// SPDX-License-Identifier: MIT
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "RemasterFixture.hpp"
#include "EmbeddedLicenseFixtures.hpp"
#include "../src/project/ProjectIo.hpp"
#include <ModernRetro3dRenderer/Media.hpp>
#include <ModernRetro3dRenderer/RemasterPackage.hpp>
#include <ModernRetro3dRenderer/RemasterProject.hpp>
#include <doctest/doctest.h>
#include <fstream>
#include <atomic>
#include <thread>
using namespace mrr::project;
namespace {
struct Temp {
    Path root =
        std::filesystem::temp_directory_path() /
        ("mrr-project-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    Temp() { std::filesystem::create_directory(root); }
    ~Temp() { /* Preserve failure artifacts; no broad recursive deletion. */ }
};
Document original() {
    Document d;
    d.id = "owned-project";
    d.name = "Original owned project";
    d.creator = "MRR tests";
    d.target = {"nes", "ares", "v148", "0aafd85789215e84e1e43415c07d4c88461b7899", {std::string(64, 'a')}};
    return d;
}
} // namespace
TEST_CASE("Shared validation rules preserve portable grammar and independent concurrent matches") {
    for(const auto value:{"a","0","component-199","a_b-1"})CHECK_NOTHROW(identifier(value));
    CHECK_NOTHROW(identifier(std::string(96,'a')));
    for(const auto value:{"","A","-a","_a","a.b","a/b","a b"})CHECK_THROWS(identifier(value));
    CHECK_THROWS(identifier(std::string(97,'a')));CHECK_THROWS(identifier(std::string("a\0b",3)));
    for(const auto value:{"0.0.0","0.14.0","999999999.123456789.0"})CHECK_NOTHROW(semanticVersion(value));
    for(const auto value:{"","01.0.0","0.01.0","0.0.01","1.2","1.2.3.4","1.2.3-alpha","1000000000.0.0","1.2.3\n"})CHECK_THROWS(semanticVersion(value));
    CHECK_THROWS(semanticVersion(std::string("1.2.3\0",6)));
    CHECK(safeRelative("A/b_c-1.json")=="A/b_c-1.json");
    CHECK(safeRelative(std::string(240,'a'))==std::string(240,'a'));
    CHECK_THROWS(safeRelative(std::string(241,'a')));
    for(const auto value:{"con","prn","aux","nul","com1","com2","com3","com4","com5","com6","com7","com8","com9","lpt1","lpt2","lpt3","lpt4","lpt5","lpt6","lpt7","lpt8","lpt9"}) {
        std::string upper=value;for(auto &c:upper)if(c>='a'&&c<='z')c=char(c-'a'+'A');
        CHECK_THROWS(safeRelative(value));CHECK_THROWS(safeRelative(upper+".json"));
        CHECK_THROWS(safeRelative(std::string("data/")+value+".txt"));
        CHECK_NOTHROW(safeRelative(std::string(value)+"-ok.json"));
    }
    for(const auto value:{"","/a","a/","a//b","a/../b","a/./b","a\\b","a:b","file.","file "})CHECK_THROWS(safeRelative(value));
    CHECK_THROWS(safeRelative(std::string("a\0b",3)));
    std::atomic<bool> good=true;std::vector<std::thread> workers;
    for(unsigned worker=0;worker<8;++worker)workers.emplace_back([&] {
        try {for(unsigned n=0;n<1000;++n) {
            identifier("component-199");semanticVersion("0.14.0");
            if(safeRelative("metadata/component-199.json")!="metadata/component-199.json")good=false;
            bool rejected{};try{identifier("Uppercase");}catch(const std::runtime_error&){rejected=true;}
            if(!rejected)good=false;
        }}catch(...){good=false;}
    });
    for(auto &worker:workers)worker.join();CHECK(good.load());
}
TEST_CASE("Build-time notice embedding preserves exact text bytes and chunk boundaries") {
    const auto joined = [](const auto& chunks) {
        std::string result;
        for (const auto* chunk : chunks) result += chunk;
        return result;
    };
    CHECK(joined(license_fixture::lf) == "First\nSecond\n");
    CHECK(joined(license_fixture::crlf) == "First\r\nSecond\r\n");
    CHECK(joined(license_fixture::mixed) == "Quotes \" and backslash \\; UTF-8: \xc3\xb1\nSecond\r\n");
    CHECK(joined(license_fixture::boundary) == std::string(1100, 'x') + "\r\nEnd\n");
    CHECK(joined(license_fixture::empty).empty());
}
TEST_CASE("SHA-256 known vectors and streaming integrity") {
    CHECK(projectLicenseNotices().at("MIT") ==
          readFile(Path(MRR_PROJECT_PROFILES).parent_path() / "LICENSE", 32768));
    CHECK(sha256("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    CHECK(sha256("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    Temp t;
    Vault v(t.root);
    auto bytes = std::string(1000000, 'a');
    auto f = v.put(bytes);
    CHECK(f.sha256 == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
    CHECK(fileSha256(v.blob(f), bytes.size()) == f.sha256);
}
TEST_CASE("coordinating projects roundtrip existing documents and independent Save As") {
    Temp t;
    auto s = Session::create(t.root / "project", original());
    auto f = s->vault().put("{\"original\":true}");
    s->edit("Import original material", [&](Document &d) {
        d.files["materials/original.json"] = f;
        d.components.push_back({"material",
                                "material",
                                "materials/original.json",
                                {"materials/original.json"},
                                {},
                                {"material/original"}});
    });
    REQUIRE(s->dirty());
    s->save();
    const auto rev = s->savedRevision();
    auto copy = s->saveAs(t.root / "independent");
    CHECK(copy->document() == s->document());
    CHECK(!copy->dirty());
    copy->close(Close::discard);
    copy.reset();
    CHECK(s->close(Close::save));
    s.reset();
    s = Session::open(t.root / "project");
    CHECK(s->savedRevision() == rev);
    CHECK(s->document().files.size() == 1);
    CHECK(!s->recovery().interrupted);
    CHECK_THROWS(Session::open(t.root / "project"));
    s->close(Close::discard);
}
TEST_CASE("multistep undo redo dirty state branch invalidation and safe edit failure") {
    Temp t;
    auto s = Session::create(t.root / "project", original());
    s->edit("Name", [](Document &d) { d.name = "Changed"; });
    s->edit("Creator", [](Document &d) { d.creator = "Changed"; });
    s->undo();
    CHECK(s->document().name == "Changed");
    CHECK(s->document().creator == "MRR tests");
    s->undo();
    CHECK(!s->dirty());
    s->redo();
    CHECK(s->dirty());
    CHECK_THROWS(s->edit("Invalid", [](Document &d) { d.id = "../bad"; }));
    CHECK(s->canRedo());
    CHECK(s->document().id == "owned-project");
    s->edit("Branch", [](Document &d) { d.name = "Branch"; });
    CHECK(!s->canRedo());
    CHECK(!s->close(Close::cancel));
    CHECK(s->dirty());
    s->close(Close::discard);
}
TEST_CASE("autosave recovery preserves manual saved revision") {
    Temp t;
    auto s = Session::create(t.root / "project", original());
    const auto saved = s->savedRevision();
    s->edit("Unsaved", [](Document &d) { d.name = "Recovered"; });
    s->autosave();
    s.reset();
    s = Session::open(t.root / "project");
    REQUIRE(s->recovery().interrupted);
    REQUIRE(s->recovery().candidates.size() == 1);
    const auto id = s->recovery().candidates.back();
    CHECK(!s->compareRecovery(id).empty());
    CHECK(s->document().name == "Original owned project");
    s->recover(id);
    CHECK(s->dirty());
    CHECK(s->document().name == "Recovered");
    CHECK(s->savedRevision() == saved);
    s->save();
    s->close(Close::save);
}
TEST_CASE("external head conflicts and failure before pointer preserve old saved document") {
    Temp t;
    auto s = Session::create(t.root / "project", original());
    const auto head = readFile(t.root / "project/head.json", 4096);
    s->edit("Edit", [](Document &d) { d.name = "New revision"; });
    Operation fail;
    fail.boundary = [](auto phase) {
        if (phase == "before-head")
            throw std::runtime_error("injected I/O failure");
    };
    CHECK_THROWS(s->save(fail));
    CHECK(readFile(t.root / "project/head.json", 4096) == head);
    atomicJson(t.root / "project", "head.json", {{"schema", 1}, {"revision", std::string(64, '0')}});
    CHECK_THROWS(s->save());
    atomicJson(t.root / "project", "head.json", Json::parse(head));
    s->close(Close::discard);
}
TEST_CASE("unsafe paths cycles limits corrupt recovery and missing assets are contained") {
    for (auto p : {"../x", "/x", "x\\y", "CON.txt", "con.txt", "x/../y", "x./y", "x:y", "a//b"})
        CHECK_THROWS(safeRelative(p));
    Temp t;
    auto s = Session::create(t.root / "project", original());
    auto f = s->vault().put("original");
    s->edit("Asset", [&](Document &d) { d.files["assets/source.rgba"] = f; });
    s->save();
    {
        std::ofstream out(s->vault().blob(f));
        out << "modified";
    }
    CHECK_THROWS(s->save());
    atomicJson(t.root / "project", "autosaves.json", Json::array({"invalid"}));
    s.reset();
    s = Session::open(t.root / "project");
    CHECK(!s->recovery().issues.empty());
    CHECK(s->recovery().candidates.empty());
    s->close(Close::discard);
    auto d = original();
    d.components = {{"a", "metadata", "", {}, {"b"}, {}}, {"b", "metadata", "", {}, {"a"}, {}}};
    CHECK_THROWS(validate(d));
}
TEST_CASE("complete directory packages verify rights closure integrity and clean import") {
    Temp t;
    auto s = Session::create(t.root / "source", original());
    Rights rights{"MRR tests", "MIT", "Original test authorship", "MRR tests", {}, true, true, true};
    auto file = s->vault().put("{\"style\":\"original\"}", rights);
    s->edit("Owned module", [&](Document &d) {
        d.files["art/style.json"] = file;
        d.components.push_back(
            {"style", "metadata", "art/style.json", {"art/style.json"}, {}, {"art/global"}});
    });
    s->save();
    Package p;
    p.project = s->document();
    exportPackage(s->vault(), p, t.root / "package");
    CHECK(inspectPackage(t.root / "package").project == s->document());
    auto imported = importPackage(t.root / "package", t.root / "import");
    CHECK(imported->document() == s->document());
    imported->close(Close::save);
    {
        std::ofstream out(t.root / "package/art/style.json");
        out << "{}";
    }
    CHECK_THROWS(inspectPackage(t.root / "package"));
    {
        std::ofstream out(t.root / "package/art/style.json");
        out << "{\"style\":\"original\"}";
    }
    {
        std::ofstream out(t.root / "package/unknown.exe");
        out << "untrusted";
    }
    CHECK_THROWS(inspectPackage(t.root / "package"));
    auto unreviewed = p;
    unreviewed.project.files.begin()->second.rights.reviewed = false;
    CHECK_THROWS(exportPackage(s->vault(), unreviewed, t.root / "unreviewed"));
    CHECK(!std::filesystem::exists(t.root / "unreviewed"));
    auto noticesMissing = p;
    noticesMissing.notices.clear();
    CHECK_THROWS(exportPackage(s->vault(), noticesMissing, t.root / "missing-notices"));
    CHECK(!std::filesystem::exists(t.root / "missing-notices"));
    s->close(Close::save);
}
TEST_CASE("registry lifecycle conflicts order failure rollback and safe uninstall") {
    Temp t;
    auto s = Session::create(t.root / "project", original());
    Rights rights{"MRR tests", "MIT", "Original test authorship", "MRR tests", {}, true, true, true};
    auto a = s->vault().put("{\"value\":1}", rights);
    auto b = s->vault().put("{\"value\":2}", rights);
    Package p;
    p.project = s->document();
    p.project.files["art/style.json"] = a;
    p.project.components = {
        {"style", "metadata", "art/style.json", {"art/style.json"}, {}, {"sprite/player", "audio/title"}}};
    exportPackage(s->vault(), p, t.root / "pack-a");
    auto q = p;
    q.project.id = "other-pack";
    q.project.files["art/style.json"] = b;
    exportPackage(s->vault(), q, t.root / "pack-b");
    std::filesystem::create_directory(t.root / "registry");
    Registry registry(t.root / "registry");
    registry.install(t.root / "pack-a");
    CHECK(!registry.snapshot().installed.at(p.project.id).enabled);
    registry.enabled(p.project.id, true);
    registry.install(t.root / "pack-b", true);
    REQUIRE(registry.conflicts().size() == 3);
    CHECK(registry.conflicts()[0].winner == q.project.id);
    auto view = registry.activeRoot(p.project.target);
    CHECK(readFile(view / "art/style.json", 1024) == "{\"value\":2}");
    registry.order(p.project.id, 50);
    view = registry.activeRoot(p.project.target);
    CHECK(readFile(view / "art/style.json", 1024) == "{\"value\":1}");
    registry.enabled(p.project.id, false);
    view = registry.activeRoot(p.project.target);
    CHECK(readFile(view / "art/style.json", 1024) == "{\"value\":2}");
    auto update = p;
    update.project.revision = "1.1.0";
    update.project.files["art/style.json"] = b;
    exportPackage(s->vault(), update, t.root / "update");
    Operation fail;
    fail.boundary = [](auto phase) {
        if (phase == "before-registry-head")
            throw std::runtime_error("registry I/O failure");
    };
    CHECK_THROWS(registry.upgrade(t.root / "update", fail));
    CHECK(registry.snapshot().installed.at(p.project.id).package.project.revision == "1.0.0");
    registry.refresh();
    CHECK(registry.snapshot().installed.at(p.project.id).package.project.revision == "1.0.0");
    registry.upgrade(t.root / "update");
    CHECK(registry.snapshot().installed.at(p.project.id).package.project.revision == "1.1.0");
    registry.rollback(p.project.id);
    CHECK(registry.snapshot().installed.at(p.project.id).package.project.revision == "1.0.0");
    {
        std::ofstream out(t.root / "registry/unknown-user-file.txt");
        out << "preserve";
    }
    registry.uninstall(p.project.id);
    CHECK(registry.snapshot().installed.size() == 1);
    CHECK(registry.validate().ok());
    CHECK(std::filesystem::exists(t.root / "registry/unknown-user-file.txt"));
    CHECK(std::filesystem::exists(s->vault().blob(a)));
    registry.enabled(q.project.id, false);
    view = registry.activeRoot(p.project.target);
    CHECK(std::filesystem::is_empty(view));
    registry.uninstall(q.project.id);
    CHECK(registry.snapshot().installed.empty());
    s->close(Close::save);
}
TEST_CASE("existing owned visual dependency collector and portable missing asset checks") {
    const Path root = MRR_PROJECT_PROFILES;
    Document d = original();
    d.target.system = "nes-ntsc";
    d.target.sha256 = {fixture::hash};
    Component c{"owned-ui", "visual", "visuals/interface-art.json", {}, {}, {"visual/interface"}};
    const auto deps = componentDependencies(root, c, d.target);
    CHECK(deps.size() > 5);
    CHECK(std::ranges::find(deps, "visuals/interface-art.json") != deps.end());
    Temp t;
    auto s = Session::create(t.root / "project", d);
    captureComponent(*s, root, c);
    CHECK(s->document().files.size() == deps.size());
    s->vault().materialize(s->document(), t.root / "view");
    CHECK(preflight(s->document(), t.root / "view", false).ok());
    CHECK(!preflight(s->document(), t.root / "view", true).ok());
    s->close(Close::save);
}
TEST_CASE("owned complete project closes over actual visual rig atlas audio movie subtitle environment and "
          "art assets") {
    if (!mrr::media::available()) {
        CHECK(!mrr::media::available());
        return;
    }
    Temp t;
    fixture::source(Path(MRR_PROJECT_PROFILES).parent_path(), t.root / "owned-source");
    auto s = Session::create(t.root / "project", fixture::document());
    fixture::capture(*s, t.root / "owned-source");
    CHECK(s->document().components.size() == 9);
    CHECK(s->document().files.size() > 25);
    s->save();
    Package p;
    p.project = s->document();
    exportPackage(s->vault(), p, t.root / "complete-package");
    const auto inspected = inspectPackage(t.root / "complete-package");
    CHECK(inspected.project == s->document());
    bool audio{}, movie{}, rig{}, png{};
    for (const auto &[path, f] : p.project.files) {
        static_cast<void>(f);
        const auto ext = Path(path).extension();
        audio |= ext == ".wav" || ext == ".ogg" || ext == ".flac";
        movie |= ext == ".webm";
        rig |= ext == ".glb";
        png |= ext == ".png";
    }
    CHECK(audio);
    CHECK(movie);
    CHECK(rig);
    CHECK(png);
    auto imported = importPackage(t.root / "complete-package", t.root / "clean-import");
    CHECK(imported->document() == s->document());
    imported->close(Close::save);
    s->close(Close::save);
}
TEST_CASE(
    "autosave retention removes obsolete checkpoints while preserving saved revisions and shared assets") {
    Temp t;
    Limits limits;
    limits.history = 1;
    limits.autosaves = 2;
    auto s = Session::create(t.root / "project", original(), limits);
    const auto saved = s->savedRevision();
    for (unsigned i = 0; i < 7; ++i) {
        auto f = s->vault().put("Original generation " + std::to_string(i));
        s->edit("Generation", [&](Document &d) { d.files["assets/generation.rgba"] = f; });
        s->autosave();
    }
    const auto index = Json::parse(readFile(t.root / "project/autosaves.json", 16384));
    CHECK(index.size() == 2);
    unsigned revisions{};
    for (const auto &e : std::filesystem::directory_iterator(t.root / "project/revisions")) {
        static_cast<void>(e);
        ++revisions;
    }
    CHECK(revisions == 3);
    CHECK(std::filesystem::exists(t.root / "project/revisions" / (saved + ".json")));
    unsigned hashes{};
    Operation count;
    count.progress = [&](auto phase, unsigned, unsigned) { hashes += phase == "hash"; };
    s->autosave(count);
    CHECK(hashes == 0);
    s->autosavePolicy(false, std::chrono::seconds(1), std::chrono::seconds(0));
    s->edit("Disabled", [](Document &d) { d.name = "No autosave"; });
    s->autosave();
    CHECK(Json::parse(readFile(t.root / "project/autosaves.json", 16384)) == index);
    s->close(Close::discard);
    s = Session::open(t.root / "project", limits);
    CHECK(s->recovery().candidates.empty());
    CHECK(!s->tick(std::chrono::steady_clock::now() + std::chrono::hours(1)));
    s->close(Close::discard);
}
TEST_CASE(
    "portable packages reject protected payloads aliases unknown fields links corrupt JSON and bounds") {
    Temp t;
    auto s = Session::create(t.root / "project", original());
    auto f = s->vault().put("{\"format\":\"mrr-observation\",\"version\":1}", fixture::rights());
    Package p;
    p.project = s->document();
    p.project.files["metadata/source.json"] = f;
    p.project.components = {
        {"source", "metadata", "metadata/source.json", {"metadata/source.json"}, {}, {"metadata/source"}}};
    CHECK_THROWS(exportPackage(s->vault(), p, t.root / "private-source"));
    for(const auto&format:{"mrr-private-progress-export","mrr-private-progress-device","mrr-controller-preferences","mrr-controller-profile","mrr-game-set","mrr-private-launch",
            "mrr-private-startup-report","mrr-private-renderer-cache-directory","mrr-private-pipeline-cache-index","mrr-private-vulkan-pipeline-cache",
            "mrr-private-photo-bookmark","mrr-private-recording-session","mrr-display-preferences","mrr-presentation-preferences","mrr-display-output-preferences"}){
        auto privateFile=s->vault().put(Json{{"format",format},{"version",1}}.dump(),fixture::rights());
        p.project.files["metadata/source.json"]=privateFile;
        CHECK_THROWS(exportPackage(s->vault(),p,t.root/(std::string("rejected-")+format)));
    }
    auto d = original();
    d.files["assets/x.json"] = f;
    d.files["Assets/X.json"] = f;
    CHECK_THROWS(validate(d));
    p.project.files.clear();
    p.project.components.clear();
    exportPackage(s->vault(), p, t.root / "valid");
    auto j = Json(p);
    j["execute"] = "never";
    atomicJson(t.root / "valid", "package.json", j);
    CHECK_THROWS(inspectPackage(t.root / "valid"));
    j = Json(p);
    j["version"] = 1.0;
    atomicJson(t.root / "valid", "package.json", j);
    CHECK_THROWS(inspectPackage(t.root / "valid"));
    atomicJson(t.root / "valid", "package.json", Json(p));
    {
        std::ofstream out(t.root / "valid/unexpected.json");
        out << "{}";
    }
    CHECK_THROWS(inspectPackage(t.root / "valid"));
    std::filesystem::remove(t.root / "valid/unexpected.json");
    {
        std::ofstream out(t.root / "valid/package.json");
        out << "{\"version\":1,\"version\":2}";
    }
    CHECK_THROWS(inspectPackage(t.root / "valid"));
    atomicJson(t.root / "valid", "package.json", Json(p));
    Limits tiny;
    tiny.documentBytes = 4;
    CHECK_THROWS(inspectPackage(t.root / "valid", tiny));
    auto owned = s->vault().put("{}", fixture::rights());
    p.project.files["metadata/safe.json"] = owned;
    p.project.components = {
        {"safe", "metadata", "metadata/safe.json", {"metadata/safe.json"}, {}, {"metadata/safe"}}};
    exportPackage(s->vault(), p, t.root / "linked");
    std::filesystem::create_hard_link(t.root / "linked/metadata/safe.json", t.root / "alias.json");
    CHECK_THROWS(inspectPackage(t.root / "linked"));
    CHECK(readFile(t.root / "valid/package.json", 4096).size() > 0);
    CHECK_THROWS(Session::open(t.root));
    CHECK(!std::filesystem::exists(t.root / "writer.lock"));
    s->close(Close::save);
}
TEST_CASE("required installed dependencies and semantic conflicts fail before changing registry head") {
    Temp t;
    auto s = Session::create(t.root / "project", original());
    Package base;
    base.project = s->document();
    exportPackage(s->vault(), base, t.root / "base");
    std::filesystem::create_directory(t.root / "registry");
    Registry r(t.root / "registry");
    r.install(t.root / "base", true);
    auto dependent = base;
    dependent.project.id = "dependent";
    dependent.requiresPackages = {{base.project.id, "1.0.0", false}};
    exportPackage(s->vault(), dependent, t.root / "dependent");
    r.install(t.root / "dependent", true);
    const auto head = readFile(t.root / "registry/registry-head.json", 4096);
    CHECK_THROWS(r.enabled(base.project.id, false));
    CHECK_THROWS(r.uninstall(base.project.id));
    CHECK(readFile(t.root / "registry/registry-head.json", 4096) == head);
    CHECK(r.snapshot().installed.at(base.project.id).enabled);
    auto missing = base;
    missing.project.id = "missing-required";
    missing.requiresPackages = {{"not-installed", "1.0.0", false}};
    exportPackage(s->vault(), missing, t.root / "missing");
    CHECK_THROWS(r.install(t.root / "missing", true));
    CHECK(readFile(t.root / "registry/registry-head.json", 4096) == head);
    auto decoder =
        s->vault().put(mrr::analysis::serializeProgram(mrr::analysis::DecoderProgram{}), fixture::rights());
    auto one = base;
    one.project.id = "decoder-one";
    one.project.files["authoring/decoder.json"] = decoder;
    one.project.components = {
        {"decoder", "decoder", "authoring/decoder.json", {"authoring/decoder.json"}, {}, {"decoder/active"}}};
    exportPackage(s->vault(), one, t.root / "one");
    r.install(t.root / "one", true);
    auto program = mrr::analysis::DecoderProgram{};
    program.scene = "different-contract";
    auto two = one;
    two.project.id = "decoder-two";
    two.project.files["authoring/decoder.json"] =
        s->vault().put(mrr::analysis::serializeProgram(program), fixture::rights());
    exportPackage(s->vault(), two, t.root / "two");
    CHECK_THROWS(r.install(t.root / "two", true));
    CHECK(!r.snapshot().installed.contains(two.project.id));
    CHECK(r.validate().ok());
    s->close(Close::save);
}
TEST_CASE("two-phase package publication preserves HEAD until prepared consumers are ready") {
    Temp t;
    auto s = Session::create(t.root / "project", original());
    Package p;
    p.project = s->document();
    exportPackage(s->vault(), p, t.root / "package");
    std::filesystem::create_directory(t.root / "registry");
    Registry r(t.root / "registry");
    auto install = r.stage({PackageAction::install, t.root / "package"});
    CHECK(r.snapshot().installed.empty());
    CHECK_FALSE(std::filesystem::exists(t.root / "registry/registry-head.json"));
    r.commit(*install);
    r.cleanup(*install);
    CHECK_FALSE(r.snapshot().installed.at(p.project.id).enabled);
    const auto oldHead = readFile(t.root / "registry/registry-head.json", 4096);
    auto cancelled = r.stage({PackageAction::enabled, {}, p.project.id, {}, true});
    REQUIRE(cancelled->view(p.project.target));
    CHECK(readFile(t.root / "registry/registry-head.json", 4096) == oldHead);
    cancelled.reset();
    auto enabling = r.stage({PackageAction::enabled, {}, p.project.id, {}, true});
    Operation fail;
    fail.boundary = [](std::string_view phase) {
        if (phase == "before-transaction-head")
            throw std::runtime_error("injected precommit failure");
    };
    CHECK_THROWS(r.commit(*enabling, fail));
    CHECK_FALSE(enabling->committed());
    CHECK(readFile(t.root / "registry/registry-head.json", 4096) == oldHead);
    auto stale = r.stage({PackageAction::order, {}, p.project.id, {}, false, 1});
    fail.boundary = [](std::string_view phase) {
        if (phase == "after-transaction-head")
            throw std::runtime_error("injected postcommit failure");
    };
    CHECK_THROWS(r.commit(*enabling, fail));
    CHECK(enabling->committed());
    CHECK(r.snapshot().installed.at(p.project.id).enabled);
    r.acknowledge(*enabling, p.project.target);
    r.cleanup(*enabling);
    CHECK_THROWS(r.commit(*stale));
    CHECK(r.validate().ok());
    s->close(Close::save);
}
TEST_CASE("uninstall cleanup preserves preexisting blobs and unrelated view files") {
    Temp t;
    auto s = Session::create(t.root / "project", original());
    auto file = s->vault().put("{\"original\":true}", fixture::rights());
    Package p;
    p.project = s->document();
    p.project.files["data/original.json"] = file;
    p.project.components = {
        {"data", "metadata", "data/original.json", {"data/original.json"}, {}, {"data/original"}}};
    exportPackage(s->vault(), p, t.root / "package");
    std::filesystem::create_directories(t.root / "registry/blobs");
    std::filesystem::copy_file(s->vault().blob(file), t.root / "registry/blobs" / file.sha256);
    Registry r(t.root / "registry");
    auto installation = r.stage({PackageAction::install, t.root / "package", {}, {}, true});
    r.commit(*installation);
    r.acknowledge(*installation, p.project.target);
    r.cleanup(*installation);
    const auto oldView = installation->view(p.project.target)->root;
    {
        std::ofstream unknown(oldView / "user-note.txt");
        unknown << "preserve";
    }
    auto removal = r.stage({PackageAction::uninstall, {}, p.project.id});
    r.commit(*removal);
    r.acknowledge(*removal, p.project.target);
    r.cleanup(*removal);
    CHECK(r.snapshot().installed.empty());
    CHECK(std::filesystem::exists(t.root / "registry/blobs" / file.sha256));
    CHECK(readFile(oldView / "user-note.txt", 4096) == "preserve");
    CHECK_FALSE(std::filesystem::exists(oldView / "data/original.json"));
    CHECK(std::filesystem::exists(s->vault().blob(file)));
    s->close(Close::save);
}
TEST_CASE("portable preflight identifies renamed private renderer cache and AVI contents") {
    Temp t;auto s=Session::create(t.root/"project",original());
    for(auto [payload,code]:{std::pair{"MRRVKC1\nowned synthetic cache","private-cache"},
                            std::pair{"RIFF....AVI owned synthetic header MRR_PRIVATE_RECORDING","private-recording"}}) {
        auto d=s->document();d.files["assets/renamed.webm"]=s->vault().put(payload,fixture::rights());
        const auto view=t.root/(std::string("view-")+code);s->vault().materialize(d,view);
        const auto checked=preflight(d,view,true);
        CHECK(std::ranges::any_of(checked.findings,[&](const auto &f){return f.code==code&&f.blocking;}));
        Package p;p.project=d;CHECK_THROWS(exportPackage(s->vault(),p,t.root/(std::string("rejected-")+code)));
    }
    s->close(Close::discard);
}
TEST_CASE("package declarations and exact notices survive private import and portable reexport") {
    Temp t;
    auto s = Session::create(t.root / "project", original());
    auto rights = fixture::rights();
    rights.license = "Original-MIT";
    const auto file = s->vault().put("{}", rights);
    s->edit("Package metadata", [&](Document &d) {
        d.files["metadata/original.json"] = file;
        d.components = {{"metadata",
                         "metadata",
                         "metadata/original.json",
                         {"metadata/original.json"},
                         {},
                         {"metadata/original"}}};
        d.authoring["packageDependencies"] = std::vector<Dependency>{{"shared-original", "1.2.3", true}};
        d.authoring["packageConflicts"] = std::vector<std::string>{"incompatible-original"};
        d.authoring["packageLimitations"] = "Authored fixture only";
        d.authoring["packageNotices"] = {{rights.license, projectLicenseNotices().at("MIT")}};
        d.authoring["private-editor"] = "Private draft excluded";
    });
    auto p = packageProjection(s->document());
    CHECK(p.project.authoring.empty());
    CHECK(p.notices.size() == 1);
    exportPackage(s->vault(), p, t.root / "package");
    auto imported = importPackage(t.root / "package", t.root / "imported");
    CHECK_FALSE(imported->document().authoring.contains("private-editor"));
    CHECK(Json(packageProjection(imported->document())) == Json(p));
    imported->close(Close::save);
    s->close(Close::save);
}
TEST_CASE("complete packages carry a validated original texture larger than legacy interchange limits") {
    Temp t;
    fixture::source(Path(MRR_PROJECT_PROFILES).parent_path(), t.root / "source");
    auto atlas = Json::parse(readFile(t.root / "source/assets/enhanced2d/oversized.json", 1024 * 1024));
    atlas["width"] = 2048;
    atlas["height"] = 2048;
    atlas["texture"] = "m25-large.rgba";
    atomicJson(t.root / "source", "assets/enhanced2d/m25-large.json", atlas);
    const std::string pixels(2048 * 2048 * 4, char(127));
    {
        std::ofstream output(t.root / "source/assets/enhanced2d/m25-large.rgba", std::ios::binary);
        output.write(pixels.data(), std::streamsize(pixels.size()));
        REQUIRE(bool(output));
    }
    auto visual = Json::parse(readFile(t.root / "source/visuals/m25-owned-visual.json", 4 * 1024 * 1024));
    visual["assets"].push_back(
        {{"id", "m25-large"}, {"kind", "atlas"}, {"file", "assets/enhanced2d/m25-large.json"}});
    atomicJson(t.root / "source", "visuals/m25-owned-visual.json", visual);
    auto s = Session::create(t.root / "project", fixture::document());
    auto component = fixture::components().front();
    std::map<std::string, Rights> rights;
    for (const auto &path : componentDependencies(t.root / "source", component, s->document().target))
        rights[path] = fixture::rights();
    captureComponent(*s, t.root / "source", component, rights);
    Package p;
    p.project = s->document();
    exportPackage(s->vault(), p, t.root / "package");
    auto checked = inspectPackage(t.root / "package");
    CHECK(checked.project.files.at("assets/enhanced2d/m25-large.rgba").bytes == 16 * 1024 * 1024);
    CHECK(preflight(checked.project, t.root / "package", true).ok());
    Limits small;
    small.fileBytes = 4 * 1024 * 1024;
    CHECK_THROWS(inspectPackage(t.root / "package", small));
    s->close(Close::save);
}
