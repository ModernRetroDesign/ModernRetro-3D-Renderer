// SPDX-License-Identifier: MIT
// Explicit owned-disc diagnostic using the ordinary session scene and Vulkan path.
#include "ProgressAcceptance.hpp"
#include <ModernRetro3dRenderer/DiscGameSet.hpp>
#include <ModernRetro3dRenderer/RemasterProject.hpp>
#ifdef MRR_HAS_ARES
#include "AresAdapter.hpp"
#endif
#include <SDL3/SDL.h>
#include <algorithm>
#include <fstream>

namespace mrr {
int discPresentationAcceptance(ICartridgeBackend &core, IRenderer &renderer,
                               const std::filesystem::path &report,
                               const std::function<void(InputState)> &tick,
                               const std::function<const RenderScene &()> &scene) {
#ifndef MRR_HAS_ARES
    throw std::runtime_error("Disc publication diagnostics need the optional ares bridge");
#else
    auto need = [](bool ok, std::string_view why) {
        if (!ok)
            throw std::runtime_error(std::string(why));
    };
    auto *native = dynamic_cast<AresAdapter *>(&core);
    auto *disc = dynamic_cast<media::IGameDiscMedia *>(&core);
    need(native && disc && core.systemInformation().systemId == "ps1", "PS1 disc diagnostic only");
    need(!report.empty() && !std::filesystem::exists(report), "New private report required");
    need(disc->discStatus().gameSet && disc->discStatus().gameSet->discs.size() == 2,
         "Owned two-disc set required");
    need(native->observePresentation(true), "Optional publication observer unavailable");
    std::filesystem::create_directories(report.parent_path());
    auto hash = [](std::span<const std::uint8_t> b) { return *cartridgeSha256(b); };
    auto image = [&](std::string name, unsigned w, unsigned h, std::span<const std::uint8_t> b) {
        const auto path = report.parent_path() / name;
        need(!std::filesystem::exists(path), "Image already exists");
        std::ofstream f(path, std::ios::binary);
        f << "P6\n" << w << ' ' << h << "\n255\n";
        for (size_t n = 0; n + 3 < b.size(); n += 4)
            f.write(reinterpret_cast<const char *>(b.data() + n), 3);
        need(bool(f), "Private image write failed");
    };
    std::array<unsigned, 16> data{};
    auto observe = [&] {
        std::array<std::byte, 64> b{};
        need(core.readMemory("cpu-ram", 0x1000, b) == EmulatorResult<>{}, "Telemetry read");
        data = {};
        for (unsigned i = 0; i < 16; ++i)
            for (unsigned j = 0; j < 4; ++j)
                data[i] |= std::to_integer<unsigned>(b[i * 4 + j]) << (8 * j);
    };
    unsigned steps{};
    project::Json stages = project::Json::array();
    auto step = [&](InputState input) {
        tick(input);
        ++steps;
        observe();
    };
    auto capture = [&](std::string_view label) {
        // Borrow the real session scene. Do not upload or replace its native texture.
        const auto &input = scene();
        need(input.sourceView && input.originalFrame, "Original scene input missing");
        need(input.sourceView->mode == SourceViewMode::original, "Diagnostic requires original view");
        const auto v = std::get<VideoFrame>(core.videoFrame());
        const auto p = std::get<MrrAresPresentationInfo>(native->presentationObservation());
        const auto words = std::get<std::vector<uint32_t>>(native->upstreamVideoObservation());
        std::vector<std::uint8_t> raw(size_t(p.width) * p.height * 4);
        need(words.size() == size_t(p.sourceWidth) * p.sourceHeight && p.width && p.height,
             "Native callback missing");
        for (unsigned y = 0; y < p.height; ++y)
            for (unsigned x = 0; x < p.width; ++x) {
                auto c = words[size_t(p.top + y * p.strideY) * p.sourceWidth + p.left + x * p.strideX];
                auto at = (size_t(y) * p.width + x) * 4;
                raw[at] = c >> 16;
                raw[at + 1] = c >> 8;
                raw[at + 2] = c;
                raw[at + 3] = 255;
            }
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
        }
        RgbaImage out;
        need(renderer.render(input, {}, &out), "Vulkan presentation deferred");
        const PixelSettings display{v.width, v.height, false, true, true};
        const auto viewport = pixelViewport(display, out.width, out.height);
        size_t checked{}, different{};
        project::Json first = nullptr;
        for (unsigned y = 0; y < out.height; ++y)
            for (unsigned x = 0; x < out.width; ++x) {
                const double u = (x + .5 - viewport.x) / viewport.width,
                             w = (y + .5 - viewport.y) / viewport.height;
                if (u < 0 || u >= 1 || w < 0 || w >= 1)
                    continue;
                const auto sx = std::min(v.width - 1, unsigned(u * v.width)),
                           sy = std::min(v.height - 1, unsigned(w * v.height));
                const auto src = (size_t(sy) * v.width + sx) * 4, dst = (size_t(y) * out.width + x) * 4;
                ++checked;
                bool equal = true;
                for (unsigned c = 0; c < 4; ++c)
                    equal &= out.rgba[dst + c] == std::to_integer<unsigned>(v.rgba8[src + c]);
                if (!equal) {
                    ++different;
                    if (first.is_null())
                        first = {{"output", {x, y}}, {"native", {sx, sy}}};
                }
            }
        bool counter = v.width == 320 && v.height == 240;
        if (counter)
            for (unsigned b = 0; b < 8; ++b) {
                auto at = (80 * v.width + 28 + 36 * b) * 4;
                unsigned sum{};
                for (unsigned c = 0; c < 3; ++c)
                    sum += std::to_integer<unsigned>(v.rgba8[at + c]);
                counter &= (sum > 500) == bool(data[3] & (1U << b));
            }
        project::Json row = {
            {"stage", label},
            {"steps", steps},
            {"telemetry", data},
            {"nativeRuns", p.runs},
            {"nativePublications", p.publications},
            {"publicationRun", p.publicationRun},
            {"nativeVideoHostNs", p.videoHostNanoseconds},
            {"snapshotHostNs", p.snapshotHostNanoseconds},
            {"boundaryFlags", p.boundaryFlags},
            {"adapterFrame", v.frame},
            {"adapterBoundary", unsigned(v.boundary)},
            {"gpuFields", std::vector<unsigned>(p.device, p.device + 24)},
            {"nativeEqualsAdapter",
             p.width == v.width && p.height == v.height &&
                 std::equal(raw.begin(), raw.end(), reinterpret_cast<const uint8_t *>(v.rgba8.data()),
                            reinterpret_cast<const uint8_t *>(v.rgba8.data() + v.rgba8.size()))},
            {"nativeCounterPixelsVerified", counter},
            {"nativeRgbaSha256", hash(raw)},
            {"sceneTexture", input.sourceView->texture},
            {"sceneDimensions", {input.sourceView->width, input.sourceView->height}},
            {"vulkanDimensions", {out.width, out.height}},
            {"viewport", {viewport.x, viewport.y, viewport.width, viewport.height}},
            {"comparedPixels", checked},
            {"vulkanPixelDifferences", different},
            {"firstVulkanDifference", first}};
        stages.push_back(row);
        project::atomicJson(
            report.parent_path(), report.filename().generic_string(),
            {{"format", "mrr-m265-disc-presentation"}, {"stages", stages}, {"nativeStateCalls", 0}});
        image(std::to_string(stages.size()) + ".native.ppm", p.width, p.height, raw);
        image(std::to_string(stages.size()) + ".vulkan.ppm", out.width, out.height, out.rgba);
    };
    for (unsigned n = 0; n < 2400 && data[0] != 0x4436324d; ++n)
        step({});
    need(data[0] == 0x4436324d, "Original owned-disc program did not boot");
    for (unsigned n = 0; n < 12; ++n)
        step({});
    capture("original-boot");
    for (unsigned press = 0; press < 3; ++press) {
        for (unsigned n = 0; n < 18; ++n)
            step({.primary = true});
        for (unsigned n = 0; n < 6; ++n)
            step({});
    }
    auto read = [&](unsigned expected) {
        const auto before = data[11];
        for (unsigned n = 0; n < 300; ++n) {
            step({.start = true});
            if (data[12] || data[11] > before)
                break;
        }
        for (unsigned n = 0; n < 4; ++n)
            step({});
        need(data[10] == expected && data[11] > before && !data[12], "Native sector marker failed");
    };
    read(1);
    capture("before-any-tray-change");
    need(data[3] == 3 && !data[6], "Original card progress failed");
    for (unsigned index : {1U, 0U}) {
        const auto loop = data[2];
        need(core.pause() == EmulatorResult<>{}, "Pause");
        need(disc->ejectDisc() == EmulatorResult<>{}, "Native eject");
        capture(index ? "tray-open-first" : "tray-open-second");
        need(disc->insertDisc(index) == EmulatorResult<>{}, "Native insertion");
        need(disc->discStatus().gameSet->current == index, "Inserted identity");
        need(core.resume() == EmulatorResult<>{}, "Resume");
        read(index + 1);
        need(data[2] > loop && data[3] == 3, "Native no-reset progress");
        capture(index ? "disc-two-content-read" : "disc-one-content-read");
    }
    const bool faithful = std::ranges::all_of(stages, [](const auto &r) {
        return r.at("nativeEqualsAdapter") == true && r.at("vulkanPixelDifferences") == 0;
    });
    need(core.unloadGame() == EmulatorResult<>{}, "Normal card shutdown");
    // Native counter failure remains evidence, independent of presentation parity.
    return faithful ? 0 : 1;
#endif
}
} // namespace mrr
