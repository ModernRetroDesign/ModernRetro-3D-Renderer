#include "AresAdapter.hpp"
#include "AresBridge.h"
#include <ModernRetro3dRenderer/CartridgeSession.hpp>
#include <ModernRetro3dRenderer/CartridgeLayout.hpp>
#include <ModernRetro3dRenderer/GameLibrary.hpp>

#include <algorithm>
#include <cmath>
#include <fstream>

namespace mrr {
namespace {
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
        if(!std::ranges::equal(bytes.subspan(0x4c,10),std::string_view("MRRPS1DEMO"))) return EmulatorError::unsupported;
        const auto word=[&](unsigned at){return uint32_t(bytes[at])|uint32_t(bytes[at+1])<<8|uint32_t(bytes[at+2])<<16|uint32_t(bytes[at+3])<<24;};
        const auto entry=word(0x10),target=word(0x18),length=word(0x1c);
        if(target<0x80010000||target>=0x80200000||(target&3)||(entry&3)||length!=bytes.size()-2048||
            length>0x80200000-target||entry<target||entry>=target+length) return EmulatorError::invalidContent;
        break;
    }
    case CartridgeFormat::n64:
        if (bytes.size() != 0x20000) { return EmulatorError::unsupported; }
        if (!std::ranges::equal(bytes.subspan(0x40, 6), std::string_view("MRRN64"))) { return EmulatorError::unsupported; }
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
        if (bytes[0x1b0] == 'R' && bytes[0x1b1] == 'A') { return EmulatorError::unsupported; }
        break;
    case CartridgeFormat::snes:
        if (bytes.size() < 32768 || bytes.size() > 4 * 1024 * 1024 || bytes.size() % 32768) { return EmulatorError::invalidContent; }
        if (bytes[0x7fd6] || bytes[0x7fd8]) { return EmulatorError::unsupported; } // ROM-only LoROM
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
    std::unique_ptr<MrrAres, decltype(&mrrAresClose)> core{nullptr, mrrAresClose};
    CartridgeInfo info;
    EmulatorFrameCosts costs{};
    std::vector<MemoryRegion> regions;
    InputState input;
    std::uint64_t frame{};
    unsigned model{}, rate{};
    bool paused{}, observed{};
};

