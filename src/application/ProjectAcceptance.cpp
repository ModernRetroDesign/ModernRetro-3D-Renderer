// SPDX-License-Identifier: MIT
#include "ProjectAcceptance.hpp"
#include "ConsoleArt.hpp"
#include "ConsoleAudio.hpp"
#include "ConsoleCinematic.hpp"
#include "ConsoleEnvironment.hpp"
#include "GameAnalysisUi.hpp"
#include "ProfileUi.hpp"
#include "ProjectPresentation.hpp"
#include "ProjectWorkspace.hpp"
#include "ReconstructionWorkspace.hpp"
#include "RemasterFixture.hpp"
#include <ModernRetro3dRenderer/AnalysisStorage.hpp>
#include <SDL3/SDL.h>
#include <cmath>
#include <algorithm>
#include <fstream>
#include <iostream>
#include <numeric>

namespace mrr {
namespace {
using namespace project;
void demand(bool b, std::string_view why) {
    if (!b)
        throw std::runtime_error("Project native acceptance: " + std::string(why));
}
template <class T> T value(EmulatorResult<T> r) {
    auto p = std::get_if<T>(&r);
    demand(p != nullptr, "native observation unavailable");
    return *p;
}
struct Frozen {
    std::vector<std::byte> ram, video;
    std::vector<float> pcm;
    std::uint64_t frame{}, videoFrame{};
    unsigned width{}, height{}, rate{}, channels{};
    explicit Frozen(ICartridgeBackend &core) {
        auto regions = value(core.memoryRegions());
        auto r = std::ranges::find(regions, std::string("cpu-ram"), &MemoryRegion::id);
        demand(r != regions.end() && r->size <= 16 * 1024 * 1024, "physical RAM observation");
        ram.resize(r->size);
        demand(core.readMemory("cpu-ram", 0, ram) == EmulatorResult<>{}, "RAM read");
        auto v = value(core.videoFrame());
        video.assign(v.rgba8.begin(), v.rgba8.end());
        videoFrame = v.frame;
        width = v.width;
        height = v.height;
        auto a = value(core.audioSamples());
        pcm.assign(a.interleaved.begin(), a.interleaved.end());
        rate = a.sampleRate;
        channels = a.channels;
        frame = value(core.frameNumber());
    }
    void check(ICartridgeBackend &core) const {
        Frozen after(core);
        demand(ram == after.ram && video == after.video && pcm == after.pcm && frame == after.frame &&
                   videoFrame == after.videoFrame && width == after.width && height == after.height &&
                   rate == after.rate && channels == after.channels,
               "authoring/package/presentation operation changed native RAM/video/published PCM/frame");
    }
};
RgbaImage capture(IRenderer &renderer, const RenderScene &scene, const IRenderer::Overlay &overlay = {}) {
    RgbaImage image;
    for (unsigned i = 0; i < 16; ++i) {
        if (renderer.render(scene, overlay, &image))
            return image;
        SDL_Delay(1);
    }
    throw std::runtime_error("Project capture deferred");
}
void bmp(const Path &root, std::string_view name, const RgbaImage &image) {
    const unsigned width = std::min(image.width, 1100U), height = std::min(image.height, 650U),
                   stride = (width * 3 + 3) & ~3U;
    std::string bytes(54 + std::size_t(stride) * height, '\0');
    auto u32 = [&](unsigned at, unsigned value) {
        for (unsigned b = 0; b < 4; ++b)
            bytes[at + b] = char(value >> (8 * b));
    };
    bytes[0] = 'B';
    bytes[1] = 'M';
    u32(2, unsigned(bytes.size()));
    u32(10, 54);
    u32(14, 40);
    u32(18, width);
    u32(22, height);
    bytes[26] = 1;
    bytes[28] = 24;
    for (unsigned y = 0; y < height; ++y)
        for (unsigned x = 0; x < width; ++x) {
            const auto from = (std::size_t(y) * image.width + x) * 4,
                       to = 54 + std::size_t(height - y - 1) * stride + x * 3;
            bytes[to] = char(image.rgba[from + 2]);
            bytes[to + 1] = char(image.rgba[from + 1]);
            bytes[to + 2] = char(image.rgba[from]);
        }
    analysis::writeLocalFile(root, Path(name), bytes);
}
unsigned difference(const RgbaImage &a, const RgbaImage &b) {
    demand(a.rgba.size() == b.rgba.size(), "image comparison extent");
    unsigned changed{};
    for (std::size_t i = 0; i < a.rgba.size(); i += 4)
        changed += std::abs(int(a.rgba[i]) - b.rgba[i]) + std::abs(int(a.rgba[i + 1]) - b.rgba[i + 1]) +
                       std::abs(int(a.rgba[i + 2]) - b.rgba[i + 2]) >
                   6;
    return changed;
}
} // namespace
int projectNativeAcceptance(ICartridgeBackend &core, IRenderer &renderer, ProfileRuntime &runtime,
                            ReconstructionWorkspace &reconstruction, ProjectWorkspace &production,
                            const std::function<ConsoleAudio &()> &liveAudio,
                            const std::filesystem::path &profiles,
                            const std::function<void(InputState)> &tick,
                            const std::function<RenderScene()> &scene, const std::function<void()> &changed) {
    using namespace project;
    demand(core.cartridge() && core.cartridge()->sha256 == fixture::hash, "exact owned UI fixture");
    const auto folder = std::filesystem::absolute("out/m25-native") /
                        std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    std::filesystem::create_directories(folder);
    unsigned frozen{}, operations{}, uiOperations{};
    Json timings = Json::object();
    auto operation = [&](std::string name, const auto &action) {
        Frozen before(core);
        const auto start = std::chrono::steady_clock::now();
        action();
        timings[name] =
            std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        before.check(core);
        ++frozen;
        ++operations;
    };
    for (unsigned i = 0; i < 80; ++i)
        tick({});
    static_cast<void>(profiles);
    fixture::source(Path(MRR_PROJECT_SOURCE_ROOT), folder / "source");
    std::unique_ptr<Session> project;
    operation("create-and-capture", [&] {
        project = Session::create(folder / "project", fixture::document());
        fixture::capture(*project, folder / "source");
        project->save();
    });
    // Exercise the actual workspace serialization adapters, including unsaved
    // drafts. Preview/transient native observations are never captured.
    const auto editors = production.editorBindings();
    demand(editors.size() == 8, "Eight production editor bindings are required");
    for (const auto id : {"visual-ui-sprite", "decoder-wizard", "reconstruction-character",
                          "art-material", "audio", "cinematic", "environment", "renderer-display-recording"})
        demand(std::ranges::count(editors, id, &ProjectWorkspace::Editor::id) == 1,
               "Each production editor binding must appear exactly once");
    std::uint64_t consolePreviewSamples{};
    operation("shared-editor-history", [&] {
        Json initial = Json::object();
        for (const auto &e : editors)
            initial[e.id] = e.snapshot();
        project->edit("Workspace baseline", [&](Document &d) { d.authoring = initial; });
        project->save();
        for (const auto &e : editors) {
            auto original = Json::parse(e.snapshot()), edited = original;
            if (e.id == "visual-ui-sprite")
                edited["background"][0] = .7;
            else if (e.id == "decoder-wizard")
                edited["name"] = "M25 changed wizard";
            else if (e.id == "reconstruction-character")
                edited["character"] = "{\"authored-draft\":true}";
            else if (e.id == "art-material")
                edited["editor"] = "{\"version\":1,\"preset\":\"modern-3d\"}";
            else if (e.id == "renderer-display-recording") {
                edited["overrideDisplay"] = true;
                edited["display"]["enabled"] = true;
                edited["display"]["scanlines"] = .25;
                edited["recording"]["rate"] = 60;
                edited["recording"]["seconds"] = 20;
                edited["recording"]["MiB"] = 256;
                edited["recording"]["audio"] = false;
            }
            else
                edited["editor"] = "Unsaved partial authoring text";
            e.restore(edited.dump());
            const auto actual = e.snapshot();
            if (e.id == "renderer-display-recording")
                demand(Json::parse(actual) == edited && Json::parse(actual) != original,
                       "Display and recording preferences must actually change and round trip");
            project->edit("Edit " + e.id, [&](Document &d) { d.authoring[e.id] = actual; });
            project->undo();
            e.restore(project->document().authoring.at(e.id).get<std::string>());
            demand(Json::parse(e.snapshot()) == original, "adapter undo");
            project->redo();
            e.restore(project->document().authoring.at(e.id).get<std::string>());
            demand(e.snapshot() == actual, "adapter redo");
            e.restore(original.dump());
            project->undo();
        }
    });
    operation("save-close-reopen", [&] {
        project->save();
        const auto saved = project->document();
        project->close(Close::save);
        project.reset();
        project = Session::open(folder / "project");
        demand(project->document() == saved, "reopen exact project");
    });
    operation("autosave-recovery", [&] {
        project->edit("Unsaved metadata", [](Document &d) { d.name = "Recovered owned project"; });
        project->autosave();
        project.reset();
        project = Session::open(folder / "project");
        demand(project->recovery().interrupted && !project->recovery().candidates.empty(),
               "recovery candidates");
        project->recover(project->recovery().candidates.back());
        demand(project->document().name == "Recovered owned project", "working recovery");
        project->save();
    });
    Package pack;
    pack.project = project->document();
    pack.project.authoring = Json::object();
    operation("export-complete-package",
              [&] { exportPackage(project->vault(), pack, folder / "package-a"); });
    operation("clean-import", [&] {
        auto imported = importPackage(folder / "package-a", folder / "clean-import");
        demand(imported->document() == pack.project, "clean import");
        imported->close(Close::save);
    });
    auto other = pack;
    other.project.id = "m25-owned-conflict";
    auto texture = project->document().files.at("assets/enhanced2d/oversized.rgba");
    auto pixels = readFile(project->vault().blob(texture), 16 * 1024 * 1024);
    for (std::size_t i = 0; i + 3 < pixels.size(); i += 4)
        if (static_cast<unsigned char>(pixels[i + 3]) > 0) {
            pixels[i] = static_cast<char>(static_cast<unsigned char>(240));
            pixels[i + 1] = char(30);
            pixels[i + 2] = static_cast<char>(static_cast<unsigned char>(170));
        }
    other.project.files["assets/enhanced2d/oversized.rgba"] = project->vault().put(pixels, fixture::rights());
    other.project.files["assets/audio/title.wav"] =
        project->vault().import(folder / "source/assets/audio/victory.wav", fixture::rights());
    operation("export-conflicting-package",
              [&] { exportPackage(project->vault(), other, folder / "package-b"); });
    std::filesystem::create_directory(folder / "registry");
    Registry registry(folder / "registry");
    operation("install-and-enable", [&] {
        registry.install(folder / "package-a");
        demand(!registry.snapshot().installed.at(pack.project.id).enabled, "install default disabled");
        registry.enabled(pack.project.id, true);
        registry.install(folder / "package-b", true);
    });
    auto activate = [&] {
        const auto root = registry.activeRoot(pack.project.target);
        demand(runtime.activateFrom(root, "m25-owned-visual", "ares", "homebrew:signal-interface",
                                    fixture::hash, "signal-interface"),
               runtime.message());
        changed();
        return root;
    };
    auto audioPreview = [&](const Path &root) {
        auto profile = audio::loadProfile(root, root / "audio/m25-audio.json");
        auto clip = audio::decodeClip(profile->assets.at("title").path);
        audio::Engine engine;
        engine.mode(audio::Mode::overlay);
        demand(engine.effect("owned-preview", clip), "audio preview voice");
        std::vector<float> mixed(2048);
        engine.render({}, mixed);
        return mixed;
    };
    RgbaImage higher, lower, restored;
    std::vector<float> higherPcm, lowerPcm;
    operation("higher-package-output", [&] {
        auto root = activate();
        higher = capture(renderer, scene());
        higherPcm = audioPreview(root);
    });
    operation("reverse-load-order-output", [&] {
        registry.order(pack.project.id, 100);
        auto root = activate();
        lower = capture(renderer, scene());
        lowerPcm = audioPreview(root);
    });
    demand(difference(higher, lower) > 50, "explicit sprite order must change actual image");
    demand(higherPcm != lowerPcm, "explicit audio order must change actual mixed preview PCM");
    operation("disable-winner-restores-lower", [&] {
        registry.enabled(pack.project.id, false);
        auto root = activate();
        restored = capture(renderer, scene());
        demand(difference(higher, restored) == 0 && audioPreview(root) == higherPcm,
               "lower package fallback");
    });
    operation("disable-all-original", [&] {
        registry.enabled(other.project.id, false);
        demand(registry.compose(pack.project.target).components.empty(), "empty enabled view");
        runtime.deactivate();
        changed();
        capture(renderer, scene());
    });
    auto update = pack;
    update.project.revision = "1.1.0";
    operation("export-update", [&] { exportPackage(project->vault(), update, folder / "package-update"); });
    operation("upgrade-rollback", [&] {
        registry.upgrade(folder / "package-update");
        registry.rollback(pack.project.id);
        demand(registry.snapshot().installed.at(pack.project.id).package.project.revision == "1.0.0",
               "retained rollback");
    });
    operation("ui-controller-and-rendered-tabs", [&] {
        auto copy = project->saveAs(folder / "ui-project");
        // This descriptor exists only in the private project, not in the
        // application's original profile root. Reopen must resolve its copy.
        const auto atlas = readFile(folder / "source/assets/characters/robot-8.json", 1024 * 1024);
        atomicJson(folder / "source", "assets/characters/m25-project-only.json", Json::parse(atlas));
        auto privateProject = reconstruction.project;
        reconstruction::AssetMetadata custom;
        custom.id = "m25-project-only";
        custom.kind = reconstruction::AssetKind::atlas;
        custom.file = "assets/characters/m25-project-only.json";
        custom.actor = "articulated-robot";
        custom.author = fixture::rights().creator;
        custom.license = "MIT";
        custom.source = "Original M25 private fixture";
        privateProject.library.add(custom, folder / "source");
        auto privateDraft = Json::parse(reconstruction.projectDraft());
        privateDraft["project"] = Json::parse(reconstruction::serializeProject(privateProject));
        const auto privateFile = copy->vault().put(atlas, fixture::rights());
        copy->edit("Private project-only library reference", [&](Document &d) {
            d.files[custom.file] = privateFile;
            d.authoring["reconstruction-character"] = privateDraft.dump();
        });
        copy->save();
        copy->close(Close::save);
        copy.reset();
        auto ui=std::make_unique<ProjectWorkspace>(folder / "source",true,folder / "ui-preferences");
        unsigned activations{},originals{};
        auto bindUi=[&]{
            ui->target(fixture::document().target);
            for(const auto& editor:editors)ui->editor(editor);
            ui->openTab(0);
            ui->activate=production.activate;ui->activationReady=production.activationReady;
            ui->activationValid=production.activationValid;ui->abortActivation=production.abortActivation;
            ui->publishActivation=[&]{production.publishActivation();if(runtime.active())++activations;else ++originals;changed();};
            ui->original=[&]{production.original();changed();++originals;};
        };
        bindUi();
        auto previewActualAudio = [&](const File &expected) {
            auto &consumer = liveAudio();
            demand(consumer.profile() && fileSha256(consumer.profile()->assets.at("title").path,
                                                    64 * 1024 * 1024) == expected.sha256,
                   "Production audio consumer must use the winning installed asset");
            consumer.pause(true);
            consumer.previewAsset("title");
            const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
            bool nonzero{};
            std::size_t samples{};
            do {
                consumer.poll();
                const auto mixed = consumer.authoredPreview();
                samples = mixed.size();
                nonzero = std::ranges::any_of(
                    mixed, [](float sample) { return std::isfinite(sample) && std::abs(sample) > .00001F; });
                if (!nonzero)
                    SDL_Delay(2);
            } while (!nonzero && std::chrono::steady_clock::now() < deadline);
            demand(nonzero && samples > 0 && consumer.diagnostics().streamFailures == 0,
                   "Production audio preview must decode and mix nonzero authored samples");
            consolePreviewSamples += samples;
            consumer.mode(audio::Mode::original);
        };
        auto frame = [&] {
            auto current = scene();
            current.captureSceneOnly = false;
            return capture(renderer, current, [&] { ui->draw(); });
        };
        auto wait = [&](bool success = true) {
            Frozen before(core);
            const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
            do {
                ui->update();
                frame();
                SDL_Delay(1);
            } while (ui->busy() && std::chrono::steady_clock::now() < deadline);
            demand(!ui->busy() && (!success || ui->status().ends_with("completed")), ui->status());
            for (unsigned i = 0; i < 3; ++i) {
                ui->update();
                frame();
            }
            before.check(core);
            ++frozen;
            ++uiOperations;
        };
        ui->createProject(folder / "ui-new", fixture::document());
        wait();
        demand(ui->currentProject() && !ui->currentProject()->dirty(), "UI create saved initial draft state");
        ui->saveProject();
        wait();
        ui->closeProject(Close::cancel);
        demand(ui->currentProject() != nullptr, "UI Cancel close");
        ui->closeProject(Close::save);
        wait();
        demand(!ui->currentProject(), "UI close");
        ui->openProject(folder / "ui-project");
        wait();
        demand(ui->currentProject() && ui->currentProject()->document().components.size() == 9,
               "UI open complete project");
        const auto privateAsset =
            std::ranges::find(reconstruction.project.library.assets(), std::string("m25-project-only"),
                              &reconstruction::AssetMetadata::id);
        demand(privateAsset != reconstruction.project.library.assets().end() && privateAsset->available,
               "Private project asset must remain available after independent reopen");
        auto initial = Json::parse(editors.front().snapshot()), edit = initial;
        edit["background"][1] = .61;
        editors.front().restore(edit.dump());
        // The real editor stores float components. Compare the exact accepted
        // editor serialization, rather than an injected double-precision draft.
        const auto acceptedEdit = Json::parse(editors.front().snapshot());
        ui->update();
        demand(ui->currentProject()->dirty(), "UI shared draft dirty");
        {
            Frozen before(core);
            demand(!ui->requestExit()&&ui->exitPending()&&!ui->exitReady(),
                   "A workspace transition must wait for unsaved project edits");
            ui->closeProject(Close::cancel);
            demand(!ui->exitPending()&&!ui->exitReady()&&ui->currentProject()&&ui->currentProject()->dirty(),
                   "Cancel transition must preserve the open dirty project");
            demand(Json::parse(editors.front().snapshot())==acceptedEdit,
                   "Cancel transition must preserve exact accepted editor data");
            before.check(core);++frozen;++uiOperations;
        }
        ui->undoProject();
        demand(Json::parse(editors.front().snapshot()) == initial, "UI undo restores editor");
        ui->redoProject();
        demand(Json::parse(editors.front().snapshot()) == acceptedEdit, "UI redo restores editor");
        ui->undoProject();
        for (unsigned i = 0; i < 3; ++i)
            ui->update();
        // Exercise the actual idle timer, with no Save or Autosave command.
        ui->saveProject();wait();
        const auto autosaveRoot=ui->currentProject()->vault().root();
        const auto savedHead=readFile(autosaveRoot/"head.json",4096);
        const auto previousIndex=std::filesystem::exists(autosaveRoot/"autosaves.json")?readFile(autosaveRoot/"autosaves.json",16384):std::string{};
        const auto autoBase=editors.front().snapshot();auto autoEdit=Json::parse(autoBase);autoEdit["background"][2]=.431;
        ui->configureAutosave(true,1,0);editors.front().restore(autoEdit.dump());
        const auto acceptedAuto=editors.front().snapshot();
        {
            Frozen before(core);const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(8);
            bool checkpoint{};
            do{
                ui->update();frame();SDL_Delay(5);
                checkpoint=!ui->busy()&&std::filesystem::exists(autosaveRoot/"autosaves.json")&&readFile(autosaveRoot/"autosaves.json",16384)!=previousIndex;
            }while(!checkpoint&&std::chrono::steady_clock::now()<deadline);
            demand(checkpoint,"Real UI idle timer must publish an automatic checkpoint");before.check(core);++frozen;++uiOperations;
        }
        const auto automaticIndex=readFile(autosaveRoot/"autosaves.json",16384);
        const auto automaticRevision=Json::parse(automaticIndex).back().get<std::string>();
        demand(ui->currentProject()->vault().revision(automaticRevision).authoring.at("visual-ui-sprite")==acceptedAuto&&readFile(autosaveRoot/"head.json",4096)==savedHead,"Automatic checkpoint contains persisted edits without changing saved HEAD");
        ui->configureAutosave(false,60,3);
        ui.reset();
        demand(readFile(autosaveRoot/"autosaves.json",16384)==automaticIndex&&readFile(autosaveRoot/"head.json",4096)==savedHead,"Workspace shutdown must not substitute a manual revision for the tested automatic checkpoint");
        ui=std::make_unique<ProjectWorkspace>(folder/"source",true,folder/"ui-preferences");bindUi();wait();
        demand(ui->currentProject()->recovery().interrupted&&!ui->currentProject()->recovery().candidates.empty(),"Startup must detect interrupted project and automatic recovery data");
        demand(Json::parse(editors.front().snapshot())==Json::parse(autoBase),"Startup initially restores saved editor state");
        ui->recoverProject(automaticRevision);wait();
        demand(Json::parse(editors.front().snapshot())==Json::parse(acceptedAuto)&&readFile(autosaveRoot/"head.json",4096)==savedHead,"Recovery restores automatic persisted editor edits and preserves saved HEAD");
        ui->undoProject();for(unsigned i=0;i<3;++i)ui->update();
        ui->configureAutosave(true,60,3);
        bmp(folder, "ui-project.bmp", frame());
        ui->inspect(folder / "package-a");
        wait();
        ui->installReviewed();
        wait();
        demand(activations == 0 && originals == 0,
               "Disabled installation must preserve the active presentation");
        const auto oldHead = readFile(folder / "ui-preferences/installed-remasters/registry-head.json", 4096);
        auto readyConsumer = ui->activationReady;
        ui->activationReady = []() -> bool { throw std::runtime_error("Injected candidate upload failure"); };
        ui->setPackageEnabled(pack.project.id, true);
        wait(false);
        demand(
            ui->status().find("Injected candidate upload failure") != std::string::npos && activations == 0 &&
                readFile(folder / "ui-preferences/installed-remasters/registry-head.json", 4096) == oldHead,
            "Failed candidate must preserve registry and live presentation");
        ui->activationReady = [&] {
            ui->cancelOperation();
            return false;
        };
        ui->setPackageEnabled(pack.project.id, true);
        wait(false);
        demand(ui->status().find("cancelled") != std::string::npos && activations == 0 &&
                   readFile(folder / "ui-preferences/installed-remasters/registry-head.json", 4096) ==
                       oldHead,
               "Cancellation must preserve registry and live presentation");
        ui->activationReady = std::move(readyConsumer);
        auto readyAgain = ui->activationReady;
        ui->activationReady = [&] {
            auto changedTarget = fixture::document().target;
            changedTarget.sha256 = {std::string(64, 'b')};
            ui->target(changedTarget);
            return true;
        };
        ui->setPackageEnabled(pack.project.id, true);
        wait(false);
        demand((ui->status().find("context changed") != std::string::npos ||
                ui->status().find("exact game/backend identity") != std::string::npos) &&
                   activations == 0 &&
                   readFile(folder / "ui-preferences/installed-remasters/registry-head.json", 4096) ==
                       oldHead,
               "Context change during readiness must not publish stale content");
        ui->target(fixture::document().target);
        ui->activationReady = std::move(readyAgain);
        ui->setPackageEnabled(pack.project.id, true);
        wait();
        demand(activations == 1, "UI enable invokes presentation consumer");
        auto imageA = capture(renderer, scene());
        previewActualAudio(pack.project.files.at("assets/audio/title.wav"));
        ui->inspect(folder / "package-b");
        wait();
        ui->installReviewed();
        wait();
        ui->setPackageEnabled(other.project.id, true);
        wait();
        auto imageB = capture(renderer, scene());
        previewActualAudio(other.project.files.at("assets/audio/title.wav"));
        demand(difference(imageA, imageB) > 50, "UI enabled package changes real sprite output");
        ui->openTab(1);
        frame();
        bmp(folder, "ui-packages.bmp", frame());
        ui->setPackageOrder(pack.project.id, 100);
        wait();
        demand(difference(imageA, capture(renderer, scene())) == 0, "UI precedence reversal");
        ui->setPackageEnabled(pack.project.id, false);
        wait();
        ui->setPackageEnabled(other.project.id, false);
        wait();
        demand(originals == 1, "UI disabling all restores Original");
        ui->inspect(folder / "package-update");
        wait();
        ui->upgradeReviewed();
        wait();
        ui->rollbackPackage(pack.project.id);
        wait();
        ui->uninstallPackage(pack.project.id);
        wait();
        ui->uninstallPackage(other.project.id);
        wait();
        ui->openTab(2);
        frame();
        bmp(folder, "ui-preflight.bmp", frame());
        ui->closeProject(Close::save);
        wait();
        demand(std::filesystem::exists(folder / "ui-new/head.json") &&
                   std::filesystem::exists(folder / "ui-project/head.json"),
               "UI lifecycle preserves both source projects");
    });
    operation("uninstall-preserve-other-and-source", [&] {
        registry.uninstall(pack.project.id);
        demand(registry.validate().ok() && registry.snapshot().installed.contains(other.project.id),
               "other package integrity");
        demand(std::filesystem::exists(folder / "project/head.json") &&
                   std::filesystem::exists(folder / "source/assets/characters/robot.glb"),
               "source preserved");
        registry.uninstall(other.project.id);
    });
    project->close(Close::save);
    Json report{
        {"scope", "Original UI homebrew only; manual media previews, no native audio/cinema mapping claim"},
        {"contentSha256", fixture::hash},
        {"backendCommit", fixture::document().target.backendCommit},
        {"components", pack.project.components.size()},
        {"files", pack.project.files.size()},
        {"frozenComparisons", frozen},
        {"operations", operations},
        {"uiControllerOperations", uiOperations},
        {"spritePixelsChanged", difference(higher, lower)},
        {"audioPreviewChanged", higherPcm != lowerPcm},
        {"nativeScope",
         "Full NES physical cpu-ram, native RGBA and publication frame/dimensions, published "
         "PCM/rate/channels, source frame; frozen boundaries after 80 ordinary initialization frames"},
        {"nativeStateOperations", 0},
        {"productionSessionCallbacks", true},
        {"productionConsolePreviewSamples", consolePreviewSamples},
        {"validationEnabled", renderer.validationEnabled()},
        {"milliseconds", timings}};
    analysis::writeLocalJson(folder, "report.json", report.dump());
    std::cout << "Project native acceptance passed: " << operations << " operations, " << frozen
              << " frozen comparisons, " << pack.project.files.size() << " complete package files.\n";
    return 0;
}
} // namespace mrr
