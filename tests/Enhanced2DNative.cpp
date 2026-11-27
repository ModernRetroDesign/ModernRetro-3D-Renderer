// SPDX-License-Identifier: MIT
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>
#include "AresAdapter.hpp"
#include <ModernRetro3dRenderer/UIDemoDecoder.hpp>
#include <ModernRetro3dRenderer/ObservedSprites.hpp>
#include <ModernRetro3dRenderer/UI.hpp>
#include <chrono>
#include <iostream>
#include <set>
using namespace mrr;
namespace {bool ok(const EmulatorResult<>& value){return std::holds_alternative<std::monostate>(value);}}
TEST_CASE("original native UI20 owns composite movement, health, resources, menus and dialogue through ordinary inputs") {
    AresAdapter core;REQUIRE(ok(core.initialize()));REQUIRE(core.selectSystem("nes-ntsc"));REQUIRE(ok(core.loadRom(MRR_UI_ROM)));
    REQUIRE(core.cartridge()->sha256==uiDemoSha256);
    UIDemoDecoder decoder(core,{std::string(uiDemoDecoderId),"cpu-ram",1024,64,1});
    std::set<unsigned> health,ammo,selections,dialogue;unsigned decoded{},menus{},inventory{},comparisons{};double decodingMs{};
    for(unsigned i=0;i<400;++i){
        InputState input;input.right=i<190;input.primary=i==24||i==212||i==240;input.secondary=i==160||i==216||i==220||i==224;
        input.start=i==200||i==232;input.down=i==204||i==208;input.up=i==236;
        REQUIRE(ok(core.setInput(input)));REQUIRE(ok(core.stepFrame()));
        std::array<std::byte,2048> before{},after{};REQUIRE(ok(core.readMemory("cpu-ram",0,before)));
        const auto number=core.frameNumber();const auto video=core.videoFrame();REQUIRE(std::holds_alternative<VideoFrame>(video));
        const auto pixels=std::vector<std::byte>(std::get<VideoFrame>(video).rgba8.begin(),std::get<VideoFrame>(video).rgba8.end());
        const auto start=std::chrono::steady_clock::now();auto state=decoder.decode();decodingMs+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        REQUIRE(ok(core.readMemory("cpu-ram",0,after)));CHECK(before==after);CHECK(core.frameNumber()==number);
        const auto finalVideo=std::get<VideoFrame>(core.videoFrame());CHECK(std::equal(pixels.begin(),pixels.end(),finalVideo.rgba8.begin(),finalVideo.rgba8.end()));++comparisons;
        if(!state)continue;
        ++decoded;REQUIRE(state->ui);CHECK(state->ui->sourceFrame==state->number);REQUIRE(state->observedSprites);CHECK(state->observedSprites->groups.size()==3);
        const auto byte=[&](unsigned n){return std::to_integer<unsigned>(before[1024+n]);};
        for(const auto& e:state->ui->elements){CHECK(e.sourceFrame==state->number);CHECK(e.confidence==UIConfidence::verified);
            if(e.id=="health"){REQUIRE(e.value);CHECK(*e.value==byte(12));health.insert(unsigned(*e.value));}
            if(e.id=="ammo"){REQUIRE(e.value);CHECK(*e.value==byte(14));ammo.insert(unsigned(*e.value));}
            if(e.id=="menu"&&e.visible){++menus;selections.insert(byte(16));}
            if(e.id=="dialogue"&&e.visible){REQUIRE(e.text);REQUIRE(e.textId);dialogue.insert(byte(17));}
            if(e.id=="inventory"&&e.visible)++inventory;
        }
    }
    INFO(decoder.diagnostic());CHECK(decoded>300);CHECK(health.size()>1);CHECK(ammo.size()>1);CHECK(menus>0);CHECK(selections.contains(0));CHECK(selections.contains(1));CHECK(selections.contains(2));CHECK(dialogue.size()==3);CHECK(inventory>0);
    REQUIRE(ok(core.reset()));decoder.reset();for(unsigned i=0;i<20;++i){REQUIRE(ok(core.setInput({})));REQUIRE(ok(core.stepFrame()));}
    auto reset=decoder.decode();REQUIRE(reset);CHECK(reset->objects[0].actor->health==3);CHECK(reset->ui->elements[0].value==3);
    CHECK(supports(core.systemInformation().capabilities,Capability::saveStates));
    CHECK(core.stateCapabilities().save);CHECK(core.stateCapabilities().load);
    std::cout<<"UI20 native: "<<decoded<<" decoded / 400 ordinary input steps, "<<comparisons<<" frozen full-2048-byte RAM/video/frame checks, health/menu/dialogue/inventory source states; decode mean "<<decodingMs/400<<" ms. Save-state capability qualified separately by Milestone 23.5.\n";
}
