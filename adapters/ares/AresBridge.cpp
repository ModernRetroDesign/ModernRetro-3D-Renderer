#include "NativeHost.hpp"

#include <algorithm>
#include <chrono>
#include <memory>
#include <mutex>

namespace {
using Clock = std::chrono::steady_clock;
uint64_t elapsed(Clock::time_point start) {
    return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start).count());
}
std::mutex platformLifetime;
thread_local const char* lastLoadFailure = "No failed native load";
using Loader = bool (*)(MrrAres&, unsigned, std::span<const uint8_t>);
Loader loader(unsigned system) {
    switch (system) {
    case MRR_NES_NTSC: case MRR_FAMICOM: case MRR_NES_PAL: return openNes;
#ifdef MRR_NATIVE_SMS
    case MRR_MASTER_SYSTEM: case MRR_MARK_III: return openMasterSystem;
#endif
#ifdef MRR_NATIVE_MD
    case MRR_GENESIS: case MRR_MEGA_DRIVE: return openGenesis;
#endif
#ifdef MRR_NATIVE_SNES
    case MRR_SNES: case MRR_SUPER_FAMICOM: return openSnes;
#endif
#ifdef MRR_NATIVE_GBA
    case MRR_GBA: return openGba;
#endif
#ifdef MRR_NATIVE_N64
    case MRR_N64: return openN64;
#endif
#ifdef MRR_NATIVE_PS1
    case MRR_PS1: return openPs1;
#endif
    default: return nullptr;
    }
}
}

MrrAres::~MrrAres() {
    if (root) { root->unload(); }
    if (ares::platform == this) { ares::platform = nullptr; }
}
ares::VFS::Pak MrrAres::pak(ares::Node::Object object) {
    return object->cast<ares::Node::System>() ? systemPak : cartridgePak;
}
bool MrrAres::connect(ares::Node::Port port, const char* peripheral) {
    if (!port || !(peripheral ? port->allocate(peripheral) : port->allocate())) { return false; }
    port->connect();
    return true;
}
void MrrAres::region(MrrAresRegion spec, std::function<void(std::span<uint8_t>)> capture) {
    regions.push_back({spec, std::vector<uint8_t>(spec.size), std::move(capture)});
}
void MrrAres::bytes(MrrAresRegion spec, ares::Node::Debugger::Memory memory) {
    if (!memory || memory->size() != spec.size) { return; }
    region(spec, [memory](auto dest) {
        for (unsigned i = 0; i < dest.size(); ++i) { dest[i] = static_cast<uint8_t>(memory->read(i)); }
    });
}
void MrrAres::begin() {
    unsigned index{};
    for (auto& stream : root->find<ares::Node::Audio::Stream>()) {
        if (index == audioChannels_.size()) { break; }
        stream->setResamplerFrequency(48000);
        audioChannels_[index++].stream = stream;
    }
    root->power(false);
}
void MrrAres::reset() {
    if (resetCapture) { resetCapture(); }
    analogX = analogY = 0;
    width = height = sampleCount = buttons_ = 0;
    for (auto& region : regions) { if (region.read) { std::ranges::fill(region.data, 0); region.published = false; } }
    costs = {};
    root->power(true);
}
int MrrAres::step(unsigned input) {
    sampleCount = 0;
    samples.fill(0);
    for (auto& channel : audioChannels_) { channel.count = 0; }
    presented_ = captured_ = false;
    buttons_ = input;
    costs = {};
    const auto start = Clock::now();
    root->run();
    costs.step = elapsed(start);
    return presented_ ? (captured_ ? 1 : 2) : 0;
}
void MrrAres::input(ares::Node::Input::Input node) {
    if (const auto axis = node->cast<ares::Node::Input::Axis>()) {
        if (node->name() == "X-Axis") { axis->setValue(analogX); }
        if (node->name() == "Y-Axis") { axis->setValue(analogY); }
        return;
    }
    if (const auto button = node->cast<ares::Node::Input::Button>()) {
        for (const auto& [name, mask] : controller) {
            if (name && node->name() == name) { button->setValue((buttons_ & mask) != 0); return; }
        }
    }
}
void MrrAres::video(ares::Node::Video::Screen, const uint32_t* buffer, uint32_t pitch, uint32_t w, uint32_t h) {
    const auto area = raster ? raster(w, h) : MrrRaster{0, 0, w, h};
    if (!buffer || !area.width || !area.height || area.width > 2048 || area.height > 1024 || pitch / 4 < w ||
        area.left + (area.width - 1) * area.strideX >= w || area.top + (area.height - 1) * area.strideY >= h) { return; }
    const auto start = Clock::now();
    width = area.width;
    height = area.height;
    pixels.resize(static_cast<size_t>(width) * height * 4);
    for (unsigned y = 0; y < height; ++y) {
        const auto* row = buffer + (pitch / 4) * (area.top + y * area.strideY) + area.left;
        for (unsigned x = 0; x < width; ++x) {
            const auto value = row[x * area.strideX];
            const auto i = (y * width + x) * 4;
            pixels[i] = static_cast<uint8_t>(value >> 16);
            pixels[i + 1] = static_cast<uint8_t>(value >> 8);
            pixels[i + 2] = static_cast<uint8_t>(value);
            pixels[i + 3] = 255;
        }
    }
    presented_ = true;
    costs.pixels += elapsed(start);
}
void MrrAres::audio(ares::Node::Audio::Stream stream) {
    const auto start = Clock::now();
    auto found = std::ranges::find(audioChannels_, stream, &AudioChannel::stream);
    while (stream->pending()) {
        double stereo[2]{};
        const auto channels = stream->read(stereo);
        if (channels && found != audioChannels_.end() && found->count + 2 <= samples.size()) {
            samples[found->count++] += static_cast<float>(stereo[0]);
            samples[found->count++] += static_cast<float>(channels == 1 ? stereo[0] : stereo[1]);
            sampleCount = std::max(sampleCount, found->count);
        }
    }
    costs.audio += elapsed(start);
}
void MrrAres::event(ares::Event event) {
    if (event != ares::Event::Step) { return; }
    const auto start = Clock::now();
    for (auto& region : regions) {
        if (region.read && (captureEnabled || !region.graphics())) {
            region.read(region.data); region.published = true;
        }
    }
    costs.snapshot += elapsed(start);
    captured_ = true;
}

