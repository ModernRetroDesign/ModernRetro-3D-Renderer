// SPDX-License-Identifier: MIT
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>
#include <ModernRetro3dRenderer/GameLibrary.hpp>
#include <ModernRetro3dRenderer/NativeCompatibility.hpp>
#include <chrono>
#include <fstream>
#include <nlohmann/json.hpp>
using namespace mrr;
using namespace mrr::compatibility;
namespace {
int run(const std::vector<std::string>& args,const std::function<bool()>& cancelled={}) {
    std::vector<std::string_view> views;for(const auto& arg:args)views.push_back(arg);return runLibraryCommand(views,cancelled);
}
nlohmann::json document(const std::filesystem::path& path){return nlohmann::json::parse(analysis::readLocalJson(path));}
}
TEST_CASE("Relative scan output resolves outside the library without weakening source rejection") {
    const auto root=std::filesystem::path(MRR_TEST_PROFILES).parent_path()/"out/b17"/
        ("relative-output-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directories(root/"library");
    std::filesystem::create_directory(root/"workspace");
    const auto rom=root/"library/original.nes";
    std::filesystem::copy_file(MRR_ANALYSIS_NES_ROM,rom);
    const auto before=fileSha256(rom,1024*1024);
    struct RestoreDirectory {
        std::filesystem::path previous=std::filesystem::current_path();
        ~RestoreDirectory(){std::error_code error;std::filesystem::current_path(previous,error);}
    } restore;
    std::filesystem::current_path(root/"workspace");
    const auto scan=[&](std::string output) {
        return run({"--library",(root/"library").string(),"--profiles",MRR_TEST_PROFILES,
                    "--output",std::move(output),"--scan-only"});
    };
    CHECK(scan("test-results/milestone14")==0);
    CHECK(std::filesystem::is_regular_file(root/"workspace/test-results/milestone14/catalog.private.json"));
    CHECK(scan((root/"absolute-output").string())==0);
    CHECK(std::filesystem::is_regular_file(root/"absolute-output/catalog.private.json"));
    CHECK_THROWS_WITH(scan(""),"Output path is required");
    for(const auto& output:{(root/"library").string(),(root/"library/nested").string(),std::string("../library/inside")}) {
        CHECK_THROWS_WITH(scan(output),"Output must be outside the source game library");
    }
    CHECK_THROWS_WITH(scan((root/"workspace/../library/dot-normalized").string()),
                      "Output must be outside the source game library");
    // On this Windows filesystem a case alias names the same existing source.
    // Its spelling must not turn a source-child output into a sibling output.
    if(std::filesystem::is_directory(root/"LIBRARY")) {
        CHECK_THROWS_WITH(scan((root/"LIBRARY/case-alias").string()),
                          "Output must be outside the source game library");
        CHECK_FALSE(std::filesystem::exists(root/"library/case-alias"));
    }
    CHECK_FALSE(std::filesystem::exists(root/"library/catalog.private.json"));
    CHECK_FALSE(std::filesystem::exists(root/"library/nested"));
    CHECK_FALSE(std::filesystem::exists(root/"library/inside"));
    CHECK_FALSE(std::filesystem::exists(root/"library/dot-normalized"));
    CHECK(fileSha256(rom,1024*1024)==before);
}
TEST_CASE("M17 native batch isolates failures, times out, cancels and resumes exact successful profile analysis") {
    const auto root=std::filesystem::path(MRR_TEST_PROFILES).parent_path()/"out/b17"/std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    std::filesystem::create_directories(root/"library");
    const auto rom=root/"library/original.nes";std::filesystem::copy_file(MRR_ANALYSIS_NES_ROM,rom);
    const auto invalid=root/"library/original-invalid.nes";{std::ofstream out(invalid,std::ios::binary);out<<"Original invalid file fixture; no game content";}
    LibraryCatalog catalog;catalog.root=root/"library";catalog.files=catalog.hashed=2;
    LibraryEntry good;good.id="original-native-fixture";good.system="nes-ntsc";good.backend="ares";good.title="Original Signal Yard";
    good.format="nes";good.path=rom;good.sha256=fileSha256(rom,1024*1024);good.bytes=std::filesystem::file_size(rom);good.executable=true;good.profile="signal-yard";
    auto bad=good;bad.id="original-invalid-fixture";bad.title="Original invalid input";bad.profile.clear();bad.path=invalid;bad.sha256=fileSha256(invalid,1024*1024);bad.bytes=std::filesystem::file_size(invalid);
    catalog.entries={bad,good};analysis::writeLocalJson(root,"catalog.private.json",catalog.serialize(true));
    const std::vector<std::string> base{"--catalog",(root/"catalog.private.json").string(),"--profiles",MRR_TEST_PROFILES,"--run", "--systems","nes-ntsc",
        "--max-games-per-system","2","--process-memory-mib","1024"};
    auto args=base;args.insert(args.end(),{"--output",(root/"isolated").string(),"--timeout","30","--warmup","80","--repeat","1",
        "--profile-analysis","--analysis-frames","8","--analysis-memory-bytes","64","--profile-output",(root/"drafts").string()});
    CHECK(run(args)==1);const auto first=document(root/"isolated/batch-summary.json");REQUIRE(first.at("runs").size()==2);
    CHECK(first.at("completed")==2);CHECK(first.at("failed")==1);
    const auto successful=std::ranges::find_if(first.at("runs"),[](const auto& row){return row.at("process")=="exit-0";});REQUIRE(successful!=first.at("runs").end());
    CHECK(successful->at("profileAnalysis")=="draft-generated");const auto runId=successful->at("run").get<std::string>();
    CHECK(std::filesystem::is_regular_file(root/"drafts"/runId/"wizard.json"));
    auto resume=args;resume.push_back("--resume");CHECK(run(resume)==1);const auto resumed=document(root/"isolated/batch-summary.json");
    const auto retained=std::ranges::find_if(resumed.at("runs"),[&](const auto& row){return row.at("run")==runId;});CHECK(retained!=resumed.at("runs").end());
    auto bounded=base;bounded.insert(bounded.end(),{"--hashes",good.sha256,"--output",(root/"timeout").string(),"--timeout","1","--warmup","3000","--repeat","16"});
    CHECK(run(bounded)==1);const auto timed=document(root/"timeout/batch-summary.json");REQUIRE(timed.at("runs").size()==1);
    CHECK(timed.at("runs")[0].at("process")=="timeout");CHECK(timed.at("completed")==0);
    auto cancelled=base;cancelled.insert(cancelled.end(),{"--hashes",good.sha256,"--output",(root/"cancelled").string(),"--timeout","30","--warmup","3000","--repeat","16"});
    const auto started=std::chrono::steady_clock::now();
    CHECK(run(cancelled,[&]{return std::chrono::steady_clock::now()-started>std::chrono::seconds(2);})==3);
    const auto stopped=document(root/"cancelled/batch-summary.json");CHECK(stopped.at("cancelled")==true);CHECK(stopped.at("completed")==0);
    REQUIRE(stopped.at("runs").size()==1);CHECK(stopped.at("runs")[0].at("process")=="cancelled");
}
