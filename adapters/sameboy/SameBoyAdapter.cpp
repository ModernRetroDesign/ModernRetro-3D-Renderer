#include "SameBoyAdapter.hpp"
#include "SameBoyBridge.h"
#include "SameBoyBoot.hpp"
#include <ModernRetro3dRenderer/StatePublication.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <fstream>
#include <iostream>
#include <optional>
#include <vector>

namespace mrr {
namespace {
static_assert(std::endian::native == std::endian::little);
constexpr unsigned audioRate = 48'000;
constexpr std::size_t maxRomBytes = 8 * 1024 * 1024, maxRamBytes = 128 * 1024;

EmulatorResult<CartridgeInfo> inspectRom(const std::filesystem::path& path, std::vector<std::uint8_t>& image) {
    std::error_code error;
    if (!std::filesystem::is_regular_file(path, error)) { return EmulatorError::unreadableFile; }
    const auto size = std::filesystem::file_size(path, error);
    if (error) { return EmulatorError::unreadableFile; }
    if (size < 32 * 1024 || size > maxRomBytes || size % (16 * 1024)) { return EmulatorError::invalidContent; }
    image.resize(static_cast<std::size_t>(size));
    std::ifstream input(path, std::ios::binary);
    if (!input.read(reinterpret_cast<char*>(image.data()), static_cast<std::streamsize>(image.size())) ||
        input.peek() != EOF) { return EmulatorError::unreadableFile; }
    if (gameBoyDeclaredRomSize(image) != image.size()) { return EmulatorError::invalidContent; }
    const auto hash = cartridgeSha256(image);
    if (!hash) { return EmulatorError::backendFailure; }
    const auto flag = image[0x143];
    std::string title;
    const auto titleEnd = flag & 0x80 ? 0x13fU : 0x144U;
    for (std::size_t i = 0x134; i < titleEnd && image[i]; ++i) {
        const unsigned value = image[i];
        title += value >= 32 && value < 127 ? static_cast<char>(value) : '?';
    }
    return CartridgeInfo{path, std::move(title), *hash, image[0x147], flag, image.size()};
}
struct RawRegion {
    MrrGbRegion native;
    std::string_view id;
    std::uint16_t base;
    unsigned bankBytes;
};
constexpr std::array rawRegions{
    RawRegion{MRR_GB_WRAM, "wram", 0xc000, 0x1000},
    RawRegion{MRR_GB_HRAM, "hram", 0xff80, 0x7f},
    RawRegion{MRR_GB_VRAM, "vram", 0x8000, 0x2000},
    RawRegion{MRR_GB_OAM, "oam", 0xfe00, 0xa0},
    RawRegion{MRR_GB_IO, "io", 0xff00, 0x80},
    RawRegion{MRR_GB_IE, "ie", 0xffff, 1},
    RawRegion{MRR_GB_CART_RAM, "cart-ram", 0xa000, 0x2000},
    RawRegion{MRR_GB_BG_PALETTE, "bg-palette", 0xff69, 64},
    RawRegion{MRR_GB_OBJ_PALETTE, "obj-palette", 0xff6b, 64},
    RawRegion{MRR_GB_GRAPHICS_MODE, "graphics-mode", 0, 1}
};
} // namespace

struct SameBoyAdapter::State {
    MrrGb* gb{};
    CartridgeInfo info;
    bool color{}, paused{}, graphicsEnabled = true;
    std::uint64_t frame{};
    VideoBoundary boundary{};
    InputState input;
    std::array<std::uint32_t, gbWidth * gbHeight> screen{};
    std::array<std::uint32_t, gbWidth * gbHeight> completed{};
    std::vector<MemoryRegion> regions;
    std::array<std::vector<std::byte>, rawRegions.size()> bytes;
    std::array<float, audioRate / 10 * 2> audio{};
    std::size_t audioCount{};
    std::shared_ptr<PrivateSaveStore> saveStore;
    bool unsafeProgress{};

    ~State() { mrrGbDestroy(gb); }

    static void onAudio(void* user, std::int16_t left, std::int16_t right) {
        auto& state = *static_cast<State*>(user);
        if (state.audioCount + 2 <= state.audio.size()) {
            state.audio[state.audioCount++] = left / 32768.F;
            state.audio[state.audioCount++] = right / 32768.F;
        }
    }

