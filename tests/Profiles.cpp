#include "Mock3D.hpp"

#include <ModernRetro3dRenderer/ProfileRuntime.hpp>
#include <ModernRetro3dRenderer/ObservedSprites.hpp>
#include <ModernRetro3dRenderer/Cinematic.hpp>
#include <ModernRetro3dRenderer/Media.hpp>
#include <doctest/doctest.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <chrono>
#include <fstream>
#include <set>
#include <sstream>
#include <tuple>
#include <cstring>
#include <thread>

namespace mrr {
namespace {
namespace fs = std::filesystem;
using Json = nlohmann::json;
using namespace std::chrono_literals;
const fs::path shipped = MRR_TEST_PROFILES;
const CameraState view{{0, 5, 13}, {0, .6F, 3}, Projection::orthographic};

struct Fixture {
    fs::path root;
    Fixture() {
        const auto suffix = std::chrono::steady_clock::now().time_since_epoch().count();
        root = fs::temp_directory_path() / ("mrr-test-profiles-" + std::to_string(suffix));
        REQUIRE(fs::create_directory(root));
        fs::copy(shipped, root, fs::copy_options::recursive);
    }
    ~Fixture() {
        std::error_code ignored;
        if (root.parent_path() == fs::temp_directory_path() && root.filename().string().starts_with("mrr-test-profiles-")) {
            fs::remove_all(root, ignored);
        }
    }
    fs::path visual(std::string_view id) const { return root / "visuals" / (std::string(id) + ".json"); }
};
Json jsonFile(const fs::path& file) {
    std::ifstream input(file, std::ios::binary);
    REQUIRE(input.good());
    return Json::parse(input);
}
TEST_CASE("Compatibility entries reference each shipped game, backend and visual mode") {
    const auto registry = jsonFile(shipped / "compatibility.json");
    REQUIRE(registry.at("version") == 1);
    REQUIRE(registry.at("systems").size() == 9);
    REQUIRE(registry.at("games").size() == 8);
    const ProfileManager manager(shipped);
    for (const auto& system : registry.at("systems")) {
        CHECK(system.at("level") == 2);
        CHECK(registry.at("backends").contains(system.at("backend").get<std::string>()));
        CHECK(fs::is_regular_file(shipped / "systems" / (system.at("system").get<std::string>() + ".json")));
    }
    for (const auto& game : registry.at("games")) {
        const auto profile = game.at("profile").get<std::string>();
        CAPTURE(profile);
        CHECK(game.at("level") == 5);
        CHECK(game.at("replacementModes").size() == (profile=="n64-demo"||profile=="ps1-demo"?4:3));
        CHECK(manager.matchRom(game.at("system").get<std::string>(), game.at("backend").get<std::string>(),
            game.at("sha256").get<std::string>(), profile));
    }
}
void write(const fs::path& file, const std::string& data) {
    std::ofstream output(file, std::ios::binary);
    output << data;
    REQUIRE(output.good());
}
void startArena(Mock3D& arena) {
    REQUIRE(arena.initialize() == EmulatorResult<>{});
    REQUIRE(arena.loadGame(mock3DGame) == EmulatorResult<>{});
}

struct FakeRenderer final : IRenderer {
    std::thread::id owner=std::this_thread::get_id();
    unsigned textureUploads{}, meshUploads{}, releases{};
    bool failTexture{};
    std::set<TextureId> textures;
    std::set<MeshId> meshes;
    void resize() noexcept override {}
    bool render(const RenderScene&, const Overlay&, RgbaImage*) override { return true; }
    TextureId uploadSpriteTexture(const RgbaImage&) override {
        CHECK(std::this_thread::get_id()==owner);
        if (failTexture) { throw std::runtime_error("test allocation failure"); }
        textures.insert(++textureUploads);
        return textureUploads;
    }
    void releaseSpriteTexture(TextureId id) override { releases += static_cast<unsigned>(textures.erase(id)); }
    MeshId uploadMesh(const MeshData&) override {
        CHECK(std::this_thread::get_id()==owner);
        meshes.insert(++meshUploads);
        return meshUploads;
    }
    void releaseMesh(MeshId id) override { releases += static_cast<unsigned>(meshes.erase(id)); }
    std::uint64_t atlasPreview(TextureId) const noexcept override { return 0; }
    std::optional<double> gpuFrameMilliseconds() const noexcept override { return {}; }
    std::string_view deviceName() const noexcept override { return "fake"; }
    bool validationEnabled() const noexcept override { return false; }
};

TEST_CASE("profile CPU preparation is bounded, superseded and committed only on the renderer owner") {
    Fixture f;FakeRenderer renderer;ProfileRuntime runtime(f.root,renderer,nullptr,0);
    REQUIRE(runtime.activate("arena-skeletal","mock-arena",mock3DGame));
    const auto wait=[&](std::string_view context=mock3DGame){bool applied{};const auto until=std::chrono::steady_clock::now()+10s;
        while(runtime.preparing()&&std::chrono::steady_clock::now()<until){applied|=runtime.pollActivation("mock-arena",context);std::this_thread::sleep_for(1ms);}REQUIRE_FALSE(runtime.preparing());return applied;};
    Mock3D arena;startArena(arena);auto frame=arena.decode().value();frame.number=41;frame.simulationSeconds=1;runtime.active()->advance(frame,view);
    frame.number=42;frame.simulationSeconds=1.25;runtime.active()->advance(frame,view);REQUIRE(frame.player->object);const auto actor=*frame.player->object;
    const auto phase=runtime.active()->characters().tracks.at(actor).playback.diagnostics().seconds;
    auto *old=runtime.active();const auto uploads=renderer.meshUploads+renderer.textureUploads;
    runtime.requestActivation("arena-baked","mock-arena",std::string(mock3DGame));
    CHECK(runtime.active()==old);CHECK(renderer.meshUploads+renderer.textureUploads==uploads);
    REQUIRE(wait());CHECK(runtime.active()->profile().id=="arena-baked");CHECK(runtime.preparationMilliseconds()>0);CHECK(runtime.commitMilliseconds()>0);
    frame.number=43;frame.simulationSeconds=1.5;runtime.active()->advance(frame,view);CHECK(runtime.active()->characters().tracks.at(actor).playback.diagnostics().seconds==doctest::Approx(phase+.25));
    runtime.requestActivation("missing","mock-arena",std::string(mock3DGame));CHECK_FALSE(wait());CHECK(runtime.active()->profile().id=="arena-baked");
    runtime.requestActivation("arena-skeletal","mock-arena",std::string(mock3DGame),{},{},1);CHECK_FALSE(wait());CHECK(runtime.message().find("budget")!=std::string::npos);
    runtime.requestActivation("arena-skeletal","mock-arena",std::string(mock3DGame));CHECK_FALSE(wait("other-content"));CHECK(runtime.active()->profile().id=="arena-baked");
    for(unsigned i=0;i<100;++i)runtime.requestActivation(i%2?"arena-baked":"arena-skeletal","mock-arena",std::string(mock3DGame));
    REQUIRE(wait());CHECK(runtime.active()->profile().id=="arena-baked");
    runtime.requestActivation("arena-retarget","mock-arena",std::string(mock3DGame));runtime.cancelPreparation();CHECK_FALSE(runtime.preparing());CHECK_FALSE(runtime.pollActivation("mock-arena",mock3DGame));
    runtime.deactivate();CHECK(renderer.meshes.empty());CHECK(renderer.textures.empty());
}
TEST_CASE("profile preparation shutdown and unload discard uncommitted GPU work") {
    Fixture f;FakeRenderer renderer;
    for(unsigned i=0;i<8;++i){ProfileRuntime runtime(f.root,renderer,nullptr,0);runtime.requestActivation("arena-retarget","mock-arena",std::string(mock3DGame));if(i%2)runtime.deactivate();}
    CHECK(renderer.meshUploads==0);CHECK(renderer.textureUploads==0);CHECK(renderer.meshes.empty());CHECK(renderer.textures.empty());
}

TEST_CASE("all shipped profiles validate through the graphics-free catalog") {
    ProfileManager manager(shipped);
    const auto entries = manager.discover();
    REQUIRE(entries.size() == 90); // M24 adds three explicitly authored art-direction examples.
    for(const auto id:{"interface-art","n64-art","ps1-art"})
        CHECK(std::count_if(entries.begin(),entries.end(),[&](const auto &entry){return entry.id==id;})==1);
    for(const auto id:{"n64-cinematic","n64-cinematic-skeletal","n64-cinematic-sprites"})
        CHECK(std::count_if(entries.begin(),entries.end(),[&](const auto& entry){return entry.id==id;})==1);
    for (const auto& item : entries) {
        CHECK_MESSAGE(item.error.empty(), item.path.string(), " ", item.error);
        std::ostringstream result;
        CHECK_NOTHROW(manager.validate(item.path, result));
        CHECK(result.str().find("Valid " + item.type + " profile v"+std::to_string(jsonFile(item.path).at("version").get<unsigned>())+": " + item.id) != std::string::npos);
    }
    for(const auto& file:std::filesystem::directory_iterator(std::filesystem::path(shipped)/"cinematics")){
        CHECK_NOTHROW(cinematic::validateProfileDocument(jsonFile(file.path()).dump()));
        if(media::available()){
            std::ostringstream result;CHECK_NOTHROW(manager.validate(file.path(),result));
            CHECK(result.str().find("Valid cinematic profile v1")!=std::string::npos);
        }
    }
}
TEST_CASE("Enhanced UI20 v2 profiles round-trip sizing and UI with transactional invalid-edit rejection"){
    Fixture f;ProfileManager manager(f.root);auto profile=manager.prepare("interface-enhanced");REQUIRE(profile->ui);REQUIRE(profile->assets.size()==5);CHECK(profile->assets.at("portrait")->image.mipmaps);
    CHECK(profile->assets.at("font-hd")->atlas->font->glyphs.size()>70);
    auto ui=*profile->ui;ui.scale=1.25F;ui.textScale=1.5F;ui.highContrast=true;
    InstanceAppearanceEdit edit;edit.object=1;edit.kind=AppearanceKind::sprite;edit.asset="oversized";edit.actor="hero";edit.sizing=SpriteSizing{};
    edit.sizing->logicalSize={32,32};edit.sizing->visualSize={48,72};edit.sizing->pixelPivot=Vec2{64,184};edit.sizing->unitsPerLogical=.0625F;
    auto saved=manager.saveCopy(*profile,"ui20-roundtrip",{},edit,ui);auto restored=manager.prepare("ui20-roundtrip");
    CHECK(restored->ui->scale==1.25F);CHECK(restored->ui->textScale==1.5F);CHECK(restored->ui->highContrast);CHECK(jsonFile(saved)["version"]==2);
    const auto sized=std::ranges::find_if(restored->rules,[](const auto& rule){return rule.appearance.sizing.has_value();});REQUIRE(sized!=restored->rules.end());CHECK(sized->appearance.sizing->visualSize==Vec2{48,72});
    auto invalid=ui;invalid.scale=0;CHECK_THROWS(manager.saveCopy(*profile,"ui20-invalid",{},edit,invalid));CHECK_FALSE(fs::exists(f.visual("ui20-invalid")));
    auto legacy=jsonFile(saved);legacy["version"]=1;write(f.visual("ui20-legacy-invalid"),legacy.dump());CHECK_THROWS(manager.prepare("ui20-legacy-invalid"));
    FakeRenderer renderer;ProfileRuntime runtime(f.root,renderer,nullptr,0);CHECK(runtime.activate("interface-enhanced","ares","homebrew:signal-interface",profile->romHashes.front(),"signal-interface"));
    const auto prior=runtime.active();CHECK_FALSE(runtime.activate("ui20-legacy-invalid","ares","homebrew:signal-interface",profile->romHashes.front(),"signal-interface"));CHECK(runtime.active()==prior);
}
TEST_CASE("Observed sprite cache retains unowned pieces and rejects ambiguous composite ownership as a whole"){
    FakeRenderer renderer;FrameState frame;frame.number=1;frame.objects={{1,ObjectType::player,{}},{2,ObjectType::enemy,{}}};
    auto source=std::make_shared<ObservedSpriteFrame>();auto graphics=std::make_shared<GraphicsFrameState>();graphics->number=1;graphics->nativeWidth=256;graphics->nativeHeight=240;
    graphics->patterns.push_back({0,2,TileEncoding::nesPlanar,std::vector<std::byte>(16,std::byte{255})});
    for(unsigned i=0;i<4;++i){SpritePrimitive s;s.slot=i;s.width=s.height=8;s.x=int(i*8);s.hidden=i==3;graphics->sprites.push_back(s);}
    source->graphics=graphics;source->groups={{1,{0,1},true,"Own source membership"},{2,{2},true,"Own source membership"}};frame.observedSprites=source;
    {ObservedSpritePresentation observed(renderer);RenderScene scene;REQUIRE(observed.append(scene,frame));CHECK(scene.sprites.size()==3);CHECK(observed.statistics().uploads==1);CHECK(observed.statistics().groups==2);CHECK(observed.statistics().authoredIndexColors);
        graphics->sprites[0].x+=10;graphics->sprites[3].hidden=false;scene.sprites.clear();REQUIRE(observed.append(scene,frame));CHECK(scene.sprites.size()==4);CHECK(observed.statistics().uploads==1);CHECK(observed.statistics().hits==1);CHECK_FALSE(scene.sprites[0].source);
        source->groups[1].members={1,2};scene.sprites.clear();REQUIRE(observed.append(scene,frame));CHECK(observed.statistics().groups==0);for(const auto& sprite:scene.sprites)CHECK_FALSE(sprite.source);
        ProfileManager manager(shipped);auto p=manager.prepare("interface-enhanced");ProfilePresentation presentation(p,{{"oversized",{1}}},nullptr,0);presentation.advance(frame,view);presentation.apply(scene,frame,frame,1);CHECK(scene.sprites.size()==4);for(const auto& sprite:scene.sprites)CHECK_FALSE(sprite.source);
        source->groups={{1,{0,0},true,"Duplicate member"}};scene.sprites.clear();REQUIRE(observed.append(scene,frame));for(const auto& sprite:scene.sprites)CHECK_FALSE(sprite.source);
        graphics->number=2;scene.sprites.clear();CHECK_FALSE(observed.append(scene,frame));CHECK(scene.sprites.empty());}
    CHECK(renderer.textures.empty());
}
TEST_CASE("skeletal profiles preserve identity, per-instance suppression, phase and resources across representations") {
    Fixture f;FakeRenderer renderer;ProfileRuntime runtime(f.root,renderer,nullptr,0);
    Mock3D arena;startArena(arena);auto frame=arena.decode().value();
    REQUIRE(runtime.activate("arena-skeletal","mock-arena",mock3DGame));
    auto *p=runtime.active();p->advance(frame,view);
    const auto player=std::ranges::find(frame.objects,std::optional<ObjectId>(frame.player->object),&ObjectState::id);REQUIRE(player!=frame.objects.end());
    RenderScene scene;scene.camera=view;
    scene.meshes.push_back({Primitive::box,player->transform,{{1,1,1}},player->id});
    scene.meshes.push_back({Primitive::box,{{9,0,0},{},{1,1,1}},{{1,1,1}},999});
    p->apply(scene,frame,frame,1);
    CHECK(std::ranges::count_if(scene.meshes,[&](const auto &m){return m.source==player->id&&bool(m.skin);})==5);
    CHECK(std::ranges::count(scene.meshes,std::optional<ObjectId>(999),&MeshInstance::source)==1);
    CHECK(std::ranges::none_of(scene.meshes,[&](const auto &m){return m.source==player->id&&!m.skin&&!m.local;}));
    const auto palette=p->characters().tracks.at(*player->id).palette;
    REQUIRE(runtime.activate("arena-baked","mock-arena",mock3DGame));p=runtime.active();p->advance(frame,view);
    CHECK(p->characters().tracks.at(*player->id).playback.diagnostics().seconds==0);
    RenderScene baked;baked.camera=view;p->apply(baked,frame,frame,1);
    CHECK(std::ranges::any_of(baked.sprites,[&](const auto &s){return s.source==player->id&&s.directionCount==8;}));
    REQUIRE(runtime.activate("arena-skeletal","mock-arena",mock3DGame));p=runtime.active();p->advance(frame,view);
    const auto handles=p->handles().at("rig").primitives;const auto uploads=renderer.meshUploads;
    REQUIRE(runtime.reload("mock-arena",mock3DGame));CHECK(runtime.active()->handles().at("rig").primitives==handles);CHECK(renderer.meshUploads==uploads);
    REQUIRE(runtime.activate("arena-original","mock-arena",mock3DGame));
    REQUIRE(runtime.activate("arena-skeletal","mock-arena",mock3DGame));CHECK(runtime.active()->handles().at("rig").primitives==handles);CHECK(renderer.meshUploads==uploads);
    auto ambiguous=frame;ambiguous.objects.push_back(*player);p=runtime.active();p->advance(ambiguous,view);
    RenderScene preserved;preserved.camera=view;preserved.meshes.push_back({Primitive::box,player->transform,{{1,1,1}},player->id});
    p->apply(preserved,ambiguous,ambiguous,1);
    CHECK(std::ranges::count(preserved.meshes,player->id,&MeshInstance::source)==1);CHECK_FALSE(preserved.meshes.front().skin);
    CHECK(frame.objects.front().transform.position==arena.decode().value().objects.front().transform.position);
    auto inferred=std::make_shared<PreparedProfile>(p->profile());inferred->capabilities["instance"]=SourceStatus::inferred;
    ProfilePresentation unverified(inferred,p->handles(),nullptr,0);unverified.advance(frame,view);
    RenderScene retained;retained.camera=view;retained.meshes.push_back({Primitive::box,player->transform,{{1,1,1}},player->id});
    unverified.apply(retained,frame,frame,1);CHECK(std::ranges::count(retained.meshes,player->id,&MeshInstance::source)==1);CHECK_FALSE(retained.meshes.front().skin);
    auto unavailable=std::make_shared<PreparedProfile>(p->profile());auto asset=std::make_shared<ProfileAsset>(*unavailable->assets.at("rig"));
    auto rig=std::make_shared<character::SkeletalModel>(*asset->skeleton);
    for(unsigned node=0;node<4;++node)rig->clips[0].channels.push_back({node,character::ChannelPath::scale,false,{0,1},{{1000,1000,1000,0},{1000,1000,1000,0}}});
    character::validate(*rig);asset->skeleton=rig;unavailable->assets["rig"]=asset;
    ProfilePresentation fallback(unavailable,p->handles(),nullptr,0);CHECK_NOTHROW(fallback.advance(frame,view));
    RenderScene native;native.camera=view;native.meshes.push_back({Primitive::box,player->transform,{{1,1,1}},player->id});fallback.apply(native,frame,frame,1);
    CHECK(std::ranges::count(native.meshes,player->id,&MeshInstance::source)==1);CHECK_FALSE(native.meshes.front().skin);
    CHECK(fallback.characters().tracks.at(*player->id).confidence.starts_with("unavailable"));
    REQUIRE(runtime.activate("arena-retarget","mock-arena",mock3DGame));runtime.active()->advance(frame,view);
    CHECK_FALSE(runtime.active()->characters().tracks.empty());
}
TEST_CASE("skeletal external buffer cache checks dependency bytes before reusing an immutable rig") {
    Fixture f;auto visual=jsonFile(f.visual("arena-skeletal"));visual["assets"][0]["file"]="assets/characters/robot.gltf";write(f.visual("arena-skeletal"),visual.dump());
    ProfileManager manager(f.root);auto first=manager.prepare("arena-skeletal");auto second=manager.prepare("arena-skeletal");
    CHECK(first->assets.at("rig")==second->assets.at("rig"));
    const auto gltf=jsonFile(f.root/"assets/characters/robot.gltf");const auto a=gltf["meshes"][0]["primitives"][0]["attributes"]["POSITION"].get<unsigned>();
    const auto v=gltf["accessors"][a]["bufferView"].get<unsigned>();const auto offset=gltf["bufferViews"][v]["byteOffset"].get<std::size_t>();
    const auto path=f.root/"assets/characters/robot.bin";std::ifstream input(path,std::ios::binary);std::string data(std::istreambuf_iterator<char>(input),{});input.close();
    float value{};std::memcpy(&value,data.data()+offset,4);value+=.01F;std::memcpy(data.data()+offset,&value,4);
    {std::ofstream output(path,std::ios::binary);output.write(data.data(),std::streamsize(data.size()));REQUIRE(output.good());}
    CHECK(manager.changed(*first));auto changed=manager.prepare("arena-skeletal");CHECK(changed->assets.at("rig")!=first->assets.at("rig"));
    CHECK(changed->assets.at("rig")->skeleton->primitives[0].mesh.vertices[0].position.x==doctest::Approx(value));
}
TEST_CASE("verified hit pulses hold visual attacks and only new source event IDs restart them") {
    Fixture f;FakeRenderer renderer;ProfileRuntime runtime(f.root,renderer,nullptr,0);Mock3D arena;startArena(arena);
    auto frame=arena.decode().value();frame.sourceFrame.reset();const auto sourcePosition=frame.objects.front().transform.position;
    REQUIRE(runtime.activate("arena-skeletal","mock-arena",mock3DGame));
    auto player=std::ranges::find(frame.objects,std::optional<ObjectId>(frame.player->object),&ObjectState::id);REQUIRE(player!=frame.objects.end());REQUIRE(player->actor);
    const auto id=*player->id;frame.number=1;frame.simulationSeconds=1./60;player->actor->action=ActorAction::attack;
    frame.events={{GameplayEventType::melee,id,101,{},{}}};runtime.active()->advance(frame,view);
    const auto first=runtime.active()->characters().tracks.at(id).events.at("melee");
    frame.number=2;frame.simulationSeconds=2./60;player->actor->action=ActorAction::walk;frame.events.clear();runtime.active()->advance(frame,view);
    CHECK(runtime.active()->characters().tracks.at(id).playback.diagnostics().current=="attack");
    CHECK(runtime.active()->characters().tracks.at(id).playback.diagnostics().seconds==doctest::Approx(1./60));
    frame.number=3;frame.simulationSeconds=3./60;player->actor->action=ActorAction::attack;frame.events={{GameplayEventType::melee,id,101,{},{}}};runtime.active()->advance(frame,view);
    CHECK(runtime.active()->characters().tracks.at(id).events.at("melee")==first);
    CHECK(runtime.active()->characters().tracks.at(id).playback.diagnostics().seconds==doctest::Approx(2./60));
    frame.number=4;frame.simulationSeconds=4./60;frame.events.front().id=102;runtime.active()->advance(frame,view);
    CHECK(runtime.active()->characters().tracks.at(id).playback.diagnostics().seconds==0);
    REQUIRE(runtime.activate("arena-baked","mock-arena",mock3DGame));runtime.active()->advance(frame,view);
    CHECK(runtime.active()->characters().tracks.at(id).eventIds.at("melee")==102);
    CHECK(runtime.active()->characters().tracks.at(id).events.at("melee")==doctest::Approx(4./60));
    frame.number=5;frame.simulationSeconds=5./60;player->actor->action=ActorAction::walk;frame.events.clear();runtime.active()->advance(frame,view);
    RenderScene spriteScene;spriteScene.camera=view;runtime.active()->apply(spriteScene,frame,frame,1);
    auto sprite=std::ranges::find(spriteScene.sprites,std::optional<ObjectId>(id),&SpriteInstance::source);REQUIRE(sprite!=spriteScene.sprites.end());
    CHECK(sprite->clip=="attack");CHECK(sprite->animationLoop==false);
    CHECK(arena.decode().value().objects.front().transform.position==sourcePosition);
    auto invalid=jsonFile(f.visual("arena-skeletal"));const auto original=invalid;
    invalid["defaults"]=invalid["rules"][0]["appearance"];write(f.visual("arena-skeletal"),invalid.dump());CHECK_THROWS(runtime.manager().prepare("arena-skeletal"));
    invalid=original;invalid["rules"][0]["match"]={{"tile","floor"}};write(f.visual("arena-skeletal"),invalid.dump());CHECK_THROWS(runtime.manager().prepare("arena-skeletal"));
    invalid=original;invalid["rules"][0]["requires"]=Json::array();write(f.visual("arena-skeletal"),invalid.dump());CHECK_THROWS(runtime.manager().prepare("arena-skeletal"));
}

TEST_CASE("schema, semantic references, and asset path restrictions reject invalid profiles") {
    Fixture fixture;
    ProfileManager manager(fixture.root);
    const auto path = fixture.visual("arena-hybrid");
    const auto original = jsonFile(path);
    std::ostringstream output;
    const auto rejected = [&](const Json& bad, const char* reason) {
        write(path, bad.dump());
        CHECK_THROWS_WITH_AS(manager.validate(path, output), doctest::Contains(reason), std::runtime_error);
    };
    auto value = original;
    value["version"] = 3; // v2 is now the supported Enhanced 2D/UI extension.
    rejected(value, "unsupported profile version");
    value = original;
    value["script"] = "launch";
    rejected(value, "unknown property script");
    value = original;
    value.erase("camera");
    rejected(value, "missing required property camera");
    value = original;
    value["camera"]["pitch"] = 3;
    rejected(value, "number out of range");
    value = original;
    value["game"] = "arena-hybrid";
    rejected(value, "Missing or incompatible game");
    value["game"] = "platformer";
    rejected(value, "Visual system does not match");
    value = original;
    value["rules"].push_back(value["rules"].front());
    rejected(value, "Duplicate rule ID");
    value["rules"].back()["id"] = "duplicate-selector";
    rejected(value, "Duplicate rule selector");
    value = original;
    value["assets"][1]["file"] = "../outside.mesh.json";
    rejected(value, "Unsafe path component");
    value["assets"][1]["file"] = "https://example.test/remote.json";
    rejected(value, "Unsafe asset path");
    value = original;
    value["rules"][0]["appearance"]["aliases"][0]["to"] = "undefined";
    rejected(value, "Unknown sprite clip");
    write(path, "{\"version\":1,\"version\":2}");
    CHECK_THROWS_WITH_AS(manager.validate(path, output), doctest::Contains("Duplicate JSON key"), std::runtime_error);
    write(path, original.dump());
    write(fixture.visual("duplicate-theme"), original.dump());
    CHECK_THROWS_WITH_AS(manager.prepare("arena-hybrid"), doctest::Contains("Duplicate profile ID"), std::runtime_error);
}

TEST_CASE("validation scans alternate Windows drive spelling once and still rejects distinct duplicate profiles") {
    Fixture fixture;
    ProfileManager manager(fixture.root);
    const auto file = fixture.visual("arena-hybrid");
    auto alternate = file;
#ifdef _WIN32
    auto spelling = fs::absolute(file).native();
    REQUIRE(spelling.size() > 2);
    REQUIRE(spelling[1] == L':');
    spelling[0] = spelling[0] >= L'A' && spelling[0] <= L'Z'
        ? wchar_t(spelling[0] + (L'a' - L'A')) : wchar_t(spelling[0] - (L'a' - L'A'));
    alternate = spelling;
    REQUIRE(alternate != file);
    REQUIRE(fs::equivalent(alternate, file));
#else
    alternate = file.parent_path() / "." / file.filename();
#endif
    std::ostringstream report;
    CHECK_NOTHROW(manager.validate(alternate, report));
    const auto original = jsonFile(file);
    auto bad = original;
    bad["game"] = "platformer";
    write(file, bad.dump());
    CHECK_THROWS_WITH_AS(manager.validate(alternate, report),
        doctest::Contains("Visual system does not match"), std::runtime_error);
    write(file, original.dump());
    write(fixture.visual("distinct-duplicate"), original.dump());
    CHECK_THROWS_WITH_AS(manager.validate(alternate, report),
        doctest::Contains("Duplicate profile ID"), std::runtime_error);
}

TEST_CASE("registry precedence uses identity, capability evidence and a deterministic tie") {
    Fixture fixture;
    const auto path = fixture.visual("arena-original");
    auto doc = jsonFile(path);
    doc["fallback"] = "hide";
    doc["rules"] = Json::parse(R"json([
        {"id":"sys","scope":"system","match":{"objectType":"pilot"},"appearance":{"kind":"hide"}},
        {"id":"game","scope":"game","match":{"objectType":"pilot"},"appearance":{"kind":"original"}},
        {"id":"zz-side","scope":"scene","match":{"scene":"courtyard","actorKind":"player"},"appearance":{"kind":"mesh"}},
        {"id":"aa-side","scope":"scene","match":{"scene":"courtyard","objectType":"pilot"},"appearance":{"kind":"mesh"}},
        {"id":"exact","scope":"instance","match":{"instance":7},"appearance":{"kind":"hide"}},
        {"id":"unobserved","priority":100,"scope":"game","match":{"texture":"not-an-identity"},"appearance":{"kind":"hide"}}
    ])json");
    write(path, doc.dump());
    ProfileManager manager(fixture.root);
    const auto profile = manager.prepare("arena-original");
    FrameState frame;
    frame.objects.push_back({7, ObjectType::player, {}, {}, {}, true, {}, {}, ActorState{ActorKind::player}});
    auto keys = profile->identify(frame, frame.objects.front());
    const auto match = [&](std::string_view id) {
        const auto result = profile->resolve(keys, true);
        REQUIRE(result.rule);
        CHECK(result.rule->id == id);
        CHECK(result.trace.size() >= 5);
    };
    match("exact");
    frame.objects.push_back(frame.objects.front());
    keys = profile->identify(frame, frame.objects.front());
    CHECK(keys.at("instance").status == SourceStatus::invalid);
    CHECK(keys.at("scene").status == SourceStatus::inferred);
    CHECK(keys.at("texture").status == SourceStatus::unsupported);
    CHECK(keys.at("tile").status == SourceStatus::missing);
    match("aa-side");
    keys.at("scene").status = SourceStatus::missing;
    match("game");
    keys.at("objectType").value.clear();
    const auto missing = profile->resolve(keys, true);
    CHECK_FALSE(missing.rule);
    CHECK(missing.fallback == Fallback::hide);
    CHECK(std::ranges::any_of(profile->warnings, [](const auto& warning) { return warning.starts_with("Ambiguous rules"); }));
    CHECK(std::ranges::any_of(missing.trace, [](const auto& line) { return line.find("texture is unsupported") != std::string::npos; }));
}

TEST_CASE("fallback policies apply to corrupt assets and unknown references remain invalid") {
    Fixture fixture;
    const auto path = fixture.visual("arena-hybrid");
    auto doc = jsonFile(path);
    const auto mesh = fixture.root / "assets" / "barricade.mesh.json";
    write(mesh, "{\"version\":1,\"vertices\":[],\"indices\":[42]}");
    ProfileManager manager(fixture.root);
    CHECK_THROWS_WITH_AS(manager.prepare("arena-hybrid"), doctest::Contains("Invalid mesh topology"), std::runtime_error);
    const auto atlas = loadSpriteAtlas(MRR_TEST_ATLAS);
    Mock3D arena;
    startArena(arena);
    const auto frame = arena.decode().value();
    for (const auto fallback : {"original", "genericMesh", "genericSprite", "hide", "reject"}) {
        doc["fallback"] = fallback;
        write(path, doc.dump());
        FakeRenderer renderer;
        ProfileRuntime live(fixture.root, renderer, &atlas, 100);
        if (std::string_view(fallback) == "reject") {
            CHECK_FALSE(live.activate("arena-hybrid", "mock-arena", mock3DGame));
            CHECK_FALSE(live.active());
            continue;
        }
        REQUIRE(live.activate("arena-hybrid", "mock-arena", mock3DGame));
        REQUIRE(live.active());
        CHECK(std::ranges::any_of(live.active()->profile().warnings, [](const auto& line) { return line.starts_with("Asset armor:"); }));
        const auto result = live.active()->inspect(live.active()->profile().identify(TerrainKind::obstacle));
        CHECK_FALSE(result.appearance);
        CHECK(fallbackName(result.fallback) == fallback);
        ArenaPresentation scene(&atlas, 100);
        const auto& p = live.active()->profile();
        const auto& display = scene.compose(frame, frame, 1, view, p.presentation, p.arena, live.active());
        const auto markers = std::ranges::count_if(display.meshes, [](const auto& item) { return item.material.color == Vec3{.74F, .22F, .58F}; });
        const auto icons = std::ranges::count_if(display.sprites, [](const auto& item) {
            return item.tint == std::array{.74F, .22F, .58F, 1.F};
        });
        if (std::string_view(fallback) == "genericMesh") { CHECK(markers > 0); }
        if (std::string_view(fallback) == "genericSprite") { CHECK(icons > 0); }
        if (std::string_view(fallback) == "hide" || std::string_view(fallback) == "original") { CHECK(markers + icons == 0); }
    }
}

TEST_CASE("reload reuses existing handles and rolls back a partial GPU upload") {
    Fixture fixture;
    FakeRenderer renderer;
    ProfileRuntime live(fixture.root, renderer, nullptr, 900);
    REQUIRE(live.activate("arena-hybrid", "mock-arena", mock3DGame));
    const auto handles = live.active()->handles();
    CHECK(handles.at("robots").texture == 900);
    CHECK(renderer.meshUploads == 1);
    CHECK(renderer.textureUploads == 1);
    CHECK_FALSE(live.manager().changed(live.active()->profile()));
    REQUIRE(live.reload("mock-arena", mock3DGame));
    CHECK(live.active()->handles().at("armor").mesh == handles.at("armor").mesh);
    CHECK(live.active()->handles().at("panels").texture == handles.at("panels").texture);
    CHECK_FALSE(live.activate("platformer-flat", "mock-arena", mock3DGame));
    CHECK(live.active()->profile().id == "arena-hybrid");
    const auto file = fixture.root / "assets" / "barricade.mesh.json";
    auto mesh = jsonFile(file);
    mesh["vertices"][0][0] = -.3F;
    write(file, mesh.dump());
    write(fixture.root / "assets" / "industrial.rgba", std::string(16 * 16 * 4, 'x'));
    CHECK(live.manager().changed(live.active()->profile()));
    renderer.failTexture = true;
    CHECK_FALSE(live.reload("mock-arena", mock3DGame));
    CHECK(live.message().find("test allocation failure") != std::string::npos);
    CHECK(live.active()->handles().at("armor").mesh == handles.at("armor").mesh);
    CHECK(renderer.meshUploads == 2);
    CHECK(renderer.meshes.size() == 1);
    CHECK(renderer.releases == 1);
    renderer.failTexture = false;
    REQUIRE(live.reload("mock-arena", mock3DGame));
    CHECK(live.active()->handles().at("armor").mesh != handles.at("armor").mesh);
    CHECK(live.active()->handles().at("panels").texture != handles.at("panels").texture);
    CHECK(renderer.meshes.size() == 1);
    CHECK(renderer.textures.size() == 1);
    CHECK_FALSE(live.manager().changed(live.active()->profile()));
    const InstanceAppearanceEdit edit{1, AppearanceKind::mesh, "armor", {}, {0, 1, 0}, 2};
    const auto saved = live.manager().saveCopy(live.active()->profile(), "custom-copy", Vec3{.1F, .2F, .3F}, edit);
    CHECK(fs::exists(saved));
    CHECK_THROWS(live.manager().saveCopy(live.active()->profile(), "custom-copy"));
    REQUIRE(live.activate("custom-copy", "mock-arena", mock3DGame));
    CHECK(live.active()->profile().background == Vec3{.1F, .2F, .3F});
    const auto resolved = live.active()->inspect({{"instance", {SourceStatus::verified, "1"}}});
    REQUIRE(resolved.appearance);
    CHECK(resolved.appearance->adjustment.scale == Vec3{2, 2, 2});
    CHECK(resolved.appearance->adjustment.position == Vec3{0, 1, 0});
    InstanceAppearanceEdit materialEdit;
    materialEdit.object=1;materialEdit.kind=AppearanceKind::material;materialEdit.material="cladding";
    materialEdit.classification="authored-player";
    const auto materialFile=live.manager().saveCopy(live.active()->profile(),"material-classified-copy",{},materialEdit);
    REQUIRE(fs::exists(materialFile));
    const auto classified=live.manager().prepare("material-classified-copy");
    const auto choice=classified->resolve({{"instance",{SourceStatus::verified,"1"}}});
    REQUIRE(choice.appearance);CHECK(choice.appearance->kind==AppearanceKind::material);
    CHECK(choice.appearance->material=="cladding");CHECK(choice.appearance->variant=="authored-player");
    live.deactivate();
    CHECK(renderer.meshes.empty());
    CHECK(renderer.textures.empty());
}

TEST_CASE("local RGBA8 atlas, layered background, and actor replacement use the staged handles") {
    Fixture fixture;
    const auto path = fixture.visual("arena-original");
    auto theme = jsonFile(path);
    theme["assets"] = Json::parse(R"json([
        {"id":"actor","kind":"atlas","file":"assets/pixel.json"},
        {"id":"sky","kind":"texture","file":"assets/pixel.rgba","dimensions":[4,2]}
    ])json");
    theme["rules"] = Json::parse(R"json([
        {"id":"pilot","scope":"game","match":{"objectType":"pilot"},
         "appearance":{"kind":"sprite","asset":"actor","actor":"pilot","animationRate":2,"aliases":[{"from":"strike","to":"burst"}]}}
    ])json");
    theme["backgroundLayers"] = Json::parse(R"json([
        {"id":"second","texture":"sky","depth":2,"tint":[0.7,0.5,0.4,0.5]},
        {"id":"first","texture":"sky","depth":1,"origin":[0.1,0.2],"parallax":0.03}
    ])json");
    write(path, theme.dump());
    write(fixture.root / "assets" / "pixel.json", R"json({
      "version":1,"texture":"pixel.rgba","width":4,"height":2,
      "grid":{"columns":2,"rows":1,"frameWidth":2,"frameHeight":2},
      "actors":{"pilot":{"size":[1,1.5],"defaultClip":"burst",
        "clips":{"burst":{"loop":false,"directions":[{"start":0,"durationsMs":[60,60]}]}}}}
    })json");
    write(fixture.root / "assets" / "pixel.rgba", std::string(32, 'x'));
    FakeRenderer renderer;
    ProfileRuntime live(fixture.root, renderer, nullptr, 0);
    REQUIRE(live.activate("arena-original", "mock-arena", mock3DGame));
    auto& visual = *live.active();
    CHECK(renderer.textureUploads == 2);
    CHECK(visual.profile().backgroundLayers.front().id == "first");
    FrameState current;
    current.objects.push_back({1, ObjectType::player, {}, {}, AnimationState{"unknown", 0}, true, {}, {},
        ActorState{ActorKind::player, ActorAction::attack}});
    const auto previous = current;
    visual.advance(previous, view);
    current.number = 1;
    current.simulationSeconds = .04;
    visual.advance(current, view);
    RenderScene scene;
    scene.camera = view;
    visual.apply(scene, previous, current, 1);
    REQUIRE(scene.sprites.size() == 1);
    CHECK(scene.sprites.front().texture == visual.handles().at("actor").texture);
    CHECK(scene.sprites.front().clip == "burst");
    CHECK(scene.sprites.front().frame == 1);
    REQUIRE(scene.backgrounds.size() == 2);
    CHECK(scene.backgrounds.front().texture == visual.handles().at("sky").texture);
    CHECK(scene.backgrounds.back().tint[3] == .5F);
    write(fixture.root / "assets" / "pixel.rgba", "bad");
    CHECK_FALSE(live.reload("mock-arena", mock3DGame));
    CHECK(live.active()->handles().size() == 2);
}

