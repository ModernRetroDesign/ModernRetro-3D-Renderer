// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/FilePublication.hpp>
#include "ConsoleArt.hpp"
#include <ModernRetro3dRenderer/ArtProfileExport.hpp>
#include <ModernRetro3dRenderer/ProfileExchange.hpp>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <imgui.h>
#include <nlohmann/json.hpp>
#include <regex>
#include <thread>

namespace mrr {
namespace {
using Json = nlohmann::json;
void demand(bool b, std::string_view s) {
    if (!b)
        throw std::runtime_error("Art workspace: " + std::string(s));
}
struct ScopedId {
    explicit ScopedId(int value) { ImGui::PushID(value); }
    ~ScopedId() { ImGui::PopID(); }
};
struct ScopedChild {
    explicit ScopedChild(const char *id) { ImGui::BeginChild(id, {0, 420}, true); }
    ~ScopedChild() { ImGui::EndChild(); }
};
struct ScopedWidth {
    ScopedWidth() { ImGui::PushItemWidth(130); }
    ~ScopedWidth() { ImGui::PopItemWidth(); }
};
struct ScopedTable {
    bool open;
    ScopedTable()
        : open(ImGui::BeginTable("Texture inspection", 2,
                                 ImGuiTableFlags_Resizable | ImGuiTableFlags_SizingStretchProp)) {}
    ~ScopedTable() {
        if (open)
            ImGui::EndTable();
    }
};
std::string read(const std::filesystem::path &p, std::size_t max) {
    std::ifstream f(p, std::ios::binary | std::ios::ate);
    demand(f && f.tellg() >= 0 && f.tellg() <= std::streampos(max), "file size");
    std::string s(std::size_t(f.tellg()), '\0');
    f.seekg(0);
    demand(bool(f.read(s.data(), std::streamsize(s.size()))), "file read");
    return s;
}
std::filesystem::path utf8(std::string_view s) {
    return std::filesystem::path(std::u8string(reinterpret_cast<const char8_t *>(s.data()), s.size()));
}
void writeNew(const std::filesystem::path &file, std::string_view content) {
    demand(!std::filesystem::exists(file), "copy already exists");
    const auto stage =
        file.parent_path() /
        (".art-document-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    demand(std::filesystem::create_directory(stage), "document stage");
    try {
        std::ofstream out(stage / "document.json", std::ios::binary);
        out << content;
        out.close();
        demand(bool(out), "document write");
        files::publishNewFile(stage / "document.json", file);
        std::filesystem::remove(stage);
    } catch (...) {
        std::error_code ignored;
        std::filesystem::remove(stage / "document.json", ignored);
        std::filesystem::remove(stage, ignored);
        throw;
    }
}
} // namespace
ConsoleArt::ConsoleArt(IRenderer &r, std::filesystem::path root) : renderer_(r), root_(std::move(root)) {
    std::snprintf(saveId_.data(), saveId_.size(), "my-art-direction");
    options_.scale = 4;
    art::Profile p;
    p.preset = "enhanced-pixel";
    edit(art::profileJson(p));
    const auto palette = art::paletteJson(
        std::array<art::Color, 4>{{{12, 18, 28}, {55, 85, 95}, {150, 180, 140}, {240, 238, 200}}});
    std::copy(palette.begin(), palette.end(), paletteEditor_.begin());
}
ConsoleArt::~ConsoleArt() {
    cancel();
    if (worker_.valid())
        worker_.wait();
    if (batchWorker_.valid())
        batchWorker_.wait();
    release();
}
void ConsoleArt::release() {
    if (preview_)
        for (auto texture : preview_->textures)
            if (texture)
                renderer_.releaseSpriteTexture(texture);
    preview_.reset();
}
void ConsoleArt::clear() {
    cancel();
    release();
    selected_.reset();
    queued_.reset();
    previous_.reset();
    boundArt_.reset();
    controller_.activate({});
    userOverride_ = false;
    profileIdentity_ = nullptr;
    textureAssets_.clear();
    meshAssets_.clear();
    registryAssets_.clear();
    findings_.clear();
    asset_.clear();
}
void ConsoleArt::cancel() { stop_.request_stop(); }
void ConsoleArt::edit(std::string_view text) {
    demand(text.size() < editor_.size(), "editor byte limit");
    std::fill(editor_.begin(), editor_.end(), 0);
    std::copy(text.begin(), text.end(), editor_.begin());
}
void ConsoleArt::choose(std::shared_ptr<const art::Profile> p) {
    demand(bool(p), "missing art policy");
    queued_ = art::parseProfile(art::profileJson(*p));
    followRequested_ = false;
}
void ConsoleArt::followProfile() { followRequested_ = true; }
void ConsoleArt::revert() {
    if (previous_)
        queued_ = previous_;
    else
        followRequested_ = true;
    previewEnabled_ = false;
}
void ConsoleArt::loadStyle(const std::filesystem::path &file) {
    auto text = read(file, 256 * 1024);
    auto parsed = art::parseProfile(text);
    edit(art::profileJson(*parsed));
    choose(std::move(parsed));
}
std::filesystem::path ConsoleArt::saveStyle(std::string_view id) {
    demand(std::regex_match(std::string(id), std::regex("[A-Za-z0-9][A-Za-z0-9_.-]{0,63}")) && id != "." &&
               id != "..",
           "copy identifier");
    auto p = art::parseProfile(editor_.data());
    const auto folder = root_ / "generated/art/styles";
    std::filesystem::create_directories(folder);
    const auto file = folder / (std::string(id) + ".json");
    writeNew(file, art::profileJson(*p));
    choose(p);
    return file;
}
std::filesystem::path ConsoleArt::saveRevision(ProfileRuntime &runtime, std::string_view id) {
    demand(runtime.active() != nullptr, "activate a visual profile first");
    demand(std::regex_match(std::string(id), std::regex("[A-Za-z0-9][A-Za-z0-9_.-]{0,63}")) && id != "." &&
               id != "..",
           "copy identifier");
    const auto policy = art::parseProfile(editor_.data());
    std::vector<art::Derivative> derivatives;
    if (preview_)
        derivatives.push_back({preview_->source.id, preview_->enhanced, preview_->source.atlasJson,
                               preview_->source.texture.scale, preview_->maps,
                               preview_->source.maps ? preview_->source.maps->emissiveIntensity : 1,
                               preview_->source.maps ? preview_->source.maps->emissivePulse : 0});
    if (preview_) {
        const auto &p = preview_->source.provenance;
        Json history = {{"source", p.source},
                        {"author", p.author},
                        {"license", p.license},
                        {"game", p.game},
                        {"history", p.history},
                        {"authored", p.authored},
                        {"redistributionAllowed", p.redistributionAllowed},
                        {"sourceHash", art::imageHash(preview_->source.image)},
                        {"outputHash", art::imageHash(preview_->enhanced)},
                        {"generator", "mrr-art-1"},
                        {"texture", Json::parse(art::textureOptionsJson(preview_->source.texture))}};
        if (preview_->source.maps)
            history["maps"] = Json::parse(art::mapOptionsJson(*preview_->source.maps));
        if (preview_->maps)
            history["mapMethods"] = {{"normal", preview_->maps->normalMethod},
                                     {"height", preview_->maps->heightMethod},
                                     {"ao", preview_->maps->aoMethod}};
        derivatives.back().provenanceJson = history.dump();
    }
    auto pack = art::profileSnapshot(runtime.manager(), runtime.active()->profile().id, *policy, derivatives);
    const auto folder = root_ / "generated/art/revisions" / std::string(id);
    demand(!std::filesystem::exists(folder), "revision copy exists");
    std::filesystem::create_directories(folder);
    authoring::RevisionStore store(folder);
    const auto revision = store.save(pack, "Art Direction workspace", {});
    store.checkout(revision.id, folder / "checkout");
    return folder / "checkout";
}
ConsoleArt::Prepared ConsoleArt::prepare(art::BatchAsset asset, TextureId target, std::filesystem::path root,
                                         bool publish, std::stop_token stop) {
    Prepared result;
    result.target = target;
    const auto begin = std::chrono::steady_clock::now();
    if (asset.atlasJson.empty())
        result.enhanced = art::enhance(asset.image, asset.texture, {}, stop);
    else {
        std::istringstream stream(asset.atlasJson);
        auto atlas = readSpriteAtlas(stream);
        auto transformed = art::enhanceAtlas(asset.image, atlas, asset.texture, {}, stop);
        result.enhanced = std::move(transformed.image);
        result.atlas = std::make_shared<const SpriteAtlas>(std::move(transformed.atlas));
    }
    if (asset.maps) {
        auto resizeMask = [&](const std::optional<RgbaImage> &im) {
            if (!im)
                return std::optional<RgbaImage>{};
            art::TextureOptions o;
            o.width = result.enhanced.width;
            o.height = result.enhanced.height;
            o.channels = art::Channels::linear;
            o.resample = art::Resample::bilinear;
            return std::optional<RgbaImage>(art::enhance(*im, o, {}, stop));
        };
        auto h = resizeMask(asset.height), r = resizeMask(asset.roughness), m = resizeMask(asset.metallic),
             a = resizeMask(asset.ao), e = resizeMask(asset.emissive);
        result.maps = art::generateMaps(
            result.enhanced, *asset.maps,
            {h ? &*h : nullptr, r ? &*r : nullptr, m ? &*m : nullptr, a ? &*a : nullptr, e ? &*e : nullptr},
            {}, stop);
    }
    result.difference = art::compare(asset.image, result.enhanced, true);
    result.split = art::compare(asset.image, result.enhanced, false);
    if (publish)
        result.batch = art::processBatch(root, std::span(&asset, 1), {}, stop);
    result.source = std::move(asset);
    result.milliseconds =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count();
    return result;
}
void ConsoleArt::requestPreview(art::BatchAsset asset, TextureId target) {
    demand(!worker_.valid() && !batchWorker_.valid(), "preparation already running");
    const auto w = asset.texture.width ? asset.texture.width : asset.image.width * asset.texture.scale,
               h = asset.texture.height ? asset.texture.height : asset.image.height * asset.texture.scale;
    demand(std::uint64_t(w) * h * 4 * (asset.maps ? 20 : 8) + asset.image.rgba.size() * 2 <=
               128 * 1024 * 1024,
           "preview working set exceeds 128 MiB; reduce output dimensions");
    demand(!asset.maps || asset.texture.channels == art::Channels::srgb,
           "material candidates require a color source; data-map reinterpretation unavailable");
    stop_ = std::stop_source();
    failed_ = false;
    progress_ = 0;
    auto token = stop_.get_token();
    auto root = root_ / "generated/art/assets";
    const bool publish = exportRequested_;
    exportRequested_ = false;
    worker_ = std::async(std::launch::async, [asset = std::move(asset), target, root = std::move(root),
                                              publish, token]() mutable {
        return prepare(std::move(asset), target, std::move(root), publish, token);
    });
    message_ = "Preparing a private derivative";
}
void ConsoleArt::poll(ProfileRuntime *runtime) {
    if (runtime) {
        const auto *p = runtime->active() ? &runtime->active()->profile() : nullptr;
        if (p != profileIdentity_) {
            if (profileIdentity_)
                cancel();
            release();
            profileIdentity_ = p;
            textureAssets_.clear();
            meshAssets_.clear();
            registryAssets_.clear();
            boundArt_ = p ? p->artDirection : nullptr;
            if (p)
                for (const auto &[id, asset] : p->assets) {
                    (void)asset;
                    registryAssets_.insert(id);
                }
            if (p)
                for (const auto &[id, h] : runtime->active()->handles()) {
                    if (h.texture)
                        textureAssets_[h.texture] = id;
                    if (h.mesh)
                        meshAssets_[h.mesh] = id;
                    for (auto mesh : h.primitives)
                        meshAssets_[mesh] = id;
                }
            if (!userOverride_)
                controller_.activate(boundArt_);
        }
    }
    if (followRequested_) {
        selected_.reset();
        queued_.reset();
        controller_.activate(boundArt_);
        userOverride_ = false;
        followRequested_ = false;
    }
    if (queued_) {
        const bool unknown =
            profileIdentity_ &&
            std::any_of(queued_->assets.begin(), queued_->assets.end(),
                        [&](const auto &entry) { return !registryAssets_.contains(entry.first); });
        if (unknown) {
            queued_.reset();
            failed_ = true;
            message_ = "Art policy targets an unregistered asset; current style retained";
        } else {
            previous_ = selected_;
            selected_ = std::exchange(queued_, {});
            controller_.activate(selected_);
            userOverride_ = true;
        }
    }
    if (batchWorker_.valid() && batchWorker_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        try {
            batch_ = batchWorker_.get();
            message_ = "Batch finished; immutable derivatives remain private";
            failed_ = false;
        } catch (const std::exception &e) {
            message_ = e.what();
            failed_ = true;
        }
    }
    if (!worker_.valid() || worker_.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
        return;
    std::array<TextureId, 8> handles{};
    try {
        auto result = worker_.get();
        if (stop_.stop_requested()) {
            message_ = "Preparation cancelled; active preview retained";
            return;
        }
        auto upload = [&](unsigned i, const RgbaImage &im, bool linear) {
            handles[i] = linear ? renderer_.uploadDataTexture(im) : renderer_.uploadSpriteTexture(im);
            demand(handles[i] != 0, "GPU image upload");
        };
        upload(0, result.source.image, false);
        upload(1, result.enhanced, result.source.texture.channels != art::Channels::srgb);
        if (result.maps) {
            upload(2, result.maps->normal, true);
            upload(3, result.maps->orm, true);
            upload(4, result.maps->height, true);
            upload(5, result.maps->emissive, false);
        }
        upload(6, result.difference, false);
        upload(7, result.split, false);
        Preview next;
        static_cast<Prepared &>(next) = std::move(result);
        next.textures = handles;
        release();
        preview_ = std::move(next);
        batch_ = preview_->batch;
        failed_ = false;
        progress_ = 1;
        message_ = "Derivative ready; original pixels and logical bounds retained";
    } catch (const std::exception &e) {
        for (auto id : handles)
            if (id)
                renderer_.releaseSpriteTexture(id);
        failed_ = true;
        message_ = e.what();
    }
}
void ConsoleArt::apply(RenderScene &scene, const FrameState *frame, const environment::State &environment,
                       bool cinematic) {
    const bool original = scene.sourceView && scene.sourceView->mode == SourceViewMode::original;
    if (original && !cinematic)
        return;
    if ((userOverride_ && selected_) || (!userOverride_ && boundArt_)) {
        art::Context context;
        context.source = environment.context;
        context.environmentState = environment.active;
        context.cinematic = cinematic;
        if (frame) {
            context.source.frame = frame->sourceFrame.value_or(frame->number);
            context.source.generation = frame->timelineGeneration;
            context.source.sceneId = frame->sceneId;
            context.sourceSeconds = frame->simulationSeconds;
            context.source.sourceAvailable = true;
            if (frame->world) {
                context.source.worldAvailable = true;
                context.source.positionConfidence = environment::Confidence::authored;
                if (frame->player && frame->player->object)
                    for (const auto &object : frame->objects)
                        if (object.id == *frame->player->object)
                            context.source.player = object.transform.position;
            }
            context.source.camera = scene.camera.eye;
        }
        auto style = controller_.advance(context);
        auto p = std::make_shared<art::Presentation>();
        p->global = style;
        for (const auto &[texture, id] : textureAssets_)
            p->textures[texture] = controller_.forAsset(id);
        for (const auto &[mesh, id] : meshAssets_)
            p->meshes[mesh] = controller_.forAsset(id);
        for (const auto &id : registryAssets_)
            p->assets[id] = controller_.forAsset(id);
        scene.art = std::move(p);
    }
    if (original)
        return;
    if (previewEnabled_ && preview_ && preview_->target) {
        const auto &p = *preview_;
        auto selected = [&](std::string_view id) {
            return !registryAssets_.contains(p.source.id) || id.empty() || id == p.source.id;
        };
        auto material = [&](Material &m) {
            if (m.texture != p.target)
                return;
            m.texture = p.textures[1];
            if (p.maps) {
                m.normalTexture = p.textures[2];
                m.ormTexture = p.textures[3];
                m.emissiveTexture = p.textures[5];
                m.normalScale = 1;
                m.roughness = m.metallic = m.occlusion = 1;
                m.emission = p.source.maps->emissiveIntensity;
                m.emissionPulse = p.source.maps->emissivePulse;
                m.emissiveColor = {1, 1, 1};
            }
        };
        for (auto &mesh : scene.meshes)
            if (selected(mesh.artAsset))
                material(mesh.material);
        for (auto *list : {&scene.sprites, &scene.backgrounds})
            for (auto &sprite : *list)
                if (sprite.texture == p.target && selected(sprite.artAsset))
                    sprite.texture = p.textures[1];
        if (scene.ui && scene.ui->resources) {
            auto ui = std::make_shared<UIPresentation>(*scene.ui);
            auto resources = std::make_shared<UIResources>(*ui->resources);
            for (auto &[id, image] : resources->textures)
                if (image.texture == p.target && selected(id)) {
                    image.texture = p.textures[1];
                    image.width = p.enhanced.width;
                    image.height = p.enhanced.height;
                    if (p.atlas)
                        image.atlas = p.atlas;
                }
            ui->resources = std::move(resources);
            scene.ui = std::move(ui);
        }
        if (scene.art) {
            auto policies = std::make_shared<art::Presentation>(*scene.art);
            if (const auto found = policies->textures.find(p.target); found != policies->textures.end())
                policies->textures[p.textures[1]] = found->second;
            scene.art = std::move(policies);
        }
    }
    if (neutralLighting_) {
        scene.graphics.enabled = true;
        scene.graphics.bloom = false;
        scene.graphics.fog = false;
        scene.graphics.exposure = 1;
        scene.graphics.ambient = {.2F, .2F, .2F};
        scene.lights = {Light{}};
        scene.lights[0].intensity = 2;
    }
}
void ConsoleArt::mapInput(ProfileRuntime &runtime, const char *label, std::string &id) {
    if (ImGui::BeginCombo(label, id.empty() ? "Authored constant / no source" : id.c_str())) {
        if (ImGui::Selectable("No map", id.empty()))
            id.clear();
        if (runtime.active())
            for (const auto &[name, a] : runtime.active()->profile().assets)
                if (!a->image.rgba.empty() && ImGui::Selectable(name.c_str(), name == id))
                    id = name;
        ImGui::EndCombo();
    }
}
void ConsoleArt::runSelected(ProfileRuntime &runtime, bool all) {
    demand(runtime.active() != nullptr, "activate a visual profile with decoded assets first");
    const auto &active = *runtime.active();
    const auto &profile = active.profile();
    std::vector<art::BatchAsset> jobs;
    for (const auto &[id, a] : profile.assets) {
        if ((!all && id != asset_) || a->image.rgba.empty())
            continue;
        art::BatchAsset b;
        b.id = id;
        b.image = a->image;
        b.texture = options_;
        demand(a->linear == (options_.channels != art::Channels::srgb),
               "processing semantics must match the registered color/data asset");
        b.provenance = {"profile asset " + id,
                        "User",
                        "unknown/private",
                        profile.game,
                        "Explicit authoring operation",
                        true,
                        false};
        if (profile.artDirection) {
            const auto policy = profile.artDirection->assets.find(id);
            if (policy != profile.artDirection->assets.end() && !policy->second.provenanceJson.empty()) {
                const auto p = Json::parse(policy->second.provenanceJson);
                b.provenance = {p.value("source", b.provenance.source),
                                p.value("author", b.provenance.author),
                                p.value("license", b.provenance.license),
                                p.value("game", b.provenance.game),
                                p.value("history", std::string{}) + "; explicit authoring operation",
                                p.value("authored", false),
                                p.value("redistributionAllowed", false)};
            }
        }
        if (a->atlas)
            demand(a->builtin.empty(), "builtin atlas has no decoded source pixels");
        // Reconstruct atlas metadata from its registered source document, never a second registry.
        if (a->atlas) {
            for (const auto &[path, hash] : a->dependencies) {
                (void)hash;
                if (path.extension() == ".json") {
                    auto s = read(path, 256 * 1024);
                    auto j = Json::parse(s);
                    if (j.contains("actors") && j.contains("width")) {
                        b.atlasJson = a->textureScale > 1
                                          ? art::scaledAtlasJson(s, a->textureScale, "prepared.rgba")
                                          : std::move(s);
                        break;
                    }
                }
            }
            demand(!b.atlasJson.empty(), "atlas source metadata unavailable");
        }
        auto input = [&](const std::string &name, std::optional<RgbaImage> &to) {
            if (name.empty())
                return;
            auto it = profile.assets.find(name);
            demand(it != profile.assets.end() && !it->second->image.rgba.empty(), "map source missing");
            demand(it->second->linear, "authored height/ORM masks must be declared linear");
            to = it->second->image;
        };
        if (makeMaps_) {
            b.maps = mapOptions_;
            input(height_, b.height);
            input(roughness_, b.roughness);
            input(metallic_, b.metallic);
            input(ao_, b.ao);
            input(emissive_, b.emissive);
        }
        jobs.push_back(std::move(b));
    }
    demand(!jobs.empty(), "select a decoded image asset");
    if (!all) {
        auto h = active.handles().find(jobs[0].id);
        requestPreview(std::move(jobs[0]), h == active.handles().end() ? 0 : h->second.texture);
        return;
    }
    demand(!preparing() && !batchWorker_.valid(), "preparation already running");
    stop_ = std::stop_source();
    auto stop = stop_.get_token();
    auto root = root_ / "generated/art/assets";
    progress_ = 0;
    batchWorker_ =
        std::async(std::launch::async, [this, root = std::move(root), jobs = std::move(jobs), stop] {
            return art::processBatch(root, jobs, {}, stop, &progress_);
        });
}
void ConsoleArt::analyze(ProfileRuntime &runtime, std::string_view scene) {
    findings_.clear();
    demand(runtime.active() != nullptr, "activate a profile first");
    std::vector<art::AssetObservation> observations;
    const auto &profile = runtime.active()->profile();
    for (const auto &[id, a] : profile.assets) {
        if (a->image.rgba.empty())
            continue;
        art::AssetObservation o;
        o.id = id;
        o.scene = scene;
        o.image = &a->image;
        o.linearData = a->linear;
        auto policy = selected_ ? selected_ : profile.artDirection;
        if (policy) {
            auto found = policy->assets.find(id);
            if (found != policy->assets.end()) {
                o.classification = found->second.classification;
            }
        }
        for (const auto &[name, m] : profile.materials) {
            (void)name;
            if (m.texture == id) {
                o.filter = m.value.filter;
                o.roughness = m.value.roughness;
                o.metallic = m.value.metallic;
                o.normalStrength = m.value.normalScale;
                o.emission = m.value.emission;
                o.hasNormal = !m.normalTexture.empty();
                o.hasOrm = !m.ormTexture.empty();
            }
        }
        observations.push_back(o);
    }
    art::Profile fallback;
    const auto &policy = selected_ ? *selected_ : profile.artDirection ? *profile.artDirection : fallback;
    findings_ = art::analyze(observations, policy,
                             userOverride_ ? controller_.style()
                                           : art::applyPatch(art::preset(policy.preset), policy.game));
}
void ConsoleArt::approveFinding(std::size_t index, std::string_view reason) {
    demand(index < findings_.size() && !reason.empty() && reason.size() <= 1024,
           "select a finding and give a bounded approval reason");
    auto &finding = findings_[index];
    auto policy = selected_ ? *selected_ : boundArt_ ? *boundArt_ : art::Profile{};
    policy.assets[finding.asset].exceptions.insert(finding.code);
    policy.assets[finding.asset].exceptionReason = reason;
    edit(art::profileJson(policy));
    choose(std::make_shared<const art::Profile>(policy));
    finding.approvedException = true;
}
void ConsoleArt::correctFinding(ProfileRuntime &runtime, std::size_t index) {
    demand(index < findings_.size(), "select a consistency finding");
    const auto &finding = findings_[index];
    demand(finding.automatic && !finding.approvedException, "finding requires manual review");
    asset_ = finding.asset;
    const auto style = controller_.forAsset(asset_);
    options_ = style.texture;
    options_.palette = style.palette;
    options_.paletteLimit = style.paletteLimit;
    if (finding.code == "filter-mismatch") {
        auto policy = selected_ ? *selected_ : boundArt_ ? *boundArt_ : art::Profile{};
        policy.assets[asset_].override.filter = style.filter;
        choose(std::make_shared<const art::Profile>(policy));
    }
    runSelected(runtime, false);
}
void ConsoleArt::inspector(ProfileRuntime &runtime) {
    ScopedTable table;
    if (!table.open)
        return;
    ImGui::TableSetupColumn("Processing");
    ImGui::TableSetupColumn("Comparison");
    ImGui::TableNextRow();
    ImGui::TableSetColumnIndex(0);
    {
        ScopedChild controls{"Texture processing"};
        ScopedWidth widthScope;
        if (ImGui::BeginCombo("Source asset",
                              asset_.empty() ? "Select decoded profile image" : asset_.c_str())) {
            if (runtime.active())
                for (const auto &[id, a] : runtime.active()->profile().assets)
                    if (!a->image.rgba.empty() && ImGui::Selectable(id.c_str(), id == asset_))
                        asset_ = id;
            ImGui::EndCombo();
        }
        int algorithm = int(options_.resample);
        if (ImGui::Combo("Algorithm", &algorithm, "Nearest\0Bilinear\0Bicubic\0Area downsample\0Scale2x\0"))
            options_.resample = art::Resample(algorithm);
        int scale = int(options_.scale);
        if (ImGui::SliderInt("Integer scale", &scale, 1, 8))
            options_.scale = unsigned(scale);
        int width = int(options_.width), height = int(options_.height);
        if (ImGui::InputInt("Output width (0 = scale)", &width))
            options_.width = unsigned(std::clamp(width, 0, 4096));
        if (ImGui::InputInt("Output height (0 = scale)", &height))
            options_.height = unsigned(std::clamp(height, 0, 4096));
        int channels = int(options_.channels);
        if (ImGui::Combo("Image semantics", &channels, "sRGB color\0Linear data\0Tangent normal\0"))
            options_.channels = art::Channels(channels);
        ImGui::SliderFloat("Sharpen", &options_.sharpen, 0, 2);
        ImGui::SliderFloat("Noise reduction", &options_.denoise, 0, 1);
        ImGui::SliderFloat("Exposure stops", &options_.exposure, -4, 4);
        ImGui::SliderFloat("Contrast", &options_.contrast, 0, 3);
        ImGui::SliderFloat("Saturation", &options_.saturation, 0, 3);
        int threshold = int(options_.alphaThreshold);
        if (ImGui::SliderInt("Alpha cleanup threshold", &threshold, 0, 255))
            options_.alphaThreshold = unsigned(threshold);
        ImGui::Checkbox("Input RGB is premultiplied", &options_.premultiplied);
        ImGui::Checkbox("Outline derivative", &options_.outline);
        int limit = int(options_.paletteLimit);
        if (ImGui::SliderInt("Maximum colors (0 = unrestricted)", &limit, 0, 256))
            options_.paletteLimit = unsigned(limit);
        int dither = int(options_.dither);
        if (ImGui::Combo("Dither", &dither, "None\0Ordered Bayer\0Floyd-Steinberg diffusion\0"))
            options_.dither = art::Dither(dither);
        if (ImGui::Button("Prepare preview")) {
            exportRequested_ = false;
            runSelected(runtime, false);
        }
        ImGui::SameLine();
        if (ImGui::Button("Export derivative")) {
            exportRequested_ = true;
            runSelected(runtime, false);
        }
        if (ImGui::Button("Process all registered images"))
            runSelected(runtime, true);
        ImGui::SameLine();
        if (ImGui::Button("Cancel processing"))
            cancel();
        ImGui::Checkbox("Apply prepared texture to mapped presentation", &previewEnabled_);
    }
    ImGui::TableSetColumnIndex(1);
    {
        ScopedChild comparison{"Texture comparison"};
        if (preview_) {
            ImGui::Combo("Compare", &previewMode_,
                         "Original\0Enhanced\0Split\0Difference\0Normal\0ORM\0Height\0Emissive\0");
            ImGui::SliderFloat("Preview zoom", &zoom_, .25F, 12);
            const unsigned index = std::array<unsigned, 8>{0, 1, 7, 6, 2, 3, 4, 5}[unsigned(previewMode_)];
            const auto texture = preview_->textures[index];
            const auto &image = index == 0 ? preview_->source.image : preview_->enhanced;
            const float displayScale = std::min(zoom_, std::max(32.F, ImGui::GetContentRegionAvail().x) /
                                                           std::max(image.width, image.height));
            if (texture)
                ImGui::Image(
                    static_cast<ImTextureID>(renderer_.texturePreview(texture, SpriteFilter::nearest)),
                    {image.width * displayScale, image.height * displayScale});
            ImGui::Text("%u x %u -> %u x %u; %.3f ms", preview_->source.image.width,
                        preview_->source.image.height, preview_->enhanced.width, preview_->enhanced.height,
                        preview_->milliseconds);
            ImGui::TextWrapped("Interpolation changes samples, not missing authored detail. Difference "
                               "pixels are changes, not a quality score.");
        }
    }
}
void ConsoleArt::panel(ProfileRuntime &runtime, std::string_view game, std::string_view scene) {
    if (visible)
        ImGui::SetNextItemOpen(true, ImGuiCond_Once);
    if (!ImGui::CollapsingHeader("Art Direction"))
        return;
    visible = true;
    ImGui::Text("Game: %.*s / Scene: %.*s", int(game.size()), game.data(), int(scene.size()), scene.data());
    ImGui::Text("Style: %s; rule: %s; %.4f ms",
                userOverride_ ? controller_.style().id.c_str() : "Visual profile",
                controller_.activeRule().c_str(), controller_.evaluationMilliseconds());
    ImGui::TextWrapped("%s", message_.c_str());
    ImGui::TextWrapped("%s", controller_.diagnostic().c_str());
    if (ImGui::BeginTabBar("Art tools")) {
        try {
            auto tab = [&](const char *name, int index) {
                const bool select = requestedTab_ == index;
                if (select)
                    requestedTab_ = -1;
                return ImGui::BeginTabItem(name, nullptr, select ? ImGuiTabItemFlags_SetSelected : 0);
            };
            if (tab("Textures", 0)) {
                inspector(runtime);
                ImGui::EndTabItem();
            }
            if (tab("Materials", 1)) {
                ImGui::Checkbox("Generate reviewed material candidates", &makeMaps_);
                if (ImGui::BeginCombo("Authored material preset", "Choose")) {
                    for (const auto *name : {"stone", "wood", "metal", "fabric", "ceramic", "glass",
                                             "plastic", "painted", "wet"})
                        if (ImGui::Selectable(name))
                            mapOptions_ = art::materialPreset(name);
                    ImGui::EndCombo();
                }
                ImGui::SliderFloat("Normal strength", &mapOptions_.normalStrength, 0, 16);
                ImGui::Checkbox("Flip normal Y", &mapOptions_.flipNormalY);
                ImGui::SliderFloat("Roughness", &mapOptions_.roughness, 0, 1);
                ImGui::SliderFloat("Metallic (authored)", &mapOptions_.metallic, 0, 1);
                ImGui::SliderFloat("Height amplitude", &mapOptions_.heightAmplitude, 0, 4);
                ImGui::SliderFloat("Height bias", &mapOptions_.heightBias, -1, 1);
                ImGui::SliderFloat("Height blur", &mapOptions_.heightBlur, 0, 1);
                ImGui::Checkbox("Invert height", &mapOptions_.invertHeight);
                ImGui::SliderFloat("AO estimate strength", &mapOptions_.aoStrength, 0, 1);
                ImGui::SliderFloat("Emissive intensity", &mapOptions_.emissiveIntensity, 0, 8);
                ImGui::Checkbox("Permit luminance height estimate", &mapOptions_.estimateHeight);
                ImGui::Checkbox("Permit local height AO estimate", &mapOptions_.estimateAo);
                ImGui::SliderFloat("Emission pulse Hz (0 = constant)", &mapOptions_.emissivePulse, 0, 20);
                float emission[3]{mapOptions_.emissiveColor[0] / 255.F, mapOptions_.emissiveColor[1] / 255.F,
                                  mapOptions_.emissiveColor[2] / 255.F};
                if (ImGui::ColorEdit3("Emissive color", emission))
                    for (unsigned c = 0; c < 3; ++c)
                        mapOptions_.emissiveColor[c] =
                            std::uint8_t(std::clamp(std::round(emission[c] * 255), 0.F, 255.F));
                int edge = int(mapOptions_.edge);
                if (ImGui::Combo("Map edge handling", &edge, "Clamp\0Wrap\0"))
                    mapOptions_.edge = art::Edge(edge);
                mapInput(runtime, "Authored height", height_);
                mapInput(runtime, "Roughness mask", roughness_);
                mapInput(runtime, "Metallic mask", metallic_);
                mapInput(runtime, "AO mask", ao_);
                mapInput(runtime, "Emissive mask", emissive_);
                ImGui::Checkbox("Neutral preview lighting", &neutralLighting_);
                ImGui::TextWrapped(
                    "Height/AO from an image are estimates. Height is exported for authoring; the renderer "
                    "does not displace geometry. Normal/ORM are linear; base/emissive use sRGB.");
                if (preview_ && preview_->maps) {
                    const auto &m = *preview_->maps;
                    ImGui::TextWrapped("%s / %s / %s", m.normalMethod.c_str(), m.aoMethod.c_str(),
                                       m.metallicMethod.c_str());
                }
                ImGui::EndTabItem();
            }
            if (tab("Palette", 2)) {
                if (ImGui::BeginCombo("Technical palette preset", "Custom / imported")) {
                    for (const auto *name :
                         {"monochrome", "8bit-inspired", "16bit-inspired", "32bit-inspired", "hd"})
                        if (ImGui::Selectable(name)) {
                            options_.palette = art::palettePreset(name);
                            options_.paletteLimit = unsigned(options_.palette.size());
                            if (!options_.palette.empty()) {
                                auto text = art::paletteJson(options_.palette);
                                std::fill(paletteEditor_.begin(), paletteEditor_.end(), 0);
                                std::copy(text.begin(), text.end(), paletteEditor_.begin());
                            }
                        }
                    ImGui::EndCombo();
                }
                ImGui::TextWrapped("Technical art presets; not exact console hardware color restrictions.");
                ImGui::InputTextMultiline("Palette JSON", paletteEditor_.data(), paletteEditor_.size(),
                                          {-1, 150});
                if (ImGui::Button("Use approved palette")) {
                    options_.palette = art::parsePalette(paletteEditor_.data());
                    options_.paletteLimit = unsigned(options_.palette.size());
                }
                ImGui::SameLine();
                if (ImGui::Button("Clear palette"))
                    options_.palette.clear();
                if (ImGui::Button("Extract dominant palette") && runtime.active()) {
                    auto found = runtime.active()->profile().assets.find(asset_);
                    demand(found != runtime.active()->profile().assets.end(), "select an image");
                    auto colors = art::dominantPalette(found->second->image,
                                                       options_.paletteLimit ? options_.paletteLimit : 16);
                    const auto text = art::paletteJson(colors);
                    std::fill(paletteEditor_.begin(), paletteEditor_.end(), 0);
                    std::copy(text.begin(), text.end(), paletteEditor_.begin());
                }
                ImGui::InputText("Palette / style file", path_.data(), path_.size());
                if (ImGui::Button("Import palette")) {
                    auto p = art::parsePalette(read(utf8(path_.data()), 16384));
                    auto text = art::paletteJson(p);
                    std::fill(paletteEditor_.begin(), paletteEditor_.end(), 0);
                    std::copy(text.begin(), text.end(), paletteEditor_.begin());
                    options_.palette = std::move(p);
                }
                ImGui::SameLine();
                if (ImGui::Button("Save palette copy")) {
                    demand(std::regex_match(std::string(saveId_.data()),
                                            std::regex("[A-Za-z0-9][A-Za-z0-9_.-]{0,63}")) &&
                               std::string(saveId_.data()) != "." && std::string(saveId_.data()) != "..",
                           "copy identifier");
                    const auto p = root_ / "generated/art/palettes";
                    std::filesystem::create_directories(p);
                    writeNew(p / (std::string(saveId_.data()) + ".json"),
                             art::paletteJson(art::parsePalette(paletteEditor_.data())));
                }
                ImGui::EndTabItem();
            }
            if (tab("Styles", 3)) {
                if (ImGui::BeginCombo("Preset", userOverride_ ? controller_.style().id.c_str()
                                                              : "Follow visual profile")) {
                    for (auto id : art::presetNames())
                        if (ImGui::Selectable(std::string(id).c_str())) {
                            art::Profile p;
                            p.preset = id;
                            edit(art::profileJson(p));
                            choose(std::make_shared<const art::Profile>(p));
                        }
                    ImGui::EndCombo();
                }
                ImGui::InputTextMultiline("Art policy JSON", editor_.data(), editor_.size(), {-1, 250});
                auto draft = art::parseProfile(editor_.data());
                auto grade = draft->game.grade.value_or(art::Grade{});
                bool changed = false;
                changed |= ImGui::SliderFloat("Scene exposure", &grade.exposure, .01F, 5);
                changed |= ImGui::SliderFloat("Scene contrast", &grade.contrast, 0, 3);
                changed |= ImGui::SliderFloat("Scene saturation", &grade.saturation, 0, 3);
                changed |= ImGui::SliderFloat("White balance", &grade.temperature, -1, 1);
                changed |= ImGui::ColorEdit3("Grade tint", &grade.tint.x);
                changed |= ImGui::SliderFloat3("Lift", &grade.lift.x, -1, 1);
                changed |= ImGui::SliderFloat3("Gamma", &grade.gamma.x, .1F, 4);
                changed |= ImGui::SliderFloat3("Gain", &grade.gain.x, 0, 4);
                bool videoGrade = draft->game.videoGrade.has_value();
                changed |= ImGui::Checkbox("Explicitly grade decoded video", &videoGrade);
                if (changed) {
                    auto copy = *draft;
                    copy.game.grade = grade;
                    if (videoGrade)
                        copy.game.videoGrade = grade;
                    else
                        copy.game.videoGrade.reset();
                    edit(art::profileJson(copy));
                }
                if (ImGui::Button("Validate and preview"))
                    choose(art::parseProfile(editor_.data()));
                ImGui::SameLine();
                if (ImGui::Button("Revert"))
                    revert();
                ImGui::SameLine();
                if (ImGui::Button("Follow visual profile"))
                    followProfile();
                ImGui::InputText("Copy ID", saveId_.data(), saveId_.size());
                if (ImGui::Button("Save private style copy"))
                    message_ = saveStyle(saveId_.data()).filename().string();
                ImGui::SameLine();
                if (ImGui::Button("Load style"))
                    loadStyle(utf8(path_.data()));
                if (ImGui::Button("Save private visual-profile revision"))
                    message_ = "Validated private checkout: " +
                               saveRevision(runtime, saveId_.data()).filename().string();
                ImGui::TextWrapped(
                    "Precedence: asset > scene > game > reusable preset > compatible defaults. Grade blocks "
                    "replace as a whole. Scene fields come from existing verified observation context. "
                    "Explicit processing never changes gameplay bounds.");
                ImGui::EndTabItem();
            }
            if (tab("Consistency", 4)) {
                if (ImGui::Button("Analyze registered assets"))
                    analyze(runtime, scene);
                for (std::size_t i = 0; i < findings_.size(); ++i) {
                    auto &f = findings_[i];
                    ScopedId scope{int(i)};
                    ImGui::TextWrapped("%s / %s: %s%s", f.asset.c_str(), f.code.c_str(), f.evidence.c_str(),
                                       f.approvedException ? " (approved)" : "");
                    ImGui::TextWrapped("%s", f.suggestion.c_str());
                    ImGui::Text("Scene %s / category %s / severity %s", f.scene.c_str(), f.category.c_str(),
                                f.severity == art::Severity::error ? "error" :
                                f.severity == art::Severity::warning ? "warning" : "information");
                    if (ImGui::Button("Approve intentional difference")) {
                        approveFinding(i, "Explicitly approved in Art Direction workspace");
                    }
                    ImGui::SameLine();
                    if (ImGui::Button("Select asset for correction"))
                        asset_ = f.asset;
                    if (f.automatic && !f.approvedException &&
                        ImGui::Button("Prepare non-destructive correction")) {
                        correctFinding(runtime, i);
                    }
                }
                ImGui::TextWrapped("Findings are visual heuristics. Approval does not change asset bytes or "
                                   "verification status.");
                ImGui::EndTabItem();
            }
        } catch (const std::exception &e) {
            message_ = e.what();
            failed_ = true; // Balance the current tab even on a rejected edit.
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
    if (worker_.valid() || batchWorker_.valid())
        ImGui::ProgressBar(progress_.load(), {-1, 0}, "Preparing off the gameplay thread");
    ImGui::Text("Batch %u processed / %u cached; %.3f ms; %llu bytes", batch_.processed, batch_.cacheHits,
                batch_.milliseconds, static_cast<unsigned long long>(batch_.generatedBytes));
    const auto stats = renderer_.resourceStatistics();
    ImGui::Text("Style application %.4f ms; GPU %.4f ms; textures %u / %llu bytes",
                renderer_.renderTimings().artDirection, renderer_.gpuFrameMilliseconds().value_or(-1),
                stats.textures, static_cast<unsigned long long>(stats.textureBytes));
}
} // namespace mrr
