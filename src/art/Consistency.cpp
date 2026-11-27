// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/ArtDirection.hpp>
#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>

namespace mrr::art {
std::vector<Finding> analyze(std::span<const AssetObservation> assets, const Profile &profile,
                             const Style &global) {
    if (assets.size() > 512)
        throw std::runtime_error("Art analysis asset budget");
    std::vector<Finding> out;
    std::map<Category, std::vector<unsigned>> extents;
    for (const auto &a : assets)
        if (a.image) {
            validateImage(*a.image);
            extents[a.classification.category].push_back(std::max(a.image->width, a.image->height));
        }
    for (auto &[category, values] : extents) {
        (void)category;
        std::sort(values.begin(), values.end());
    }
    for (const auto &a : assets) {
        auto found = profile.assets.find(a.id);
        const AssetPolicy *p = found == profile.assets.end() ? nullptr : &found->second;
        if (p && p->excluded)
            continue;
        const auto s = p ? applyPatch(global, p->override) : global;
        const auto &classification = p ? p->classification : a.classification;
        auto add = [&](std::string code, std::string evidence, std::string suggestion,
                       Severity severity = Severity::warning, bool automatic = false) {
            const bool exception = p && p->exceptions.contains(code);
            out.push_back({a.id, a.scene, s.id, std::string(categoryName(classification.category)),
                           std::move(code), std::move(evidence),
                           exception ? "Approved: " + p->exceptionReason : std::move(suggestion), severity,
                           environment::Confidence::inferred, automatic, exception});
        };
        if (classification.category == Category::unknown)
            add("unknown-classification", "No reviewed presentation category",
                "Retain safe defaults; classify manually before category-specific processing",
                Severity::information);
        if (s.applyFilter && a.filter != s.filter)
            add("filter-mismatch", "Asset sampler differs from selected style",
                "Apply an explicit sampler override", Severity::warning, true);
        if (s.applyMaterials && s.roughness >= 0 && (std::abs(a.roughness - s.roughness) > .25F))
            add("roughness-mismatch",
                "Roughness " + std::to_string(a.roughness) + " vs style " + std::to_string(s.roughness),
                "Review material category or approve intentional contrast");
        if (s.applyMaterials && s.metallic >= 0 && std::abs(a.metallic - s.metallic) > .25F)
            add("metallic-conflict", "Authored metallic value differs from style",
                "Review material evidence; gray pixels do not establish metal");
        if (s.normalStrength >= 0 && a.normalStrength > s.normalStrength * 2)
            add("normal-strength", "Normal intensity exceeds style reference",
                "Review under neutral lighting");
        if (s.emissionLimit >= 0 && a.emission > s.emissionLimit)
            add("emission-range", "Emission exceeds authored style limit",
                "Review scene lighting and authored emission");
        if (s.pixelGrid && a.logicalPixels > 0 && std::abs(a.logicalPixels - (p ? p->logicalPixels : 1)) > .01F)
            add("logical-pixel-size", "Logical sprite pixel scale differs from policy",
                "Review display dimensions; preserve explicit anchors and oversized bounds");
        if (p && p->expectedTexelsPerUnit > 0 && a.texelsPerUnit > 0 &&
            std::abs(std::log2(a.texelsPerUnit / p->expectedTexelsPerUnit)) > 1)
            add("texel-density", "Measured density differs by more than one octave",
                "Review scene scale under a fixed camera");
        if (a.outlinePixels > 1 && !s.outlines)
            add("outline-policy", "Asset has an authored outline while style requests none",
                "Approve the intentional outline or prepare a derivative");
        if (s.applyMaterials && !a.hasOrm)
            add("missing-material-map", "No ORM map; existing constant material fallback remains active",
                "Author a mask or retain the reviewed constant", Severity::information);
        if (a.dataMap && !a.linearData)
            add("data-color-space", "Material data map is marked sRGB", "Use linear texture interpretation",
                Severity::error);
        if (!a.image)
            continue;
        const auto &im = *a.image;
        const auto &sizes = extents.at(a.classification.category);
        const auto median = sizes[sizes.size() / 2];
        if (sizes.size() > 1 &&
            (std::max(im.width, im.height) > median * 4ULL || std::max(im.width, im.height) * 4ULL < median))
            add("texture-resolution", "Texture extent differs by more than 4x from its category median",
                "Review intentional resolution differences; resize non-destructively");
        const auto histogram = colors(im);
        if (s.paletteLimit && histogram.size() > s.paletteLimit)
            add("palette-limit",
                std::to_string(histogram.size()) + " visible colors vs " + std::to_string(s.paletteLimit),
                "Prepare a palette-constrained derivative", Severity::warning, true);
        if (!s.palette.empty() && std::any_of(histogram.begin(), histogram.end(), [&](const auto &c) {
                return std::find(s.palette.begin(), s.palette.end(), c.color) == s.palette.end();
            }))
            add("palette-mismatch", "Visible colors occur outside approved palette",
                "Remap to the shared approved palette", Severity::warning, true);
        double brightness{}, saturation{}, count{};
        std::size_t transparentRgb{};
        for (std::size_t i = 0; i < im.rgba.size(); i += 4) {
            if (!im.rgba[i + 3]) {
                transparentRgb += im.rgba[i] || im.rgba[i + 1] || im.rgba[i + 2];
                continue;
            }
            const auto low = std::min({im.rgba[i], im.rgba[i + 1], im.rgba[i + 2]}),
                       high = std::max({im.rgba[i], im.rgba[i + 1], im.rgba[i + 2]});
            brightness += (im.rgba[i] * .2126 + im.rgba[i + 1] * .7152 + im.rgba[i + 2] * .0722) / 255;
            saturation += high ? double(high - low) / high : 0;
            ++count;
        }
        if (count && brightness / count > .95)
            add("brightness-outlier", "Mean encoded brightness exceeds .95",
                "Review intentional highlights under the neutral preview");
        if (count && saturation / count > .9 && s.grade.saturation < 1)
            add("saturation-outlier", "High encoded saturation conflicts with a muted style",
                "Review intentional accent colors");
        if (transparentRgb && a.filter == SpriteFilter::linear)
            add("alpha-edge-risk", std::to_string(transparentRgb) + " transparent pixels carry RGB",
                "Use alpha-weighted processing; inspect runtime filtering halos");
    }
    return out;
}
std::string findingsJson(std::span<const Finding> findings) {
    nlohmann::json j = {{"type", "mrr-art-consistency"},
                        {"version", 1},
                        {"heuristic", true},
                        {"findings", nlohmann::json::array()}};
    for (const auto &f : findings)
        j["findings"].push_back({{"asset", f.asset},
                                 {"scene", f.scene},
                                 {"style", f.style},
                                 {"category", f.category},
                                 {"code", f.code},
                                 {"evidence", f.evidence},
                                 {"suggestion", f.suggestion},
                                 {"severity", unsigned(f.severity)},
                                 {"confidence", unsigned(f.confidence)},
                                 {"automatic", f.automatic},
                                 {"approvedException", f.approvedException}});
    return j.dump(2);
}
} // namespace mrr::art