TEST_CASE("directional sprite mapping uses game animation aliases and keeps per-object overrides") {
    ProfileManager manager(shipped);
    const auto profile = manager.prepare("arena-retro");
    const auto atlas = loadSpriteAtlas(MRR_TEST_ATLAS);
    ProfilePresentation presentation(profile, {{"robots", {7}}}, &atlas, 7);
    Mock3D arena;
    startArena(arena);
    auto frame = arena.decode().value();
    auto& pilot = frame.objects.front();
    REQUIRE(pilot.actor);
    pilot.actor->action = ActorAction::attack;
    pilot.animation = AnimationState{"unrecognized-decoder-label", 0};
    presentation.advance(frame, view);
    ArenaPresentation base(&atlas, 7);
    auto settings = profile->arena;
    const auto& themed = base.compose(frame, frame, 1, view, profile->presentation, settings, &presentation);
    const auto sprite = std::ranges::find(themed.sprites, pilot.id, &SpriteInstance::source);
    REQUIRE(sprite != themed.sprites.end());
    CHECK(sprite->clip == "attack");
    CHECK(sprite->directionCount > 1);
    settings.spriteOverrides[*pilot.id] = false;
    const auto& overridden = base.compose(frame, frame, 1, view, profile->presentation, settings, &presentation);
    CHECK(std::ranges::find(overridden.sprites, pilot.id, &SpriteInstance::source) == overridden.sprites.end());
    CHECK(std::ranges::find(overridden.meshes, pilot.id, &MeshInstance::source) != overridden.meshes.end());
}

