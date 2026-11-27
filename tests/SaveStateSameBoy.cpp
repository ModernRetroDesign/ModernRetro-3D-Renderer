// SPDX-License-Identifier: MIT
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>
#include "SameBoyAdapter.hpp"
#include <ModernRetro3dRenderer/SaveState.hpp>
#include <array>
#include <algorithm>
#include <stdexcept>
#include <cstring>
#include <future>
#include <iostream>

namespace {
using namespace mrr;
template<class T> T value(savestate::Result<T> result) {
    if(auto *error=std::get_if<savestate::Error>(&result))throw std::runtime_error(error->message);
    return std::get<T>(std::move(result));
}
std::vector<std::byte> ram(SameBoyAdapter &core) {
    const auto regions=std::get<std::span<const MemoryRegion>>(core.memoryRegions());
    for(const auto &r:regions)if(r.id=="wram"){
        std::vector<std::byte> bytes(r.size);REQUIRE(core.readMemory("wram",0,bytes)==EmulatorResult<>{});return bytes;
    }
    throw std::runtime_error("No native WRAM");
}
TEST_CASE("SameBoy genuine save advance load continue uses unchanged native buffers on owner boundary") {
    for(const auto system:{"gameboy","gameboy-color"}) {
        CAPTURE(system);
        SameBoyAdapter core;
        REQUIRE(core.initialize()==EmulatorResult<>{});REQUIRE(core.selectSystem(system));
        REQUIRE(core.loadRom(MRR_GB_ROM)==EmulatorResult<>{});
        bool ready=false;
        for(unsigned frame=0;frame<600 && !ready;++frame){
            REQUIRE(core.stepFrame()==EmulatorResult<>{});
            auto bytes=ram(core);ready=std::memcmp(bytes.data()+0x100,"MRR5",4)==0;
        }
        REQUIRE(ready);REQUIRE(core.stateCapabilities().save);REQUIRE(core.stateCapabilities().load);
        for(unsigned f=0;f<12;++f){REQUIRE(core.setInput({.right=true})==EmulatorResult<>{});REQUIRE(core.stepFrame()==EmulatorResult<>{});}
        auto state=value(core.saveState());const auto savedRam=ram(core);
        const auto video=std::get<VideoFrame>(core.videoFrame());const std::vector<std::byte> savedVideo(video.rgba8.begin(),video.rgba8.end());
        const auto second=value(core.saveState());CHECK(state.payload==second.payload);
        for(unsigned f=0;f<20;++f){REQUIRE(core.setInput({.right=true})==EmulatorResult<>{});REQUIRE(core.stepFrame()==EmulatorResult<>{});}
        CHECK(ram(core)!=savedRam);
        REQUIRE(core.pause()==EmulatorResult<>{});
        for(unsigned repeat=0;repeat<3;++repeat){
            value(core.loadState(state));CHECK(ram(core)==savedRam);CHECK(std::get<std::uint64_t>(core.frameNumber())==state.frame);
            auto restored=std::get<VideoFrame>(core.videoFrame());CHECK(std::ranges::equal(restored.rgba8,savedVideo));
            CHECK(std::get<AudioSamples>(core.audioSamples()).interleaved.empty());CHECK(core.paused());
            REQUIRE(core.setInput({.left=true})==EmulatorResult<>{});REQUIRE(core.stepFrame(StepMode::singleFrame)==EmulatorResult<>{});
        }
        auto wrongThread=std::async(std::launch::async,[&]{return core.saveState();}).get();
        REQUIRE(std::holds_alternative<savestate::Error>(wrongThread));CHECK(std::get<savestate::Error>(wrongThread).code==savestate::ErrorCode::wrongThread);
        auto invalid=state;invalid.payload.resize(12);CHECK(std::holds_alternative<savestate::Error>(core.loadState(invalid)));
        value(core.loadState(state));CHECK(ram(core)==savedRam);
        REQUIRE(core.reset()==EmulatorResult<>{});REQUIRE(core.resume()==EmulatorResult<>{});REQUIRE(core.stepFrame()==EmulatorResult<>{});
        REQUIRE(core.unloadGame()==EmulatorResult<>{});CHECK_FALSE(core.stateCapabilities().save);CHECK(std::holds_alternative<savestate::Error>(core.loadState(state)));
        std::cout<<system<<" genuine native payload "<<state.payload.size()<<" bytes; repeated load, full WRAM/video and continue passed\n";
    }
}
}
