#include "SameBoyAdapter.hpp"
#include "SameBoyBridge.h"
#include "SameBoyBoot.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <fstream>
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
    return {};
}
void SameBoyAdapter::shutdown() noexcept {
    state_.reset();
    initialized_ = false;
}
EmulatorResult<> SameBoyAdapter::loadGame(std::string_view game) {
    return loadRom(std::filesystem::path(std::u8string(game.begin(), game.end())));
}
EmulatorResult<> SameBoyAdapter::loadRom(const std::filesystem::path& path) {
    if (!initialized_) { return EmulatorError::wrongState; }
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
    next->initializeSnapshots();
    state_.swap(next);
    return {};
}
EmulatorResult<> SameBoyAdapter::unloadGame() {
    if (!state_) { return EmulatorError::wrongState; }
    state_.reset();
    return {};
}
EmulatorResult<> SameBoyAdapter::reset() {
    if (!state_) { return EmulatorError::wrongState; }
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
    if (!state_ || (mode == StepMode::singleFrame) != state_->paused) { return EmulatorError::wrongState; }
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
    return {};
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
    return {state_ && state_->color ? "gameboy-color" : "gameboy", gbRateNumerator, gbRateDenominator, caps,
        ControllerLayout::gameBoy};
}
EmulatorResult<std::uint64_t> SameBoyAdapter::frameNumber() const noexcept {
    if (!state_) { return EmulatorError::wrongState; }
    return state_->frame;
}
EmulatorResult<> SameBoyAdapter::pause() {
    if (!state_ || state_->paused) { return EmulatorError::wrongState; }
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
} // namespace mrr
