// SPDX-License-Identifier: MIT
// Wrapper only; the generated MIA functions/database retain the upstream license.
#include "SnesMedia.hpp"
#include <ModernRetro3dRenderer/CartridgeLayout.hpp>
#include <nall/nall.hpp>
#include <nall/span-helpers.hpp>
#include <ares/ares.hpp>
namespace {
using namespace nall;
auto operator+=(string& lhs,const string& rhs)->string&{lhs.append(rhs);return lhs;}
struct Medium {static auto name(const string& location)->string{return location;}};
struct SuperFamicom {
    string location="Super Famicom cartridge",sha256;
    auto analyze(std::vector<u8>&)->string;
#include "MrrSnesMediaDecl.inc"
};
#include "MrrSnesMedia.inc"
#include "MrrSnesBoards.inc"
}
std::optional<SnesMediaInfo> analyzeSnesMedia(std::span<const std::uint8_t> image){
    const auto layout=mrr::snesLayout(image,image.size());
    if(!layout||image.size()>4*1024*1024+512||layout->type>2||layout->ramBytes>128*1024)return {};
    SnesMediaInfo out;SuperFamicom analyzer;analyzer.rom.assign(image.begin(),image.end());
    // The pinned analyzer helpers read their object's ROM, as MIA::load does.
    const auto text=analyzer.analyze(analyzer.rom);out.rom=std::move(analyzer.rom);const auto doc=BML::unserialize(text);
    if(!doc)return {};
    out.manifest=text.data();out.board=doc["game/board"].string().data();
    if(out.board!="LOROM"&&out.board!="LOROM-RAM"&&out.board!="LOROM-RAM#A"&&out.board!="HIROM"&&out.board!="HIROM-RAM")return {};
    // Same frontend region selection as pinned MIA SuperFamicom::load.
    const auto region=doc["game/region"].string();
    out.region=region.endsWith("BRA")||region.endsWith("CAN")||region.endsWith("HKG")||region.endsWith("JPN")||region.endsWith("KOR")||region.endsWith("LTN")||region.endsWith("ROC")||region.endsWith("USA")||region.beginsWith("SHVC-")||region=="NTSC"?"NTSC":"PAL";
    out.ramBytes=unsigned(doc["game/board/memory(type=RAM,content=Save)/size"].natural());
    // Do not silently drop extra device resources (e.g. expansion save RAM).
    if(doc.find("game/board/memory").size()!=(out.ramBytes?2U:1U))return {};
    if(out.ramBytes!=layout->ramBytes||out.rom.size()+((image.size()%32768)==512?512:0)!=image.size())return {};
    return out;
}
std::string_view snesBoards(){return mrrSnesBoards;}
