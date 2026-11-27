// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/Display.hpp>
#include <algorithm>
#include <bit>
#include <cmath>
#include <stdexcept>
namespace mrr {
void validateOutput(const OutputSettings &s) {
    if(unsigned(s.mode)>1||!std::isfinite(s.paperWhiteNits)||!std::isfinite(s.peakNits)||
       s.paperWhiteNits<80||s.paperWhiteNits>400||s.peakNits<s.paperWhiteNits||s.peakNits>4000)
        throw std::runtime_error("Display white must be 80..400 nits; peak must be white..4000 nits");
}
float binary16(std::uint16_t h) noexcept {
    const auto sign=std::uint32_t(h&0x8000U)<<16;auto exp=(h>>10)&31U;auto m=std::uint32_t(h&1023U);
    std::uint32_t bits;
    if(exp==31)bits=sign|0x7f800000U|(m<<13);
    else if(exp)bits=sign|((exp+112U)<<23)|(m<<13);
    else if(!m)bits=sign;
    else {unsigned shifts{};while(!(m&1024U)){m<<=1;++shifts;}bits=sign|((113U-shifts)<<23)|((m&1023U)<<13);}
    return std::bit_cast<float>(bits);
}
float scRgbValue(float linear,float white,float peak) {
    validateOutput({DisplayOutput::scRgb,white,peak});
    if(!std::isfinite(linear))throw std::runtime_error("Nonfinite display color");
    return std::clamp(linear*white/80.F,0.F,peak/80.F);
}
std::uint8_t scRgbSdrByte(float value,float white) {
    if(!std::isfinite(value)||!std::isfinite(white)||white<80||white>400)throw std::runtime_error("Invalid scRGB readback");
    // Explicit SDR capture policy: normalize at paper white, clip highlights, encode sRGB once.
    const auto linear=std::clamp(value*80.F/white,0.F,1.F);
    const auto encoded=linear<=.0031308F?linear*12.92F:1.055F*std::pow(linear,1.F/2.4F)-.055F;
    return std::uint8_t(std::lround(std::clamp(encoded,0.F,1.F)*255));
}
std::array<std::uint8_t,65536> scRgbSdrTable(float white) {
    validateOutput({DisplayOutput::scRgb,white,std::max(white,1000.F)});
    std::array<std::uint8_t,65536> values{};
    for(unsigned h=0;h<65536;++h)if((h&0x7c00U)!=0x7c00U)values[h]=scRgbSdrByte(binary16(std::uint16_t(h)),white);
    return values;
}
} // namespace mrr
