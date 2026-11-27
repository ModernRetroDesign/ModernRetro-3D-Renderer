#include "AresAdapter.hpp"
#include "AresBridge.h"
#include "PrivateSaveStore.hpp"
#include <ModernRetro3dRenderer/StatePublication.hpp>
#include <ModernRetro3dRenderer/CartridgeSession.hpp>
#include <ModernRetro3dRenderer/CartridgeLayout.hpp>
#include <ModernRetro3dRenderer/GameLibrary.hpp>
#include <ModernRetro3dRenderer/Ps1MemoryCard.hpp>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>

namespace mrr {
namespace {
constexpr std::string_view ps1ProgressSha="b3bed04aa376f69048a90a4be3805f5f841de21cc8d9a2aef682534ab20081b8";
constexpr std::string_view ps1ProgressPort2Sha="eb14ae23301f8c9015b1a1cebbe9e1218e1624d4638bed216251e3b09418bcbc";
bool ownedProgress(std::string_view sha){return sha==ps1ProgressSha||sha==ps1ProgressPort2Sha;}
struct Model {
    std::string_view id;
    CartridgeFormat format;
    unsigned width, height;
    ControllerLayout controller;
};
constexpr std::array<Model, MRR_ARES_SYSTEMS> models{{
    {"nes-ntsc", CartridgeFormat::ines, 256, 240, ControllerLayout::nes},
    {"famicom", CartridgeFormat::ines, 256, 240, ControllerLayout::nes},
    {"nes-pal", CartridgeFormat::ines, 256, 240, ControllerLayout::nes},
    {"master-system", CartridgeFormat::masterSystem, 256, 192, ControllerLayout::masterSystem},
    {"mark-iii", CartridgeFormat::masterSystem, 256, 192, ControllerLayout::masterSystem},
    {"genesis", CartridgeFormat::megaDrive, 320, 224, ControllerLayout::megaDriveThreeButton},
    {"mega-drive", CartridgeFormat::megaDrive, 320, 224, ControllerLayout::megaDriveThreeButton},
    {"snes", CartridgeFormat::snes, 256, 224, ControllerLayout::snes},
    {"super-famicom", CartridgeFormat::snes, 256, 224, ControllerLayout::snes},
    {"gba", CartridgeFormat::gba, 240, 160, ControllerLayout::gba},
    {"n64", CartridgeFormat::n64, 320, 240, ControllerLayout::n64},
    {"ps1", CartridgeFormat::psxExecutable, 320, 240, ControllerLayout::playStation}
}};

EmulatorResult<> validate(std::span<const std::uint8_t> bytes, CartridgeFormat format) {
    switch (format) {
    case CartridgeFormat::psxExecutable: {
        if(bytes.size()<2048||bytes.size()>2048+0x1f0000) return EmulatorError::invalidContent;
        const bool legacy=std::ranges::equal(bytes.subspan(0x4c,10),std::string_view("MRRPS1DEMO"));
        const auto progressHash=cartridgeSha256(bytes);
        const bool progress=std::ranges::equal(bytes.subspan(0x4c,9),std::string_view("MRR26CARD"))&&progressHash&&ownedProgress(*progressHash);
        if(!legacy&&!progress)return EmulatorError::unsupported;
        const auto word=[&](unsigned at){return uint32_t(bytes[at])|uint32_t(bytes[at+1])<<8|uint32_t(bytes[at+2])<<16|uint32_t(bytes[at+3])<<24;};
        const auto entry=word(0x10),target=word(0x18),length=word(0x1c);
        if(target<0x80010000||target>=0x80200000||(target&3)||(entry&3)||length!=bytes.size()-2048||
            length>0x80200000-target||entry<target||entry>=target+length) return EmulatorError::invalidContent;
        break;
    }
    case CartridgeFormat::n64:
        if(bytes.size()<0x1000||bytes.size()>64*1024*1024||bytes.size()%4)return EmulatorError::invalidContent;
        break;
    case CartridgeFormat::ines: {
        if(bytes.size()<16)return EmulatorError::invalidContent;
        if(const auto declared=nesDeclaredBytes(bytes);declared&&*declared!=bytes.size())return EmulatorError::invalidContent;
        if (!nesLayout(bytes,bytes.size())) { return EmulatorError::unsupported; }
        break;
    }
    case CartridgeFormat::masterSystem:
        if (bytes.size() < 8192 || bytes.size() > 1024 * 1024 || bytes.size() % 8192) { return EmulatorError::invalidContent; }
        break;
    case CartridgeFormat::megaDrive:
        if (bytes.size() < 0x200 || bytes.size() > 4 * 1024 * 1024 || bytes.size() % 2) { return EmulatorError::invalidContent; }
        break;
    case CartridgeFormat::snes:
        if (const auto layout=snesLayout(bytes,bytes.size());!layout||bytes.size()>4*1024*1024+512||layout->type>2||layout->ramBytes>128*1024)return EmulatorError::unsupported;
        break;
    case CartridgeFormat::gba:
        if (bytes.size() < 0xc0 || bytes.size() > 32 * 1024 * 1024 || bytes.size() % 4) { return EmulatorError::invalidContent; }
        // Retail content is gated on an explicit local BIOS in loadRom().
        break;
    default: return EmulatorError::unsupported;
    }
    return {};
}
}

struct AresAdapter::State {
    std::string firmwareIdentity;
    std::string saveIdentity;
    std::optional<media::GameSet> gameSet;
    bool trayOpen{};
    std::vector<std::shared_ptr<PrivateSaveStore>> saveStores;
    std::vector<std::string> saveNames;
    MrrAresSessionOptions options{1,1,0};
    bool restrictedConfiguration{};
    std::filesystem::path saveRoot;
    std::array<std::string,2> cardProfiles{"default","default"};
    unsigned saveCount{};
    std::string saveDescription;
    std::unique_ptr<MrrAres, decltype(&mrrAresClose)> core{nullptr, mrrAresClose};
    CartridgeInfo info;
    EmulatorFrameCosts costs{};
    std::vector<MemoryRegion> regions;
    InputState input;
    std::array<InputState,4> portInputs{};
    std::uint64_t frame{};
    unsigned model{}, rate{};
    bool paused{}, observed{};
    bool unsafeState{}, disc{};
    savestate::PublishedVideo restoredVideo;
};

AresAdapter::AresAdapter() = default;
AresAdapter::~AresAdapter() { shutdown(); }
bool AresAdapter::observePresentation(bool enabled){
#ifdef MRR_ARES_PRESENTATION_DIAGNOSTICS
    return state_&&owner_==std::this_thread::get_id()&&mrrAresObservePresentation(state_->core.get(),enabled);
#else
    (void)enabled;return false;
#endif
}
EmulatorResult<MrrAresPresentationInfo> AresAdapter::presentationObservation() const {
#ifdef MRR_ARES_PRESENTATION_DIAGNOSTICS
    MrrAresPresentationInfo info{};
    if(!state_||owner_!=std::this_thread::get_id()||!mrrAresPresentationInfo(state_->core.get(),&info))return EmulatorError::wrongState;
    return info;
#else
    return EmulatorError::unsupported;
#endif
}
EmulatorResult<std::vector<uint32_t>> AresAdapter::upstreamVideoObservation() const {
#ifdef MRR_ARES_PRESENTATION_DIAGNOSTICS
    if(!state_||owner_!=std::this_thread::get_id())return EmulatorError::wrongState;
    size_t size{};const auto* data=mrrAresUpstreamVideo(state_->core.get(),&size);
    if(!data||!size)return EmulatorError::wrongState;
    return std::vector<uint32_t>(data,data+size);
#else
    return EmulatorError::unsupported;
#endif
}
bool AresAdapter::configurePeripherals(const PeripheralConfiguration& value){
    if(value.controllerMask>15||(value.ps1CardMask&&*value.ps1CardMask>3))return false;
    if(value.ps1CardMask&&system_&&*system_!=MRR_PS1)return false;
    if(value.ps1GameSet){
        if(system_&&*system_!=MRR_PS1)return false;
        try{media::validate(*value.ps1GameSet);}catch(const std::exception&){return false;}
        if(value.ps1GameSet->region!="unknown"&&value.ps1GameSet->region!="NTSC-U")return false;
    }
    for(const auto& profile:value.ps1CardProfiles)if(!validProgressProfile(profile))return false;
    if(system_&&*system_!=MRR_PS1&&(value.ps1CardProfiles[0]!="default"||value.ps1CardProfiles[1]!="default"))return false;
    peripherals_=value;return true;
}
unsigned AresAdapter::controllerMask()const noexcept{return state_?state_->options.controllerMask:0;}
EmulatorResult<> AresAdapter::setControllerMask(unsigned mask){
    if(!state_||owner_!=std::this_thread::get_id()||!state_->paused||state_->unsafeState){inputFailure_="Pause a usable game before changing native ports";return EmulatorError::wrongState;}
    const unsigned allowed=state_->model==MRR_N64?15:state_->model==MRR_GBA?1:3;
    if(mask&~allowed){inputFailure_="Requested controller ports are not integrated for this console";return EmulatorError::unsupported;}
    if(mask==state_->options.controllerMask){inputFailure_.clear();return {};}
    if(state_->model==MRR_GBA){inputFailure_="The GBA keypad is built in; disable host input instead of removing a native port";return EmulatorError::unsupported;}
    if(state_->model==MRR_PS1&&mrrAresPs1CardBusy(state_->core.get())){inputFailure_="Wait for the game to finish its card transfer before changing ports";return EmulatorError::wrongState;}
    state_->restrictedConfiguration=true;
    const auto previous=state_->options.controllerMask;
    const bool changed=mrrAresSetControllerMask(state_->core.get(),mask)!=0;
    state_->options.controllerMask=mrrAresControllerMask(state_->core.get());
    for(unsigned port=0;port<4;++port)if((previous^state_->options.controllerMask)&(1U<<port)){
        if(!port)state_->input={};else state_->portInputs[port]={};
    }
    state_->firmwareIdentity+="; runtime-controller-mask="+std::to_string(state_->options.controllerMask);
    if(!changed){inputFailure_="Native controller change was refused or incomplete; inspect current ports";return EmulatorError::unsupported;}
    inputFailure_.clear();
    return {};
}
bool AresAdapter::configureFirmware(const std::filesystem::path &root) {
    firmwareRoot_=root;return root.empty()||std::filesystem::is_directory(root);
}
std::string AresAdapter::configurationIdentity() const {
    if(!state_)return {};
    const auto media=state_->gameSet?"; current-disc="+state_->info.sha256+"; tray="+(state_->trayOpen?"open":"closed"):std::string{};
    return state_->firmwareIdentity+media;
}
media::DiscStatus AresAdapter::discStatus()const{
    media::DiscStatus result;
    if(!state_||state_->model!=MRR_PS1||!state_->disc){result.restriction="UNSUPPORTED_INTEGRATION: live media changes require the existing PS1 CUE/BIOS path";return result;}
    result.gameSet=state_->gameSet;result.trayOpen=state_->trayOpen;result.currentDiscSha256=state_->info.sha256;
    result.supported=state_->gameSet.has_value()&&!state_->unsafeState;
    if(state_->gameSet)result.gameSetSha256=state_->saveIdentity;
    result.restriction=state_->gameSet?
        "Normal public hot-swappable tray port; NTSC-U CUE only. Use a game-supported change point; game-specific continuation is not implied by API success.":
        "INTEGRATION_LIMITATION: load an explicitly authored game set before live disc changes; existing single-disc loading remains available";
    return result;
}
EmulatorResult<> AresAdapter::ejectDisc(){
    if(!state_||owner_!=std::this_thread::get_id()||!state_->paused||state_->unsafeState){discFailure_="Pause a usable game at its supported disc-change point";return EmulatorError::wrongState;}
    if(!state_->disc||!state_->gameSet){discFailure_=discStatus().restriction;return EmulatorError::unsupported;}
    if(state_->trayOpen){discFailure_="Tray is already open";return EmulatorError::wrongState;}
    if(mrrAresPs1CardBusy(state_->core.get())){discFailure_="Wait for the original game to finish its memory-card transfer";return EmulatorError::wrongState;}
    const auto saved=flushSaveData();if(!std::holds_alternative<std::monostate>(saved)){discFailure_=saveDiagnostic();return saved;}
    state_->restrictedConfiguration=true;
    if(!mrrAresPs1Eject(state_->core.get())){discFailure_="INTEGRATION_LIMITATION: normal native tray disconnect was refused";return EmulatorError::unsupported;}
    state_->trayOpen=true;discFailure_.clear();return {};
}
EmulatorResult<> AresAdapter::insertDisc(unsigned index,const std::function<bool()>&cancelled){
    if(!state_||owner_!=std::this_thread::get_id()||!state_->paused||state_->unsafeState){discFailure_="Pause a usable game before native disc insertion";return EmulatorError::wrongState;}
    if(!state_->disc||!state_->gameSet){discFailure_=discStatus().restriction;return EmulatorError::unsupported;}
    if(!state_->trayOpen){discFailure_="Open the normal native tray before selecting another disc";return EmulatorError::wrongState;}
    if(mrrAresPs1CardBusy(state_->core.get())){discFailure_="Wait for the original game to finish its memory-card transfer";return EmulatorError::wrongState;}
    try{media::verifyDisc(*state_->gameSet,index,cancelled);}
    catch(const std::exception&e){discFailure_=e.what();return EmulatorError::invalidContent;}
    if(cancelled&&cancelled()){discFailure_="Disc insertion cancelled before native media mutation";return EmulatorError::wrongState;}
    const auto&disc=state_->gameSet->discs[index];const auto value=disc.path.generic_u8string();const std::string filename(value.begin(),value.end());
    if(!mrrAresPs1Insert(state_->core.get(),filename.c_str())){discFailure_="INTEGRATION_LIMITATION: normal native tray insertion failed; tray remains open";return EmulatorError::unsupported;}
    state_->trayOpen=false;state_->gameSet->current=index;
    state_->info.path=disc.path;state_->info.title=disc.label;state_->info.sha256=disc.sha256;
    std::error_code ec;const auto bytes=std::filesystem::file_size(disc.path,ec);if(!ec)state_->info.bytes=std::size_t(bytes);
    state_->restrictedConfiguration=true;discFailure_.clear();return {};
}
EmulatorResult<> AresAdapter::initialize() {
    if (initialized_) { return EmulatorError::wrongState; }
    initialized_ = true;
    owner_ = std::this_thread::get_id();
    return {};
}
void AresAdapter::shutdown() noexcept {
    try{if(!std::holds_alternative<std::monostate>(flushSaveData()))std::cerr<<saveDiagnostic()<<'\n';}catch(...){std::cerr<<"Private save flush failed during shutdown\n";}
    state_.reset(); initialized_ = false;
}
EmulatorResult<> AresAdapter::loadGame(std::string_view game) {
    return loadRom(std::filesystem::path(std::u8string(game.begin(), game.end())));
}
EmulatorResult<> AresAdapter::loadRom(const std::filesystem::path& path) {
    loadFailure_.clear();
    if (!initialized_) { return EmulatorError::wrongState; }
    if(owner_!=std::this_thread::get_id())return EmulatorError::wrongState;
    std::error_code ec;
    if (!std::filesystem::is_regular_file(path, ec)) { return EmulatorError::unreadableFile; }
    const auto size = std::filesystem::file_size(path, ec);
    if (ec) { return EmulatorError::unreadableFile; }
    auto extension=path.extension().string();std::ranges::transform(extension,extension.begin(),[](unsigned char c){return char(std::tolower(c));});
    const bool disc=extension==".cue";
    if (size < (disc?1U:16U) || size > (disc?1024U*1024U:64U * 1024 * 1024)) { return EmulatorError::invalidContent; }
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
    std::ifstream input(path, std::ios::binary);
    if (!input.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(size)) || input.peek() != EOF) {
        return EmulatorError::unreadableFile;
    }
    unsigned model{};
    if(disc) {
        if(system_&&*system_!=MRR_PS1)return EmulatorError::unsupported;
        model=MRR_PS1;
    } else if (system_) {
        model = *system_;
        if (models[model].format != CartridgeFormat::ines &&
            !std::holds_alternative<CartridgeFormat>(classifyCartridge(bytes, bytes.size(), models[model].format))) {
            return EmulatorError::invalidContent;
        }
    } else {
        const auto detected = classifyCartridge(bytes, bytes.size());
        if (const auto* error = std::get_if<EmulatorError>(&detected)) { return *error; }
        const auto it = std::ranges::find(models, std::get<CartridgeFormat>(detected), &Model::format);
        if (it == models.end()) { return EmulatorError::unsupported; }
        model = static_cast<unsigned>(it - models.begin());
        if (model == MRR_NES_NTSC && bytes[9] == 1) { model = MRR_NES_PAL; }
    }
    if (!mrrAresSupports(model)) { return EmulatorError::unsupported; }
    if(!disc){const auto validation = validate(bytes, models[model].format);
    if (!std::holds_alternative<std::monostate>(validation)) {if(models[model].format==CartridgeFormat::snes)loadFailure_="INTEGRATION_LIMITATION: supported SNES media is ordinary LoROM/HiROM with optional save RAM, at most 4 MiB plus optional copier header; coprocessors/accessories require separate integration";return validation; }}
    auto digest = cartridgeSha256(bytes);
    if(disc){try{digest=compatibility::inspectCue(path).sha256;}catch(const std::exception &){return EmulatorError::invalidContent;}}
    if (!digest) { return EmulatorError::backendFailure; }
    if(peripherals_.ps1GameSet){
        if(!disc||model!=MRR_PS1){loadFailure_="INTEGRATION_LIMITATION: game sets require the existing PS1 CUE/BIOS path";return EmulatorError::unsupported;}
        try{
            const auto&set=*peripherals_.ps1GameSet;media::validate(set);
            media::verifyDisc(set,set.current);
            if(set.discs[set.current].sha256!=*digest){loadFailure_="Selected CUE does not match the current disc of the authored game set";return EmulatorError::invalidContent;}
        }catch(const std::exception&e){loadFailure_=e.what();return EmulatorError::invalidContent;}
    }
    std::vector<std::uint8_t> firmware;
    std::string firmwareIdentity;
    const bool snesRetail=models[model].format==CartridgeFormat::snes&&!snesLabBoot(*digest);
    if(snesRetail){
        const auto file=firmwareRoot_/"ipl.rom";std::error_code error;
        if(firmwareRoot_.empty()||!std::filesystem::is_regular_file(file,error)||std::filesystem::file_size(file,error)!=64||error){loadFailure_="INTEGRATION_LIMITATION: ordinary SNES cartridges require local 64-byte SPC700 ipl.rom; no audio-boot bypass is used";return EmulatorError::unsupported;}
        firmware.resize(64);std::ifstream boot(file,std::ios::binary);if(!boot.read(reinterpret_cast<char*>(firmware.data()),64)){loadFailure_="INTEGRATION_LIMITATION: local SNES ipl.rom could not be read";return EmulatorError::unreadableFile;}
        auto hash=cartridgeSha256(firmware);if(!hash)return EmulatorError::backendFailure;
        firmwareIdentity="; snes-normal-boot; firmware-sha256="+*hash+"; cartridge-save=cold-volatile; board=pinned-mia";
    }
    const bool n64Retail=model==MRR_N64&&!(bytes.size()==0x20000&&bytes[0]==0x80&&std::ranges::equal(std::span(bytes).subspan(0x40,6),std::string_view("MRRN64")));
    if(n64Retail){
        const unsigned endian=bytes[0]==0x37?1:bytes[0]==0x40?3:0;const auto region=bytes[0x3e^endian];
        const bool pal=std::string_view("DFHILPSUWXYZ").find(char(region))!=std::string_view::npos;
        const auto file=firmwareRoot_/(pal?"pif.pal.rom":"pif.ntsc.rom");
        if(firmwareRoot_.empty()||!std::filesystem::is_regular_file(file)||std::filesystem::file_size(file)!=0x7c0){loadFailure_="INTEGRATION_LIMITATION: retail N64 requires local "+std::string(pal?"pif.pal.rom":"pif.ntsc.rom")+" (1984 bytes); no boot bypass is used";return EmulatorError::unsupported;}
        firmware.resize(0x7c0);std::ifstream boot(file,std::ios::binary);if(!boot.read(reinterpret_cast<char*>(firmware.data()),firmware.size()))return EmulatorError::unreadableFile;
        auto hash=cartridgeSha256(firmware);if(!hash)return EmulatorError::backendFailure;firmwareIdentity="; n64-retail-normal-boot; firmware-sha256="+*hash+"; cartridge-save=cold-volatile; expansion-pak=8MiB; vi-processing=upstream";
    }
    const bool retailGba=model==MRR_GBA&&!std::ranges::equal(std::span(bytes).subspan(0xa0,8),std::string_view("MRRPORT "));
    if(disc||retailGba){
        const auto file=firmwareRoot_/(disc?"PSX_3.0(A).bin":"GBA_bios.rom");
        const auto expected=disc?512U*1024U:16384U;
        if(firmwareRoot_.empty()||!std::filesystem::is_regular_file(file)||std::filesystem::file_size(file)!=expected)return EmulatorError::unsupported;
        firmware.resize(expected);std::ifstream bios(file,std::ios::binary);
        if(!bios.read(reinterpret_cast<char*>(firmware.data()),firmware.size())||bios.peek()!=EOF)return EmulatorError::unreadableFile;
        const auto sha=cartridgeSha256(firmware);if(!sha)return EmulatorError::backendFailure;
        firmwareIdentity="; firmware-sha256="+*sha;
    }
    auto candidate = std::make_unique<State>();
    candidate->saveRoot=saveRoot_;candidate->cardProfiles=peripherals_.ps1CardProfiles;
    candidate->gameSet=peripherals_.ps1GameSet;
    candidate->saveIdentity=candidate->gameSet?media::identity(*candidate->gameSet):*digest;
    if(candidate->gameSet)firmwareIdentity+="; game-set-sha256="+candidate->saveIdentity;
    candidate->options.controllerMask=peripherals_.controllerMask;
    const unsigned validControllers=model==MRR_N64?15:model==MRR_GBA?1:3;
    if(peripherals_.controllerMask&~validControllers){loadFailure_="INTEGRATION_LIMITATION: requested native controller ports are unavailable for this system";return EmulatorError::unsupported;}
    if(model==MRR_PS1){
        candidate->options.ps1CardMask=peripherals_.ps1CardMask.value_or(saveRoot_.empty()?0U:3U);
        if(candidate->options.ps1CardMask&&saveRoot_.empty()){loadFailure_="Private save storage is required for the requested PS1 cards";return EmulatorError::unsupported;}
    }else if(peripherals_.ps1CardMask||peripherals_.ps1GameSet||peripherals_.ps1CardProfiles[0]!="default"||peripherals_.ps1CardProfiles[1]!="default"){loadFailure_="PS1 media selection cannot be applied to a different console";return EmulatorError::unsupported;}
    candidate->restrictedConfiguration=candidate->options.controllerMask!=1||candidate->options.ps1CardMask!=0||ownedProgress(*digest);
    if(candidate->options.controllerMask!=1)firmwareIdentity+="; controller-mask="+std::to_string(candidate->options.controllerMask);
    if(candidate->options.ps1CardMask)firmwareIdentity+="; ps1-card-mask="+std::to_string(candidate->options.ps1CardMask);
    std::array<MrrAresSaveData,3> devices{};int saveCount=0;
    const bool saveFamily=true; // Every existing ordinary cartridge frontend now describes its fixed save devices.
    const auto progressRestrictions=mrrAresProgressRestrictions(model,bytes.data(),bytes.size());
    if(model==MRR_PS1){
        if(candidate->options.ps1CardMask&1)devices[saveCount++]={"card-1.mcd",128*1024,nullptr};
        if(candidate->options.ps1CardMask&2)devices[saveCount++]={"card-2.mcd",128*1024,nullptr};
    }else if(saveFamily){saveCount=mrrAresDescribeSaves(model,bytes.data(),bytes.size(),devices.data(),unsigned(devices.size()));
        if(saveCount<0){
            if(models[model].format==CartridgeFormat::snes){loadFailure_="INTEGRATION_LIMITATION: unsupported SNES cartridge board/media";return EmulatorError::backendFailure;}
            if(model==MRR_N64){loadFailure_="INTEGRATION_LIMITATION: unsupported N64 cartridge media/region or disk/RTC accessory";return EmulatorError::backendFailure;}
            loadFailure_="INTEGRATION_LIMITATION: unsupported cartridge storage/board metadata for "+std::string(models[model].id);return EmulatorError::unsupported;
        }}
    candidate->saveCount=unsigned(saveCount);
    candidate->saveDescription=saveFamily?"Save files disabled; cartridge storage is volatile":"INTEGRATION_LIMITATION: save-file persistence is not integrated for this ares system";
    std::array<std::optional<std::vector<uint8_t>>,3> initialSaves;
    try{
        if(!saveRoot_.empty()&&saveCount){
            if(model!=MRR_PS1&&saveCount!=1){loadFailure_="INTEGRATION_LIMITATION: multi-device cartridge save transactions are not integrated";return EmulatorError::unsupported;}
            const std::string_view family=model==MRR_PS1?"ps1":model==MRR_N64?"n64":models[model].format==CartridgeFormat::snes?"snes":
                model<=MRR_NES_PAL?"nes":model==MRR_MASTER_SYSTEM||model==MRR_MARK_III?"master-system":model==MRR_GBA?"gba":"mega-drive";
            for(int i=0;i<saveCount;++i){
                const unsigned card=std::string_view(devices[i].name)=="card-2.mcd"?1:0;
                const auto root=model==MRR_PS1&&candidate->cardProfiles[card]!="default"?saveRoot_/"profiles"/candidate->cardProfiles[card]:saveRoot_;
                const auto deviceDirectory=(std::filesystem::absolute(root)/"ares"/family/candidate->saveIdentity).lexically_normal();
                std::shared_ptr<PrivateSaveStore> store;
                if(state_)for(unsigned old=0;old<state_->saveStores.size();++old)
                    if(state_->saveNames[old]==devices[i].name&&state_->saveStores[old]->directory()==deviceDirectory)store=state_->saveStores[old];
                if(!store)store=std::make_shared<PrivateSaveStore>(root,family,candidate->saveIdentity,devices[i].name,devices[i].size);
                candidate->saveStores.push_back(std::move(store));candidate->saveNames.emplace_back(devices[i].name);
            }
        }
        if(state_&&state_->unsafeState)state_.reset();
        else if(!std::holds_alternative<std::monostate>(flushSaveData())){loadFailure_=saveDiagnostic();return EmulatorError::backendFailure;}
        if(!candidate->saveStores.empty()){
            candidate->saveDescription=model==MRR_PS1?"Private PS1 memory cards active; checkpoints wait for an idle card bus":"Private save files active (automatic checkpoints and close)";
            const std::string_view token="cartridge-save=cold-volatile";const auto at=firmwareIdentity.find(token);if(at!=std::string::npos)firmwareIdentity.replace(at,token.size(),"cartridge-save=private-files");
            for(unsigned i=0;i<candidate->saveStores.size();++i){
                initialSaves[i]=candidate->saveStores[i]->read();
                if(model==MRR_PS1){
                    const unsigned card=candidate->saveNames[i]=="card-2.mcd"?1:0;
                    if(candidate->cardProfiles[card]!="default"&&!initialSaves[i])throw std::runtime_error("Selected PS1 card profile is missing; create/import it explicitly first");
                }
                const auto hash=initialSaves[i]?cartridgeSha256(*initialSaves[i]):std::optional<std::string>{"new-empty-device"};if(!hash)throw std::runtime_error("Save identity hashing unavailable");
                firmwareIdentity+=model==MRR_PS1?"; initial-"+candidate->saveNames[i]+"="+*hash:"; initial-save="+*hash;
            }
        }else if(saveFamily&&!saveRoot_.empty()&&!saveCount)candidate->saveDescription=progressRestrictions?"No persistent cartridge device is connected":"No cartridge save device is declared";
    }catch(const std::exception& error){loadFailure_="INTEGRATION_LIMITATION: "+std::string(error.what());return EmulatorError::unreadableFile;}
    if(progressRestrictions&MRR_PROGRESS_DYNAMIC_EEPROM)candidate->saveDescription+="; INTEGRATION_LIMITATION: GBA EEPROM size detection remains native; persistent file lifecycle is not connected for dynamic-size EEPROM";
    if(progressRestrictions&MRR_PROGRESS_RTC)candidate->saveDescription+="; INTEGRATION_LIMITATION: GBA RTC peripheral/storage is not connected";
    if(progressRestrictions&MRR_PROGRESS_NES_NV_LAYOUT)candidate->saveDescription+="; INTEGRATION_LIMITATION: mixed or character NES 2.0 nonvolatile layouts are not connected to private files";
    candidate->firmwareIdentity=std::move(firmwareIdentity);
    const auto filename = path.filename().u8string();
    candidate->info = {path, std::string(filename.begin(), filename.end()), *digest, 0, 0, bytes.size()};
    candidate->model = model; candidate->disc=disc;
    state_.reset();
    const auto cue=path.generic_u8string();const std::string cueText(cue.begin(),cue.end());
    std::vector<MrrAresSaveData> saved;
    for(unsigned i=0;i<initialSaves.size();++i)if(initialSaves[i])saved.push_back({devices[i].name,initialSaves[i]->size(),initialSaves[i]->data()});
    candidate->core.reset(mrrAresOpenSession(model, bytes.data(), bytes.size(),firmware.data(),firmware.size(),disc?cueText.c_str():nullptr,saved.data(),unsigned(saved.size()),1,&candidate->options));
    if (!candidate->core) {loadFailure_=std::string("INTEGRATION_LIMITATION: ")+mrrAresLastLoadFailure(); return EmulatorError::backendFailure; }
    const double rate = mrrAresRate(candidate->core.get());
    if (!std::isfinite(rate) || rate < 45 || rate > 65) { return EmulatorError::backendFailure; }
    candidate->rate = static_cast<unsigned>(std::lround(rate * 10000.0));
    for (unsigned i = 0; i < mrrAresRegionCount(candidate->core.get()); ++i) {
        MrrAresRegion native{};
        if (!mrrAresRegion(candidate->core.get(), i, &native)) { return EmulatorError::backendFailure; }
        const auto bus = native.addressSpace == MRR_CPU_BUS ? MemoryAddressSpace::cpu :
            native.addressSpace == MRR_VIDEO_BUS ? MemoryAddressSpace::ppu : MemoryAddressSpace::unspecified;
        candidate->regions.push_back({native.id, native.base, native.size, native.bankSize, 0, MemoryView::physical, bus});
    }
    state_ = std::move(candidate);
    saveFailure_.clear();
    inputFailure_.clear();
    if(model==MRR_PS1&&!state_->saveStores.empty()&&!std::holds_alternative<std::monostate>(flushSaveData())){loadFailure_=saveDiagnostic();return EmulatorError::backendFailure;}
    return {};
}
EmulatorResult<> AresAdapter::unloadGame() {
    if (!state_) { return EmulatorError::wrongState; }
    if(!state_->unsafeState&&!std::holds_alternative<std::monostate>(flushSaveData()))return EmulatorError::backendFailure;
    state_.reset();
    return {};
}
EmulatorResult<> AresAdapter::reset() {
    if (!state_) { return EmulatorError::wrongState; }
    if(state_->unsafeState)return EmulatorError::wrongState;
    if(!std::holds_alternative<std::monostate>(flushSaveData()))return EmulatorError::backendFailure;
    mrrAresReset(state_->core.get());
    state_->frame = 0;
    state_->input = {};
    state_->portInputs = {};
    state_->costs = {};
    state_->observed = false;
    state_->restoredVideo = {};
    return {};
}
EmulatorResult<> AresAdapter::stepFrame(StepMode mode) {
    if (!state_ || state_->unsafeState || (mode == StepMode::singleFrame) != state_->paused) { return EmulatorError::wrongState; }
    const auto keysFor=[](const InputState& in){return (in.right ? MRR_RIGHT : 0) | (in.left ? MRR_LEFT : 0) | (in.up ? MRR_UP : 0) | (in.down ? MRR_DOWN : 0) |
        (in.primary || in.jumpPressed ? MRR_A : 0) | (in.secondary ? MRR_B : 0) | (in.select ? MRR_SELECT : 0) | (in.start ? MRR_START : 0) |
        (in.tertiary ? MRR_C : 0) | (in.faceX ? MRR_X : 0) | (in.faceY ? MRR_Y : 0) | (in.shoulderL ? MRR_L : 0) | (in.shoulderR ? MRR_R : 0) |
        (in.triggerZ ? MRR_Z : 0) | (in.cameraUp ? MRR_C_UP : 0) | (in.cameraDown ? MRR_C_DOWN : 0) |
        (in.cameraLeft ? MRR_C_LEFT : 0) | (in.cameraRight ? MRR_C_RIGHT : 0) |
        (in.triggerL2 ? MRR_L2 : 0) | (in.triggerR2 ? MRR_R2 : 0);};
    const auto& in=state_->input;const auto keys=keysFor(in);
    const auto axis = [](float v) { return std::isfinite(v) ? static_cast<int>(std::clamp(v, -1.F, 1.F) * 32767.F) : 0; };
    mrrAresAnalog(state_->core.get(), axis(in.analogX), -axis(in.analogY));
    for(unsigned port=1;port<4;++port)if(state_->options.controllerMask&(1U<<port)){
        const auto& value=state_->portInputs[port];
        if(!mrrAresPortInput(state_->core.get(),port,keysFor(value),axis(value.analogX),-axis(value.analogY)))return EmulatorError::backendFailure;
    }
    const auto result = mrrAresStep(state_->core.get(), keys);
    if (!result && state_->model != MRR_N64 && state_->model != MRR_PS1) { return EmulatorError::backendFailure; }
    const auto boundary=mrrAresBoundaryFlags(state_->core.get());
    state_->observed = (boundary&1U)!=0;
    if(boundary&2U)state_->restoredVideo={};
    else if(!state_->restoredVideo.pixels.empty())state_->restoredVideo.boundary=VideoBoundary::repeated;
    MrrAresCosts native{};
    mrrAresFrameCosts(state_->core.get(), &native);
    const auto ms = [](std::uint64_t ns) { return static_cast<double>(ns) / 1'000'000; };
    const double snapshot = ms(native.snapshot), pixels = ms(native.pixels), audio = ms(native.audio);
    const auto rsp=ms(native.captureRsp),rdp=ms(native.captureRdp);
    const auto gpu=ms(native.captureGpu),gte=ms(native.captureGte),vram=ms(native.captureVram);
    state_->costs = {std::max(0.0, ms(native.step) - snapshot - pixels - audio-rsp-rdp-gpu-gte-vram), snapshot, pixels, audio,rsp,rdp,gpu,gte,vram};
    ++state_->frame;
    if(!state_->saveStores.empty()&&state_->frame%300==0)static_cast<void>(flushSaveData());
    return {};
}
EmulatorResult<> AresAdapter::flushSaveData(){
    if(state_&&state_->unsafeState){saveFailure_="Native state recovery failed or is pending; persistent writes disabled. Reload content to resume.";return EmulatorError::wrongState;}
    if(!state_||state_->saveStores.empty())return {};
    if(owner_!=std::this_thread::get_id())return EmulatorError::wrongState;
    if(state_->model==MRR_PS1&&mrrAresPs1CardBusy(state_->core.get())){saveFailure_="PS1 card transfer is active; resume until the game finishes saving, then retry";return EmulatorError::wrongState;}
    try{std::array<MrrAresSaveData,3> data{};
        if(mrrAresExportSaves(state_->core.get(),data.data(),unsigned(data.size()))!=static_cast<int>(state_->saveStores.size()))throw std::runtime_error("Native persistent device export unavailable");
        std::array<const MrrAresSaveData*,3> selected{};
        for(unsigned i=0;i<state_->saveStores.size();++i){
            for(unsigned n=0;n<state_->saveStores.size();++n)
                if(data[n].name&&state_->saveNames[i]==data[n].name&&data[n].data&&data[n].size==state_->saveStores[i]->size())selected[i]=&data[n];
            if(!selected[i])throw std::runtime_error("Native persistent device identity/size changed; previous files retained");
        }
        for(unsigned i=0;i<state_->saveStores.size();++i)state_->saveStores[i]->commit({selected[i]->data,selected[i]->size});
        saveFailure_.clear();return {};
    }catch(const std::exception& error){saveFailure_="INTEGRATION_LIMITATION: "+std::string(error.what());return EmulatorError::backendFailure;}
}
std::string AresAdapter::saveDiagnostic()const {return !saveFailure_.empty()?saveFailure_:state_?state_->saveDescription:"No cartridge save session";}
bool AresAdapter::saveFilesActive()const noexcept{return state_&&!state_->unsafeState&&!state_->saveStores.empty();}
std::vector<ProgressDevice> AresAdapter::progressDevices()const{
    std::vector<ProgressDevice> result;
    if(state_)for(const auto& store:state_->saveStores){
        auto device=store->metadata();
        if(state_->model==MRR_PS1)device.profile=state_->cardProfiles[device.device=="card-2.mcd"?1:0];
        if(state_->unsafeState){device.persistenceActive=false;device.warnings.push_back("Native state recovery is incomplete; progress writes are disabled");}
        result.push_back(std::move(device));
    }
    return result;
}
ProgressMediaCapabilities AresAdapter::progressMediaCapabilities()const{
    const bool cards=state_&&state_->model==MRR_PS1&&!state_->unsafeState&&!state_->saveRoot.empty();
    return {saveFilesActive(),cards,cards,cards?"Pause the game and confirm it has finished saving before changing cards":"Cartridge saves load with their media; unload before importing/restoring them"};
}
EmulatorResult<std::string> AresAdapter::backupProgressDevice(std::string_view device){
    if(!state_)return EmulatorError::wrongState;
    const auto entry=std::ranges::find(state_->saveNames,device);
    if(entry==state_->saveNames.end())return EmulatorError::unsupported;
    const auto saved=flushSaveData();if(const auto* error=std::get_if<EmulatorError>(&saved))return *error;
    try{return state_->saveStores[std::size_t(entry-state_->saveNames.begin())]->backup();}
    catch(const std::exception& e){saveFailure_=std::string("INTEGRATION_LIMITATION: ")+e.what();return EmulatorError::backendFailure;}
}
EmulatorResult<> AresAdapter::attachProgressDevice(const ProgressAttachment& request){
    if(!state_||owner_!=std::this_thread::get_id())return EmulatorError::wrongState;
    if(state_->model!=MRR_PS1||state_->saveRoot.empty())return EmulatorError::unsupported;
    if(!state_->paused||state_->unsafeState||mrrAresPs1CardBusy(state_->core.get())){
        saveFailure_="Pause the game after its card transfers finish before changing cards";return EmulatorError::wrongState;
    }
    const int port=request.device=="card-1.mcd"?0:request.device=="card-2.mcd"?1:-1;
    if(port<0||!validProgressProfile(request.profile))return EmulatorError::invalidContent;
    try{
        const auto root=request.profile=="default"?state_->saveRoot:state_->saveRoot/"profiles"/request.profile;
        const auto directory=(std::filesystem::absolute(root)/"ares"/"ps1"/state_->saveIdentity).lexically_normal();
        std::shared_ptr<PrivateSaveStore> candidate;
        auto old=std::ranges::find(state_->saveNames,request.device);
        if(old!=state_->saveNames.end()){
            const auto& active=state_->saveStores[std::size_t(old-state_->saveNames.begin())];
            if(active->directory()==directory)candidate=active;
        }
        if(!candidate)candidate=std::make_shared<PrivateSaveStore>(root,"ps1",state_->saveIdentity,request.device,128*1024);
        auto initial=candidate->read();
        if(request.createNew&&initial){saveFailure_="Card profile already exists; no card was replaced";return EmulatorError::invalidContent;}
        if(!request.createNew&&!initial){saveFailure_="Selected card profile is missing; create/import it explicitly first";return EmulatorError::unreadableFile;}
        if(initial&&!media::validPs1RawCard(*initial)){saveFailure_="Selected card has an invalid native format; current card retained";return EmulatorError::invalidContent;}
        const auto flushed=flushSaveData();if(const auto* error=std::get_if<EmulatorError>(&flushed))return *error;
        if(initial)initial=candidate->read(); // Same active profile must use its just-completed checkpoint.
        state_->restrictedConfiguration=true;
        const bool connected=mrrAresPs1CardMount(state_->core.get(),unsigned(port),1,initial?initial->data():nullptr,initial?initial->size():0)!=0;
        const auto mask=mrrAresPs1CardMask(state_->core.get());
        if(!connected){
            if(!(mask&(1U<<port))&&old!=state_->saveNames.end()){
                const auto index=std::size_t(old-state_->saveNames.begin());state_->saveNames.erase(old);state_->saveStores.erase(state_->saveStores.begin()+index);
            }
            state_->options.ps1CardMask=mask;state_->saveCount=unsigned(state_->saveStores.size());
            saveFailure_="Native card connection failed; inspect the actual port. Previous private files were retained";return EmulatorError::backendFailure;
        }
        if(old!=state_->saveNames.end())state_->saveStores[std::size_t(old-state_->saveNames.begin())]=std::move(candidate);
        else{state_->saveNames.push_back(request.device);state_->saveStores.push_back(std::move(candidate));}
        state_->cardProfiles[unsigned(port)]=request.profile;state_->options.ps1CardMask=mask;
        state_->saveCount=unsigned(state_->saveStores.size());state_->restrictedConfiguration=true;
        state_->saveDescription="Private PS1 memory cards active; checkpoints wait for an idle card bus";
        state_->firmwareIdentity+="; runtime-card="+request.device+":"+request.profile;
        // Bind persistence to the NEW physical card before writing any new data.
        // A failed commit leaves it selected for retry and retains the old profile.
        return flushSaveData();
    }catch(const std::exception& e){saveFailure_=std::string("INTEGRATION_LIMITATION: ")+e.what();return EmulatorError::backendFailure;}
}
EmulatorResult<> AresAdapter::detachProgressDevice(std::string_view device){
    if(!state_||owner_!=std::this_thread::get_id())return EmulatorError::wrongState;
    if(state_->model!=MRR_PS1)return EmulatorError::unsupported;
    if(!state_->paused||state_->unsafeState||mrrAresPs1CardBusy(state_->core.get())){saveFailure_="Pause after the game finishes saving before detaching cards";return EmulatorError::wrongState;}
    const int port=device=="card-1.mcd"?0:device=="card-2.mcd"?1:-1;
    const auto old=std::ranges::find(state_->saveNames,device);
    if(port<0||old==state_->saveNames.end())return EmulatorError::unsupported;
    const auto flushed=flushSaveData();if(const auto* error=std::get_if<EmulatorError>(&flushed))return *error;
    if(!mrrAresPs1CardMount(state_->core.get(),unsigned(port),0,nullptr,0)){saveFailure_="Native card detach was refused; current profile retained";return EmulatorError::backendFailure;}
    const auto index=std::size_t(old-state_->saveNames.begin());state_->saveNames.erase(old);state_->saveStores.erase(state_->saveStores.begin()+index);
    state_->options.ps1CardMask=mrrAresPs1CardMask(state_->core.get());state_->saveCount=unsigned(state_->saveStores.size());
    state_->restrictedConfiguration=true;state_->firmwareIdentity+="; runtime-card-detach="+std::to_string(port+1);
    state_->saveDescription=state_->saveCount?"Private PS1 memory cards active; checkpoints wait for an idle card bus":"No PS1 memory cards attached; existing private profiles were retained";
    saveFailure_.clear();return {};
}
EmulatorResult<std::vector<std::byte>> AresAdapter::exportBattery()const{
    if(state_&&state_->unsafeState)return EmulatorError::wrongState;
    if(!state_||state_->saveCount!=1||state_->model==MRR_PS1)return EmulatorError::unsupported;
    std::array<MrrAresSaveData,3> data{};
    if(mrrAresExportSaves(state_->core.get(),data.data(),unsigned(data.size()))!=1)return EmulatorError::backendFailure;
    const auto bytes=std::as_bytes(std::span(data[0].data,data[0].size));return std::vector<std::byte>(bytes.begin(),bytes.end());
}
EmulatorResult<> AresAdapter::setInput(InputState input) {
    if (!state_) { return EmulatorError::wrongState; }
    state_->input = input;
    return {};
}
EmulatorResult<> AresAdapter::setPortInput(unsigned port,InputState input){
    if(!state_||owner_!=std::this_thread::get_id())return EmulatorError::wrongState;
    if(port>=4||!(state_->options.controllerMask&(1U<<port)))return EmulatorError::unsupported;
    if(!port)return setInput(input);
    state_->portInputs[port]=input;return {};
}
EmulatorResult<> AresAdapter::pause() {
    if (!state_ || state_->paused) { return EmulatorError::wrongState; }
    state_->paused = true;
    static_cast<void>(flushSaveData());
    return {};
}
EmulatorResult<> AresAdapter::resume() {
    if (!state_ || !state_->paused) { return EmulatorError::wrongState; }
    state_->paused = false;
    return {};
}
EmulatorResult<> AresAdapter::readMemory(std::string_view id, std::uint64_t offset, std::span<std::byte> out) const {
    if (!state_) { return EmulatorError::wrongState; }
    const auto item = std::ranges::find(state_->regions, id, &MemoryRegion::id);
    if (item == state_->regions.end()) { return EmulatorError::unsupported; }
    if (offset > item->size || out.size() > item->size - offset) { return EmulatorError::invalidAddress; }
    if (!state_->observed && id != "cartridge-wiring" && id != "chr-rom") { return EmulatorError::wrongState; }
    const auto* ptr = mrrAresMemory(state_->core.get(), static_cast<unsigned>(item - state_->regions.begin()));
    if (!ptr) { return EmulatorError::unsupported; }
    std::ranges::copy(std::as_bytes(std::span(ptr + offset, out.size())), out.begin());
    return {};
}
EmulatorResult<std::span<const MemoryRegion>> AresAdapter::memoryRegions() const {
    if (!state_) { return EmulatorError::wrongState; }
    return std::span<const MemoryRegion>(state_->regions);
}
EmulatorResult<VideoFrame> AresAdapter::videoFrame() const {
    if (!state_) { return EmulatorError::wrongState; }
    if(!state_->restoredVideo.pixels.empty()){
        const auto &v=state_->restoredVideo;
        return VideoFrame{v.width,v.height,v.width*4,std::as_bytes(std::span(v.pixels)),state_->frame,v.boundary};
    }
    const auto& model = models[state_->model];
    unsigned w{}, h{};
    const auto* data = mrrAresVideo(state_->core.get(), &w, &h);
    if (!w || !h) {
        static const auto black = [] {
            std::array<std::uint8_t, 320 * 240 * 4> pixels{};
            for (size_t i = 3; i < pixels.size(); i += 4) { pixels[i] = 255; }
            return pixels;
        }();
        return VideoFrame{model.width, model.height, model.width * 4,
            std::as_bytes(std::span(black).first(model.width * model.height * 4)), 0, VideoBoundary::unavailable};
    }
    return VideoFrame{w, h, w * 4, std::as_bytes(std::span(data, w * h * 4)), state_->frame, VideoBoundary::rendered};
}
EmulatorResult<AudioSamples> AresAdapter::audioSamples() const {
    if (!state_) { return EmulatorError::wrongState; }
    unsigned size{};
    const auto* source = mrrAresAudio(state_->core.get(), &size);
    return AudioSamples{48000, 2, std::span(source, size)};
}
SystemInformation AresAdapter::systemInformation() const noexcept {
    auto caps = Capability::input | Capability::video | Capability::audio | Capability::pause | Capability::singleStep;
    if(state_&&owner_==std::this_thread::get_id()&&stateCapabilities().save)caps=caps|Capability::saveStates;
    if(state_&&state_->saveCount==1&&state_->model!=MRR_PS1)caps=caps|Capability::batteryData;
    if (state_ && !state_->regions.empty()) {
        caps = caps | Capability::memory;
        for (const auto& region : state_->regions) {
            if (region.id == "cpu-ram" || region.id == "rdram") { caps = caps | Capability::workRam; }
            else if(region.id=="save-ram"){caps=caps|Capability::cartridgeRam;}
            else if (region.id == "vram" || region.id == "ciram") { caps = caps | Capability::videoRam; }
            else if (region.id == "oam" || region.id == "sprite-table") { caps = caps | Capability::spriteMemory; }
            else if (region.id == "palette") { caps = caps | Capability::paletteMemory; }
            else if (region.id.ends_with("-state")) { caps = caps | Capability::ioRegisters; }
        }
    }
    const auto model = state_ ? state_->model : system_.value_or(0);
    return {models[model].id, state_ ? state_->rate : 0, 10000, caps, models[model].controller};
}
EmulatorResult<std::uint64_t> AresAdapter::frameNumber() const noexcept {
    return state_ ? EmulatorResult<std::uint64_t>(state_->frame) : EmulatorError::wrongState;
}
const CartridgeInfo* AresAdapter::cartridge() const noexcept { return state_ ? &state_->info : nullptr; }
bool AresAdapter::paused() const noexcept { return state_ && state_->paused; }
std::optional<EmulatorFrameCosts> AresAdapter::frameCosts() const noexcept {
    return state_ && state_->frame ? std::optional(state_->costs) : std::nullopt;
}
bool AresAdapter::selectSystem(std::string_view system) noexcept {
    if (system.empty()) { system_.reset(); return true; }
    const auto it = std::ranges::find(models, system, &Model::id);
    if (it == models.end()) { return false; }
    const unsigned index = static_cast<unsigned>(it - models.begin());
    if (!mrrAresSupports(index)) { return false; }
    system_ = index;
    return true;
}
std::span<const std::string_view> AresAdapter::availableSystems() noexcept {
    static const auto supported = [] {
        std::array<std::string_view, models.size()> found{};
        unsigned count{};
        for (unsigned i = 0; i < models.size(); ++i) { if (mrrAresSupports(i)) { found[count++] = models[i].id; } }
        return found;
    }();
    return std::span(supported).first(static_cast<size_t>(std::ranges::find(supported, std::string_view{}) - supported.begin()));
}
bool AresAdapter::graphicsCapture(bool enabled) noexcept {
    if (!state_) { return false; }
    mrrAresCapture(state_->core.get(), enabled);
    return true;
}
savestate::Capabilities AresAdapter::stateCapabilities() const {
    if(!state_||owner_!=std::this_thread::get_id())return {false,false,{},"Load a cartridge on the owner thread first"};
    const auto marker=std::string(mrrAresStateCompatibility(state_->core.get()));
    if(state_->unsafeState)return {false,false,marker,"Native recovery incomplete; reload content before continuing",savestate::Status::loadFailed};
    const auto& sha=state_->info.sha256;
    if(state_->restrictedConfiguration)return {false,false,marker,"This peripheral/media configuration has not been qualified for production native states; normal game-progress files remain separate",savestate::Status::notYetVerified};
    if(state_->disc){
        const bool measuredBios=state_->firmwareIdentity.find("firmware-sha256=11052b6499e466bbf0a709b1f9cb6834a9418e66680387912451e971cf8a1fef")!=std::string::npos;
        const bool measured=measuredBios&&(sha=="5329eafe1d9456b95609cc134678e16173fb85538bab89a35ca58d1f7cdfe537"||sha=="7708ae170f1cd3c55f21703d66001d33d4ba1980556f709228bf231f34e4c019");
        return {false,false,marker,measured?"Disc save/load APIs succeeded, but measured full-RAM continuation differs. Cause unconfirmed; states disabled for this title. See Milestone23-6Investigation.md":"Disc state continuation has not been qualified for this content. Original experimental PS1 remains available.",measured?savestate::Status::continuationFailed:savestate::Status::notYetVerified};
    }
    if(state_->model==MRR_N64){
        const bool owned=sha=="88e9918ce849728b877b6a509b8ef60f23346d69a14304d15e42868a00e188d2";
        if(owned)return {false,false,marker,"N64 GPU state load restores measured RAM continuation but loses native video. Cause unconfirmed; states remain gated. See Milestone23-6Investigation.md",savestate::Status::presentationFailed};
        const bool measuredPif=state_->firmwareIdentity.find("firmware-sha256=fa7b09795ef1e54461e59f6f2d902368133e3f1cd980e34383e6a780d74beffd")!=std::string::npos&&
            state_->firmwareIdentity.find("cartridge-save=cold-volatile")!=std::string::npos;
        if(measuredPif&&sha=="17ce077343c6133f8c9f2d6d6d9a4ab62c8cd2aa57c40aea1f490b4c8bb21d91")return {false,false,marker,"Measured accelerated N64 save/load succeeds and immediate RAM restores, but full-RAM and video continuation differ. Cause unconfirmed; states remain gated. See Milestone23-6Investigation.md",savestate::Status::continuationFailed};
        if(measuredPif&&sha=="49acd3885f13b0730119b78fb970911cc8aba614fe383368015c21565983368d")return {false,false,marker,"Measured accelerated N64 save/load and full-RAM continuation match, but native video differs after restoration. Cause unconfirmed; states remain gated. See Milestone23-6Investigation.md",savestate::Status::presentationFailed};
        return {false,false,marker,"This N64 content/configuration is not qualified for production states. See the measured per-title outcomes in Milestone23-6Investigation.md",savestate::Status::notYetVerified};
    }
    return {!marker.empty(),!marker.empty(),marker,"Pinned native synchronized serialization; see per-system tested scope and raw PCM restrictions",savestate::Status::supportedWithRestrictions};
}
savestate::Result<savestate::Image> AresAdapter::saveState() {
    using namespace savestate;
    if(owner_!=std::this_thread::get_id())return Error{ErrorCode::wrongThread,"State requests must run on the emulator owner thread"};
    if(!state_)return Error{ErrorCode::wrongState,"No cartridge loaded"};
    if(state_->unsafeState)return Error{ErrorCode::wrongState,"Reload content after failed native state recovery; persistent writes remain disabled"};
    if(!stateCapabilities().save)return Error{ErrorCode::unsupported,stateCapabilities().reason};
    const std::uint8_t* bytes{};std::size_t size{};
    if(!mrrAresSaveState(state_->core.get(),&bytes,&size)||!bytes||size>maxPayloadBytes)
        return Error{ErrorCode::nativeFailure,"Native synchronized serialization unavailable or failed"};
    Image image;image.payload.assign(bytes,bytes+size);image.frame=state_->frame;
    unsigned count{};const auto* pcm=mrrAresAudio(state_->core.get(),&count);
    if(pcm&&count)image.boundaryAudio.assign(pcm,pcm+count);
    try{image.adapter=publication(std::get<VideoFrame>(videoFrame()));}
    catch(const std::exception &e){return Error{ErrorCode::invalid,e.what()};}
    if(!seal(image))return Error{ErrorCode::nativeFailure,"Native state integrity hashing failed"};
    return image;
}
savestate::Result<> AresAdapter::loadState(const savestate::Image &image) {
    using namespace savestate;
    if(owner_!=std::this_thread::get_id())return Error{ErrorCode::wrongThread,"State requests must run on the emulator owner thread"};
    if(!state_)return Error{ErrorCode::wrongState,"No cartridge loaded"};
    // UI capabilities stay disabled in quarantine. The transaction must still
    // be able to attempt its genuine backup through this internal load path.
    if(state_->model==MRR_N64||state_->disc||state_->restrictedConfiguration)return Error{ErrorCode::unsupported,stateCapabilities().reason};
    if(image.payload.size()<533 || !intact(image))return Error{ErrorCode::invalid,"Native state length/checksum mismatch"};
    PublishedVideo video;
    try{video=publication(image.adapter);}
    catch(const std::exception &e){return Error{ErrorCode::invalid,e.what()};}
    if(!mrrAresLoadState(state_->core.get(),image.payload.data(),image.payload.size())){
        state_->unsafeState=true;
        return Error{ErrorCode::nativeFailure,"ares rejected the state; recovery may be required",true};
    }
    state_->unsafeState=false;saveFailure_.clear();
    state_->restoredVideo=std::move(video);state_->frame=image.frame;
    state_->input={};state_->portInputs={};state_->observed=true;state_->costs={};
    return {};
}
} // namespace mrr
