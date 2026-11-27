// SPDX-License-Identifier: MIT
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>
#include <ModernRetro3dRenderer/ProfileWorkbench.hpp>
#include <ModernRetro3dRenderer/ProfileBootstrap.hpp>
#include <ModernRetro3dRenderer/ProfileExchange.hpp>
#include <ModernRetro3dRenderer/ProfileTemplates.hpp>
#include <ModernRetro3dRenderer/ProfileWizard.hpp>
#include <ModernRetro3dRenderer/ProfileAnalysis.hpp>
#include <ModernRetro3dRenderer/ProceduralReconstruction.hpp>
#include <chrono>
#include <nlohmann/json.hpp>
using namespace mrr;
using namespace mrr::authoring;
using namespace mrr::compatibility;
namespace {
Game fixture() {
    Game g;g.id="workbench-original-nes";g.system="nes-ntsc";g.title="Original Signal Yard";
    g.sha256="9f0eae1d16e1ddb6f08f2c4925e7989d7a6ba7d93987bdb6e04af6b5a67d2421";
    g.backend={"ares","v148","test-pin",std::string(64,'a')};return g;
}
}
TEST_CASE("M17 coverage separates catalog existence, source declarations and actual profile scenario evidence") {
    ProfileManager manager(MRR_TEST_PROFILES);auto g=fixture();
    auto i=inspectProfile(manager,g);CHECK(i.profile=="signal-yard");CHECK_FALSE(i.scenarioVerified);
    CHECK_FALSE(i.gameRevision.empty());CHECK_FALSE(i.visualRevision.empty());
    for(const auto& c:i.capabilities)CHECK(c.state!=EvidenceState::verified);
    Report r;r.system=g.system;r.sha256=g.sha256;r.backend=g.backend;r.outcome=Outcome::passed;r.executed=r.planned=12;
    r.scenario="original-native-rendering";r.gameProfile=i.profile;r.visualProfile=i.visual;
    r.gameRevision=i.gameRevision;r.visualRevision=i.visualRevision;r.stages[3].status=Status::verified;r.stages[4].status=Status::verified;
    const auto checked=inspectProfile(manager,g,std::span(&r,1));CHECK(checked.scenarioVerified);CHECK(checked.replacementVerified);
    CHECK_FALSE(readiness(checked,"roamingSprites").verified); // One passed scene cannot certify all capabilities.
    for(unsigned fault=0;fault<8;++fault) {
        auto bad=r;
        if(fault==0)bad.backend.binaryDigest=std::string(64,'b');
        if(fault==1)bad.gameRevision+="changed";
        if(fault==2)bad.visualRevision+="changed";
        if(fault==3)bad.outcome=Outcome::cancelled;
        if(fault==4)--bad.executed;
        if(fault==5)bad.stages[3].status=Status::partial;
        if(fault==6)bad.backend.commit="different";
        if(fault==7)bad.sha256=std::string(64,'c');
        CHECK_FALSE(inspectProfile(manager,g,std::span(&bad,1)).scenarioVerified);
    }
}
TEST_CASE("M17 mode readiness distinguishes critical, optional, configured and independently verified requirements") {
    Inspection i;i.profile="fixture";
    for(const auto key:{"decoder","rules","geometry","camera","textures","regression"})
        i.capabilities.push_back({key,"Scoped independent fixture check","",EvidenceState::verified});
    auto r=readiness(i,"retro3d");CHECK(r.verified);CHECK(r.configured);
    CHECK(std::ranges::any_of(r.requirements,[](const auto& q){return !q.required&&q.capability.key=="assets";}));
    i.modelOnly=true;CHECK_FALSE(readiness(i,"retro3d").verified);CHECK(readiness(i,"retro3d","selected-model").verified);
    i.draft=true;CHECK_FALSE(readiness(i,"retro3d","selected-model").verified);
    CHECK_THROWS(readiness(i,"arbitrary-mode"));CHECK_THROWS(readiness(i,"retro3d","all-games"));
}
TEST_CASE("M17 coverage inventory preserves unidentified and boot-only records without inventing profile support") {
    ProfileManager manager(MRR_TEST_PROFILES);Database database;auto unknown=fixture();
    unknown.id="unknown-revision";unknown.sha256=std::string(64,'b');unknown.stages[0].status=Status::verified;
    unknown.stages[0].evidence={"actual bounded native boot; no semantic data"};
    unknown.stages[0].scenarios={"unit-native-boot"};database.upsert(unknown);
    auto planned=fixture();planned.id="unidentified-planning-record";planned.sha256.clear();database.upsert(planned);
    auto native=fixture();database.upsert(native);
    const auto rows=inventory(database,manager);REQUIRE(rows.size()==3);
    CHECK(std::ranges::count_if(rows,[](const auto& r){return r.tested;})==1);
    CHECK(std::ranges::none_of(rows,[](const auto& r){return r.inspection.scenarioVerified;}));
    const auto doc=nlohmann::json::parse(serializeInventory(rows));CHECK(doc["summary"]["scenarioVerifiedProfiles"]==0);
    CHECK(doc["summary"]["identifiedRecords"]==2);CHECK_FALSE(doc.contains("percentage"));
    CHECK_THROWS(inventory(database,manager,{},2));
    unsigned done{};
    const auto partial=inventory(database,manager,{},4096,[&]{return done==1;},[&](unsigned n,unsigned total){CHECK(total==3);done=n;});
    CHECK(partial.size()==1);CHECK_FALSE(nlohmann::json::parse(serializeInventory(partial,3))["complete"].get<bool>());
}
TEST_CASE("M17 selected retail model is not promoted to native gameplay identity, camera or full-game readiness") {
    ProfileManager manager(MRR_MODEL_PROFILES);Game g;
    g.id="original-local-title-record";g.system="ps1";g.backend.id="ares";
    g.sha256="5329eafe1d9456b95609cc134678e16173fb85538bab89a35ca58d1f7cdfe537";
    const auto i=inspectProfile(manager,g);CHECK(i.modelOnly);CHECK_FALSE(i.draft);
    const auto identity=std::ranges::find(i.capabilities,"identity",&authoring::Capability::key);REQUIRE(identity!=i.capabilities.end());
    CHECK(identity->state==EvidenceState::inferred);
    for(const auto mode:{"roamingSprites","enhanced3d","retro3d"})CHECK_FALSE(readiness(i,mode).verified);
}
TEST_CASE("M17 bootstrap keeps missing semantics absent and candidate meanings separate from executable mappings") {
    ProfileManager manager(MRR_TEST_PROFILES);
    analysis::Context context{"ares","nes-ntsc",std::string(64,'b'),"v148","test-observation"};
    auto d=bootstrap(manager,context,"m17-original-draft","Original authoring draft","enhanced2d");
    CHECK_FALSE(d.program.complete);CHECK(d.program.objects.empty());CHECK(d.program.camera.fields.empty());
    CHECK(d.proposals.empty());CHECK(nlohmann::json::parse(d.bundle.visualJson)["assets"].empty());
    analysis::Candidate c;c.context=context;c.region.id="cpu-ram";c.region.extent=c.region.bankSize=2048;c.offset=3;c.meaning="horizontal";
    c.review=analysis::Review::automaticallyValidated;c.notes="Independent scalar check, semantic object unassigned";
    c.history.push_back({1,std::uint64_t(17)});
    const std::array input{c,c};d=bootstrap(manager,context,"m17-original-draft","Original authoring draft","spritesIn3d",input);
    REQUIRE(d.proposals.size()==2);CHECK(d.proposals[0].ambiguous);CHECK(d.proposals[0].candidate.history.empty());
    CHECK(d.program.objects.empty());CHECK_FALSE(d.program.complete);
    auto wrong=c;wrong.context.romHash=std::string(64,'c');CHECK_THROWS(bootstrap(manager,context,"draft","Draft","enhanced2d",std::span(&wrong,1)));
    const auto root=std::filesystem::temp_directory_path()/("mrr-m17-draft-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    saveDraft(root,d);
    struct Cleanup {std::filesystem::path p;~Cleanup(){std::error_code ec;std::filesystem::remove_all(p,ec);}} cleanup{root};
    ProfileManager imported(root);const auto game=imported.matchRom(context.console,context.backend,context.romHash);
    REQUIRE(game);CHECK_FALSE(analysis::parseProgram(game->decoder.rules).complete);
    CHECK_THROWS(saveDraft(root,d));
    CHECK(nlohmann::json::parse(analysis::readLocalJson(root/"draft.json"))["automaticActivation"]==false);
    CHECK(parseWizard(analysis::readLocalJson(root/"wizard.json"),context).id==d.bundle.gameId);
    CHECK(analysis::parseCandidates(analysis::readLocalJson(root/"candidates.json")).size()==2);
    const auto drafts=discoverDrafts(root);
    CHECK(std::ranges::any_of(drafts,[&](const auto& found){return found.id==d.bundle.gameId&&found.context==context;}));
    auto missing=fixture();missing.sha256=context.romHash;missing.backend.id=context.backend;
    const auto rows=inventory(std::span(&missing,1),manager,{},4096,{}, {},std::span(drafts));
    REQUIRE(rows.size()==1);CHECK_FALSE(rows[0].availableDrafts.empty());CHECK(rows[0].inspection.draft);
    for(const auto mode:{"enhanced2d","spritesIn3d","meshesIn3d","roamingSprites","retro3d","enhanced3d"}) {
        const auto target=bootstrap(manager,context,std::string("m17-target-")+mode,"Empty target draft",mode);
        CHECK_FALSE(target.program.complete);CHECK(target.program.objects.empty());CHECK(target.program.camera.fields.empty());
        CHECK(target.program.volume==(std::string_view(mode)=="retro3d"||std::string_view(mode)=="enhanced3d"));
        saveDraft(root/mode,target);ProfileManager targetManager(root/mode);
        CHECK(targetManager.prepare(target.bundle.gameId+"-visual")->mode==mode);
    }
}
TEST_CASE("M17 offline packages validate data, licensing and assets before publishing an isolated root") {
    ProfileManager manager(MRR_TEST_PROFILES);
    Attribution provenance{"ModernRetro3dRenderer contributors","MIT","Original project fixtures","See project LICENSE",true,true};
    std::map<std::string,Attribution> assets;
    const auto visual=manager.prepare("signal-yard-2d");
    for(const auto& [file,unused]:visual->dependencies) {
        static_cast<void>(unused);const auto relative=file.lexically_relative(std::filesystem::canonical(manager.root())).generic_string();
        if(relative.starts_with("assets/"))assets.emplace(relative,provenance);
    }
    auto p=collectPackage(manager,"signal-yard-2d",provenance,assets);
    const auto encoded=serializePackage(p);CHECK(parsePackage(encoded).files==p.files);
    auto j=nlohmann::json::parse(encoded);CHECK(j["localVerification"]==false);
    for(unsigned fault=0;fault<9;++fault) {
        auto bad=j;
        if(fault==0)bad["files"][0]["path"]="assets/../../escape.json";
        if(fault==1)bad["files"][0]["path"]="assets/native.dll";
        if(fault==2)bad["files"].push_back(bad["files"][0]);
        if(fault==3)bad["files"][0]["bytes"]=16777217;
        if(fault==4)bad["localVerification"]=true;
        if(fault==5)bad["version"]=2;
        if(fault==6)bad["provenance"]["redistributionAllowed"]=false;
        if(fault==7)bad["files"][0]["path"]="assets/CON.json";
        if(fault==8)bad["runScript"]="payload";
        CHECK_THROWS(parsePackage(bad.dump()));
    }
    CHECK_THROWS(parsePackage("{\"format\":0,\"format\":1}"));
    auto missing=p;missing.assetRights.clear();if(!assets.empty())CHECK_THROWS(serializePackage(missing));
    const auto root=std::filesystem::temp_directory_path()/("mrr-m17-package-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(root);
    struct Cleanup {std::filesystem::path p;~Cleanup(){std::error_code ec;std::filesystem::remove_all(p,ec);}} cleanup{root};
    quarantinePackage(root/"imported",p);ProfileManager imported(root/"imported");CHECK(imported.prepare(p.visual)->game==p.id);
    const auto metadata=nlohmann::json::parse(analysis::readLocalJson(root/"imported"/"community-import.json"));
    CHECK(metadata["activationRequired"]==true);CHECK(metadata["localVerification"]==false);
    CHECK(metadata["assetRights"]==j["assetRights"]);
    CHECK_THROWS(quarantinePackage(root/"imported",p));
    auto malformed=p;const auto file="visuals/"+p.visual+".json";
    auto v=nlohmann::json::parse(malformed.files.at(file));v["rendering"]["mode"]="unknown";malformed.files[file]=v.dump();
    CHECK_THROWS(quarantinePackage(root/"invalid",malformed));CHECK_FALSE(std::filesystem::exists(root/"invalid"));
    CHECK(imported.prepare(p.visual)->game==p.id);
    std::filesystem::create_directory(root/"history");RevisionStore revisions(root/"history");
    const auto first=revisions.save(p,"Original author",revisions.head(),{"original-fixture-schema-check"});const auto firstHead=revisions.head();
    CHECK(first.parent.empty());CHECK(revisions.read(first.id).snapshot.files==p.files);
    auto next=p;auto view=nlohmann::json::parse(next.files.at(file));view["rendering"]["lighting"]=.4;next.files[file]=view.dump();
    const auto second=revisions.save(next,"Second author",firstHead);CHECK(second.parent==first.id);CHECK_FALSE(revisions.compare(first.id,second.id).empty());
    CHECK_THROWS(revisions.save(p,"Stale editor",firstHead));const auto secondHead=revisions.head();
    CHECK_THROWS(revisions.save(malformed,"Invalid editor",secondHead));CHECK(revisions.head()==secondHead);
    const auto restored=revisions.restore(first.id,"Reviewer",secondHead);CHECK(restored.parent==second.id);CHECK(restored.snapshot.files==p.files);
    const auto privateSnapshot=collectSnapshot(manager,"signal-yard-2d","Private author");
    CHECK_FALSE(privateSnapshot.provenance.redistributionAllowed);CHECK_THROWS(serializePackage(privateSnapshot));
    const auto privateRevision=revisions.save(privateSnapshot,"Private author",revisions.head());
    CHECK_FALSE(revisions.read(privateRevision.id).snapshot.provenance.redistributionAllowed);
    revisions.checkout(privateRevision.id,root/"private-checkout");ProfileManager privateRoot(root/"private-checkout");
    CHECK(privateRoot.prepare(p.visual)->game==p.id);
    CHECK_THROWS(quarantinePackage(root/"not-a-community-import",privateSnapshot));
    const auto stored=nlohmann::json::parse(analysis::readLocalJson(root/"history"/(privateRevision.id+".json")));
    CHECK_THROWS(parsePackage(stored["snapshot"].dump()));
}
TEST_CASE("M18 skeletal packages retain bounded data dependencies and require separate asset rights") {
    ProfileManager manager(MRR_TEST_PROFILES);const auto visual=manager.prepare("n64-skeletal");
    Attribution rights{"ModernRetro3dRenderer contributors","MIT","Original articulated fixture","Project MIT license; original mesh, rig and clips",true,true};
    std::map<std::string,Attribution> assets;
    for(const auto &[file,unused]:visual->dependencies){static_cast<void>(unused);const auto name=file.lexically_relative(std::filesystem::canonical(manager.root())).generic_string();if(name.starts_with("assets/"))assets.emplace(name,rights);}
    const auto package=collectPackage(manager,"n64-skeletal",rights,assets);CHECK(package.files.contains("assets/characters/robot.glb"));
    const auto encoded=serializePackage(package);CHECK(parsePackage(encoded).files==package.files);
    const auto parent=std::filesystem::current_path()/"out";std::filesystem::create_directories(parent);
    const auto root=parent/("mrr-m18-exchange-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(root);quarantinePackage(root/"imported",package);ProfileManager imported(root/"imported");
    const auto restored=imported.prepare("n64-skeletal");REQUIRE(restored->assets.at("rig")->skeleton);CHECK(restored->assets.at("rig")->skeleton->clips.size()==9);
    auto noRights=package;noRights.assetRights.erase("assets/characters/robot.glb");CHECK_THROWS(serializePackage(noRights));
    auto broken=package;broken.files.at("assets/characters/robot.glb")[0]='X';CHECK_THROWS(quarantinePackage(root/"broken",broken));CHECK_FALSE(std::filesystem::exists(root/"broken"));
    auto surplus=package;surplus.files["assets/unreferenced.bin"]="not a dependency";surplus.assetRights["assets/unreferenced.bin"]=rights;
    CHECK_THROWS(quarantinePackage(root/"surplus",surplus));CHECK_FALSE(std::filesystem::exists(root/"surplus"));
}
TEST_CASE("M17 templates reuse presentation and unbound structures across games without transferring addresses") {
    ProfileManager manager(MRR_TEST_PROFILES);analysis::Context a{"ares","nes-ntsc",std::string(64,'a'),"v148","fixture-a"};
    auto b=a;b.romHash=std::string(64,'b');b.configuration="fixture-b";
    const auto first=bootstrap(manager,a,"m17-template-a","Template A","enhanced2d");
    const auto second=bootstrap(manager,b,"m17-template-b","Template B","enhanced2d");
    reconstruction::RulePack environment;environment.author="Original project";environment.source="Original reusable presentation rules";
    const std::array<std::pair<std::string,std::pair<std::string,std::string>>,7> recipes{{
        {"console-defaults",{"pixels",R"({"lowResolution":true,"resolution":[256,240],"preserveAspect":true,"integerScale":false})"}},
        {"graphics-architecture",{"rendering",R"({"mode":"enhanced2d","characters":"sprites","world":"original"})"}},
        {"camera-behavior",{"camera",R"({"mode":"decoded","projection":"orthographic","orthoHeight":15,"fov":0.8})"}},
        {"object-structure",{"object-slots",R"({"name":"unbound-actors","roles":["x","y","id","active"],"strideHint":16,"maximumCount":8})"}},
        {"animation",{"animation-slots",R"({"clip":"idle","action":0,"rate":1,"directions":8,"loop":true,"oneShot":false,"when":[]})"}},
        {"environment",{"reconstruction",reconstruction::serializeRulePack(environment)}},
        {"visual-style",{"rendering",R"({"mode":"spritesIn3d","characters":"sprites","world":"original"})"}}
    }};
    for(const auto& [kind,recipe]:recipes) {
        ProfileTemplate t;t.id="original-reusable";t.kind=kind;t.author="Original project";t.license="MIT";t.systems={"nes-ntsc"};
        t.limitations="Bindings, camera and source ownership require target-game checks.";
        t.rules.push_back({"selected",recipe.first,recipe.second,{"observed-source"},{"gameplay"},{"Independent target-game alignment scenario"}});
        t=parseTemplate(serializeTemplate(t));const std::array<std::string,1> selected{"selected"};
        CHECK(applyTemplate(first,t,selected,{},{}).skipped.size()==1);
        const auto reusedA=applyTemplate(first,t,selected,{"observed-source"},{"gameplay"},{recipe.first});
        const auto reusedB=applyTemplate(second,t,selected,{"observed-source"},{"gameplay"},{recipe.first});
        CHECK(reusedA.applied.size()==1);CHECK(reusedB.applied.size()==1);
        CHECK(reusedA.draft.context==a);CHECK(reusedB.draft.context==b);
        CHECK(reusedB.draft.program.objects.empty());CHECK(reusedB.draft.program.camera.fields.empty());CHECK_FALSE(reusedB.draft.program.complete);
        const auto saved=std::filesystem::temp_directory_path()/("mrr-m17-template-"+kind+"-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        saveDraft(saved,reusedB.draft);
        struct Cleanup {std::filesystem::path p;~Cleanup(){std::error_code ec;std::filesystem::remove_all(p,ec);}} cleanup{saved};
        ProfileManager reload(saved);CHECK(reload.prepare(reusedB.draft.bundle.gameId+"-visual")->game==reusedB.draft.bundle.gameId);
        CHECK(nlohmann::json::parse(reusedB.draft.bundle.gameJson)["romHashes"][0]==b.romHash);
        auto wrong=t;wrong.systems={"ps1"};CHECK_THROWS(applyTemplate(second,wrong,selected,{},{}));
        auto malicious=nlohmann::json::parse(serializeTemplate(t));malicious["rules"][0]["value"]["location"]={{"region","cpu-ram"},{"offset",768}};
        CHECK_THROWS(parseTemplate(malicious.dump()));
        if(recipe.first=="camera"||recipe.first=="pixels"||recipe.first=="rendering")
            CHECK(applyTemplate(first,t,selected,{"observed-source"},{"gameplay"}).conflicts.size()==1);
    }
}
TEST_CASE("M17 shipped template files are readable address-free recipes") {
    unsigned files{};for(const auto& file:std::filesystem::directory_iterator(std::filesystem::path(MRR_TEST_PROFILES)/"templates")) {
        if(file.path().extension()!=".json")continue;
        const auto t=parseTemplate(analysis::readLocalJson(file.path()));CHECK(t.rules.size()==1);CHECK_FALSE(t.limitations.empty());++files;
    }
    CHECK(files==7);
}
TEST_CASE("M17 draft validation preserves template assets through deep nested staging") {
    ProfileManager manager(MRR_TEST_PROFILES);
    analysis::Context context{"ares","nes-ntsc",std::string(64,'c'),"v148","deep-owned-draft"};
    const auto draft=bootstrap(manager,context,"deep-original","Deep original draft","enhanced2d");
    reconstruction::RulePack pack;pack.author="Original fixture";pack.source="Owned address-free recipe";
    ProfileTemplate recipe;recipe.id="m17-original-tile-environment";recipe.kind="environment";
    recipe.author="Original fixture";recipe.license="MIT";recipe.systems={"nes-ntsc"};
    recipe.rules.push_back({"ground-platform","reconstruction",reconstruction::serializeRulePack(pack),{}, {},
                           {"Review target semantics before activation"}});
    const std::array<std::string,1> selection{"ground-platform"};
    const auto applied=applyTemplate(draft,recipe,selection,{},{});
    REQUIRE(applied.applied.size()==1);
    const auto &asset=*applied.draft.supplementaryJson.begin();
    auto parent=std::filesystem::current_path()/
        ("mrr-deep-draft-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    const auto stageName=".draft-stage-"+draft.bundle.gameId;
    while((parent/stageName).native().size()<165)parent/="owned-pad";
    // Both source and root are valid ordinary paths; the additional validation
    // stage pushes the destination beyond MAX_PATH, as in the interactive build.
    const auto nested=parent/stageName/".analysis-stage-000000000000"/asset.first;
    REQUIRE(nested.native().size()>260);
    std::filesystem::create_directories(parent);
    const auto output=parent/"published";
    REQUIRE_NOTHROW(saveDraft(output,applied.draft));
    CHECK(analysis::readLocalJson(output/asset.first)==asset.second);
    ProfileManager loaded(output);
    CHECK(loaded.prepare(draft.bundle.gameId+"-visual")->game==draft.bundle.gameId);
    CHECK_FALSE(std::filesystem::exists(parent/stageName));
    for(const auto &entry:std::filesystem::directory_iterator(output))
        CHECK_FALSE(entry.path().filename().string().starts_with(".analysis-stage-"));
    CHECK_FALSE(applied.draft.program.complete);
    CHECK(applied.draft.program.objects.empty());
    auto invalid=applied.draft;
    invalid.supplementaryJson[asset.first]="{}"; // Valid JSON, invalid reconstruction rules.
    CHECK_THROWS(saveDraft(parent/"rejected",invalid));
    CHECK_FALSE(std::filesystem::exists(parent/"rejected"));
    CHECK_FALSE(std::filesystem::exists(parent/stageName));
    CHECK(analysis::readLocalJson(output/asset.first)==asset.second);
    // Retain this uniquely owned small fixture; no broad recursive deletion.
}
TEST_CASE("M17 wizard progress resumes exact game interpretations without activation or cross-revision reuse") {
    WizardProgress w;w.context={"ares","nes-ntsc",std::string(64,'a'),"v148","wizard-test"};w.stage=4;
    w.notes[2]="Geometry unavailable: retain original sprites";w.skipped[2]=true;
    analysis::ObjectRule object;object.fields["x"]=analysis::constant(3);object.fields["y"]=analysis::constant(7);w.program.objects={object};
    w.assets.push_back({1,"mesh","assets/original.mesh.json","",2,{1,2,3}});
    w.assets.back().rotation={0,.5F,0};
    const auto encoded=serializeWizard(w);const auto resumed=parseWizard(encoded,w.context);
    CHECK(resumed.stage==4);CHECK(resumed.skipped[2]);CHECK(resumed.notes==w.notes);CHECK(resumed.assets.size()==1);
    CHECK(analysis::serializeProgram(resumed.program)==analysis::serializeProgram(w.program));
    CHECK(resumed.assets[0].rotation.y==.5F);
    auto wrong=w.context;wrong.revision="different";CHECK_THROWS(parseWizard(encoded,wrong));
    w.assets[0].file="../../outside.json";CHECK_THROWS(serializeWizard(w));
    auto j=nlohmann::json::parse(encoded);j["automaticActivation"]=true;CHECK_THROWS(parseWizard(j.dump(),wrong));
}
TEST_CASE("M17 bounded recording analysis proposes correlations, associations and animation without semantic certification") {
    ProfileManager manager(MRR_TEST_PROFILES);analysis::Recording recording;
    recording.id="original-m17-evidence";recording.context={"ares","nes-ntsc",std::string(64,'c'),"v148","analysis-test"};
    for(unsigned n=0;n<6;++n) {
        auto snap=std::make_shared<analysis::Snapshot>();snap->context=recording.context;snap->frame=n+1;
        snap->regions.push_back({{"cpu-ram",0,2048,2048,0},0,std::vector<std::byte>(32)});
        snap->regions[0].bytes[3]=std::byte(n);analysis::Observation o;o.snapshot=snap;o.action=analysis::Action::right;
        analysis::GraphicsReference graphics;graphics.identity="original-source";graphics.source="fixture-native-group";graphics.position={float(n),0,0};
        graphics.space=CoordinateSpace::world;graphics.shapeSignature=7;graphics.appearanceSignature=n%2;o.graphics.push_back(graphics);
        FrameState frame;frame.number=n+1;frame.camera=CameraState{{0,0,21},{0,0,0}};ObjectState object;object.id=1;
        object.transform.position=graphics.position;object.type=ObjectType::player;frame.objects.push_back(object);o.decoded=frame;recording.append(o);
    }
    const auto before=analysis::serializeRecording(recording,{true});unsigned progress{};
    const auto analyzed=analyzeRecording(manager,recording,"m17-analyzed-fixture","Original observed fixture","enhanced2d",{},nullptr,{},
        [&](unsigned done,unsigned planned){CHECK(planned==6);progress=done;});
    CHECK(progress==6);CHECK(analyzed.analyzedFrames==6);CHECK_FALSE(analyzed.draft.program.complete);CHECK(analyzed.draft.program.objects.empty());
    CHECK_FALSE(analyzed.draft.proposals.empty());CHECK(analyzed.draft.proposals[0].candidate.review==analysis::Review::inferred);
    const auto report=nlohmann::json::parse(analyzed.reportJson);
    CHECK_FALSE(report["graphicsAssociations"].empty());CHECK_FALSE(report["cameraObservations"].empty());CHECK_FALSE(report["animationSuggestions"].empty());
    CHECK(report["metrics"]["newVerifiedMappings"]==0);CHECK(analysis::serializeRecording(recording,{true})==before);
    unsigned done{};CHECK_THROWS(analyzeRecording(manager,recording,"cancelled","Cancelled","enhanced2d",{},nullptr,[&]{return done==2;},[&](unsigned n,unsigned){done=n;}));
    auto wrong=recording;auto snapshot=std::make_shared<analysis::Snapshot>(*wrong.frames[2].snapshot);snapshot->context.romHash=std::string(64,'d');wrong.frames[2].snapshot=snapshot;
    CHECK_THROWS(analyzeRecording(manager,wrong,"wrong-context","Wrong context","enhanced2d"));
    AnalysisBudget invalid;invalid.frames=129;CHECK_THROWS(analyzeRecording(manager,recording,"over-budget","Over budget","enhanced2d",invalid));
    auto duplicated=recording;for(auto& frame:duplicated.frames)frame.graphics.push_back(frame.graphics.front());
    const auto ambiguous=analyzeRecording(manager,duplicated,"ambiguous-source","Ambiguous source","enhanced2d");
    const auto ambiguousReport=nlohmann::json::parse(ambiguous.reportJson);CHECK_FALSE(ambiguousReport["ambiguousAnimationSources"].empty());CHECK(ambiguousReport["animationSuggestions"].empty());
}