    void captureMemory() {
        regions.clear();
        for (std::size_t i = 0; i < rawRegions.size(); ++i) {
            const auto& spec = rawRegions[i];
            auto& output = bytes[i];
            output.clear();
            if (!graphicsEnabled && (spec.native == MRR_GB_VRAM || spec.native == MRR_GB_OAM ||
                spec.native == MRR_GB_IO || spec.native == MRR_GB_BG_PALETTE || spec.native == MRR_GB_OBJ_PALETTE ||
                spec.native == MRR_GB_GRAPHICS_MODE)) continue;
            if (!color && (spec.native == MRR_GB_BG_PALETTE || spec.native == MRR_GB_OBJ_PALETTE)) { continue; }
            std::size_t count{};
            std::uint16_t bank{};
            const auto* start = static_cast<const std::byte*>(mrrGbMemory(gb, spec.native, &count, &bank));
            if (!start || !count || count > maxRamBytes) { continue; }
            output.assign(start, start + count);
            regions.push_back({spec.id, spec.base, count, std::min<std::size_t>(spec.bankBytes, count), bank});
        }
    }
    void initializeSnapshots() {
        boundary = VideoBoundary::unavailable;
        frame = 0;
        input = {};
        audioCount = 0;
        completed.fill(0xff000000);
        screen.fill(0xff000000);
        captureMemory();
    }
};

SameBoyAdapter::SameBoyAdapter() = default;
SameBoyAdapter::~SameBoyAdapter() { shutdown(); }

EmulatorResult<> SameBoyAdapter::initialize() {
    if (initialized_) { return EmulatorError::wrongState; }
    initialized_ = true;
    owner_ = std::this_thread::get_id();
    return {};
}
void SameBoyAdapter::shutdown() noexcept {
    try {
        if (!std::holds_alternative<std::monostate>(flushSaveData())) std::cerr << saveDiagnostic() << '\n';
    } catch (...) { std::cerr << "Private SameBoy progress flush failed during shutdown\n"; }
    state_.reset();
    initialized_ = false;
}
EmulatorResult<> SameBoyAdapter::loadGame(std::string_view game) {
    return loadRom(std::filesystem::path(std::u8string(game.begin(), game.end())));
}
EmulatorResult<> SameBoyAdapter::loadRom(const std::filesystem::path& path) {
    if (!initialized_) { return EmulatorError::wrongState; }
    if (owner_ != std::this_thread::get_id()) return EmulatorError::wrongState;
    loadFailure_.clear();
    std::vector<std::uint8_t> image;
    auto metadata = inspectRom(path, image);
    if (const auto* error = std::get_if<EmulatorError>(&metadata)) { return *error; }
    auto next = std::make_unique<State>();
    next->info = std::get<CartridgeInfo>(std::move(metadata));
    if (selectedColor_ == false && next->info.colorFlag == 0xc0) { return EmulatorError::unsupported; }
    next->color = selectedColor_.value_or((next->info.colorFlag & 0x80) != 0);
    const auto boot = next->color ? std::span<const std::uint8_t>(sameboy_boot::cgb) : std::span<const std::uint8_t>(sameboy_boot::dmg);
    next->gb = mrrGbCreate(next->color, boot.data(), boot.size(), next->screen.data(), audioRate, State::onAudio, next.get());
    if (!next->gb) { return EmulatorError::backendFailure; }
    mrrGbLoad(next->gb, image.data(), image.size());
    mrrGbReset(next->gb);
    if (state_ && !state_->unsafeProgress && !std::holds_alternative<std::monostate>(flushSaveData())) {
        loadFailure_ = saveDiagnostic(); return EmulatorError::backendFailure;
    }
    try {
        const auto size = mrrGbBatterySize(next->gb);
        if (!saveRoot_.empty() && size) {
            if (size > maxRamBytes + 4096) throw std::runtime_error("Native battery size exceeds the supported budget");
            const auto system = next->color ? "gameboy-color" : "gameboy";
            const auto directory = (std::filesystem::absolute(saveRoot_) / "sameboy" / system / next->info.sha256).lexically_normal();
            if (state_ && state_->saveStore && state_->saveStore->directory() == directory)
                next->saveStore = state_->saveStore;
            else next->saveStore = std::make_shared<PrivateSaveStore>(saveRoot_, "sameboy", system, next->info.sha256, "battery.sav", size);
            if (const auto data = next->saveStore->read())
                mrrGbImportBattery(next->gb, data->data(), data->size());
        }
    } catch (const std::exception& error) {
        loadFailure_ = std::string("INTEGRATION_LIMITATION: ") + error.what();
        return EmulatorError::unreadableFile;
    }
    next->initializeSnapshots();
    state_.swap(next);
    saveFailure_.clear();
    return {};
}
EmulatorResult<> SameBoyAdapter::unloadGame() {
    if (!state_) { return EmulatorError::wrongState; }
    if (!state_->unsafeProgress && !std::holds_alternative<std::monostate>(flushSaveData())) return EmulatorError::backendFailure;
    state_.reset();
    return {};
}
EmulatorResult<> SameBoyAdapter::reset() {
    if (!state_) { return EmulatorError::wrongState; }
    if (state_->unsafeProgress) return EmulatorError::wrongState;
    if (!std::holds_alternative<std::monostate>(flushSaveData())) return EmulatorError::backendFailure;
    mrrGbReset(state_->gb);
    state_->initializeSnapshots();
    return {};
}
EmulatorResult<> SameBoyAdapter::setInput(InputState input) {
    if (!state_) { return EmulatorError::wrongState; }
    state_->input = input;
    return {};
}
EmulatorResult<> SameBoyAdapter::stepFrame(StepMode mode) {
    if (!state_ || state_->unsafeProgress || (mode == StepMode::singleFrame) != state_->paused) { return EmulatorError::wrongState; }
    const auto& input = state_->input;
    const std::uint8_t keys = static_cast<std::uint8_t>((input.right ? 1 : 0) | (input.left ? 2 : 0) | (input.up ? 4 : 0) |
        (input.down ? 8 : 0) | (input.primary || input.jumpPressed ? 16 : 0) | (input.secondary ? 32 : 0) |
        (input.select ? 64 : 0) | (input.start ? 128 : 0));
    state_->audioCount = 0;
    switch (mrrGbStep(state_->gb, keys)) {
    case MRR_GB_RENDERED: state_->boundary = VideoBoundary::rendered; break;
    case MRR_GB_BLANK: state_->boundary = VideoBoundary::blank; break;
    case MRR_GB_REPEAT: state_->boundary = VideoBoundary::repeated; break;
    default: state_->boundary = VideoBoundary::unavailable; break;
    }
    ++state_->frame;
    if (state_->boundary != VideoBoundary::repeated) { state_->completed = state_->screen; }
    state_->captureMemory();
    if (state_->saveStore && state_->frame % 300 == 0) static_cast<void>(flushSaveData());
    return {};
}

EmulatorResult<> SameBoyAdapter::flushSaveData() {
    if (!state_ || !state_->saveStore) return {};
    if (owner_ != std::this_thread::get_id() || state_->unsafeProgress) {
        saveFailure_ = "Private progress writes require the owner thread and a usable native state";
        return EmulatorError::wrongState;
    }
    try {
        const auto size = mrrGbBatterySize(state_->gb);
        if (!size || size > maxRamBytes + 4096) throw std::runtime_error("Native battery device unavailable");
        std::vector<std::uint8_t> data(size);
        if (!mrrGbExportBattery(state_->gb, data.data(), size)) throw std::runtime_error("Native battery export failed");
        state_->saveStore->commit(data); saveFailure_.clear(); return {};
    } catch (const std::exception& error) {
        saveFailure_ = std::string("INTEGRATION_LIMITATION: ") + error.what();
        return EmulatorError::backendFailure;
    }
}
bool SameBoyAdapter::saveFilesActive() const noexcept { return state_ && !state_->unsafeProgress && bool(state_->saveStore); }
std::string SameBoyAdapter::saveDiagnostic() const {
    if (!saveFailure_.empty()) return saveFailure_;
    if (!state_) return "No Game Boy progress session";
    if (state_->saveStore) return "Private SameBoy battery files active; native RTC semantics are retained where present";
    return mrrGbBatterySize(state_->gb) ? "Save files disabled; native battery storage is volatile" : "No native battery device is declared";
}
std::vector<ProgressDevice> SameBoyAdapter::progressDevices() const {
    if (state_ && state_->saveStore) return {state_->saveStore->metadata()};
    return {};
}
ProgressMediaCapabilities SameBoyAdapter::progressMediaCapabilities()const {
    return {saveFilesActive(),false,false,"Battery files are loaded with the cartridge; unload before importing/restoring them"};
}
EmulatorResult<std::string> SameBoyAdapter::backupProgressDevice(std::string_view device){
    if(!state_||!state_->saveStore||device!="battery.sav")return EmulatorError::unsupported;
    const auto flushed=flushSaveData();if(const auto* error=std::get_if<EmulatorError>(&flushed))return *error;
    try{return state_->saveStore->backup();}catch(const std::exception& e){saveFailure_=std::string("INTEGRATION_LIMITATION: ")+e.what();return EmulatorError::backendFailure;}
}

EmulatorResult<> SameBoyAdapter::readMemory(std::string_view id, std::uint64_t offset, std::span<std::byte> output) const {
    if (!state_) { return EmulatorError::wrongState; }
    const auto spec = std::ranges::find(rawRegions, id, &RawRegion::id);
    if (spec == rawRegions.end()) { return EmulatorError::unsupported; }
    const auto& bytes = state_->bytes[static_cast<std::size_t>(spec - rawRegions.begin())];
    if (bytes.empty()) { return EmulatorError::unsupported; }
    if (offset > bytes.size() || output.size() > bytes.size() - offset) { return EmulatorError::invalidAddress; }
    std::ranges::copy(std::span(bytes).subspan(static_cast<std::size_t>(offset), output.size()), output.begin());
    return {};
}
bool SameBoyAdapter::graphicsCapture(bool enabled) {
    if (!state_) return false;
    state_->graphicsEnabled = enabled;
    state_->captureMemory();
    return true;
}
EmulatorResult<std::span<const MemoryRegion>> SameBoyAdapter::memoryRegions() const {
    if (!state_) { return EmulatorError::wrongState; }
    return std::span<const MemoryRegion>(state_->regions);
}
EmulatorResult<VideoFrame> SameBoyAdapter::videoFrame() const {
    if (!state_) { return EmulatorError::wrongState; }
    return VideoFrame{gbWidth, gbHeight, gbWidth * 4, std::as_bytes(std::span(state_->completed)), state_->frame, state_->boundary};
}
EmulatorResult<AudioSamples> SameBoyAdapter::audioSamples() const {
    if (!state_) { return EmulatorError::wrongState; }
    return AudioSamples{audioRate, 2, std::span<const float>(state_->audio.data(), state_->audioCount)};
}
EmulatorResult<std::vector<std::byte>> SameBoyAdapter::exportBattery() const {
    if (!state_) { return EmulatorError::wrongState; }
    const auto size = mrrGbBatterySize(state_->gb);
    if (!size || size > maxRamBytes + 4096) { return EmulatorError::unsupported; }
    std::vector<std::byte> bytes(size);
    if (!mrrGbExportBattery(state_->gb, reinterpret_cast<std::uint8_t*>(bytes.data()), bytes.size())) {
        return EmulatorError::backendFailure;
    }
    return bytes;
}
EmulatorResult<> SameBoyAdapter::importBattery(std::span<const std::byte> bytes) {
    if (!state_) { return EmulatorError::wrongState; }
    const auto size = mrrGbBatterySize(state_->gb);
    if (!size || size > maxRamBytes + 4096) { return EmulatorError::unsupported; }
    if (size != bytes.size()) { return EmulatorError::invalidContent; }
    mrrGbImportBattery(state_->gb, reinterpret_cast<const std::uint8_t*>(bytes.data()), bytes.size());
    state_->captureMemory();
    return {};
}
SystemInformation SameBoyAdapter::systemInformation() const noexcept {
    auto caps = Capability::input | Capability::memory | Capability::video | Capability::audio | Capability::pause |
        Capability::singleStep | Capability::workRam | Capability::videoRam | Capability::spriteMemory | Capability::ioRegisters;
    if (state_ && std::ranges::find(state_->regions, "cart-ram", &MemoryRegion::id) != state_->regions.end()) {
        caps = caps | Capability::cartridgeRam;
    }
    if (state_ && mrrGbBatterySize(state_->gb)) { caps = caps | Capability::batteryData; }
    if (state_ && state_->color) { caps = caps | Capability::paletteMemory; }
    if (state_) { caps = caps | Capability::saveStates; }
    return {state_ && state_->color ? "gameboy-color" : "gameboy", gbRateNumerator, gbRateDenominator, caps,
        ControllerLayout::gameBoy};
}
EmulatorResult<std::uint64_t> SameBoyAdapter::frameNumber() const noexcept {
    if (!state_) { return EmulatorError::wrongState; }
    return state_->frame;
}
EmulatorResult<> SameBoyAdapter::pause() {
    if (!state_ || state_->paused) { return EmulatorError::wrongState; }
    if (!std::holds_alternative<std::monostate>(flushSaveData())) return EmulatorError::backendFailure;
    state_->paused = true;
    state_->audioCount = 0;
    return {};
}
EmulatorResult<> SameBoyAdapter::resume() {
    if (!state_ || !state_->paused) { return EmulatorError::wrongState; }
    state_->paused = false;
    return {};
}
const CartridgeInfo* SameBoyAdapter::cartridge() const noexcept { return state_ ? &state_->info : nullptr; }
bool SameBoyAdapter::paused() const noexcept { return state_ && state_->paused; }
std::string_view SameBoyAdapter::version() noexcept { return sameboy_boot::version; }

bool SameBoyAdapter::selectSystem(std::string_view system) noexcept {
    if (system.empty()) { selectedColor_.reset(); }
    else if (system == "gameboy") { selectedColor_ = false; }
    else if (system == "gameboy-color") { selectedColor_ = true; }
    else { return false; }
    return true;
}

savestate::Capabilities SameBoyAdapter::stateCapabilities() const {
    const bool ready=initialized_ && state_ && owner_==std::this_thread::get_id();
    return {ready,ready,"sameboy-1.0.5-ea667ad79aa28409f034b1fd6da7304e1844750d-buffer-v1",
        ready?"Native buffer save/load; owner thread at frame boundary. See tested content and PCM scope":"Load a game on the owning thread first",
        ready?savestate::Status::supportedWithRestrictions:savestate::Status::notYetVerified};
}
savestate::Result<savestate::Image> SameBoyAdapter::saveState() {
    using namespace savestate;
    if(owner_!=std::this_thread::get_id())return Error{ErrorCode::wrongThread,"State requests must run on the emulator owner thread"};
    if(!state_)return Error{ErrorCode::wrongState,"No Game Boy cartridge loaded"};
    const auto size=mrrGbStateSize(state_->gb);
    if(!size || size>maxPayloadBytes)return Error{ErrorCode::nativeFailure,"Native state size unavailable or exceeds budget"};
    Image image;image.payload.resize(size);image.frame=state_->frame;
    if(!mrrGbSaveState(state_->gb,image.payload.data(),image.payload.size()))return Error{ErrorCode::nativeFailure,"Native buffer save rejected at this boundary"};
    try{image.adapter=publication(std::get<VideoFrame>(videoFrame()));}
    catch(const std::exception &e){return Error{ErrorCode::invalid,e.what()};}
    if(!seal(image))return Error{ErrorCode::nativeFailure,"Native state integrity hashing failed"};
    return image;
}
savestate::Result<> SameBoyAdapter::loadState(const savestate::Image &image) {
    using namespace savestate;
    if(owner_!=std::this_thread::get_id())return Error{ErrorCode::wrongThread,"State requests must run on the emulator owner thread"};
    if(!state_)return Error{ErrorCode::wrongState,"No Game Boy cartridge loaded"};
    if(image.payload.size()<32 || !intact(image))return Error{ErrorCode::invalid,"Invalid native payload length/checksum"};
    PublishedVideo video;
    try{video=publication(image.adapter);if(video.width!=gbWidth||video.height!=gbHeight)throw std::runtime_error("Wrong Game Boy video cache dimensions");}
    catch(const std::exception &e){return Error{ErrorCode::invalid,e.what()};}
    if(!mrrGbLoadState(state_->gb,image.payload.data(),image.payload.size())){state_->unsafeProgress=true;return Error{ErrorCode::nativeFailure,"SameBoy rejected the state; recovery may be required",true};}
    state_->unsafeProgress=false;
    state_->frame=image.frame;state_->input={};state_->audioCount=0;state_->boundary=video.boundary;
    std::memcpy(state_->screen.data(),video.pixels.data(),video.pixels.size());state_->completed=state_->screen;
    state_->captureMemory();
    return {};
}
} // namespace mrr
