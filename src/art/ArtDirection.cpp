// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/ArtDirection.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <stdexcept>

namespace mrr::art {
const std::array<std::string_view, 7> &presetNames() {
    static const std::array<std::string_view, 7> names{"original",        "classic-pixel", "enhanced-pixel",
                                                       "hand-painted-2d", "stylized-3d",   "modern-3d",
                                                       "retro-3d"};
    return names;
}
std::string_view categoryName(Category c) {
    constexpr std::array<std::string_view, 14> names{
        "character",  "enemy", "weapon",   "prop", "architecture", "ground",    "water",
        "vegetation", "sky",   "particle", "ui",   "text",         "cinematic", "unknown"};
    if (unsigned(c) >= names.size())
        throw std::runtime_error("Invalid art category");
    return names[unsigned(c)];
}
Style preset(std::string_view id) {
    if (std::find(presetNames().begin(), presetNames().end(), id) == presetNames().end())
        throw std::runtime_error("Unknown art preset");
    Style s;
    s.id = id;
    s.pixelWidth = s.pixelHeight = 0; // Inherit the existing logical viewport unless explicitly overridden.
    if (id == "original") {
        s.roughness = s.metallic = s.normalStrength = s.emissionLimit = -1;
        return s;
    }
    s.applyMaterials = s.applyFilter = s.gradeEnabled = true;
    if (id == "classic-pixel" || id == "enhanced-pixel" || id == "retro-3d") {
        s.pixelGrid = true;
        s.paletteLimit = id == "classic-pixel" ? 16 : id == "retro-3d" ? 32 : 64;
        s.outlines = id == "classic-pixel";
        s.texture.resample = Resample::nearest;
        s.texture.paletteLimit = s.paletteLimit;
        s.texture.outline = s.outlines;
        s.roughness = .85F;
        s.grade.saturation = .9F;
    } else {
        s.filter = SpriteFilter::linear;
        s.texture.resample = Resample::bicubic;
        s.roughness = id == "hand-painted-2d" ? .85F : id == "stylized-3d" ? .65F : .5F;
        s.grade.toneMap = ToneMap::filmic;
    }
    // These policies do not synthesize artwork, geometry, affine UVs, or outlines at runtime.
    return s;
}
Style applyPatch(Style s, const Patch &p) {
    if (p.roughness || p.metallic || p.normalStrength || p.emissionLimit)
        s.applyMaterials = true;
    if (p.filter)
        s.applyFilter = true;
    if (p.grade) {
        s.grade = *p.grade;
        s.gradeEnabled = true;
    }
    if (p.videoGrade)
        s.videoGrade = p.videoGrade;
#define APPLY(field)                                                                                         \
    if (p.field)                                                                                             \
    s.field = *p.field
    APPLY(filter);
    APPLY(pixelGrid);
    APPLY(applyMaterials);
    APPLY(applyFilter);
    APPLY(styleUi);
    APPLY(outlines);
    APPLY(pixelWidth);
    APPLY(pixelHeight);
    APPLY(paletteLimit);
    APPLY(roughness);
    APPLY(metallic);
    APPLY(normalStrength);
    APPLY(emissionLimit);
    APPLY(palette);
    APPLY(texture);
    APPLY(maps);
#undef APPLY
    if (p.palette)
        s.texture.palette = *p.palette;
    if (p.paletteLimit)
        s.texture.paletteLimit = *p.paletteLimit;
    return s;
}
namespace {
float blend(float a, float b, float t) { return a + (b - a) * t; }
Vec3 blend(Vec3 a, Vec3 b, float t) { return {blend(a.x, b.x, t), blend(a.y, b.y, t), blend(a.z, b.z, t)}; }
Style interpolate(const Style &a, const Style &b, float t) {
    Style s = t < 1 ? a : b;
    s.grade.exposure = blend(a.grade.exposure, b.grade.exposure, t);
    s.grade.contrast = blend(a.grade.contrast, b.grade.contrast, t);
    s.grade.saturation = blend(a.grade.saturation, b.grade.saturation, t);
    s.grade.temperature = blend(a.grade.temperature, b.grade.temperature, t);
    s.grade.tint = blend(a.grade.tint, b.grade.tint, t);
    s.grade.lift = blend(a.grade.lift, b.grade.lift, t);
    s.grade.gamma = blend(a.grade.gamma, b.grade.gamma, t);
    s.grade.gain = blend(a.grade.gain, b.grade.gain, t);
    auto material = [&](float from, float to) {
        return from < 0 || to < 0 ? (t < 1 ? from : to) : blend(from, to, t);
    };
    s.roughness = material(a.roughness, b.roughness);
    s.metallic = material(a.metallic, b.metallic);
    s.normalStrength = material(a.normalStrength, b.normalStrength);
    s.emissionLimit = material(a.emissionLimit, b.emissionLimit);
    if (a.videoGrade || b.videoGrade) {
        const auto from = a.videoGrade.value_or(Grade{}), to = b.videoGrade.value_or(Grade{});
        Grade g = t < 1 ? from : to;
        g.exposure = blend(from.exposure, to.exposure, t);
        g.contrast = blend(from.contrast, to.contrast, t);
        g.saturation = blend(from.saturation, to.saturation, t);
        g.temperature = blend(from.temperature, to.temperature, t);
        g.tint = blend(from.tint, to.tint, t);
        g.lift = blend(from.lift, to.lift, t);
        g.gamma = blend(from.gamma, to.gamma, t);
        g.gain = blend(from.gain, to.gain, t);
        s.videoGrade = g;
        if (t >= 1 && !b.videoGrade)
            s.videoGrade.reset();
    }
    return s;
}
bool matches(const ScenePolicy &r, const Context &c) {
    if (!c.source.sourceAvailable)
        return false;
    if (!r.scene.empty() && (!c.source.sceneId || *c.source.sceneId != r.scene))
        return false;
    if (!r.environmentState.empty() && r.environmentState != c.environmentState)
        return false;
    if (r.cinematicOnly && !c.cinematic)
        return false;
    for (const auto &q : r.conditions) {
        const auto found = c.source.values.find(q.field);
        if (found == c.source.values.end() || !found->second.value ||
            found->second.confidence < q.minimumConfidence || *found->second.value < q.minimum ||
            *found->second.value > q.maximum)
            return false;
    }
    if (r.region) {
        const auto &pos = r.region->target == "camera" ? c.source.camera : c.source.player;
        if (!c.source.worldAvailable || !pos ||
            c.source.positionConfidence < environment::Confidence::authored || !r.region->contains(*pos))
            return false;
    }
    return true;
}
} // namespace
Selection resolve(const Profile &p, const Context &c) {
    Selection out;
    out.style = applyPatch(preset(p.preset), p.game);
    out.rule = "game";
    const ScenePolicy *chosen{};
    bool conflict{};
    for (const auto &r : p.scenes)
        if (matches(r, c)) {
            if (!chosen || r.priority > chosen->priority) {
                chosen = &r;
                conflict = false;
            } else if (r.priority == chosen->priority) {
                conflict = true;
            }
        }
    if (conflict) {
        out.diagnostic = "Equal-priority scene policies conflict; using game defaults";
        return out;
    }
    if (chosen) {
        out.style = applyPatch(out.style, chosen->override);
        out.rule = chosen->id;
        out.duration = chosen->transitionSeconds;
        out.confirmations = chosen->confirmationFrames;
    }
    return out;
}
void Controller::activate(std::shared_ptr<const Profile> p) {
    profile_ = std::move(p);
    reset();
}
void Controller::reset() {
    current_ = profile_ ? applyPatch(preset(profile_->preset), profile_->game) : preset("original");
    from_ = target_ = current_;
    active_ = "game";
    pending_.clear();
    frame_.reset();
    confirmations_ = 0;
    transition_ = 1;
    diagnostic_.clear();
    duration_ = 0;
}
const Style &Controller::advance(const Context &c) {
    const auto begin = std::chrono::steady_clock::now();
    if (!profile_)
        return current_;
    if (!c.source.rateNumerator || !c.source.rateDenominator)
        throw std::runtime_error("Art source clock invalid");
    const double now =
        c.sourceSeconds.value_or(double(c.source.frame) * c.source.rateDenominator / c.source.rateNumerator);
    if (!std::isfinite(now) || now < 0)
        throw std::runtime_error("Art source time invalid");
    if (frame_ && (c.source.generation != generation_ || c.source.frame < *frame_)) {
        reset();
    }
    if (c.source.paused || frame_ == c.source.frame)
        return current_;
    auto selected = resolve(*profile_, c);
    diagnostic_ = selected.diagnostic;
    if (pending_ != selected.rule) {
        pending_ = selected.rule;
        confirmations_ = 0;
    }
    ++confirmations_;
    if (selected.rule != active_ && confirmations_ >= selected.confirmations) {
        from_ = current_;
        target_ = selected.style;
        start_ = now;
        duration_ = selected.duration;
        active_ = selected.rule;
        transition_ = 0;
    }
    transition_ = duration_ > 0 ? std::clamp((now - start_) / duration_, 0., 1.) : 1;
    const float t = float(transition_ * transition_ * (3 - 2 * transition_));
    current_ = interpolate(from_, target_, t);
    frame_ = c.source.frame;
    generation_ = c.source.generation;
    evaluationMs_ =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count();
    return current_;
}
Style Controller::forAsset(std::string_view id) const {
    if (!profile_)
        return current_;
    const auto found = profile_->assets.find(id);
    return found == profile_->assets.end() ? current_
           : found->second.excluded        ? preset("original")
                                           : applyPatch(current_, found->second.override);
}
void applyGrade(GraphicsSettings &s, const Grade &g) {
    s.exposure *= g.exposure;
    s.contrast *= g.contrast;
    s.saturation *= g.saturation;
    s.tint = {s.tint.x * g.tint.x * (1 + g.temperature * .1F), s.tint.y * g.tint.y,
              s.tint.z * g.tint.z * (1 - g.temperature * .1F)};
    s.gradeLift = g.lift;
    s.gradeGamma = g.gamma;
    s.gradeGain = g.gain;
    if (g.toneMap != ToneMap::none)
        s.toneMap = g.toneMap;
    // Existing environment grades compose first. Keep the existing graphics contract bounded.
    s.exposure = std::clamp(s.exposure, .01F, 20.F);
    s.contrast = std::clamp(s.contrast, 0.F, 3.F);
    s.saturation = std::clamp(s.saturation, 0.F, 3.F);
    s.tint = {std::clamp(s.tint.x, 0.F, 8.F), std::clamp(s.tint.y, 0.F, 8.F), std::clamp(s.tint.z, 0.F, 8.F)};
}
Vec3 gradeColor(Vec3 c, const Grade &g) {
    auto tone = [&](float v) {
        v *= g.exposure;
        if (g.toneMap == ToneMap::reinhard)
            v = v / (1 + v);
        if (g.toneMap == ToneMap::filmic)
            v = std::clamp((v * (2.51F * v + .03F)) / (v * (2.43F * v + .59F) + .14F), 0.F, 1.F);
        return v;
    };
    c = {tone(c.x), tone(c.y), tone(c.z)};
    const float lum = c.x * .2126F + c.y * .7152F + c.z * .0722F;
    auto channel = [&](float v, float tint, float lift, float gamma, float gain) {
        v = lum + (v - lum) * g.saturation;
        v = std::max(0.F, (v - .18F) * g.contrast + .18F) * tint;
        return std::pow(std::max(0.F, v + lift), 1 / gamma) * gain;
    };
    return {channel(c.x, g.tint.x * (1 + g.temperature * .1F), g.lift.x, g.gamma.x, g.gain.x),
            channel(c.y, g.tint.y, g.lift.y, g.gamma.y, g.gain.y),
            channel(c.z, g.tint.z * (1 - g.temperature * .1F), g.lift.z, g.gamma.z, g.gain.z)};
}
void applyMaterial(Material &m, const Style &s) {
    if (s.applyFilter)
        m.filter = s.filter;
    if (s.applyMaterials) {
        if (s.roughness >= 0)
            m.roughness = s.roughness;
        if (s.metallic >= 0)
            m.metallic = s.metallic;
        if (s.normalStrength >= 0)
            m.normalScale = s.normalStrength;
        if (s.emissionLimit >= 0)
            m.emission = std::min(m.emission, s.emissionLimit);
    }
}
void applyStyle(RenderScene &scene, const Style &s, bool allowUi) {
    if (s.id == "original" && !s.gradeEnabled && !s.applyMaterials && !s.applyFilter && !s.pixelGrid &&
        s.palette.empty() && !s.paletteLimit && !s.styleUi && !s.videoGrade)
        return;
    if (s.videoGrade && scene.cinematic)
        scene.cinematic->artGrade = s.videoGrade;
    for (auto &m : scene.meshes)
        applyMaterial(m.material, s);
    for (auto *list : {&scene.sprites, &scene.backgrounds})
        for (auto &sprite : *list)
            if (s.applyFilter)
                sprite.style.filter = s.filter;
    if (s.pixelGrid) {
        scene.pixels.snapScreenSprites = true;
        scene.pixels.integerScale = true;
        if (s.pixelWidth)
            scene.pixels.width = s.pixelWidth;
        if (s.pixelHeight)
            scene.pixels.height = s.pixelHeight;
        scene.pixels.lowResolution = true;
    }
    if (s.gradeEnabled) {
        scene.graphics.enabled = true;
        applyGrade(scene.graphics, s.grade);
    }
    if (!s.palette.empty() || s.paletteLimit) {
        auto palette = s.palette;
        if (palette.empty()) {
            if (s.paletteLimit == 4)
                palette = palettePreset("monochrome");
            else if (s.paletteLimit == 16)
                palette = palettePreset("8bit-inspired");
            else if (s.paletteLimit == 32)
                palette = palettePreset("16bit-inspired");
            else if (s.paletteLimit == 64)
                palette = palettePreset("32bit-inspired");
            else
                for (unsigned i = 0; i < s.paletteLimit; ++i) {
                    const auto v = std::uint8_t(s.paletteLimit > 1 ? i * 255 / (s.paletteLimit - 1) : 0);
                    palette.push_back({v, v, v});
                }
        }
        scene.graphics.enabled = true;
        scene.graphics.gradePalette.clear();
        auto linear = [](float v) {
            return v <= .04045F ? v / 12.92F : std::pow((v + .055F) / 1.055F, 2.4F);
        };
        for (auto c : palette)
            scene.graphics.gradePalette.push_back(
                {linear(c[0] / 255.F), linear(c[1] / 255.F), linear(c[2] / 255.F)});
    }
    // UI stays in the existing final composition pass. Pixelating readable text needs opt-in.
    if (allowUi && s.styleUi && scene.ui && scene.ui->profile) {
        auto ui = std::make_shared<UIPresentation>(*scene.ui);
        auto policy = std::make_shared<UIProfile>(*ui->profile);
        for (auto &b : policy->bindings) {
            if (b.kind == UIKind::text)
                continue; // readability and authored fonts retain their existing policy
            b.color[0] *= s.grade.tint.x;
            b.color[1] *= s.grade.tint.y;
            b.color[2] *= s.grade.tint.z;
            if (s.applyFilter)
                b.filter = s.filter;
        }
        ui->profile = std::move(policy);
        scene.ui = std::move(ui);
    }
}
void applyPresentation(RenderScene &scene) {
    if (!scene.art)
        return;
    if (scene.sourceView && scene.sourceView->mode == SourceViewMode::original) {
        if (scene.art->global.videoGrade && scene.cinematic)
            scene.cinematic->artGrade = scene.art->global.videoGrade;
        scene.art.reset();
        return;
    }
    const auto &p = *scene.art;
    // Material/filter exceptions select from the original scene values, before the
    // global policy. Thus an excluded authored asset keeps its precise values.
    for (auto &m : scene.meshes) {
        const auto t = p.textures.find(m.material.texture), mesh = p.meshes.find(m.mesh);
        const auto asset = p.assets.find(m.artAsset);
        applyMaterial(m.material, asset != p.assets.end()  ? asset->second
                                  : mesh != p.meshes.end() ? mesh->second
                                  : t != p.textures.end()  ? t->second
                                                           : p.global);
    }
    for (auto *list : {&scene.sprites, &scene.backgrounds})
        for (auto &s : *list) {
            auto t = p.textures.find(s.texture);
            auto asset = p.assets.find(s.artAsset);
            const auto &policy = asset != p.assets.end() ? asset->second
                                 : t == p.textures.end() ? p.global
                                                         : t->second;
            if (policy.applyFilter)
                s.style.filter = policy.filter;
        }
    auto global = p.global;
    global.applyMaterials = global.applyFilter = false;
    applyStyle(scene, global, true);
    scene.art.reset();
}
} // namespace mrr::art
