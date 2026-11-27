// SPDX-License-Identifier: MIT
// Disposable public-interface frontend. No serialization, MMIO or hardware writes
// for observation, upstream hooks, forced seeds, waits or GPU synchronization.
// nall's CD headers require the upstream umbrella/types first.
// clang-format off
#include <ps1/ps1.hpp>
#include <nall/vfs/cdrom.hpp>
// clang-format on
#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <nlohmann/json.hpp>
namespace ps1 = ares::PlayStation;
using Json = nlohmann::json;
#undef dllexport
#define API extern "C" __declspec(dllexport)
namespace {
std::string text;
std::vector<uint8_t> copied;
std::vector<uint8_t> read(const char *p) {
    std::ifstream f(std::filesystem::u8path(p), std::ios::binary);
    if (!f)
        throw std::runtime_error("Private input missing");
    return {std::istreambuf_iterator<char>(f), {}};
}
std::string hash(std::span<const uint8_t> b) {
    auto s = nall::Hash::SHA256(b).digest();
    return {s.data(), s.size()};
}
struct Frontend final : ares::Platform {
    ares::Node::System root;
    ares::VFS::Pak sys = std::make_shared<nall::vfs::directory>(),
                   cart = std::make_shared<nall::vfs::directory>();
    std::array<ares::VFS::Pak, 2> cards;
    std::array<unsigned, 2> buttons{};
    std::array<ares::Node::Port, 2> ports;
    std::mutex mutex;
    std::vector<uint32_t> argb;
    std::vector<uint8_t> rgba;
    std::vector<float> pcm;
    std::vector<std::pair<ares::Node::Audio::Stream, size_t>> streams;
    std::atomic<uint64_t> runs{};
    uint64_t publications{}, publicationRun{}, timestamp{};
    unsigned width{}, height{}, pitch{};
    ares::VFS::Pak pak(ares::Node::Object node) override {
        if (auto parent = node->parent().lock())
            for (unsigned i = 0; i < 2; ++i)
                if (parent->name() == (i ? "Memory Card Port 2" : "Memory Card Port 1"))
                    return cards[i];
        return node->cast<ares::Node::System>() ? sys : cart;
    }
    void input(ares::Node::Input::Input node) override {
        unsigned port{};
        for (ares::Node::Object p = node; p; p = p->parent().lock())
            for (unsigned i = 0; i < 2; ++i)
                if (p == ports[i])
                    port = i;
        if (auto b = node->cast<ares::Node::Input::Button>()) {
            const std::pair<const char *, unsigned> map[] = {
                {"Right", 1},   {"Left", 2},    {"Up", 4},      {"Down", 8},     {"Cross", 16},
                {"Circle", 32}, {"Select", 64}, {"Start", 128}, {"Square", 512}, {"Triangle", 1024},
                {"L1", 2048},   {"R1", 4096},   {"L2", 262144}, {"R2", 524288}};
            for (auto [name, mask] : map)
                if (node->name() == name) {
                    b->setValue(bool(buttons[port] & mask));
                    return;
                }
        }
    }
    void video(ares::Node::Video::Screen, const uint32_t *data, uint32_t stride, uint32_t w,
               uint32_t h) override {
        std::lock_guard lock(mutex);
        if (!data || w > 2048 || h > 1024 || stride / 4 < w)
            return;
        width = w;
        height = h;
        pitch = stride;
        argb.resize(size_t(w) * h);
        rgba.resize(argb.size() * 4);
        for (unsigned y = 0; y < h; ++y)
            for (unsigned x = 0; x < w; ++x) {
                auto v = data[size_t(y) * stride / 4 + x];
                auto at = size_t(y) * w + x;
                argb[at] = v;
                rgba[at * 4] = v >> 16;
                rgba[at * 4 + 1] = v >> 8;
                rgba[at * 4 + 2] = v;
                rgba[at * 4 + 3] = 255;
            }
        ++publications;
        publicationRun = runs;
        timestamp = std::chrono::duration_cast<std::chrono::nanoseconds>(
                        std::chrono::steady_clock::now().time_since_epoch())
                        .count();
    }
    void audio(ares::Node::Audio::Stream stream) override {
        auto found = std::ranges::find(streams, stream, [](const auto &p) { return p.first; });
        if (found == streams.end())
            return;
        double samples[8]{};
        while (stream->pending()) {
            stream->read(samples);
            auto index = found->second++;
            if (index >= 4096)
                continue;
            if (pcm.size() < (index + 1) * 2)
                pcm.resize((index + 1) * 2);
            pcm[index * 2] += float(samples[0]);
            pcm[index * 2 + 1] += float(samples[1]);
        }
    }
    bool connect(ares::Node::Port port, const char *kind = nullptr) {
        if (!port) {
            text = "Missing native port";
            return false;
        }
        if (!(kind ? port->allocate(kind) : port->allocate())) {
            text = "Cannot allocate native port: " + std::string(port->name().data()) +
                   " kind=" + (kind ? kind : "default");
            return false;
        }
        port->connect();
        return true;
    }
    bool open(const Json &c) {
        const bool owned = c.value("owned", false);
        auto media = c.at("media").get<std::string>();
        std::replace(media.begin(), media.end(), '\\', '/');
        std::vector<uint8_t> bios;
        if (owned) {
            bios.assign(512 * 1024, 0);
            uint32_t reset[]{0x3c088003, 0x01000008, 0};
            for (unsigned i = 0; i < 3; ++i)
                for (unsigned b = 0; b < 4; ++b)
                    bios[i * 4 + b] = reset[i] >> (b * 8);
            auto bytes = read(media.c_str());
            cart->append("program.exe", {bytes.data(), bytes.size()});
        } else {
            bios = read(c.at("firmware").get<std::string>().c_str());
            if (bios.size() != 512 * 1024) {
                text = "BIOS size";
                return false;
            }
            auto cd = nall::vfs::cdrom::open(media.c_str());
            if (!cd) {
                text = "Native CUE open";
                return false;
            }
            cart->append("cd.rom", cd);
        }
        sys->append("bios.rom", {bios.data(), bios.size()});
        cart->setAttribute("title", "Local PlayStation content");
        cart->setAttribute("region", "NTSC-U");
        cart->setAttribute("audio", false);
        cart->setAttribute("executable", owned);
        ps1::option("Homebrew Mode", owned ? "true" : "false");
        if (!ps1::load(root, "[Sony] PlayStation (NTSC-U)")) {
            text = "Native system load";
            return false;
        }
        if (!connect(ps1::disc.tray))
            return false;
        ports = {ps1::controllerPort1.port, ps1::controllerPort2.port};
        unsigned mask = c.value("controllerMask", 1U);
        for (unsigned i = 0; i < 2; ++i)
            if (mask & (1U << i))
                if (!connect(ports[i], "Digital Gamepad"))
                    return false;
        for (unsigned i = 0; i < 2; ++i)
            if (c.value("cardMask", 3U) & (1U << i)) {
                cards[i] = std::make_shared<nall::vfs::directory>();
                cards[i]->append("save.card", 128 * 1024);
                auto fp = cards[i]->write("save.card");
                const auto path = c.at("cards").at(i).get<std::string>();
                const bool loaded = !path.empty();
                fp->setAttribute("loaded", loaded);
                if (loaded) {
                    auto bytes = read(path.c_str());
                    if (bytes.size() != 128 * 1024)
                        return false;
                    std::copy(bytes.begin(), bytes.end(), fp->data());
                }
                if (!connect(i ? ps1::memoryCardPort2.port : ps1::memoryCardPort1.port, "Memory Card"))
                    return false;
            }
        for (auto s : root->find<ares::Node::Audio::Stream>()) {
            s->setResamplerFrequency(48000);
            streams.emplace_back(s, 0);
        }
        root->power(false);
        return true;
    }
    ~Frontend() {
        if (root)
            root->unload();
        ares::platform = nullptr;
    }
};
std::unique_ptr<Frontend> active;
} // namespace
API int ps1ProbeOpen(const char *config) {
    try {
        if (active)
            return 0;
        auto c = Json::parse(read(config));
        auto h = std::make_unique<Frontend>();
        ares::platform = h.get();
        if (!h->open(c))
            return 0;
        active = std::move(h);
        return 1;
    } catch (const std::exception &e) {
        text = e.what();
        return 0;
    }
}
API const char *ps1ProbeError() { return text.c_str(); }
API int ps1ProbeStep(unsigned p1, unsigned p2) {
    if (!active)
        return 0;
    active->buttons = {p1, p2};
    active->pcm.clear();
    for (auto &p : active->streams)
        p.second = 0;
    ++active->runs;
    active->root->run();
    return 1;
}
API const char *ps1ProbeObserve() {
    if (!active)
        return "{}";
    auto &g = ps1::gpu;
    auto &i = g.io;
    Json telemetry = Json::array();
    for (unsigned n = 0; n < 16; ++n) {
        unsigned v{};
        for (unsigned b = 0; b < 4; ++b)
            v |= unsigned(ps1::cpu.ram.data[0x1000 + n * 4 + b]) << (b * 8);
        telemetry.push_back(v);
    }
    Json device = {unsigned(i.displayDisable),
                   unsigned(i.displayStartX),
                   unsigned(i.displayStartY),
                   unsigned(i.displayRangeX1),
                   unsigned(i.displayRangeX2),
                   unsigned(i.displayRangeY1),
                   unsigned(i.displayRangeY2),
                   unsigned(i.colorDepth),
                   unsigned(i.interlace),
                   unsigned(i.field),
                   unsigned(i.mode),
                   unsigned(i.drawingAreaOriginX1),
                   unsigned(i.drawingAreaOriginY1),
                   unsigned(i.drawingAreaOriginX2),
                   unsigned(i.drawingAreaOriginY2),
                   unsigned(i.drawingAreaOffsetX),
                   unsigned(i.drawingAreaOffsetY),
                   unsigned(i.checkMaskBit),
                   unsigned(i.forceMaskBit),
                   unsigned(g.display.width),
                   unsigned(g.display.height),
                   unsigned(g.display.dotclock),
                   unsigned(i.hcounter),
                   unsigned(i.vcounter)};
    Json scan = Json::array();
    for (unsigned bit = 0; bit < 8; ++bit)
        scan.push_back(unsigned(g.blitter.vram.readHalf((80 * 1024 + 28 + 36 * bit) * 2)));
    std::lock_guard lock(active->mutex);
    Json j = {{"run", uint64_t(active->runs)},
              {"publications", active->publications},
              {"publicationRun", active->publicationRun},
              {"videoHostNanoseconds", active->timestamp},
              {"sourceWidth", active->width},
              {"sourceHeight", active->height},
              {"sourcePitchBytes", active->pitch},
              {"ownedTelemetry", telemetry},
              {"ps1DisplayAndDrawFields", device},
              {"scanoutVramCounterPixels", scan},
              {"nativeRgbaSha256", hash(active->rgba)},
              {"ramSha256", hash({ps1::cpu.ram.data, ps1::cpu.ram.size})}};
    text = j.dump();
    return text.c_str();
}
API const uint8_t *ps1ProbeVideo(unsigned *w, unsigned *h) {
    std::lock_guard lock(active->mutex);
    *w = active->width;
    *h = active->height;
    copied = active->rgba;
    return copied.data();
}
API int ps1ProbeExportCard(unsigned port, const char *file) {
    if (!active || port > 1 || !active->cards[port] || ps1::memoryCardPort1.active() ||
        ps1::memoryCardPort2.active())
        return 0;
    active->root->save();
    auto fp = active->cards[port]->read("save.card");
    std::ofstream out(std::filesystem::u8path(file), std::ios::binary);
    out.write(reinterpret_cast<const char *>(fp->data()), fp->size());
    return out.good();
}
API int ps1ProbeEject() {
    if (!active || !ps1::disc.tray->connected())
        return 0;
    ps1::disc.tray->disconnect();
    return 1;
}
API int ps1ProbeInsert(const char *cue) {
    if (!active || ps1::disc.tray->connected())
        return 0;
    auto path = std::filesystem::u8path(cue).generic_string();
    auto cd = nall::vfs::cdrom::open(path.c_str());
    if (!cd)
        return 0;
    auto pak = std::make_shared<nall::vfs::directory>();
    pak->setAttribute("title", "Local PlayStation disc");
    pak->setAttribute("region", "NTSC-U");
    pak->setAttribute("audio", false);
    pak->setAttribute("executable", false);
    pak->append("cd.rom", cd);
    active->cart = pak;
    return active->connect(ps1::disc.tray);
}
API void ps1ProbeClose() { active.reset(); }
