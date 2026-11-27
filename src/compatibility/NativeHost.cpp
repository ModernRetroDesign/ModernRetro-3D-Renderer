// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/NativeCompatibility.hpp>
#include <ModernRetro3dRenderer/ProfileRuntime.hpp>
#include <ModernRetro3dRenderer/DeclarativeDecoder.hpp>
#include <ModernRetro3dRenderer/NesGraphics.hpp>
#include <ModernRetro3dRenderer/ObservedSprites.hpp>
#ifdef MRR_HAS_ARES
#include "AresAdapter.hpp"
#include <ModernRetro3dRenderer/NesDemoDecoder.hpp>
#include <ModernRetro3dRenderer/UIDemoDecoder.hpp>
#include <ModernRetro3dRenderer/RelayDecoder.hpp>
#include <ModernRetro3dRenderer/N64Graphics.hpp>
#include <ModernRetro3dRenderer/Ps1Graphics.hpp>
#endif
#ifdef MRR_HAS_SAMEBOY
#include "SameBoyAdapter.hpp"
#include "HomebrewDecoder.hpp"
#endif
#include "CompatibilityJson.hpp"
#include <fstream>
#include <thread>
#include <cstring>
#if defined(_MSC_VER) && (defined(_M_X64) || defined(_M_IX86))
#include <intrin.h>
#endif
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#include <psapi.h>
#endif

namespace mrr::compatibility {
using namespace detail;
namespace {
using Clock = std::chrono::steady_clock;
double elapsed(Clock::time_point start) {
    return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
}
void check(const EmulatorResult<> &result, std::string_view operation) {
    if (const auto *error = std::get_if<EmulatorError>(&result))
        throw std::runtime_error(std::string(operation) + ": " + std::string(emulatorErrorName(*error)));
}
std::string read(const std::filesystem::path &p, std::size_t maximum) {
    demand(std::filesystem::is_regular_file(p) && std::filesystem::file_size(p) <= maximum,
           "Missing/over-budget local content");
    std::ifstream file(p, std::ios::binary);
    std::string data(std::size_t(std::filesystem::file_size(p)), '\0');
    demand(bool(file.read(data.data(), std::streamsize(data.size()))) && file.peek() == EOF,
           "File changed during read");
    return data;
}
class SemanticResources final : public IRenderer {
  public:
    void resize() noexcept override {}
    bool render(const RenderScene &, const Overlay &, RgbaImage *) override {
        return false;
    }
    TextureId uploadSpriteTexture(const RgbaImage &image) override {
        demand(image.width && image.height && image.rgba.size() == std::size_t(image.width) * image.height * 4,
               "Invalid semantic image staging");
        return ++texture_;
    }
    void releaseSpriteTexture(TextureId) override {}
    MeshId uploadMesh(const MeshData &mesh) override {
        demand(!mesh.vertices.empty() && !mesh.indices.empty(), "Invalid semantic mesh staging");
        return ++mesh_;
    }
    void releaseMesh(MeshId) override {}
    std::uint64_t atlasPreview(TextureId) const noexcept override {
        return 0;
    }
    std::optional<double> gpuFrameMilliseconds() const noexcept override {
        return {};
    }
    std::string_view deviceName() const noexcept override {
        return "semantic-only; no GPU rendering";
    }
    bool validationEnabled() const noexcept override {
        return false;
    }

