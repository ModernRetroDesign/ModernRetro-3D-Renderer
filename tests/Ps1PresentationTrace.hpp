// SPDX-License-Identifier: MIT
#pragma once
#include "AresAdapter.hpp"
#include <ModernRetro3dRenderer/CartridgeSession.hpp>
#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <nlohmann/json.hpp>
// Explicit private observation, with no changed inputs, waits or pixel assertions.
class Ps1PresentationTrace {
    using Json = nlohmann::json;
    mrr::AresAdapter *core_{};
    std::filesystem::path root_;
    std::ofstream log_;
    unsigned rows_{};
    uint64_t previous_{};
    static std::string hash(std::span<const std::byte> bytes) {
        return *mrr::cartridgeSha256({reinterpret_cast<const uint8_t *>(bytes.data()), bytes.size()});
    }
    static void image(const std::filesystem::path &p, unsigned w, unsigned h,
                      std::span<const std::byte> rgba) {
        if (std::filesystem::exists(p))
            throw std::runtime_error("Diagnostic image already exists");
        std::ofstream out(p, std::ios::binary);
        out << "P6\n" << w << ' ' << h << "\n255\n";
        for (size_t at = 0; at + 3 < rgba.size(); at += 4)
            out.write(reinterpret_cast<const char *>(rgba.data() + at), 3);
        if (!out)
            throw std::runtime_error("Diagnostic image write failed");
    }

  public:
    explicit Ps1PresentationTrace(mrr::AresAdapter &core) {
        const char *path = std::getenv("MRR_PS1_PRESENTATION_TRACE");
        if (!path || !*path)
            return;
        root_ = std::filesystem::absolute(std::filesystem::u8path(path));
        if (std::filesystem::exists(root_))
            throw std::runtime_error("Diagnostic directory already exists");
        std::filesystem::create_directories(root_);
        log_.open(root_ / "frames.private.jsonl");
        if (!log_ || !core.observePresentation(true))
            throw std::runtime_error("Publication observation unavailable");
        core_ = &core;
    }
    void record(std::string_view stage = {}) {
        if (!core_ || rows_ >= 10000)
            return;
        ++rows_;
        const auto observed = core_->presentationObservation();
        if (!std::holds_alternative<MrrAresPresentationInfo>(observed))
            throw std::runtime_error("Publication metadata unavailable");
        const auto p = std::get<MrrAresPresentationInfo>(observed);
        Json row = {{"format", "mrr-ps1-publication-trace"},
                    {"row", rows_},
                    {"stage", stage},
                    {"run", p.runs},
                    {"snapshots", p.snapshots},
                    {"callbacks", p.callbacks},
                    {"publications", p.publications},
                    {"publicationRun", p.publicationRun},
                    {"nativeFresh", p.publications != previous_},
                    {"boundaryFlags", p.boundaryFlags},
                    {"callbackAccepted", p.accepted != 0},
                    {"videoHostNanoseconds", p.videoHostNanoseconds},
                    {"snapshotHostNanoseconds", p.snapshotHostNanoseconds},
                    {"sourceWidth", p.sourceWidth},
                    {"sourceHeight", p.sourceHeight},
                    {"sourcePitchBytes", p.sourcePitchBytes},
                    {"crop", {p.left, p.top, p.width, p.height, p.strideX, p.strideY}},
                    {"ps1DisplayAndDrawFields", std::vector<unsigned>(p.device, p.device + 24)},
                    {"nativeHostButtons", std::vector<unsigned>(p.device + 24, p.device + 28)}};
        if (stage.empty())
            previous_ = p.publications;
        std::array<std::byte, 64> ram{};
        if (core_->readMemory("cpu-ram", 0x1000, ram) == mrr::EmulatorResult<>{}) {
            Json data = Json::array();
            for (unsigned i = 0; i < 16; ++i) {
                unsigned word{};
                for (unsigned j = 0; j < 4; ++j)
                    word |= std::to_integer<unsigned>(ram[i * 4 + j]) << (j * 8);
                data.push_back(word);
            }
            row["ownedTelemetry"] = data;
        }
        const auto raw = core_->upstreamVideoObservation();
        const auto frame = core_->videoFrame();
        if (const auto *v = std::get_if<mrr::VideoFrame>(&frame)) {
            row["adapter"] = {{"width", v->width},
                              {"height", v->height},
                              {"frame", v->frame},
                              {"boundary", unsigned(v->boundary)},
                              {"sha256", hash(v->rgba8)}};
            if (const auto *words = std::get_if<std::vector<uint32_t>>(&raw);
                words && words->size() == size_t(p.sourceWidth) * p.sourceHeight) {
                row["nativeArgbSha256"] = hash(std::as_bytes(std::span(*words)));
                std::vector<std::byte> rgba(size_t(p.width) * p.height * 4);
                if (p.width && p.height && p.left + (p.width - 1) * p.strideX < p.sourceWidth &&
                    p.top + (p.height - 1) * p.strideY < p.sourceHeight) {
                    for (unsigned y = 0; y < p.height; ++y)
                        for (unsigned x = 0; x < p.width; ++x) {
                            auto value = (*words)[size_t(p.top + y * p.strideY) * p.sourceWidth + p.left +
                                                  x * p.strideX];
                            auto at = (size_t(y) * p.width + x) * 4;
                            rgba[at] = std::byte(value >> 16);
                            rgba[at + 1] = std::byte(value >> 8);
                            rgba[at + 2] = std::byte(value);
                            rgba[at + 3] = std::byte{255};
                        }
                    row["nativeConvertedSha256"] = hash(rgba);
                    row["nativeEqualsAdapter"] =
                        p.width == v->width && p.height == v->height && std::ranges::equal(rgba, v->rgba8);
                    if (!stage.empty())
                        image(root_ / (std::to_string(rows_) + ".native.ppm"), p.width, p.height, rgba);
                }
            }
            if (!stage.empty())
                image(root_ / (std::to_string(rows_) + ".adapter.ppm"), v->width, v->height, v->rgba8);
        }
        Json vram = Json::array();
        for (unsigned bit = 0; bit < 8; ++bit) {
            std::array<std::byte, 2> bytes{};
            if (core_->readMemory("vram", (80 * 1024 + 28 + 36 * bit) * 2, bytes) != mrr::EmulatorResult<>{})
                break;
            vram.push_back(std::to_integer<unsigned>(bytes[0]) | (std::to_integer<unsigned>(bytes[1]) << 8));
        }
        row["publishedVramCounterPixels"] = vram;
        log_ << row.dump() << '\n';
        log_.flush();
        if (!log_)
            throw std::runtime_error("Diagnostic trace write failed");
    }
};
