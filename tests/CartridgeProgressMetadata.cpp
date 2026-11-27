// SPDX-License-Identifier: MIT
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "AresBridge.h"
#include <algorithm>
#include <array>
#include <doctest/doctest.h>
#include <string>
#include <vector>
namespace {
std::vector<std::uint8_t> gba(std::string_view signature) {
    std::vector<std::uint8_t> rom(32768);
    std::copy(signature.begin(), signature.end(), rom.begin() + 256);
    return rom;
}
int describe(unsigned model, const std::vector<std::uint8_t> &rom, std::array<MrrAresSaveData, 3> &out) {
    return mrrAresDescribeSaves(model, rom.data(), rom.size(), out.data(), unsigned(out.size()));
}
} // namespace
TEST_CASE("fixed native save descriptors follow pinned frontend metadata and do not guess EEPROM sizes") {
    std::array<MrrAresSaveData, 3> out{};
    for (const auto &pair : std::array{std::pair{"SRAM_V113", 32768U}, std::pair{"FLASH512_V130", 65536U},
                                       std::pair{"FLASH1M_V103", 131072U}}) {
        const auto rom = gba(pair.first);
        REQUIRE(describe(MRR_GBA, rom, out) == 1);
        CHECK(out[0].size == pair.second);
        CHECK(std::string(out[0].name) == (pair.second == 32768 ? "save.ram" : "save.flash"));
    }
    auto rom = gba("EEPROM_V124");
    CHECK(describe(MRR_GBA, rom, out) == 0);
    CHECK((mrrAresProgressRestrictions(MRR_GBA, rom.data(), rom.size()) & MRR_PROGRESS_DYNAMIC_EEPROM)!=0);
    rom = gba("SRAM_V113 SIIRTC_V001");
    REQUIRE(describe(MRR_GBA, rom, out) == 1);
    CHECK((mrrAresProgressRestrictions(MRR_GBA, rom.data(), rom.size()) & MRR_PROGRESS_RTC)!=0);
    rom = gba("");
    CHECK(describe(MRR_GBA, rom, out) == 0);
}
TEST_CASE("NES volatile and unsupported mixed nonvolatile layouts are not silently persisted") {
    std::array<MrrAresSaveData, 3> out{};
    std::vector<std::uint8_t> rom(16 + 32768 + 8192);
    rom[0] = 'N';
    rom[1] = 'E';
    rom[2] = 'S';
    rom[3] = 26;
    rom[4] = 2;
    rom[5] = 1;
    CHECK(describe(MRR_NES_NTSC, rom, out) == 0);
    rom[6] = 2;
    REQUIRE(describe(MRR_NES_NTSC, rom, out) == 1);
    CHECK(out[0].size == 8192);
    rom[7] = 8;
    rom[10] = 0x77;
    CHECK((mrrAresProgressRestrictions(MRR_NES_NTSC, rom.data(), rom.size()) & MRR_PROGRESS_NES_NV_LAYOUT)!=0);
    CHECK(describe(MRR_NES_NTSC, rom, out) == 0);
}
TEST_CASE("standard MD SRAM header boundaries are interpreted by the unchanged pinned storage function") {
    std::array<MrrAresSaveData, 3> out{};
    std::vector<std::uint8_t> rom(65536);
    rom[0x1b0] = 'R';
    rom[0x1b1] = 'A';
    for (const bool lower : {false, true}) {
        rom[0x1b4] = rom[0x1b8] = 0;
        rom[0x1b5] = rom[0x1b9] = 0x20;
        rom[0x1b6] = 0;
        rom[0x1b7] = lower ? 1 : 0;
        rom[0x1ba] = 0x3f;
        rom[0x1bb] = lower ? 0xff : 0xfe;
        REQUIRE(describe(MRR_GENESIS, rom, out) == 1);
        CHECK(std::string(out[0].name) == "save.ram");
        CHECK(out[0].size == 8192);
    }
    rom[0x1b7] = 0;
    rom[0x1bb] = 0xff;
    REQUIRE(describe(MRR_GENESIS, rom, out) == 1);
    CHECK(out[0].size == 16384);
    rom[0x1b8] = 1;
    CHECK(describe(MRR_GENESIS, rom, out) == -1);
}
