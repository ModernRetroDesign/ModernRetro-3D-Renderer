// SPDX-License-Identifier: MIT
#define DOCTEST_CONFIG_IMPLEMENT
#include <doctest/doctest.h>
#include <ModernRetro3dRenderer/UiPreferences.hpp>
#include <ModernRetro3dRenderer/RecentFiles.hpp>
#include <ModernRetro3dRenderer/Localization.hpp>
#include <ModernRetro3dRenderer/LocalDiagnostics.hpp>
#include "../src/project/ProjectIo.hpp"
#include <ModernRetro3dRenderer/UiInputOwnership.hpp>
#include <ModernRetro3dRenderer/RemasterProject.hpp>
#include <nlohmann/json.hpp>
#include <array>
#include <cmath>
#include <limits>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <future>
#include <latch>

using namespace mrr::ui;
using Json=nlohmann::json;
TEST_CASE("bundled captured-scene labels and local-only policy survive catalog embedding") {
    auto language = bundledLocalization();
    CHECK(language.text("menu.capture") == "Captured Scene Viewer");
    CHECK(language.text("privacy.offline").find("Local-only") != std::string::npos);
    language.language("es");
    CHECK(language.text("menu.capture") == "Visor de escenas capturadas");
    CHECK(language.current().review == "provisional-unreviewed");
    // Exact Unicode survives JSON embedding; glyph availability alone also accepts mojibake.
    CHECK(language.text("settings.targets") == "Controles m\u00e1s grandes");
    CHECK(language.text("settings.language") == "Idioma de la aplicaci\u00f3n");
    CHECK(language.text("language.es") == "Espa\u00f1ol (borrador provisional)");
    CHECK(language.text("open.project") == "Abrir proyecto de remasterizaci\u00f3n");
    CHECK(language.text("open.hint") == "Elige un archivo de juego local o arr\u00e1stralo aqu\u00ed. La biblioteca y la configuraci\u00f3n inicial son opcionales.");
}
int main(int argc,char** argv) {
    if(argc==5&&std::string_view(argv[1])=="--owned-session-process") {
        try {
            mrr::diagnostics::Session session(argv[2]);
            const auto previous=session.previous();
            std::cout<<Json{{"previous",unsigned(previous)},{"capacityAvailable",session.capacityAvailable()}}.dump()<<std::endl;
            if(std::string_view(argv[4])!=std::to_string(unsigned(previous)))return 41;
            if(std::string_view(argv[3])=="interrupt")std::_Exit(23); // Owned non-emulator child at completed start-marker boundary.
            if(std::string_view(argv[3])!="clean")return 42;
            session.finish();return 0;
        }catch(const std::exception&){return 43;}
    }
    doctest::Context context(argc,argv);return context.run();
}
namespace {
Json catalog(std::string locale,std::initializer_list<std::pair<std::string,std::string>> rows) {
    Json j={{"format","mrr-ui-catalog"},{"version",1},{"locale",locale},{"review","provisional-unreviewed"},{"strings",Json::array()}};
    for(const auto& [key,value]:rows)j["strings"].push_back({{"key",key},{"value",value}});
    return j;
}
}
TEST_CASE("UI preference values and versions are strict without modifying old formats") {
    Preferences p;
    for(const float scale:{1.F,1.25F,1.5F,2.F})for(const auto theme:{Theme::standard,Theme::highContrastDark,Theme::highContrastLight}) {
        p.scale=scale;p.theme=theme;p.reducedMotion=true;p.largeTargets=true;p.locale="es";p.gamepadMenu=true;
        p.libraryDirectory="C:/Synthetic User/Library";
        CHECK(parsePreferences(serialize(p))==p);
    }
    auto j=Json::parse(serialize(p));
    j["version"]=4294967297ULL;CHECK_THROWS(parsePreferences(j.dump()));
    j["version"]=1;j["unexpected"]=true;CHECK_THROWS(parsePreferences(j.dump()));j.erase("unexpected");
    j["theme"]=3;CHECK_THROWS(parsePreferences(j.dump()));
    j["theme"]=0;j["scale"]=0;CHECK_THROWS(parsePreferences(j.dump()));
    p.scale=std::numeric_limits<float>::infinity();CHECK_THROWS(serialize(p));
    CHECK_THROWS(parsePreferences("{\"format\":\"a\",\"format\":\"b\"}"));
    CHECK_THROWS(parsePreferences(std::string(16385,' ')));
}
TEST_CASE("Recent local references persist without discovering or touching game files") {
    namespace fs=std::filesystem;
    const auto root=fs::temp_directory_path()/("mrr-owned-recents-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    REQUIRE(fs::create_directory(root));INFO(root.string());
    RecentStore first(root),second(root);CHECK(first.load().empty());
    RecentFile game;game.path=root/fs::path(u8"Unconfigured folder/Espa\u00f1a juego.nes");game.backend="ares";game.system="nes-ntsc";game.sha256=std::string(64,'a');
    first.remember(game);CHECK_FALSE(fs::exists(game.path.parent_path()));
    CHECK(RecentStore(root).load()==std::vector<RecentFile>{game});
    RecentFile project;project.kind=FileKind::project;project.path=root/"Never opened project";
    second.remember(project);CHECK((first.load()==std::vector<RecentFile>{project,game}));
    CHECK_FALSE(fs::exists(project.path));
    first.remember(game);CHECK((second.load()==std::vector<RecentFile>{game,project}));
    for(unsigned n=0;n<14;++n){auto next=game;next.path=root/("owned-"+std::to_string(n)+".nes");first.remember(next);}
    const auto bounded=second.load();REQUIRE(bounded.size()==12);CHECK(bounded.front().path.filename()=="owned-13.nes");CHECK(bounded.back().path.filename()=="owned-2.nes");
    const auto preferences=fs::directory_iterator(root);
    for(const auto& item:preferences)CHECK((item.path().filename()=="recent-files.json"||item.path().filename()=="recent-files.lock"));
    // Retain the small owned fixture for evidence; no user media or project was opened.
}
TEST_CASE("Recent corruption and remote references are rejected while old bytes survive") {
    namespace fs=std::filesystem;
    const auto root=fs::temp_directory_path()/("mrr-owned-recents-invalid-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    REQUIRE(fs::create_directory(root));INFO(root.string());RecentStore store(root);
    RecentFile game;game.path=root/"Missing.nes";game.sha256=std::string(64,'a');
    for(const auto* path:{"relative.nes","https://example.invalid/game.nes","//server/share/game.nes","\\\\server\\share\\game.nes"}){
        auto bad=game;bad.path=path;CHECK_THROWS(store.remember(bad));
    }
    CHECK_FALSE(fs::exists(root/"recent-files.json"));
    auto j=Json::parse(serializeRecent({game}));j["version"]=2;
    mrr::project::atomicJson(root,"recent-files.json",j);
    const auto before=mrr::project::readFile(root/"recent-files.json",65536);
    CHECK_THROWS(store.load());CHECK_THROWS(store.remember(game));
    CHECK(mrr::project::readFile(root/"recent-files.json",65536)==before);
    CHECK_THROWS(parseRecent("{\"format\":\"mrr-recent-files\",\"format\":\"other\"}"));
    CHECK_THROWS(serializeRecent({game,game}));
    CHECK_THROWS(parseRecent(std::string(65537,' ')));
    j=Json::parse(serializeRecent({game}));j["entries"][0]["unexpected"]=true;CHECK_THROWS(parseRecent(j.dump()));
    j=Json::parse(serializeRecent({game}));j["entries"][0]["sha256"]="not-a-hash";CHECK_THROWS(parseRecent(j.dump()));
}
TEST_CASE("UI high contrast includes disabled text and selection surfaces; scale is finite and bounded") {
    for(auto theme:{Theme::highContrastDark,Theme::highContrastLight}) {
        const auto p=palette(theme);
        for(auto background:{p.background,p.surface,p.selected}) {
            CHECK(contrast(p.text,background)>=4.5F);
            CHECK(contrast(p.disabled,background)>=4.5F);
        }
        CHECK(contrast(p.focus,p.background)>=3.F);
    }
    CHECK(effectiveScale(1,1)==1);CHECK(effectiveScale(1.25F,1)==1.25F);
    CHECK(effectiveScale(1.5F,1)==1.5F);CHECK(effectiveScale(2,1)==2);
    CHECK(effectiveScale(3,2)==6);CHECK(effectiveScale(3,1000)==12);
    CHECK(effectiveScale(1,std::nanf(""))==1);
    CHECK_THROWS(effectiveScale(0,1));CHECK_THROWS(contrast({-1,0,0},{0,0,0}));
}
TEST_CASE("Common application scales stay proportional on 300 and 400 percent displays") {
    for(const float display:{3.F,4.F})for(const float preference:{1.F,1.25F,1.5F,2.F}) {
        INFO("Display scale="<<display<<", requested application scale="<<preference);
        CHECK(effectiveScale(preference,display)==preference*display);
    }
}
TEST_CASE("Private UI settings use optimistic concurrency and existing atomic publication") {
    namespace fs=std::filesystem;
    const auto root=fs::temp_directory_path()/fs::path("mrr-ui-test-"+mrr::project::sha256(std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())).substr(0,20));
    // Newly owned fixture only. No existing preferences or authored data are used.
    REQUIRE(fs::create_directory(root));
    PreferenceStore first(root/"preferences"),second(root/"preferences");
    auto a=first.load();auto b=second.load();a.scale=2;a.locale="es";a.reducedMotion=true;
    first.save(a);CHECK_THROWS(second.save(b));
    CHECK(second.load()==a);
    const auto before=mrr::project::fileSha256(root/"preferences/ui.json",16384);
    auto bad=a;bad.scale=0;CHECK_THROWS(second.save(bad));
    CHECK(mrr::project::fileSha256(root/"preferences/ui.json",16384)==before);
    b=second.load();b.largeTargets=true;second.save(b);
    PreferenceStore restarted(root/"preferences");CHECK(restarted.load()==b);
    REQUIRE(fs::canonical(root).parent_path()==fs::canonical(fs::temp_directory_path()));
    REQUIRE_FALSE(fs::is_symlink(fs::symlink_status(root)));
    fs::remove_all(root); // Verified newly created immediate child of the temp directory.
}
TEST_CASE("Localization switches atomically, preserves UTF8, and falls back by stable key") {
    const auto en=parseCatalog(catalog("en",{{"menu.home","Home"},{"error.count","{count} errors"},{"items.one","{count} item"},{"items.other","{count} items"}}).dump());
    auto es=parseCatalog(catalog("es",{{"menu.home","Inicio \u2014 espa\u00f1ol"},{"items.one","{count} elemento"},{"items.other","{count} elementos"}}).dump());
    Localization l(en);l.add(es);l.language("es");CHECK(l.text("menu.home")=="Inicio \u2014 espa\u00f1ol");
    CHECK(l.text("error.count",{{"count","3"}})=="3 errors");CHECK(l.missing().contains("error.count"));
    CHECK(l.plural("items",1)=="1 elemento");CHECK(l.plural("items",2)=="2 elementos");
    CHECK_THROWS(l.language("de"));CHECK(l.language()=="es");
    l.language("en");CHECK(l.text("menu.home")=="Home");
    CHECK_THROWS(l.text("error.count"));CHECK_THROWS(l.text("error.count",{{"path","wrong"}}));
    // Braces in arguments are data and are never recursively interpreted or passed to printf.
    CHECK(l.text("error.count",{{"count","{not-a-key}"}})=="{not-a-key} errors");
    CHECK_THROWS(l.text("absent"));
}
TEST_CASE("Invalid catalogs, duplicate keys and placeholder mismatches fail closed") {
    auto en=parseCatalog(catalog("en",{{"message","Hello {name}"}}).dump());
    auto duplicate=catalog("es",{{"message","Hola"},{"message","Otro"}});CHECK_THROWS(parseCatalog(duplicate.dump()));
    auto bad=parseCatalog(catalog("es",{{"message","Hola {path}"}}).dump());CHECK_THROWS(validateTranslation(en,bad));
    auto unknown=parseCatalog(catalog("es",{{"other","Hola"}}).dump());CHECK_THROWS(validateTranslation(en,unknown));
    CHECK_THROWS(placeholders("Unclosed {name"));CHECK_THROWS(placeholders("Stray }"));
    CHECK_THROWS(parseCatalog("{\"locale\":\"es\",\"locale\":\"en\"}"));
    // The parser rejects raw malformed UTF8 rather than replacing its bytes.
    const std::array<unsigned char,1> badByte{255};
    std::string invalid="{\"strings\":\"";
    invalid.append(reinterpret_cast<const char*>(badByte.data()),badByte.size());invalid+="\"}";
    CHECK_THROWS(parseCatalog(invalid));
}
TEST_CASE("Bundled primary scope has matching placeholders and an explicitly provisional second catalog") {
    auto language=bundledLocalization();CHECK(language.current().strings.size()==131);
    language.language("es");CHECK(language.current().review=="provisional-unreviewed");
    CHECK(language.current().strings.size()==131);CHECK(language.text("menu.settings")=="Ajustes");
    CHECK(language.text("setup.progress",{{"current","2"},{"total","10"}})=="Paso 2 de 10");
}
TEST_CASE("UI return owns input until held controls are released; reopening never leaks navigation") {
    InputOwnership owner;CHECK_FALSE(owner.blocksGame());
    owner.open();CHECK(owner.blocksGame());owner.neutral(true);CHECK(owner.blocksGame());
    owner.resume();CHECK(owner.blocksGame());owner.neutral(false);CHECK(owner.blocksGame());
    owner.neutral(true);CHECK_FALSE(owner.blocksGame());
    owner.resume();owner.open();owner.neutral(true);CHECK(owner.blocksGame());
}
TEST_CASE("Diagnostic preview has an exact allowlist and requires consent to unchanged bytes") {
    using namespace mrr;diagnostics::Summary summary;summary.buildSha256=std::string(64,'a');summary.applicationVersion="0.14.0";
    summary.gpuVendor=0x10de;summary.stage=diagnostics::Stage::interfaceReady;
    const auto p=diagnostics::preview(summary,diagnostics::Outcome::unclean);
    CHECK_NOTHROW(diagnostics::validatePreview(p));
    const auto j=Json::parse(p.document);CHECK(j.at("summary").size()==16);CHECK(j.at("priorSession")=="unclean");
    // Synthetic secrets are never redacted heuristically; unknown categories
    // fail schema validation even if an attacker recalculates integrity fields.
    for(const auto* secret:{"C:/Fake User/Private/game.rom","token=FAKE_SECRET_42","FAKE_BIOS_MARKER",
        "FAKE_ROM_BYTES","FAKE_MEMORY_CARD_SIGNATURE","commercial-capture-metadata",
        "C:/Fake/recording.avi","fake.person@example.invalid"}) {
        CHECK(p.document.find(secret)==std::string::npos);
        auto bad=j;bad["summary"]["arbitraryLog"]=secret;
        bad["summarySha256"]=project::sha256(bad["summary"].dump());
        const auto bytes=bad.dump();CHECK_THROWS(diagnostics::validatePreview({bytes,project::sha256(bytes)}));
        auto invalid=summary;invalid.buildSha256=secret;CHECK_THROWS(diagnostics::preview(invalid));
    }
    auto invalid=summary;invalid.stage=diagnostics::Stage(99);CHECK_THROWS(diagnostics::preview(invalid));
    const auto root=std::filesystem::temp_directory_path()/("mrr-diagnostic-test-"+project::token());
    REQUIRE(std::filesystem::create_directory(root));INFO("Retained diagnostic fixture "<<root.string());
    CHECK_THROWS(diagnostics::exportReviewed(p,"",root/"report.json"));
    CHECK_FALSE(std::filesystem::exists(root/"report.json"));
    CHECK_NOTHROW(diagnostics::exportReviewed(p,p.sha256,root/"report.json"));
    CHECK(project::readFile(root/"report.json",16384)==p.document);
    CHECK_THROWS(diagnostics::exportReviewed(p,p.sha256,root/"report.json"));
    CHECK(project::fileSha256(root/"report.json",16384)==p.sha256);
    auto changed=p;changed.document+=" ";CHECK_THROWS(diagnostics::exportReviewed(changed,p.sha256,root/"changed.json"));
    CHECK_THROWS(diagnostics::exportReviewed(p,p.sha256,root/"missing/report.json"));
#ifdef _WIN32
    CHECK_THROWS(diagnostics::exportReviewed(p,p.sha256,L"\\\\mrr-synthetic.invalid\\share\\report.json"));
    CHECK_THROWS(diagnostics::exportReviewed(p,p.sha256,L"\\\\?\\C:\\report.json"));
#endif
    CHECK(std::distance(std::filesystem::directory_iterator(root),std::filesystem::directory_iterator{})==1);
}
TEST_CASE("Two diagnostic exports race without replacement or staging residue") {
    using namespace mrr;
    const auto root=std::filesystem::temp_directory_path()/("mrr-diagnostic-race-"+project::token());
    REQUIRE(std::filesystem::create_directory(root));INFO("Retained diagnostic race "<<root.string());
    diagnostics::Summary summary;summary.applicationVersion="0.14.0";
    summary.buildSha256=std::string(64,'a');summary.configuration=diagnostics::Build::release;
    summary.stage=diagnostics::Stage::recording;summary.error=diagnostics::Error::recordingFailed;
    const auto first=diagnostics::preview(summary);
    summary.error=diagnostics::Error::rendererFailed;
    const auto second=diagnostics::preview(summary);
    REQUIRE(first.sha256!=second.sha256);
    const auto final=root/"report.json";std::latch start(2);
    const auto publish=[&](const diagnostics::Preview& candidate){
        start.arrive_and_wait();
        try{diagnostics::exportReviewed(candidate,candidate.sha256,final);return true;}
        catch(const std::exception&){return false;}
    };
    auto a=std::async(std::launch::async,[&]{return publish(first);});
    auto b=std::async(std::launch::async,[&]{return publish(second);});
    const bool wonA=a.get(),wonB=b.get();
    REQUIRE(wonA!=wonB);
    const auto bytes=project::readFile(final,16384);
    CHECK(bytes==(wonA?first.document:second.document));
    CHECK_NOTHROW(diagnostics::validatePreview({bytes,project::sha256(bytes)}));
    CHECK(std::distance(std::filesystem::directory_iterator(root),std::filesystem::directory_iterator{})==1);
}
TEST_CASE("Local session markers preserve unclean history, exclude concurrent writers and stop at capacity") {
    using namespace mrr;const auto root=std::filesystem::temp_directory_path()/("mrr-session-test-"+project::token());
    REQUIRE(std::filesystem::create_directory(root));INFO("Retained session fixture "<<root.string());
    {
        diagnostics::Session s(root/"journal");CHECK(s.previous()==diagnostics::Outcome::noPrevious);
        CHECK_THROWS(diagnostics::Session(root/"journal"));CHECK(s.capacityAvailable());
        // No finish models an interrupted lifecycle, not a claim of native crash reproduction.
    }
    {
        diagnostics::Session s(root/"journal");CHECK(s.previous()==diagnostics::Outcome::unclean);s.finish();s.finish();
    }
    CHECK(std::filesystem::exists(root/"journal/session-1-start.json"));
    CHECK_FALSE(std::filesystem::exists(root/"journal/session-1-clean.json"));
    for(unsigned i=3;i<=32;++i){diagnostics::Session s(root/"journal");CHECK(s.previous()==diagnostics::Outcome::clean);s.finish();}
    const auto count=std::distance(std::filesystem::directory_iterator(root/"journal"),std::filesystem::directory_iterator{});
    {diagnostics::Session s(root/"journal");CHECK_FALSE(s.capacityAvailable());s.finish();}
    CHECK(std::distance(std::filesystem::directory_iterator(root/"journal"),std::filesystem::directory_iterator{})==count);
    project::writeNew(root/"journal/unknown.json","{\"privatePath\":\"C:/Synthetic/User\"}");
    CHECK_THROWS(diagnostics::Session(root/"journal"));
}
