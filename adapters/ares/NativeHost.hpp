#pragma once
#include "AresBridge.h"
#include <ares/ares.hpp>

#include <array>
#include <functional>
#include <span>

struct MrrRaster {
    unsigned left{}, top{}, width{}, height{}, strideX = 1, strideY = 1;
};

struct MrrAres final : ares::Platform {
    ares::Node::System root;
    ares::VFS::Pak systemPak, cartridgePak;
    std::vector<uint8_t> firmware;
    std::string discPath;
    const char* loadFailure = "Native loader rejected the supplied configuration";
    std::function<MrrRaster(unsigned, unsigned)> raster;
    std::function<void(bool)> captureControl;
    bool captureEnabled = true;
    std::function<void()> resetCapture;
    std::function<void(uint32_t, uint32_t, uint32_t, bool)> n64Dma;
    std::function<void(const uint32_t*, uint32_t)> n64Rdp;
    std::function<void(const void*)> ps1Render;
    std::function<void(uint32_t)> ps1Word;
    std::function<void(uint32_t, uint32_t)> ps1Dma;
    std::function<void(bool)> ps1Gte;
    std::function<void()> ps1Seal;
    std::function<void()> ps1Blank;
    std::array<std::pair<const char*, unsigned>, 16> controller{};
    int analogX{}, analogY{};
    double rate{};

    ~MrrAres();
    void refreshRateHint(double hz) override { if (hz > 1) { rate = hz; } }
    ares::VFS::Pak pak(ares::Node::Object object) override;
    void input(ares::Node::Input::Input) override;
    void video(ares::Node::Video::Screen, const uint32_t*, uint32_t pitch, uint32_t width, uint32_t height) override;
    void audio(ares::Node::Audio::Stream) override;
    void event(ares::Event) override;
    bool connect(ares::Node::Port, const char* peripheral = nullptr);
    void region(MrrAresRegion, std::function<void(std::span<uint8_t>)>);
    void bytes(MrrAresRegion, ares::Node::Debugger::Memory);
    void begin();
    void reset();
    int step(unsigned input);
    struct Region {
        MrrAresRegion spec{};
        std::vector<uint8_t> data;
        std::function<void(std::span<uint8_t>)> read;
        bool published{};
        bool graphics() const {
            return spec.addressSpace != MRR_CPU_BUS && std::string_view(spec.id) != "cpu-execution";
        }
    };
    std::vector<Region> regions;
    MrrAresCosts costs{};
    std::vector<uint8_t> pixels;
    unsigned width{}, height{};
    static constexpr unsigned audioLimit = 4096;
    std::array<float, audioLimit> samples{};
    unsigned sampleCount{};
private:
    struct AudioChannel {
        ares::Node::Audio::Stream stream;
        unsigned count{};
    };
    std::array<AudioChannel, 8> audioChannels_{};
    unsigned buttons_{};
    bool presented_{}, captured_{};
};

bool openNes(MrrAres&, unsigned system, std::span<const uint8_t>);
bool openMasterSystem(MrrAres&, unsigned system, std::span<const uint8_t>);
bool openGenesis(MrrAres&, unsigned system, std::span<const uint8_t>);
bool openSnes(MrrAres&, unsigned system, std::span<const uint8_t>);
bool openGba(MrrAres&, unsigned system, std::span<const uint8_t>);
bool openN64(MrrAres&, unsigned system, std::span<const uint8_t>);
bool openPs1(MrrAres&, unsigned system, std::span<const uint8_t>);
