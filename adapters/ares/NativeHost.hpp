#pragma once
#include "AresBridge.h"
#include <ares/ares.hpp>

#include <array>
#include <functional>
#include <span>
#include <thread>

struct MrrRaster {
    unsigned left{}, top{}, width{}, height{}, strideX = 1, strideY = 1;
};

struct MrrAres final : ares::Platform {
    const std::thread::id owner = std::this_thread::get_id();
    unsigned system{};
    bool running{};
    bool n64GpuAcceleration=true;
    std::vector<uint8_t> nativeState;
    ares::Node::System root;
    ares::VFS::Pak systemPak, cartridgePak;
    std::array<ares::VFS::Pak,2> cardPaks;
    MrrAresSessionOptions options{1,1,0};
    struct Pad {unsigned buttons{};int x{},y{};};
    std::array<Pad,4> pads{};
    std::array<ares::Node::Port,4> controllerPorts;
    std::array<const char*,4> controllerPeripherals{};
    std::function<unsigned()> ps1CardBusy;
    std::function<unsigned()> ps1CardMask;
    std::function<bool(unsigned,bool,std::span<const uint8_t>)> ps1CardMount;
    std::function<bool()> ps1Eject;
    std::function<bool(const char*)> ps1Insert;
    std::vector<uint8_t> firmware;
    struct SaveMedia {std::string name;std::vector<uint8_t> data;};
    std::vector<SaveMedia> initialSaves;
    std::vector<std::pair<std::string,size_t>> saveDevices;
    bool provisionSave(const char* name,size_t size);
    std::string discPath;
    const char* loadFailure = "Native loader rejected the supplied configuration";
    std::function<MrrRaster(unsigned, unsigned)> raster;
    std::function<void(bool)> captureControl;
    bool captureEnabled = true;
    bool observePresentation{};
    MrrAresPresentationInfo presentation{};
    std::vector<uint32_t> upstreamPixels;
    std::function<void(unsigned*)> presentationDevice;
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
    double rate{};

    ~MrrAres();
    void refreshRateHint(double hz) override { if (hz > 1) { rate = hz; } }
    ares::VFS::Pak pak(ares::Node::Object object) override;
    void input(ares::Node::Input::Input) override;
    void video(ares::Node::Video::Screen, const uint32_t*, uint32_t pitch, uint32_t width, uint32_t height) override;
    void audio(ares::Node::Audio::Stream) override;
    void event(ares::Event) override;
    bool connect(ares::Node::Port, const char* peripheral = nullptr);
    bool connectController(ares::Node::Port, unsigned index, const char* peripheral);
    void region(MrrAresRegion, std::function<void(std::span<uint8_t>)>);
    void bytes(MrrAresRegion, ares::Node::Debugger::Memory);
    void begin();
    void reset();
    void restored();
    void beginStateAudio();
    int step(unsigned input);
    unsigned boundaryFlags() const {return (captured_?1U:0U)|(presented_?2U:0U); }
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
    bool presented_{}, captured_{};
};

bool openNes(MrrAres&, unsigned system, std::span<const uint8_t>);
bool openMasterSystem(MrrAres&, unsigned system, std::span<const uint8_t>);
bool openGenesis(MrrAres&, unsigned system, std::span<const uint8_t>);
bool openSnes(MrrAres&, unsigned system, std::span<const uint8_t>);
bool openGba(MrrAres&, unsigned system, std::span<const uint8_t>);
bool openN64(MrrAres&, unsigned system, std::span<const uint8_t>);
bool openPs1(MrrAres&, unsigned system, std::span<const uint8_t>);