AresAdapter::AresAdapter() = default;
AresAdapter::~AresAdapter() { shutdown(); }
bool AresAdapter::configureFirmware(const std::filesystem::path &root) {
    firmwareRoot_=root;return root.empty()||std::filesystem::is_directory(root);
}
std::string AresAdapter::configurationIdentity() const {return state_?state_->firmwareIdentity:std::string{};}
EmulatorResult<> AresAdapter::initialize() {
    if (initialized_) { return EmulatorError::wrongState; }
    initialized_ = true;
    return {};
}
void AresAdapter::shutdown() noexcept { state_.reset(); initialized_ = false; }
EmulatorResult<> AresAdapter::loadGame(std::string_view game) {
    return loadRom(std::filesystem::path(std::u8string(game.begin(), game.end())));
}
EmulatorResult<> AresAdapter::loadRom(const std::filesystem::path& path) {
    if (!initialized_) { return EmulatorError::wrongState; }
    std::error_code ec;
    if (!std::filesystem::is_regular_file(path, ec)) { return EmulatorError::unreadableFile; }
    const auto size = std::filesystem::file_size(path, ec);
    if (ec) { return EmulatorError::unreadableFile; }
    auto extension=path.extension().string();std::ranges::transform(extension,extension.begin(),[](unsigned char c){return char(std::tolower(c));});
    const bool disc=extension==".cue";
    if (size < (disc?1U:16U) || size > (disc?1024U*1024U:32U * 1024 * 1024)) { return EmulatorError::invalidContent; }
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
    if (!std::holds_alternative<std::monostate>(validation)) { return validation; }}
    auto digest = cartridgeSha256(bytes);
    if(disc){try{digest=compatibility::inspectCue(path).sha256;}catch(const std::exception &){return EmulatorError::invalidContent;}}
    if (!digest) { return EmulatorError::backendFailure; }
    std::vector<std::uint8_t> firmware;
    std::string firmwareIdentity;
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
    candidate->firmwareIdentity=std::move(firmwareIdentity);
    const auto filename = path.filename().u8string();
    candidate->info = {path, std::string(filename.begin(), filename.end()), *digest, 0, 0, bytes.size()};
    candidate->model = model;
    state_.reset();
    const auto cue=path.generic_u8string();const std::string cueText(cue.begin(),cue.end());
    candidate->core.reset(mrrAresOpenConfigured(model, bytes.data(), bytes.size(),firmware.data(),firmware.size(),disc?cueText.c_str():nullptr));
    if (!candidate->core) { return EmulatorError::backendFailure; }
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
    return {};
}
EmulatorResult<> AresAdapter::unloadGame() {
    if (!state_) { return EmulatorError::wrongState; }
    state_.reset();
    return {};
}
EmulatorResult<> AresAdapter::reset() {
    if (!state_) { return EmulatorError::wrongState; }
    mrrAresReset(state_->core.get());
    state_->frame = 0;
    state_->input = {};
    state_->costs = {};
    state_->observed = false;
    return {};
}
EmulatorResult<> AresAdapter::stepFrame(StepMode mode) {
    if (!state_ || (mode == StepMode::singleFrame) != state_->paused) { return EmulatorError::wrongState; }
    const auto& in = state_->input;
    const unsigned keys = (in.right ? MRR_RIGHT : 0) | (in.left ? MRR_LEFT : 0) | (in.up ? MRR_UP : 0) | (in.down ? MRR_DOWN : 0) |
        (in.primary || in.jumpPressed ? MRR_A : 0) | (in.secondary ? MRR_B : 0) | (in.select ? MRR_SELECT : 0) | (in.start ? MRR_START : 0) |
        (in.tertiary ? MRR_C : 0) | (in.faceX ? MRR_X : 0) | (in.faceY ? MRR_Y : 0) | (in.shoulderL ? MRR_L : 0) | (in.shoulderR ? MRR_R : 0) |
        (in.triggerZ ? MRR_Z : 0) | (in.cameraUp ? MRR_C_UP : 0) | (in.cameraDown ? MRR_C_DOWN : 0) |
        (in.cameraLeft ? MRR_C_LEFT : 0) | (in.cameraRight ? MRR_C_RIGHT : 0) |
        (in.triggerL2 ? MRR_L2 : 0) | (in.triggerR2 ? MRR_R2 : 0);
    const auto axis = [](float v) { return std::isfinite(v) ? static_cast<int>(std::clamp(v, -1.F, 1.F) * 32767.F) : 0; };
    mrrAresAnalog(state_->core.get(), axis(in.analogX), -axis(in.analogY));
    const auto result = mrrAresStep(state_->core.get(), keys);
    if (!result && state_->model != MRR_N64 && state_->model != MRR_PS1) { return EmulatorError::backendFailure; }
    state_->observed = result == 1;
    MrrAresCosts native{};
    mrrAresFrameCosts(state_->core.get(), &native);
    const auto ms = [](std::uint64_t ns) { return static_cast<double>(ns) / 1'000'000; };
    const double snapshot = ms(native.snapshot), pixels = ms(native.pixels), audio = ms(native.audio);
    const auto rsp=ms(native.captureRsp),rdp=ms(native.captureRdp);
    const auto gpu=ms(native.captureGpu),gte=ms(native.captureGte),vram=ms(native.captureVram);
    state_->costs = {std::max(0.0, ms(native.step) - snapshot - pixels - audio-rsp-rdp-gpu-gte-vram), snapshot, pixels, audio,rsp,rdp,gpu,gte,vram};
    ++state_->frame;
    return {};
}
EmulatorResult<> AresAdapter::setInput(InputState input) {
    if (!state_) { return EmulatorError::wrongState; }
    state_->input = input;
    return {};
}
EmulatorResult<> AresAdapter::pause() {
    if (!state_ || state_->paused) { return EmulatorError::wrongState; }
    state_->paused = true;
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
    std::ranges::copy(std::as_bytes(std::span(ptr + offset, out.size())), out.begin());
    return {};
}
EmulatorResult<std::span<const MemoryRegion>> AresAdapter::memoryRegions() const {
    if (!state_) { return EmulatorError::wrongState; }
    return std::span<const MemoryRegion>(state_->regions);
}
EmulatorResult<VideoFrame> AresAdapter::videoFrame() const {
    if (!state_) { return EmulatorError::wrongState; }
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
    if (state_ && !state_->regions.empty()) {
        caps = caps | Capability::memory;
        for (const auto& region : state_->regions) {
            if (region.id == "cpu-ram" || region.id == "rdram") { caps = caps | Capability::workRam; }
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
    if (!state_ || (state_->model != MRR_N64 && state_->model != MRR_PS1)) { return false; }
    mrrAresCapture(state_->core.get(), enabled);
    return true;
}
} // namespace mrr
