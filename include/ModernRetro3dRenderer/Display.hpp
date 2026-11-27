// SPDX-License-Identifier: MIT
#pragma once
#include <string_view>
#include <string>
#include <vector>
#include <array>
#include <cstdint>
namespace mrr {
enum class CrtPreset { clean, consumer, arcade, professional, subtle, custom };
enum class CrtPolicy { game, gameAndHud, entirePresentation };
enum class CrtMask { shadow, aperture };
enum class DisplayOutput { sdr,scRgb };
struct OutputSettings {
    DisplayOutput mode=DisplayOutput::sdr;
    float paperWhiteNits=200,peakNits=1000;
};
void validateOutput(const OutputSettings &);
float binary16(std::uint16_t) noexcept;
float scRgbValue(float linear,float paperWhiteNits,float peakNits);
std::uint8_t scRgbSdrByte(float value,float paperWhiteNits);
std::array<std::uint8_t,65536> scRgbSdrTable(float paperWhiteNits);
struct DisplaySettings {
    bool enabled{}, reducedFlicker=true, logicalScanlines=true, interlaced{};
    CrtPreset preset=CrtPreset::clean;
    CrtPolicy policy=CrtPolicy::gameAndHud;
    CrtMask pattern=CrtMask::shadow;
    float scanlines{},mask{},curvature{},glow{},softness{},bleed{},vignette{},convergence{},brightness=1;
    bool operator==(const DisplaySettings &) const = default;
};
DisplaySettings displayPreset(CrtPreset);
void validateDisplay(const DisplaySettings &);
bool activeDisplay(const DisplaySettings &) noexcept;
DisplaySettings parseDisplay(std::string_view);
struct DisplayOutputCapabilities {
    bool colorSpaceExtension{},osHdrKnown{},osHdrEnabled{},windowHdrKnown{},windowHdrEnabled{},hdr10Pair{},scRgbPair{},activeHdr{};
    float sdrWhiteLevel=1,hdrHeadroom=1;
    bool sdrWhiteKnown{},headroomKnown{};
    unsigned selectedFormat{},selectedColorSpace{};
    std::vector<std::array<unsigned,2>> surfacePairs;
    std::string reason="Display output has not been observed";
};
} // namespace mrr