  private:
    TextureId texture_{};
    MeshId mesh_{};
};
std::string digestText(std::string_view text) {
    return "fnv64:" + std::to_string(analysis::contentDigest(std::as_bytes(std::span(text))));
}
std::string backendCommit(std::string_view backend) {
    return backend == "ares"      ? "0aafd85789215e84e1e43415c07d4c88461b7899"
           : backend == "sameboy" ? "ea667ad79aa28409f034b1fd6da7304e1844750d"
                                  : "";
}
Environment environment(IRenderer *renderer) {
    Environment e;
#ifdef MRR_BUILD_CONFIGURATION
    e.build = MRR_BUILD_CONFIGURATION;
#else
    e.build = "unavailable";
#endif
#ifdef MRR_GIT_REVISION
    e.git = MRR_GIT_REVISION;
#endif
#ifdef _WIN32
    e.os = "Windows (target; exact build unavailable)";
    using GetVersion = LONG(WINAPI *)(OSVERSIONINFOW *);
    if (const auto module = GetModuleHandleW(L"ntdll.dll"))
        if (const auto query = reinterpret_cast<GetVersion>(GetProcAddress(module, "RtlGetVersion"))) {
            OSVERSIONINFOW version{};
            version.dwOSVersionInfoSize = sizeof(version);
            if (query(&version) == 0)
                e.os = "Windows NT " + std::to_string(version.dwMajorVersion) + "." +
                       std::to_string(version.dwMinorVersion) + "." + std::to_string(version.dwBuildNumber);
        }
    char cpu[512]{};
    const auto length = GetEnvironmentVariableA("PROCESSOR_IDENTIFIER", cpu, DWORD(std::size(cpu)));
    if (length && length < std::size(cpu))
        e.cpu = cpu;
#if defined(_MSC_VER) && (defined(_M_X64) || defined(_M_IX86))
    int registers[4]{};
    __cpuid(registers, int(0x80000000U));
    if (unsigned(registers[0]) >= 0x80000004U) {
        char brand[49]{};
        for (unsigned leaf = 0; leaf < 3; ++leaf) {
            __cpuid(registers, int(0x80000002U + leaf));
            std::memcpy(brand + leaf * 16, registers, 16);
        }
        std::string name = brand;
        const auto begin = name.find_first_not_of(' ');
        if (begin != std::string::npos)
            e.cpu = name.substr(begin, name.find_last_not_of(' ') - begin + 1);
    }
#endif
    if (!e.cpu.empty())
        e.cpu += "; logical processors " + std::to_string(std::thread::hardware_concurrency());
#else
    e.os = "non-Windows target";
#endif
    e.hardwareRendering = renderer && renderer->graphicsCapabilities().apiVersion;
    e.renderer = e.hardwareRendering ? "Vulkan" : "semantic-only";
    if (e.hardwareRendering) {
        e.gpu = renderer->deviceName();
        e.driver = "Vulkan encoded driver version " + std::to_string(renderer->graphicsCapabilities().driverVersion);
        e.validation = renderer->validationEnabled();
    }
    return e;
}
RgbaImage atViewport(const RgbaImage &image, const PixelSettings &settings, unsigned width, unsigned height) {
    const auto viewport = pixelViewport(settings, image.width, image.height);
    demand(width && height && width <= 2048 && height <= 2048, "Invalid capture viewport");
    RgbaImage out{width, height, std::vector<std::uint8_t>(std::size_t(width) * height * 4)};
    for (unsigned y = 0; y < height; ++y)
        for (unsigned x = 0; x < width; ++x) {
            const auto sx = std::min(image.width - 1,
                                     unsigned(std::max(0.F, viewport.x + (x + .5F) * viewport.width / width))),
                       sy = std::min(image.height - 1,
                                     unsigned(std::max(0.F, viewport.y + (y + .5F) * viewport.height / height)));
            std::copy_n(image.rgba.begin() + (std::size_t(sy) * image.width + sx) * 4, 4,
                        out.rgba.begin() + (std::size_t(y) * width + x) * 4);
        }
    return out;
}
} // namespace
std::span<const CartridgeBackend> nativeBackends() {
#ifdef MRR_HAS_SAMEBOY
    static constexpr std::array<std::string_view, 2> gb{"gameboy", "gameboy-color"};
#endif
    static const std::array backends{
#ifdef MRR_HAS_SAMEBOY
        CartridgeBackend{"sameboy", "SameBoy", SameBoyAdapter::version(), gb, CartridgeFormat::gameBoy,
                         []() -> std::unique_ptr<ICartridgeBackend> { return std::make_unique<SameBoyAdapter>(); }},
#endif
#ifdef MRR_HAS_ARES
        CartridgeBackend{"ares", "ares", AresAdapter::version(), AresAdapter::availableSystems(),
                         CartridgeFormat::ines | CartridgeFormat::masterSystem | CartridgeFormat::megaDrive |
                             CartridgeFormat::snes | CartridgeFormat::gba | CartridgeFormat::n64 |
                             CartridgeFormat::psxExecutable,
                         []() -> std::unique_ptr<ICartridgeBackend> { return std::make_unique<AresAdapter>(); }},
#endif
    };
    return backends;
}
std::unique_ptr<IGameStateDecoder> nativeDecoder(const ICartridgeBackend &core, const RomGameProfile &game,
                                                 const analysis::Context &context) {
    if (game.decoder.id == analysis::declarativeDecoderId)
        return std::make_unique<analysis::DeclarativeDecoder>(core, context, game.decoder);
#ifdef MRR_HAS_ARES
    if (game.decoder.id == signalYardDecoderId)
        return std::make_unique<NesDemoDecoder>(core, game.decoder);
    if(game.decoder.id==uiDemoDecoderId)return std::make_unique<UIDemoDecoder>(core,game.decoder);
    if (game.decoder.id == relayDecoderId)
        return std::make_unique<RelayDecoder>(core, game.decoder);
    if (game.decoder.id == n64DecoderId)
        return std::make_unique<N64DemoDecoder>(core, game.decoder);
    if (game.decoder.id == ps1DecoderId)
        return std::make_unique<Ps1DemoDecoder>(core, game.decoder);
#endif
#ifdef MRR_HAS_SAMEBOY
    if (game.decoder.id == skyDockDecoderId)
        return std::make_unique<HomebrewDecoder>(core, core.cartridge()->sha256, game.decoder);
#endif
    return {};
}
std::optional<GraphicsFrameState> hardwareGraphics(const ICartridgeBackend &core) {
    const auto system = core.systemInformation().systemId;
#ifdef MRR_HAS_ARES
    if (auto extractor = makeGraphicsExtractor(system))
        return extractor->extract(core);
    if (system == "nes-ntsc" || system == "nes-pal" || system == "famicom") {
        const auto hardware=readNesGraphics(core);
        return hardware?std::optional<GraphicsFrameState>(nesGraphicsFrame(*hardware)):std::nullopt;
    }
#endif
#ifdef MRR_HAS_SAMEBOY
    if (system == "gameboy" || system == "gameboy-color") {
        const auto hardware = readGameBoyGraphics(core);
        if (!hardware)
            return {};
        return gameBoyGraphicsFrame(*hardware);
    }
#endif
    return {};
}
struct NativeScenarioHost::State {
    NativeHostOptions options;
    SemanticResources semantic;
    IRenderer &renderer;
    CartridgeSession consoles{nativeBackends()};
    std::unique_ptr<ProfileRuntime> profiles;
    std::unique_ptr<GeometryPresentation> geometry;
    std::unique_ptr<ObservedSpritePresentation> observed;
    std::unique_ptr<IGameStateDecoder> decoder;
    std::unique_ptr<IGraphics3DExtractor> graphics3D;
    std::optional<SpriteAtlas> atlas;
    TextureId placeholder{}, originalTexture{};
    unsigned originalWidth{}, originalHeight{};
    std::optional<RomGameProfile> game;
    std::optional<FrameState> decoded;
    Manifest manifest;
    unsigned sequence{};
    std::map<unsigned, RgbaImage> referenceImages;
#ifdef MRR_COMPATIBILITY_TESTING
    RenderScene liveScene;
#endif
    HostInfo info;
    analysis::ObjectTracker tracker;
    std::thread::id owner = std::this_thread::get_id();
    explicit State(NativeHostOptions settings)
        : options(std::move(settings)), renderer(options.renderer ? *options.renderer : semantic) {}
    ~State() {
        profiles.reset();
        geometry.reset();
        observed.reset();
        if (originalTexture)
            renderer.releaseSpriteTexture(originalTexture);
        if (placeholder)
            renderer.releaseSpriteTexture(placeholder);
    }
    void checkThread() const {
        demand(std::this_thread::get_id() == owner, "Native scenario accessed outside its owner thread");
    }
};
NativeScenarioHost::NativeScenarioHost(NativeHostOptions options)
    : state_(std::make_unique<State>(std::move(options))) {}
NativeScenarioHost::~NativeScenarioHost() = default;
const ICartridgeBackend *NativeScenarioHost::backend() const {
    return state_->consoles.active();
}
std::optional<std::uint64_t> NativeScenarioHost::observedFrame() const noexcept {
    try {
        state_->checkThread();
        if (!backend())
            return {};
        const auto value = backend()->frameNumber();
        if (const auto *frame = std::get_if<std::uint64_t>(&value))
            return *frame;
    } catch (...) {
    }
    return {};
}
const ProfilePresentation *NativeScenarioHost::presentation() const {
    return state_->profiles ? state_->profiles->active() : nullptr;
}
std::optional<FrameState> NativeScenarioHost::decoded() const {
    return state_->decoded;
}
HostInfo NativeScenarioHost::open(const Manifest &manifest, const std::filesystem::path &selected) {
    auto &s = *state_;
    s.checkThread();
    s.profiles.reset();
    s.geometry.reset();
    s.observed.reset();
    s.decoder.reset();
    s.graphics3D.reset();
    s.decoded.reset();
    s.tracker.clear();
    s.manifest = manifest;
    s.sequence = 0;
    s.referenceImages.clear();
    for (const auto &checkpoint : manifest.references)
        if (!checkpoint.referenceImage.empty()) {
            demand(!s.options.references.empty(), "Reference image root was not supplied");
            const auto file = confinedFile(s.options.references, checkpoint.referenceImage);
            demand(file.extension() == ".rgba",
                   "Reference images use bounded raw RGBA8 .rgba files at the manifest viewport size");
            const auto bytes = read(file, 16 * 1024 * 1024);
            demand(bytes.size() == std::size_t(manifest.width) * manifest.height * 4,
                   "Reference RGBA dimensions differ from authored viewport");
            s.referenceImages[checkpoint.frame] = {manifest.width, manifest.height, {bytes.begin(), bytes.end()}};
        }
    const auto content = selected.empty() ? confinedFile(s.options.contentRoot, manifest.content) : selected;
    demand(std::filesystem::is_regular_file(content),
           "Required locally supplied game content is missing; not executed");
    const auto loaded=s.consoles.load(content, manifest.backend, manifest.system,
                            manifest.backend == "ares" ? s.options.firmwareRoot : std::filesystem::path{},s.options.saveRoot);
    if(const auto* error=std::get_if<EmulatorError>(&loaded))throw IntegrationLoadLimitation("INTEGRATION_LIMITATION: Loading scenario content: "+std::string(emulatorErrorName(*error))+(s.consoles.loadDiagnostic().empty()?"":"; "+s.consoles.loadDiagnostic()));
    auto &core = *s.consoles.active();
    demand(core.graphicsCapture(manifest.extraction), "Requested graphics-observation policy is unavailable");
    demand(core.cartridge() && core.cartridge()->sha256 == manifest.sha256,
           "Loaded content hash differs from required revision");
    if (manifest.initial == "reset")
        check(core.reset(), "Resetting initial conditions");
    else
        demand(manifest.initial == "cold-load", "Save-state/unanchored initialization is unavailable for this adapter; "
                                                "no substitute initialization was used");
#ifdef MRR_HAS_ARES
    if (manifest.extraction && manifest.system == "n64")
        s.graphics3D = std::make_unique<N64GraphicsExtractor>();
    if (manifest.extraction && manifest.system == "ps1")
        s.graphics3D = std::make_unique<Ps1GraphicsExtractor>();
#endif
    s.info = {};
    s.info.backend = {
        manifest.backend, std::string(s.consoles.descriptor()->version), backendCommit(manifest.backend), {}};
    s.info.context = {manifest.backend, manifest.system, manifest.sha256, s.info.backend.version,
                      manifest.configuration};
    s.info.environment = compatibility::environment(s.options.renderer);
    s.info.environment.configuration =
        manifest.configuration + "; mode=" + manifest.mode + "; viewport=" + std::to_string(manifest.width) + "x" +
        std::to_string(manifest.height) + "; extraction=" + (manifest.extraction ? "on" : "off");
    s.info.environment.configuration += core.configurationIdentity();
    if (s.options.overlay)
        s.info.environment.configuration += "; interactive-overlay";
#ifdef _WIN32
    wchar_t executable[32768]{};
    const auto executableLength = GetModuleFileNameW(nullptr, executable, DWORD(std::size(executable)));
    if (executableLength && executableLength < std::size(executable)) {
        const auto binary = std::filesystem::path(executable).parent_path() /
                            (manifest.backend == "ares" ? "mrr_ares_native.dll" : "libsameboy.dll");
        if (std::filesystem::is_regular_file(binary)) {
            const auto bytes = read(binary, 128 * 1024 * 1024);
            if (const auto hash = cartridgeSha256({reinterpret_cast<const std::uint8_t *>(bytes.data()), bytes.size()}))
                s.info.backend.binaryDigest = *hash;
        }
    }
#endif
    const SpriteAtlas *atlas = s.options.atlas;
    TextureId texture = s.options.atlasTexture;
    if (!s.options.renderer && !atlas &&
        std::filesystem::is_regular_file(s.options.profiles.parent_path() / "assets/demo/robots.json")) {
        s.atlas = loadSpriteAtlas(s.options.profiles.parent_path() / "assets/demo/robots.json");
        atlas = &*s.atlas;
        if (!s.placeholder)
            s.placeholder = s.renderer.uploadSpriteTexture({1, 1, {255, 255, 255, 255}});
        texture = s.placeholder;
        s.info.limitations.push_back("Headless staging uses placeholder GPU handles; no reconstructed pixels or "
                                     "hardware-rendering pass is claimed");
    }
    s.profiles = std::make_unique<ProfileRuntime>(s.options.profiles, s.renderer, atlas, texture);
    s.geometry = std::make_unique<GeometryPresentation>(s.renderer);
    s.observed=std::make_unique<ObservedSpritePresentation>(s.renderer);
    s.game = s.profiles->manager().matchRom(manifest.system, manifest.backend, manifest.sha256, manifest.gameProfile);
    if (s.game) {
        s.info.gameProfile = s.game->id;
        const auto file = s.options.profiles / "games" / (s.game->id + ".json");
        s.info.gameRevision = digestText(analysis::readLocalJson(file));
        if (manifest.extraction || manifest.required[2] || manifest.required[3])
            s.decoder = nativeDecoder(core, *s.game, s.info.context);
        const auto visual = manifest.visualProfile.empty() ? s.game->defaultVisual : manifest.visualProfile;
        if (!visual.empty() &&
            (manifest.mode == "geometry" || manifest.mode == "replacement" || !manifest.visualProfile.empty())) {
            demand(s.profiles->activate(visual, manifest.backend, s.game->content, manifest.sha256, s.game->id),
                   s.profiles->message());
            s.info.visualProfile = visual;
            const auto &profile = s.profiles->active()->profile();
            std::string fingerprint = profile.sourceJson;
            for (const auto &[dependency, stamp] : profile.dependencies) {
                static_cast<void>(stamp);
                fingerprint += digestText(read(dependency, 8 * 1024 * 1024));
            }
            s.info.visualRevision = digestText(fingerprint);
        }
    }
    if (!s.game)
        s.info.limitations.push_back("No exact-ROM game profile/semantic decoder; only actually available original/raw "
                                     "observations can be tested");
    s.info.limitations.push_back(
        "Initialization uses the adapter's actual cold-load/reset path; no portable save-state API is available");
    s.info.limitations.push_back("Native RAM can be withheld during boot; absent bytes are recorded as unavailable, "
                                 "and repeat equality covers only available observations in the declared window");
    s.info.limitations.push_back("Emulator commit identifies the declared build pin; the recorded on-disk DLL SHA-256 "
                                 "distinguishes local binaries but does not attest their source build");
    s.info.limitations.push_back(
        "Report hardware fields are unavailable where the renderer/platform does not expose them");
    if (manifest.system == "ps1")
        s.info.limitations.push_back("PS1 verified world association requires the original fixture contract. A reviewed retail model rule only qualifies its selected input frame and projection; native entity/world semantics remain unavailable.");
    if (manifest.system == "n64")
        s.info.limitations.push_back("N64 verified world interpretation is limited to recognized graphics protocols; "
                                     "unknown microcode retains native output");
    return s.info;
}
Frame NativeScenarioHost::advance(InputState input, bool images) {
    auto &s = *state_;
    s.checkThread();
    auto &core = *s.consoles.active();
    Frame output;
    ++s.sequence;
    if (const auto reference = s.referenceImages.find(s.sequence); reference != s.referenceImages.end())
        output.referenceImage = reference->second;
    const auto total = Clock::now();
    auto start = Clock::now();
    check(core.setInput(input), "Injecting recorded input");
    check(core.stepFrame(core.paused() ? StepMode::singleFrame : StepMode::running), "Advancing native emulator");
    if(core.saveFilesActive()&&(s.sequence%300==0||s.sequence==s.manifest.frameCount())){
        const auto saved=core.flushSaveData();if(!std::holds_alternative<std::monostate>(saved))throw IntegrationLoadLimitation(core.saveDiagnostic());
    }
    output.timings["emulation"] = elapsed(start);
    output.backendFrame = std::get<std::uint64_t>(core.frameNumber());
    output.emulated = true;
    if (const auto costs = core.frameCosts()) {
        output.timings["native-core"] = costs->core;
        output.timings["native-snapshot"] = costs->snapshot;
        output.timings["native-pixels"] = costs->pixels;
        output.timings["native-audio"] = costs->audio;
    }
    const auto video = core.videoFrame();
    const auto *pixels = std::get_if<VideoFrame>(&video);
    if (pixels)
        output.videoFrame = pixels->frame;
    output.videoAvailable = pixels && pixels->boundary != VideoBoundary::unavailable && pixels->frame == output.backendFrame;
    start = Clock::now();
    if (!s.manifest.memory.empty()) {
        try {
            output.snapshot =
                std::make_shared<analysis::Snapshot>(analysis::capture(core, s.info.context, s.manifest.memory));
        } catch (const std::exception &error) {
            // Some native adapters deliberately withhold RAM before their first
            // committed snapshot. Keep this executed input frame in the recording;
            // never substitute zero bytes or skip the emulator's boot timeline.
            if (std::string_view(error.what()) != "Region cannot be safely inspected at this frame")
                throw;
            output.memoryUnavailable = error.what();
        }
    }
    if (!output.snapshot) {
        auto snapshot = std::make_shared<analysis::Snapshot>();
        snapshot->context = s.info.context;
        snapshot->frame = output.backendFrame;
        if (output.videoAvailable && pixels && !pixels->rgba8.empty())
            snapshot->videoDigest = analysis::contentDigest(pixels->rgba8);
        output.snapshot = std::move(snapshot);
    }
    if(!output.videoAvailable&&output.snapshot->videoDigest) {
        auto metadata=std::make_shared<analysis::Snapshot>(*output.snapshot);
        metadata->videoDigest=0;output.snapshot=std::move(metadata);
    }
    output.measurements.push_back({"emulation.video-available","bool","same-frame committed backend video boundary","",output.videoAvailable?1.0:0.0});
    output.timings["memory"] = elapsed(start);
    std::shared_ptr<const Graphics3DFrame> graphics;
    start = Clock::now();
    if (s.graphics3D) {
        graphics = s.graphics3D->extract(core);
        output.extracted = graphics->confidence != GraphicsConfidence::unavailable;
        output.extractionPartial = graphics->confidence != GraphicsConfidence::verified || graphics->unsupportedCommands || graphics->dropped || graphics->unsupportedTextures;
        output.sourcePrimitives =
            graphics->nativeTriangles ? graphics->nativeTriangles : unsigned(graphics->primitives.size());
        output.unsupportedPrimitives = graphics->unsupportedCommands + graphics->dropped;
        output.graphicsReason = graphics->reason;
        output.graphics = analysis::references(*graphics);
        if(graphics->sourceProjection) {
            const auto& evidence=*graphics->sourceProjection;
            output.timings["source-projection"]=evidence.milliseconds;
            for(const auto& age:evidence.ages) {
                const auto prefix="source-projection.age-"+std::to_string(age.age)+".";
                output.measurements.push_back({prefix+"matched-vertices","count","Captured GPU/GTE coordinate evidence; not world or entity ownership","",double(age.matchedVertices)});
                output.measurements.push_back({prefix+"ambiguous-vertices","count","Distinct native-coordinate candidates retained","",double(age.ambiguousVertices)});
                output.measurements.push_back({prefix+"coherent-primitives","count","Unique coordinates and consistent captured transform within this age; not semantic truth","",double(age.coherentPrimitives)});
            }
            output.measurements.push_back({"source-projection.incomplete-intervals","count","Dropped observations make coverage partial","",double(evidence.incompleteCaptures)});
        }
    } else if (s.manifest.extraction) {
        if (const auto raw = hardwareGraphics(core)) {
            output.extracted = true;
            output.sourcePrimitives = unsigned(raw->sprites.size());
            output.graphics = analysis::references(*raw);
        }
    }
    output.timings["extraction"] = elapsed(start);
    start = Clock::now();
    if (auto *declarative = dynamic_cast<analysis::DeclarativeDecoder *>(s.decoder.get()); declarative && graphics)
        declarative->graphics(graphics);
    s.decoded = s.decoder ? s.decoder->decode() : std::nullopt;
    output.decoded = s.decoded;
    if(const auto* declarative=dynamic_cast<const analysis::DeclarativeDecoder*>(s.decoder.get());
       declarative && !declarative->memorySourceFrames().empty()) {
        const auto frames=declarative->memorySourceFrames();
        demand(frames.back()<=output.backendFrame,"Mapped memory observation is from a future frame");
        output.measurements.push_back({"decoder.memory-age-min","frames","Profile-declared copied observation; no native timing change","",double(output.backendFrame-frames.back())});
        output.measurements.push_back({"decoder.memory-age-max","frames","Profile-declared copied observation; no native timing change","",double(output.backendFrame-frames.front())});
    }
    if(s.decoded&&s.decoded->geometry&&s.decoded->geometry->modelQualification) {
        const auto& q=*s.decoded->geometry->modelQualification;
        const auto modelReferences=analysis::references(*s.decoded->geometry);
        demand(output.graphics.size()+modelReferences.size()<=1024,"Model/source reference budget exceeded");
        output.graphics.insert(output.graphics.end(),modelReferences.begin(),modelReferences.end());
        output.measurements.push_back({"model.primitives","count","Complete reviewed selected model; game-world/entity scope unavailable","",double(q.primitives)});
        output.measurements.push_back({"model.grid-vertices","count","Unique observed selected-grid nodes","",double(q.gridVertices)});
        output.measurements.push_back({"model.projection-error-max","pixels","Derived model-frame camera against captured GP0 positions","",double(q.maximumProjectionError)});
        output.measurements.push_back({"model.observation-age","frames","Copied GTE observations; no emulator timing change","",double(output.backendFrame-q.observationFrame)});
    }
    output.timings["decoding"] = elapsed(start);
    RenderScene scene;
    scene.camera = s.decoded && s.decoded->camera ? *s.decoded->camera : CameraState{{0, 2, 12}, {}};
    scene.clearColor = {.015F, .025F, .045F};
    scene.pixels = {s.manifest.width, s.manifest.height, false, true, false};
    scene.captureSceneOnly = bool(s.options.overlay);
    start = Clock::now();
    std::vector<analysis::ObjectObservation> objects;
    if (s.decoded)
        for (const auto &object : s.decoded->objects)
            if (object.id) {
                const auto* declared=dynamic_cast<const analysis::DeclarativeDecoder*>(s.decoder.get());
                const bool observedId=*object.id && (!declared || declared->observedIdentity(*object.id));
                objects.push_back({observedId?object.id:std::nullopt, "object/" + std::to_string(*object.id),
                                   object.mesh     ? object.mesh->asset
                                   : object.sprite ? object.sprite->atlas
                                                   : "decoded",
                                   observedId?"reviewed exact-ROM source identity":"authored instance alias; identity inferred",
                                   object.transform.position, CoordinateSpace::world,
                                   observedId?analysis::Review::userVerified:analysis::Review::inferred, object.visible});
            }
    // An unavailable observation is not evidence of despawn. Preserve the
    // last qualified association through native/source fallback. A successfully
    // decoded empty scene still advances removal/lifetime evidence normally.
    if (s.decoded)
        s.tracker.update(output.backendFrame, objects, 32, 3, true);
    output.timings["tracking"] = elapsed(start);
    start = Clock::now();
    std::set<MeshId> nativeHandles;
    auto *active = s.profiles->active();
    const bool validWorld = s.decoded &&
                            (!s.decoded->geometry || !pixels || s.decoded->geometry->sourceFrame == pixels->frame) &&
                            (!s.decoded->geometry || usableGeometry(*s.decoded->geometry));
    if (validWorld && s.manifest.mode != "original" && s.manifest.mode != "extraction") {
        if(s.decoded->observedSprites&&!s.observed->append(scene,*s.decoded))output.fallback=true;
        if (s.decoded->geometry) {
            s.geometry->append(scene, *s.decoded->geometry);
            for (const auto &mesh : scene.meshes)
                nativeHandles.insert(mesh.mesh);
        } else if (active) {
            CameraRig camera;
            scene.camera = camera.resolve(active->profile().camera, scene.camera, false);
        }
        if (active && s.manifest.mode == "replacement") {
            active->advance(*s.decoded, scene.camera);
            ProfileApplyCosts costs;
            active->apply(scene, *s.decoded, *s.decoded, 1, false, {}, &costs);
            output.timings["reconstruction"] = costs.world;
            output.timings["asset-mapping"] = costs.mapping;
        }
        output.scene = !scene.meshes.empty() || !scene.sprites.empty();
        output.camera = scene.camera;
    } else if (s.manifest.mode != "original" && s.manifest.mode != "extraction")
        output.fallback = true;
    const auto decoration = [&](PresentedObject &object) {
        if (!object.source || !s.decoded)
            return;
        const auto source = std::ranges::find(s.decoded->objects, object.source, &ObjectState::id);
        if (source == s.decoded->objects.end())
            return;
        const auto track = std::ranges::find_if(s.tracker.tracks(),[&](const auto& t) {
            return !t.removed && t.last==output.backendFrame &&
                (t.object.verifiedId==object.source || t.object.source=="object/"+std::to_string(*object.source));
        });
        if (track != s.tracker.tracks().end()) {
            object.track = track->id;
            object.ambiguous = track->ambiguous;
        }
        if (active) {
            const auto resolution = active->inspect(active->profile().identify(*s.decoded, *source));
            if (resolution.rule)
                object.rule = resolution.rule->id;
            object.competing = resolution.trace;
            if (s.manifest.mode == "replacement" && object.kind == "native" && resolution.appearance &&
                resolution.appearance->kind == AppearanceKind::material) {
                object.kind = "material";
                object.asset = resolution.appearance->material;
            }
        }
    };
    for (const auto &mesh : scene.meshes)
        if (mesh.source) {
            PresentedObject object;
            object.source = mesh.source;
            object.transform = mesh.transform;
            object.kind = nativeHandles.contains(mesh.mesh) ? "native" : "mesh";
            object.nativeParts = object.kind == "native" ? 1 : 0;
            if (active)
                for (const auto &[id, handles] : active->handles())
                    if (handles.mesh && handles.mesh == mesh.mesh)
                        object.asset = id;
            decoration(object);
            output.originalMeshes += object.nativeParts;
            output.presented.push_back(std::move(object));
        }
    for (const auto &sprite : scene.sprites)
        if (sprite.source) {
            PresentedObject object;
            object.source = sprite.source;
            object.transform = {sprite.position, {sprite.pitch, sprite.yaw, sprite.roll}, {1, 1, 1}};
            object.kind = "sprite";
            object.size = sprite.size;
            object.clip = std::string(sprite.clip);
            object.direction = sprite.direction;
            object.directions = sprite.directionCount;
            object.animationFrame = sprite.frame;
            object.animationSeconds = sprite.animationSeconds;
            object.animationDuration = sprite.animationDuration;
            object.animationLoop = sprite.animationLoop;
            object.animationTerminalFrame = sprite.animationTerminalFrame;
            object.directionHysteresis = sprite.directionHysteresis;
            const auto plane = spritePlane(sprite, scene.camera, false);
            const std::array corners{plane.origin, plane.origin + plane.right, plane.origin + plane.down,
                                     plane.origin + plane.right + plane.down};
            Bounds spriteBounds{corners[0], corners[0]};
            for (const auto &corner : corners) {
                spriteBounds.min = {std::min(spriteBounds.min.x, corner.x), std::min(spriteBounds.min.y, corner.y),
                                    std::min(spriteBounds.min.z, corner.z)};
                spriteBounds.max = {std::max(spriteBounds.max.x, corner.x), std::max(spriteBounds.max.y, corner.y),
                                    std::max(spriteBounds.max.z, corner.z)};
            }
            object.bounds = spriteBounds;
            object.visible = sprite.visible;
            object.world = sprite.space == SpriteSpace::world;
            if (active) {
                for (const auto &[id, handles] : active->handles())
                    if (handles.texture && handles.texture == sprite.texture) {
                        if (object.asset.empty())
                            object.asset = id;
                        else
                            object.competing.push_back("shared atlas handle: " + id);
                    }
            }
            decoration(object);
            if (active && object.source && s.decoded) {
                const auto source = std::ranges::find(s.decoded->objects, object.source, &ObjectState::id);
                if (source != s.decoded->objects.end()) {
                    const auto resolution = active->inspect(active->profile().identify(*s.decoded, *source));
                    if (resolution.appearance) {
                        object.actor = resolution.appearance->actor;
                        const auto handle = active->handles().find(resolution.appearance->asset);
                        if (handle != active->handles().end() && handle->second.texture == sprite.texture)
                            object.asset = resolution.appearance->asset;
                    }
                }
            }
            output.presented.push_back(std::move(object));
        }
    output.worldMeshes = unsigned(scene.meshes.size());
    output.timings["scene"] = elapsed(start);
    if (pixels && pixels->width && pixels->height && pixels->rowBytes == pixels->width * 4 &&
        pixels->rgba8.size() == std::size_t(pixels->width) * pixels->height * 4) {
        if (images)
            output.original =
                RgbaImage{pixels->width,
                          pixels->height,
                          {reinterpret_cast<const std::uint8_t *>(pixels->rgba8.data()),
                           reinterpret_cast<const std::uint8_t *>(pixels->rgba8.data() + pixels->rgba8.size())}};
        if (s.manifest.mode == "original" || output.fallback || scene.ui) {
            if (!s.originalTexture || s.originalWidth != pixels->width || s.originalHeight != pixels->height) {
                if (s.originalTexture)
                    s.renderer.releaseSpriteTexture(s.originalTexture);
                s.originalTexture = s.renderer.uploadSpriteTexture(
                    {pixels->width,
                     pixels->height,
                     {reinterpret_cast<const std::uint8_t *>(pixels->rgba8.data()),
                      reinterpret_cast<const std::uint8_t *>(pixels->rgba8.data() + pixels->rgba8.size())}});
                s.originalWidth = pixels->width;
                s.originalHeight = pixels->height;
            } else if (s.info.environment.hardwareRendering)
                demand(s.renderer.updateSpriteTexture(s.originalTexture, pixels->rgba8),
                       "Native framebuffer texture update unavailable");
            scene.originalFrame=SourceView{s.originalTexture,pixels->width,pixels->height,SourceViewMode::original};
            if(s.manifest.mode=="original"||output.fallback)scene.sourceView=scene.originalFrame;
        }
    }
    if (s.info.environment.hardwareRendering && (output.scene || scene.sourceView||scene.ui)) {
        start = Clock::now();
        RgbaImage readback;
        output.rendered = s.renderer.render(scene, s.options.overlay, images ? &readback : nullptr);
        output.timings["render-wall"] = elapsed(start);
        const auto timings = s.renderer.renderTimings();
        if(scene.ui){output.timings["ui-preparation"]=timings.uiPreparation;output.timings["ui-text-layout"]=timings.textLayout;
            output.measurements.push_back({"ui.original-fallback","bool","Verified same-frame UI or full native preservation","",timings.uiFallback?1.:0.});
            output.fallback|=timings.uiFallback;}
        if(timings.uiFallback){output.scene=false;output.presented.clear();output.originalMeshes=0;output.graphicsReason=timings.uiDiagnostic;}
        output.timings["vulkan-preparation"] = timings.preparation;
        output.gpuBytes = timings.targetBytes;
        if (const auto time = s.renderer.gpuFrameMilliseconds())
            output.timings["gpu-frame"] = *time;
        if (images && output.rendered && readback.width)
            output.reconstructed = atViewport(readback, scene.pixels, s.manifest.width, s.manifest.height);
    }
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS_EX memory{};
    memory.cb = sizeof(memory);
    if (GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS *>(&memory),
                             sizeof(memory))) {
        output.measurements.push_back({"memory.working-set", "bytes",
                                       "current process including emulator/driver; not isolated diagnostic overhead",
                                       "", double(memory.WorkingSetSize)});
        output.measurements.push_back(
            {"memory.private-bytes", "bytes", "current process private commit", "", double(memory.PrivateUsage)});
    }
#endif
#ifdef MRR_COMPATIBILITY_TESTING
    s.liveScene = scene;
#endif
    output.accountedBytes = output.snapshot->byteSize() + output.presented.size() * sizeof(PresentedObject) +
                            output.graphics.size() * sizeof(analysis::GraphicsReference);
    if(graphics && graphics->sourceProjection)
        output.accountedBytes+=sizeof(SourceProjectionEvidence)+
            graphics->sourceProjection->candidates.size()*sizeof(SourceProjectionCandidate)+
            graphics->sourceProjection->ages.size()*sizeof(SourceProjectionAge);
    output.timings["total-wall"] = elapsed(total);
    return output;
}
#ifdef MRR_COMPATIBILITY_TESTING
Evaluation NativeScenarioHost::probeSpriteDepth(ObjectId id) {
    auto &s = *state_;
    s.checkThread();
    demand(s.info.environment.hardwareRendering && s.decoded,
           "Depth probe requires live Vulkan and qualified native objects");
    const auto before = s.consoles.active()->frameNumber();
    const auto source = std::ranges::find(s.decoded->objects, std::optional<ObjectId>(id), &ObjectState::id);
    demand(source != s.decoded->objects.end(), "Depth source unavailable");
    auto without = s.liveScene;
    std::erase_if(without.sprites, [&](const auto &sprite) { return sprite.source == id; });
    demand(without.sprites.size() < s.liveScene.sprites.size(), "Depth probe has no sprite for this source");
    const auto difference = [](const RgbaImage &a, const RgbaImage &b) {
        demand(a.width == b.width && a.height == b.height && a.rgba.size() == b.rgba.size(),
               "Depth readback dimensions differ");
        unsigned changed{};
        for (std::size_t i = 0; i < a.rgba.size(); i += 4)
            if (a.rgba[i] != b.rgba[i] || a.rgba[i + 1] != b.rgba[i + 1] || a.rgba[i + 2] != b.rgba[i + 2])
                ++changed;
        return changed;
    };
    const auto render = [&](const RenderScene &scene) {
        RgbaImage image;
        demand(s.renderer.render(scene, {}, &image), "Depth probe rendering failed");
        return image;
    };
    const auto visible = render(s.liveScene), absent = render(without);
    const auto visiblePixels = difference(visible, absent);
    auto noWorld = s.liveScene;
    noWorld.meshes.clear();
    const auto worldPixels = difference(visible, render(noWorld));
    const auto ray = s.liveScene.camera.eye - source->transform.position;
    const auto size = std::sqrt(dot(ray, ray)) * .6F;
    MeshInstance occluder{
        Primitive::box, {source->transform.position + ray * .45F, {}, {size, size, size}}, Material{{1, 0, 1}}};
    occluder.material.lighting = 0;
    auto covered = s.liveScene;
    covered.meshes.push_back(occluder);
    without.meshes.push_back(occluder);
    const auto leaked = difference(render(covered), render(without));
    demand(s.consoles.active()->frameNumber() == before, "Rendering probe advanced simulation");
    Evaluation result;
    result.metrics = {
        {"probe.sprite-visible-pixels", "pixels", "live source removed from identical scene", "",
         double(visiblePixels)},
        {"probe.occluded-residual-pixels", "pixels",
         "foreground depth fixture; source removed from identical covered scene", "", double(leaked)},
        {"probe.environment-pixels", "pixels", "identical scene with native meshes removed", "", double(worldPixels)}};
    if (visiblePixels <= 8 || worldPixels <= 1000 || leaked > 8) {
        Issue issue;
        issue.code = "probe.depth-or-visibility";
        issue.subsystem = "rendering";
        issue.summary = "Live sprite visibility, preserved world or foreground depth probe failed";
        issue.severity = Severity::invalid;
        issue.hypothesis = false;
        result.issues.push_back(std::move(issue));
    }
    return result;
}
#endif
} // namespace mrr::compatibility