MrrAres* mrrAresOpen(unsigned system, const uint8_t* data, size_t size) {
    return mrrAresOpenConfigured(system, data, size, nullptr, 0, nullptr);
}
MrrAres* mrrAresOpenConfigured(unsigned system, const uint8_t* data, size_t size,
    const uint8_t* firmware, size_t firmwareSize, const char* cuePath) {
    const auto open = loader(system);
    if (!open || ((!data || !size) && !cuePath) || firmwareSize > 512*1024 || (firmwareSize&&!firmware)) { return nullptr; }
    try {
        const std::scoped_lock guard(platformLifetime);
        if (ares::platform) { return nullptr; }
        auto core = std::make_unique<MrrAres>();
        if(firmwareSize)core->firmware.assign(firmware,firmware+firmwareSize);
        if(cuePath)core->discPath=cuePath;
        core->systemPak = std::make_shared<nall::vfs::directory>();
        core->cartridgePak = std::make_shared<nall::vfs::directory>();
        ares::platform = core.get();
        if (!open(*core, system, {data, size})) { lastLoadFailure=core->loadFailure; return nullptr; }
        core->begin();
        return core.release();
    } catch (...) { lastLoadFailure="Exception during native content initialization";return nullptr; }
}
const char* mrrAresLastLoadFailure(void) {return lastLoadFailure;}
void mrrAresClose(MrrAres* core) {
    const std::scoped_lock guard(platformLifetime);
    delete core;
}
void mrrAresReset(MrrAres* core) { core->reset(); }
double mrrAresRate(const MrrAres* core) { return core->rate; }
int mrrAresSupports(unsigned system) { return loader(system) != nullptr; }
int mrrAresStep(MrrAres* core, unsigned buttons) { return core->step(buttons); }
void mrrAresAnalog(MrrAres* core, int x, int y) {
    core->analogX = std::clamp(x, -32767, 32767);
    core->analogY = std::clamp(y, -32767, 32767);
}
void mrrAresCapture(MrrAres* core, int enabled) {
    if (core->captureControl) { core->captureControl(enabled != 0); }
    core->captureEnabled = enabled != 0;
    for (auto& region : core->regions) if (region.graphics() && region.read) {
        std::ranges::fill(region.data, 0); region.published = false;
    }
}
const uint8_t* mrrAresVideo(const MrrAres* core, unsigned* width, unsigned* height) {
    *width = core->width;
    *height = core->height;
    return core->pixels.data();
}
const float* mrrAresAudio(const MrrAres* core, unsigned* count) { *count = core->sampleCount; return core->samples.data(); }
unsigned mrrAresRegionCount(const MrrAres* core) { return static_cast<unsigned>(core->regions.size()); }
int mrrAresRegion(const MrrAres* core, unsigned index, MrrAresRegion* out) {
    if (index >= core->regions.size()) { return 0; }
    *out = core->regions[index].spec;
    return 1;
}
const uint8_t* mrrAresMemory(const MrrAres* core, unsigned index) {
    if (index >= core->regions.size()) return nullptr;
    const auto& region = core->regions[index];
    if (region.graphics() && (!core->captureEnabled || (region.read && !region.published))) return nullptr;
    return region.data.data();
}
void mrrAresFrameCosts(const MrrAres* core, MrrAresCosts* out) { *out = core->costs; }
