// SPDX-License-Identifier: MIT
#include "N64Media.hpp"
#include <nall/nall.hpp>
#include <nall/span-helpers.hpp>
#include <ares/ares.hpp>
namespace {
using namespace nall;
// Same string adapter as pinned mia/mia.cpp.
auto operator+=(string& lhs,const string& rhs)->string&{lhs.append(rhs);return lhs;}
struct Medium {static auto name(const string& location)->string{return location;}};
struct Nintendo64 {
    string location="Nintendo 64 cartridge",sha256;
    auto analyze(std::vector<u8>&)->string;
    auto cic_detect(std::span<const u8>)->string;
    auto ipl2checksum(u32,std::span<const u8>)->u64;
};
// Derived at build time from exactly the pinned upstream media source. Its
// functions retain the upstream license; no firmware or cartridge data embedded.
#include "MrrN64Media.inc"
}
std::optional<N64MediaInfo> analyzeN64Media(std::span<const std::uint8_t> image){
    if(image.size()<0x1000||image.size()>64*1024*1024||image.size()%4)return {};
    N64MediaInfo out;out.rom.assign(image.begin(),image.end());Nintendo64 analyzer;
    const auto text=analyzer.analyze(out.rom);const auto doc=nall::BML::unserialize(text);
    // A DD-capable cartridge (e.g. CZL) still boots normally without a disk.
    if(!doc||doc["game/board/memory(type=RTC,content=Save)"])return {};
    out.manifest=text.data();out.region=doc["game/region"].string().data();out.cic=doc["game/board/cic"].string().data();
    if((out.region!="NTSC"&&out.region!="PAL")||out.cic.empty())return {};
    out.eeprom=unsigned(doc["game/board/memory(type=EEPROM,content=Save)/size"].natural());
    out.sram=unsigned(doc["game/board/memory(type=RAM,content=Save)/size"].natural());
    out.flash=unsigned(doc["game/board/memory(type=Flash,content=Save)/size"].natural());return out;
}
