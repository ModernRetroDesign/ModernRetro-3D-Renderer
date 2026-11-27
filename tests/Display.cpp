// SPDX-License-Identifier: MIT
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>
#include <ModernRetro3dRenderer/DisplayJson.hpp>
#include <nlohmann/json.hpp>
#include <limits>
#include <cmath>
using namespace mrr;
TEST_CASE("Display output conversion uses scRGB luminance units and an explicit SDR capture policy") {
    CHECK(scRgbValue(1,200,1000)==2.5F);CHECK(scRgbValue(4,200,1000)==10.F);
    CHECK(scRgbValue(8,200,1000)==12.5F);CHECK(scRgbValue(-1,200,1000)==0);
    CHECK(scRgbSdrByte(0,200)==0);CHECK(scRgbSdrByte(2.5F,200)==255);CHECK(scRgbSdrByte(12.5F,200)==255);
    CHECK(scRgbSdrByte(1.25F,200)==188);CHECK(scRgbSdrByte(.625F,200)==137);
    CHECK_THROWS(validateOutput({DisplayOutput::scRgb,79,1000}));CHECK_THROWS(validateOutput({DisplayOutput::scRgb,200,199}));
    CHECK_THROWS(scRgbSdrByte(std::numeric_limits<float>::infinity(),200));
    const auto table=scRgbSdrTable(200);
    for(unsigned h=0;h<=65535;++h) {
        const auto f=binary16(std::uint16_t(h));const unsigned exponent=(h/1024)%32,mantissa=h%1024;
        const auto sign=h>=32768?-1.F:1.F;
        if(exponent==31){if(mantissa)CHECK(std::isnan(f));else CHECK(std::isinf(f));}
        else {
            const auto expected=sign*(exponent?std::ldexp(1.F+float(mantissa)/1024.F,int(exponent)-15):std::ldexp(float(mantissa),-24));
            CHECK(f==expected);
            CHECK(table[h]==scRgbSdrByte(expected,200));
        }
    }
}
TEST_CASE("Neutral display has no presentation pass; presets round trip") {
    CHECK_FALSE(activeDisplay({}));DisplaySettings neutral;neutral.enabled=true;CHECK_FALSE(activeDisplay(neutral));
    for(unsigned n=0;n<6;++n) {
        const auto s=displayPreset(CrtPreset(n));const nlohmann::json j=s;
        CHECK(j.get<DisplaySettings>()==s);CHECK(parseDisplay(j.dump())==s);
        if(n<5)CHECK(activeDisplay(s));
        auto disabled=s;disabled.enabled=false;CHECK_FALSE(activeDisplay(disabled));
    }
}
TEST_CASE("Untrusted display preferences are bounded and do not alter existing settings on failure") {
    for(auto input:{"{\"scanlines\":2}","{\"curvature\":-1}","{\"brightness\":0}","{\"policy\":3}",
        "{\"preset\":4294967296}","{\"enabled\":1}","{\"pattern\":0.5}","{\"unknown\":0}","{\"mask\":{}}", "{\"enabled\":true,\"enabled\":false}"})
        CHECK_THROWS(parseDisplay(input));
    CHECK_THROWS(parseDisplay(std::string(8193,' ')));
    auto s=displayPreset(CrtPreset::consumer),previous=s;
    CHECK_THROWS(from_json(nlohmann::json{{"brightness",-1}},s));CHECK(s==previous);
    s.glow=std::numeric_limits<float>::quiet_NaN();CHECK_THROWS(validateDisplay(s));
}