TEST_CASE("switching and reloading themes during an arena replay leaves the authoritative state identical") {
    const auto atlas = loadSpriteAtlas(MRR_TEST_ATLAS);
    FakeRenderer renderer;
    ProfileRuntime profiles(shipped, renderer, &atlas, 100);
    ArenaPresentation presentation(&atlas, 100);
    CameraRig rig;
    ArenaCamera follow;
    auto layout = demoArena();
    layout.checkpoint = Vec3{0, 0, 7.6F};
    layout.controlSwitch = Vec3{0, 0, 8.F};
    Mock3D live(layout), reference(layout);
    startArena(live);
    startArena(reference);
    auto previous = live.decode().value();
    bool collected = false, checkpoint = false, projectiles = false, gate = false, tookDamage = false;
    const std::array ids{"arena-original", "arena-retro", "arena-hybrid"};
    for (unsigned tick = 0; tick < 210; ++tick) {
        if (tick % 31 == 0) { REQUIRE(profiles.activate(ids[(tick / 31) % ids.size()], "mock-arena", mock3DGame)); }
        if (tick == 75) { REQUIRE(profiles.reload("mock-arena", mock3DGame)); }
        if (tick == 101) { CHECK_FALSE(profiles.activate("invalid", "mock-arena", mock3DGame)); }
        const InputState input{.jumpPressed = tick == 69, .moveX = tick > 70 ? .65F : 0.F, .moveZ = -.75F,
            .run = tick < 68, .attackPressed = tick % 23 == 15, .shootPressed = tick % 19 == 11, .interactPressed = tick == 8};
        for (auto* arena : {&live, &reference}) {
            REQUIRE(arena->setInput(input) == EmulatorResult<>{});
            REQUIRE(arena->stepFrame() == EmulatorResult<>{});
        }
        const auto current = live.decode().value();
        auto& appearance = *profiles.active();
        const auto& profile = appearance.profile();
        follow.advance(current, profile.arenaCamera, 1.F / 60.F);
        const auto camera = follow.resolve(rig, profile.camera, profile.arenaCamera, previous, current, .5F);
        appearance.advance(current, camera);
        presentation.advance(current, camera, &appearance);
        const auto count = presentation.effectCount();
        presentation.advance(current, camera, &appearance);
        CHECK(presentation.effectCount() == count);
        presentation.compose(previous, current, .5F, camera, profile.presentation, profile.arena, &appearance);
        const auto actual = live.decode().value(), expected = reference.decode().value();
        CHECK(actual.number == expected.number);
        CHECK(actual.simulationSeconds == expected.simulationSeconds);
        REQUIRE(actual.player);
        REQUIRE(expected.player);
        const auto player = [](const PlayerState& p) { return std::tie(p.object, p.grounded, p.collectibles); };
        CHECK(player(*actual.player) == player(*expected.player));
        const auto world = [](const WorldState& w) {
            return std::tie(w.checkpointReached, w.gateOpen, w.collisionContacts, w.activeProjectiles);
        };
        REQUIRE(actual.world);
        REQUIRE(expected.world);
        CHECK(world(*actual.world) == world(*expected.world));
        REQUIRE(actual.world->terrain->size() == expected.world->terrain->size());
        for (std::size_t i = 0; i < actual.world->terrain->size(); ++i) {
            CHECK(actual.world->terrain->at(i).bounds == expected.world->terrain->at(i).bounds);
            CHECK(actual.world->terrain->at(i).kind == expected.world->terrain->at(i).kind);
        }
        REQUIRE(actual.objects.size() == expected.objects.size());
        for (std::size_t i = 0; i < actual.objects.size(); ++i) {
            const auto& a = actual.objects[i];
            const auto& b = expected.objects[i];
            const auto entity = [](const ObjectState& o) {
                return std::tie(o.id, o.type, o.transform.position, o.transform.rotation, o.transform.scale,
                    o.velocity, o.visible, o.trigger, o.poseRevision);
            };
            CHECK(entity(a) == entity(b));
            REQUIRE(a.actor.has_value() == b.actor.has_value());
            if (a.actor) {
                const auto actor = [](const ActorState& s) {
                    return std::tie(s.kind, s.action, s.ai, s.health, s.maxHealth, s.grounded, s.surfaceBelow, s.bounds, s.attackBounds);
                };
                CHECK(actor(*a.actor) == actor(*b.actor));
            }
            REQUIRE(a.animation.has_value() == b.animation.has_value());
            if (a.animation) {
                CHECK(a.animation->clip == b.animation->clip);
                CHECK(a.animation->seconds == b.animation->seconds);
            }
        }
        REQUIRE(actual.events.size() == expected.events.size());
        for (std::size_t i = 0; i < actual.events.size(); ++i) {
            const auto event = [](const GameplayEvent& e) { return std::tie(e.id, e.type, e.object, e.target, e.position); };
            CHECK(event(actual.events[i]) == event(expected.events[i]));
            tookDamage |= actual.events[i].type == GameplayEventType::damage;
        }
        collected |= actual.player->collectibles > 0;
        checkpoint |= actual.world->checkpointReached;
        projectiles |= actual.world->activeProjectiles > 0;
        gate |= actual.world->gateOpen;
        previous = current;
    }
    CHECK(collected);
    CHECK(checkpoint);
    CHECK(projectiles);
    CHECK(gate);
    CHECK(tookDamage);
}

} // namespace
} // namespace mrr
