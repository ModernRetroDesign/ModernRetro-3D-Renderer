// SPDX-License-Identifier: MIT
#include "ConsoleEnvironment.hpp"
#include "SpriteAssets.hpp"
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <imgui.h>
#include <nlohmann/json.hpp>
#include <stdexcept>

namespace mrr {
namespace {
struct DraftId {
    explicit DraftId(const char *id) { ImGui::PushID(id); }
    ~DraftId() { ImGui::PopID(); }
};
RgbaImage skyImage(const std::filesystem::path &path) {
    std::ifstream input(path, std::ios::binary);
    std::array<unsigned char, 24> prefix{};
    if (path.extension() != ".png" || !input.read(reinterpret_cast<char *>(prefix.data()), prefix.size()))
        throw std::runtime_error("Environment skies require bounded PNG files");
    auto word = [&](unsigned i) {
        return (unsigned(prefix[i]) << 24) | (unsigned(prefix[i + 1]) << 16) |
               (unsigned(prefix[i + 2]) << 8) | prefix[i + 3];
    };
    const auto width = word(16), height = word(20);
    if (!width || !height || width > 2048 || height > 2048 || std::uint64_t(width) * height > 2 * 1024 * 1024)
        throw std::runtime_error("Environment sky exceeds decoded image budget");
    SpriteAtlas atlas;
    atlas.texture = path;
    atlas.width = width;
    atlas.height = height;
    auto result = loadAtlasImage(atlas);
    result.mipmaps = true;
    return result;
}
} // namespace
ConsoleEnvironment::ConsoleEnvironment(IRenderer &renderer, std::filesystem::path root)
    : renderer_(renderer), root_(std::move(root)) {
    std::snprintf(copyId_.data(), copyId_.size(), "my-environment");
}
ConsoleEnvironment::~ConsoleEnvironment() {
    unbind();
    if (pending_.valid())
        pending_.wait();
}
void ConsoleEnvironment::release() {
    if (resources_.plane)
        renderer_.releaseMesh(resources_.plane);
    for (auto texture : {resources_.particle, resources_.foliage, resources_.decal})
        if (texture)
            renderer_.releaseSpriteTexture(texture);
    for (const auto &[id, texture] : skies_) {
        static_cast<void>(id);
        renderer_.releaseSpriteTexture(texture);
    }
    resources_ = {};
    skies_.clear();
    clips_.clear();
    preparedBytes_ = 0;
}
void ConsoleEnvironment::unbind() {
    ++epoch_;
    binding_.reset();
    requested_.reset();
    previous_.reset();
    controller_.clear();
    decals_.clear();
    release();
    ambience_.clear();
    thunder_.reset();
    audioFrame_.reset();
    audioReset_ = true;
}
void ConsoleEnvironment::bind(audio::Binding binding) {
    unbind();
    binding_ = std::move(binding);
    enabled_ = true;
    draft();
}
void ConsoleEnvironment::clear() {
    ++generation_;
    controller_.reset();
    decals_.clear();
    audioReset_ = true;
    thunder_.reset();
    audioFrame_.reset();
}
void ConsoleEnvironment::edit(std::string_view text) {
    if (text.size() >= editor_.size())
        throw std::runtime_error("Environment editor exceeds 256 KiB");
    std::copy(text.begin(), text.end(), editor_.begin());
    editor_[text.size()] = 0;
}
void ConsoleEnvironment::draft() {
    if (!binding_)
        return;
    const auto &b = *binding_;
    nlohmann::json j = {
        {"type", "mrr-environment"},
        {"version", 1},
        {"id", "my-environment"},
        {"name", "My authored environment"},
        {"binding",
         {{"system", b.system}, {"backend", b.backend}, {"revision", b.revision}, {"sha256", b.sha256}}},
        {"enabled", true},
        {"safeState", "original"},
        {"states", {{"original", {{"name", "Original"}, {"enabled", false}}}}},
        {"rules", nlohmann::json::array()},
        {"assets", nlohmann::json::object()}};
    edit(j.dump(2));
}
ConsoleEnvironment::Prepared ConsoleEnvironment::prepare(std::filesystem::path root,
                                                         std::filesystem::path file, audio::Binding binding) {
    Prepared result;
    result.profile = environment::loadProfile(root, file, binding);
    std::set<std::string> skies, audioIds;
    for (const auto &[id, s] : result.profile->states) {
        static_cast<void>(id);
        if (!s.skyAsset.empty())
            skies.insert(s.skyAsset);
        if (!s.audio.ambience.empty())
            audioIds.insert(s.audio.ambience);
        if (!s.audio.thunder.empty())
            audioIds.insert(s.audio.thunder);
    }
    auto account = [&](std::size_t bytes) {
        if (bytes > 32 * 1024 * 1024 - result.bytes)
            throw std::runtime_error("Prepared environment exceeds 32 MiB budget");
        result.bytes += bytes;
    };
    for (const auto &id : skies) {
        const auto &asset = result.profile->assets.at(id);
        RgbaImage image;
        if (asset.faces.empty())
            image = skyImage(asset.path);
        else {
            std::array<RgbaImage, 6> faces;
            std::size_t transient = 0;
            for (unsigned i = 0; i < 6; ++i) {
                faces[i] = skyImage(asset.faces[i]);
                transient += faces[i].rgba.size();
                if (transient > 24 * 1024 * 1024)
                    throw std::runtime_error("Cubemap preparation exceeds 24 MiB transient budget");
            }
            image = environment::cubePanorama(faces, 1024);
        }
        account(image.rgba.size());
        result.skies.emplace(id, std::move(image));
    }
    for (const auto &id : audioIds) {
        const auto &asset = result.profile->assets.at(id);
        if (asset.path.empty())
            throw std::runtime_error("Environment audio needs an audio file");
        auto clip = audio::decodeClip(asset.path);
        account(clip->stereo.size() * sizeof(float));
        result.audio.emplace(id, std::move(clip));
    }
    return result;
}
void ConsoleEnvironment::request(std::filesystem::path file) {
    if (binding_) {
        ++epoch_;
        requested_ = std::move(file);
    }
}
void ConsoleEnvironment::poll() {
    // Only the update/observation phase calls poll; GPU resources cannot change inside render callbacks.
    if (requested_ && requested_->empty()) {
        requested_.reset();
        previous_.reset();
        controller_.clear();
        decals_.clear();
        release();
        audioReset_ = true;
        statistics_ = {};
        draft();
        message_ = "Original environment restored";
    }
    if (pending_.valid() && pending_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        try {
            auto result = pending_.get();
            if (pendingEpoch_ == epoch_ && binding_ && result.profile->binding == *binding_)
                install(std::move(result));
        } catch (const std::exception &e) {
            if (pendingEpoch_ == epoch_)
                message_ = e.what();
        }
    }
    if (!pending_.valid() && requested_ && binding_) {
        auto path = std::exchange(requested_, {});
        pendingEpoch_ = epoch_;
        auto root = root_;
        auto binding = *binding_;
        pending_ = std::async(std::launch::async,
                              [root = std::move(root), file = std::move(*path),
                               binding = std::move(binding)] { return prepare(root, file, binding); });
    }
}
void ConsoleEnvironment::install(Prepared result) {
    if (!binding_ || result.profile->binding != *binding_)
        throw std::runtime_error("Environment source changed during preparation");
    environment::Resources next;
    std::map<std::string, TextureId, std::less<>> skies;
    try {
        next.particle = renderer_.uploadSpriteTexture(particleImage());
        next.foliage = renderer_.uploadSpriteTexture(environment::vegetationImage());
        next.decal = renderer_.uploadSpriteTexture(environment::decalImage());
        next.plane = renderer_.uploadMesh(environment::planeMesh(32));
        for (const auto &[id, image] : result.skies)
            skies.emplace(id, renderer_.uploadSpriteTexture(image));
    } catch (...) {
        if (next.plane)
            renderer_.releaseMesh(next.plane);
        for (auto id : {next.particle, next.foliage, next.decal})
            if (id)
                renderer_.releaseSpriteTexture(id);
        for (const auto &[id, texture] : skies) {
            static_cast<void>(id);
            renderer_.releaseSpriteTexture(texture);
        }
        throw;
    }
    if (controller_.profile())
        previous_ = controller_.profile()->file;
    release();
    resources_ = next;
    skies_ = std::move(skies);
    clips_ = std::move(result.audio);
    preparedBytes_ = result.bytes;
    controller_.activate(std::move(result.profile), *binding_);
    decals_.clear();
    audioReset_ = true;
    audioFrame_.reset();
    thunder_.reset();
    enabled_ = true;
    edit(controller_.profile()->sourceJson);
    message_ = "Prepared environment activated; unknown context uses the declared safe state";
}
void ConsoleEnvironment::observe(const IEmulatorBackend &backend, const FrameState *decoded,
                                 std::string_view decoder, bool singleStep) {
    poll();
    if (!controller_.profile())
        return;
    auto context = environment::observe(backend, decoded, decoder, *controller_.profile(), generation_);
    context.paused = paused_ && !singleStep;
    context.fastForward = fast_ || singleStep;
    controller_.advance(std::move(context));
    decals_.observe(controller_.state());
}
void ConsoleEnvironment::apply(RenderScene &scene, bool split) {
    if (!enabled_)
        return;
    const auto caps = renderer_.graphicsCapabilities();
    if (!caps.hdr || !caps.sampledDepth) {
        statistics_ = {};
        statistics_.worldFallback = true;
        return;
    }
    if (controller_.state().presentation.space == environment::Space::enhanced2d && scene.sourceView) {
        // Explicit enhanced-2D selection only. The caller preserves the separate Original display mode.
        const auto source = *scene.sourceView;
        SpriteInstance background;
        background.texture = source.texture;
        background.space = SpriteSpace::screen;
        background.pivot = {0, 0};
        background.position = {0, 0, 0};
        background.size = {float(source.width), float(source.height)};
        background.style.lighting = SpriteLighting::unlit;
        background.style.depthTest = false;
        background.style.depthWrite = false;
        background.style.fog = false;
        background.style.filter = SpriteFilter::nearest;
        scene.backgrounds.push_back(background);
        scene.pixels = {source.width, source.height, false, true, !split, true};
        scene.graphics.toneMap = ToneMap::none;
        scene.graphics.bloom = false;
        scene.graphics.ssr = false;
        if (split)
            scene.sourceView->mode = SourceViewMode::split;
        else
            scene.sourceView.reset();
        scene.preserveWorldAspect = true;
    }
    resources_.sky = 0;
    const auto found = skies_.find(controller_.state().presentation.skyAsset);
    if (found != skies_.end())
        resources_.sky = found->second;
    statistics_ =
        environment::append(scene, controller_.state(), resources_, decals_, scene.graphics.quality, debug_);
}
void ConsoleEnvironment::applyAudio(audio::Engine &engine, bool cinematic) {
    const auto &state = controller_.state();
    if (audioReset_ || state.epoch != audioEpoch_) {
        engine.fadeEffects("mrr-environment-", .05);
        ambience_.clear();
        thunder_.reset();
        audioEpoch_ = state.epoch;
        audioFrame_.reset();
        audioReset_ = false;
    }
    const bool active =
        enabled_ && state.enabled && !cinematic && state.presentation.audio.policy == audio::Mode::overlay &&
        engine.mode() != audio::Mode::original &&
        (state.presentation.space == environment::Space::enhanced2d || state.context.worldAvailable);
    if (!active) {
        if (!ambience_.empty())
            engine.fadeEffects("mrr-environment-", .2);
        ambience_.clear();
        thunder_.reset();
        return;
    }
    const auto &settings = state.presentation.audio;
    const float cutoff = std::min(settings.lowpass, 1 - .88F * state.immersion);
    engine.environment(std::min(engine.lowpass(), cutoff), std::max(engine.reverb(), settings.reverb));
    if (!settings.ambience.empty() || !ambience_.empty()) {
        if (auto found = clips_.find(settings.ambience); found != clips_.end()) {
            if (engine.ambience("mrr-environment-" + settings.ambience, found->second, .5, {},
                                "mrr-environment-", settings.gain))
                ambience_ = settings.ambience;
        } else {
            engine.fadeEffects("mrr-environment-", .5);
            ambience_.clear();
        }
    }
    if (state.context.fastForward) {
        thunder_.reset();
        audioFrame_ = state.context.frame;
        return;
    }
    if (audioFrame_ && *audioFrame_ == state.context.frame)
        return;
    audioFrame_ = state.context.frame;
    if (state.lightningEvent && !settings.thunder.empty())
        thunder_ = std::pair{*state.lightningEvent, state.seconds + settings.thunderDelay};
    if (thunder_ && state.seconds >= thunder_->second) {
        if (auto found = clips_.find(settings.thunder); found != clips_.end()) {
            audio::VoiceSettings voice;
            voice.bus = audio::Bus::effects;
            voice.gain = settings.gain;
            voice.maxInstances = 2;
            engine.effect("mrr-environment-thunder", found->second, voice);
        }
        thunder_.reset();
    }
}
std::filesystem::path ConsoleEnvironment::saveAndActivate(std::string_view document, std::string_view id) {
    auto file = environment::saveProfileCopy(root_, document, id);
    request(file);
    return file;
}
void ConsoleEnvironment::revert() {
    if (previous_)
        request(*previous_);
    else
        request({});
}
void ConsoleEnvironment::panel(bool expand) {
    if (expand)
        ImGui::SetNextItemOpen(true, ImGuiCond_Always);
    if (!ImGui::CollapsingHeader("Environment presentation"))
        return;
    ImGui::TextWrapped("Presentation profiles preserve native gameplay, collision and timing. World effects "
                       "require qualified world context; authored regions remain authored. Native restore "
                       "re-evaluates context and resets transients; see Save States for system support.");
    if (ImGui::Checkbox("Enable environment presentation", &enabled_) && !enabled_)
        statistics_ = {};
    ImGui::SameLine();
    if (ImGui::Button("Revert environment"))
        revert();
    if (pending_.valid() || requested_)
        ImGui::TextUnformatted("Preparing bounded environment resources...");
    if (!message_.empty())
        ImGui::TextWrapped("%s", message_.c_str());
    if (const auto *profile = controller_.profile()) {
        const auto &state = controller_.state();
        ImGui::Text("State %s; rule %s; transition %.2f", state.active.c_str(), state.rule.c_str(),
                    state.transition);
        ImGui::TextWrapped("%s", state.diagnostic.c_str());
        ImGui::Text("Frame %llu epoch %llu confidence %u",
                    static_cast<unsigned long long>(state.context.frame),
                    static_cast<unsigned long long>(state.epoch), unsigned(state.confidence));
        if (ImGui::Button("Follow context rules")) {
            controller_.userOverride({});
            controller_.advance(state.context);
        }
        if (ImGui::BeginCombo("Authored state override", state.active.c_str())) {
            for (const auto &[id, s] : profile->states)
                if (ImGui::Selectable(s.name.c_str(), id == state.active)) {
                    controller_.userOverride(id);
                    controller_.advance(state.context);
                }
            ImGui::EndCombo();
        }
        ImGui::Text("Water %u foliage %u particles %u decals %u skipped %u", statistics_.water,
                    statistics_.foliage, statistics_.precipitation, statistics_.decals, statistics_.dropped);
        ImGui::Text("Prepared CPU media %llu bytes", static_cast<unsigned long long>(preparedBytes_));
        if (statistics_.worldFallback)
            ImGui::TextWrapped(
                "World environment unavailable: preserve original/source geometry presentation.");
        for (const auto &[id, value] : state.context.values)
            ImGui::Text("%s: %s (confidence %u)", id.c_str(),
                        value.value ? std::to_string(*value.value).c_str() : "unknown",
                        unsigned(value.confidence));
        ImGui::TextWrapped(
            "Environment audio uses the existing Audio remastering policy. Select Overlay there to add "
            "ambience without suppressing native PCM. Cinematics retain priority.");
    }
    ImGui::InputText("Environment profile path", path_.data(), path_.size());
    if (ImGui::Button("Prepare environment profile")) {
        auto path = std::filesystem::path(std::u8string(reinterpret_cast<const char8_t *>(path_.data())));
        request(path.is_absolute() ? path : root_ / path);
    }
    ImGui::Checkbox("Show authored environment volumes", &debug_);
    if (ImGui::Button("Add authored biome templates to draft")) {
        try {
            const auto file = root_ / "environments/authored-biomes.json";
            const auto pack = environment::loadProfile(root_, file);
            std::ifstream input(file);
            auto source = nlohmann::json::parse(input);
            auto draft = nlohmann::json::parse(editor_.data());
            for (const auto &[id, state] : source.at("states").items())
                if (!draft["states"].contains(id))
                    draft["states"][id] = state;
            edit(draft.dump(2));
            message_ = "Authored templates added to the draft. Supply qualified context or explicitly "
                       "preview a compatible state.";
            static_cast<void>(pack);
        } catch (const std::exception &e) {
            message_ = e.what();
        }
    }
    if (expand)
        ImGui::SetNextItemOpen(true, ImGuiCond_Always);
    if (ImGui::TreeNode("Environment draft controls")) {
        ImGui::PushID("environment-draft");
        try {
            auto document = nlohmann::json::parse(editor_.data());
            const auto id = controller_.state().active.empty() ? document.at("safeState").get<std::string>()
                                                               : controller_.state().active;
            auto &state = document.at("states").at(id);
            bool changed = false;
            ImGui::Text("Draft state: %s", id.c_str());
            auto scalar = [&](nlohmann::json &object, const char *key, float fallback, float low, float high,
                              const char *label) {
                auto value = object.value(key, fallback);
                if (ImGui::SliderFloat(label, &value, low, high)) {
                    object[key] = value;
                    changed = true;
                }
            };
            auto toggle = [&](nlohmann::json &object, const char *key, bool fallback, const char *label) {
                auto value = object.value(key, fallback);
                if (ImGui::Checkbox(label, &value)) {
                    object[key] = value;
                    changed = true;
                }
            };
            auto group = [&](const char *key) -> nlohmann::json & {
                if (!state.contains(key))
                    state[key] = nlohmann::json::object();
                return state[key];
            };
            toggle(state, "enabled", true, "State enabled");
            scalar(state, "exposure", 1, .05F, 10, "Exposure");
            scalar(state, "fogDensity", .02F, 0, 1, "Fog density");
            scalar(state, "wetness", 0, 0, 1, "Tagged surface wetness");
            scalar(state, "snowCover", 0, 0, 1, "Tagged top-surface snow");
            auto &sky = group("atmosphere");
            toggle(sky, "sky", false, "Sky");
            toggle(sky, "underwater", false, "Underwater preview");
            scalar(sky, "clouds", 0, 0, 1, "Cloud coverage");
            scalar(sky, "haze", .1F, 0, 1, "Haze");
            scalar(sky, "underwaterDensity", .12F, 0, 2, "Underwater attenuation");
            scalar(sky, "caustics", 0, 0, 1, "Caustic approximation");
            auto &wind = group("wind");
            scalar(wind, "speed", 0, 0, 50, "Wind speed");
            scalar(wind, "gust", 0, 0, 20, "Gust strength");
            scalar(wind, "turbulence", 0, 0, 10, "Turbulence");
            constexpr const char *weathers[]{"clear", "rain", "snow", "storm", "dust"};
            const auto weather = state.value("weather", std::string("clear"));
            if (ImGui::BeginCombo("Weather", weather.c_str())) {
                for (const auto *type : weathers)
                    if (ImGui::Selectable(type, weather == type)) {
                        state["weather"] = type;
                        changed = true;
                    }
                ImGui::EndCombo();
            }
            scalar(state, "intensity", 0, 0, 1, "Precipitation intensity");
            toggle(state, "lightning", false, "Lightning");
            toggle(state, "reducedFlashes", true, "Reduced flashes");
            auto &audio = group("audio");
            scalar(audio, "gain", 1, 0, 2, "Environment audio gain");
            scalar(audio, "lowpass", 1, .01F, 1, "Environment filter");
            scalar(audio, "reverb", 0, 0, .6F, "Environment reverb");
            if (state.contains("waters"))
                for (auto &water : state["waters"]) {
                    DraftId waterId(water.at("id").get<std::string>().c_str());
                    ImGui::Text("Water: %s", water.at("id").get<std::string>().c_str());
                    scalar(water, "height", 0, -20, 20, "Authored surface height");
                    scalar(water, "amplitude", .06F, 0, 2, "Wave amplitude");
                    scalar(water, "frequency", 1, .01F, 20, "Wave frequency");
                    scalar(water, "speed", 1, 0, 10, "Wave speed");
                    scalar(water, "refraction", .015F, 0, .1F, "Screen refraction");
                    scalar(water, "opacity", .65F, 0, 1, "Water opacity");
                    toggle(water, "shoreline", true, "Depth shoreline approximation");
                }
            if (changed)
                edit(document.dump(2));
            ImGui::TextWrapped("Changes are draft-only until prepared. Regions, source fields, material "
                               "selections and event provenance use the strict JSON editor below.");
        } catch (const std::exception &e) {
            message_ = e.what();
        }
        ImGui::PopID();
        ImGui::TreePop();
        if (ImGui::Button("Prepare private draft preview")) {
            try {
                saveAndActivate(
                    editor_.data(),
                    "preview-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
            } catch (const std::exception &e) {
                message_ = e.what();
            }
        }
    }
    if (expand)
        showEditor_ = true;
    ImGui::Checkbox("Environment JSON editor", &showEditor_);
    if (showEditor_) {
        ImGui::InputTextMultiline("Environment document", editor_.data(), editor_.size(), {-1, 240});
        if (ImGui::Button("Validate environment")) {
            auto error = environment::validateProfileDocument(editor_.data());
            message_ = error.empty() ? "Environment document is valid" : error;
        }
        ImGui::InputText("Private environment copy ID", copyId_.data(), copyId_.size());
        if (ImGui::Button("Save private copy and prepare")) {
            try {
                saveAndActivate(editor_.data(), copyId_.data());
            } catch (const std::exception &e) {
                message_ = e.what();
            }
        }
    }
}
} // namespace mrr
