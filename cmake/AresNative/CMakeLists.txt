cmake_minimum_required(VERSION 3.28)
project(MrrAresNative LANGUAGES C CXX)
option(MRR_NATIVE_N64 "Build the pinned N64 core and its private paraLLEl-RDP renderer" ON)
option(MRR_NATIVE_PS1 "Build the pinned PlayStation bare-metal EXE core" ON)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreadedDLL)
set(CMAKE_CXX_EXTENSIONS ON)

cmake_path(CONVERT "${ARES_SOURCE}" TO_CMAKE_PATH_LIST tree NORMALIZE)
cmake_path(CONVERT "${CC65_SOURCE}" TO_CMAKE_PATH_LIST CC65_SOURCE NORMALIZE)
set(overlay "${CMAKE_CURRENT_BINARY_DIR}/include")
file(MAKE_DIRECTORY "${overlay}/ares/resource")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${tree}/ares/ares/ares.hpp")
file(READ "${tree}/ares/ares/ares.hpp" header)
if(NOT header MATCHES "static constexpr bool Threaded = true;")
    message(FATAL_ERROR "The pinned ares video header differs from v148")
endif()
string(REPLACE "static constexpr bool Threaded = true;" "static constexpr bool Threaded = false;" header "${header}")
file(CONFIGURE OUTPUT "${overlay}/ares/ares.hpp" CONTENT "${header}" @ONLY)
function(mrr_observe source anchor hook)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${tree}/ares/${source}")
    get_property(observed GLOBAL PROPERTY MRR_OBSERVED_SOURCES)
    if(source IN_LIST observed)
        file(READ "${overlay}/${source}" code)
    else()
        file(READ "${tree}/ares/${source}" code)
        set_property(GLOBAL APPEND PROPERTY MRR_OBSERVED_SOURCES "${source}")
    endif()
    string(FIND "${code}" "${anchor}" offset)
    if(offset EQUAL -1)
        message(FATAL_ERROR "The ares v148 hook location differs in ${source}")
    endif()
    string(LENGTH "${anchor}" anchorSize)
    math(EXPR after "${offset} + ${anchorSize}")
    string(SUBSTRING "${code}" ${after} -1 tail)
    string(FIND "${tail}" "${anchor}" duplicate)
    if(NOT duplicate EQUAL -1)
        message(FATAL_ERROR "The ares v148 hook location is ambiguous in ${source}")
    endif()
    get_filename_component(parent "${source}" DIRECTORY)
    string(REPLACE "${anchor}" "${hook}\n${anchor}" code "${code}")
    string(REGEX REPLACE "#include \"([^\"]+)\"" "#include <${parent}/\\1>" code "${code}")
    file(MAKE_DIRECTORY "${overlay}/${parent}")
    file(CONFIGURE OUTPUT "${overlay}/${source}" CONTENT "${code}" @ONLY)
endfunction()
mrr_observe(fc/ppu/ppu.cpp "  cartridge.scanline(io.ly);" "  if(io.ly == 240) platform->event(Event::Step);")
mrr_observe(ms/vdp/vdp.cpp "  if(io.vcounter == 240) {" "  if(io.vcounter == vlines()) platform->event(Event::Step);")
mrr_observe(md/vdp/vdp.cpp "#include \"main.cpp\"" "// Use the observed VDP timing translation unit.")
mrr_observe(md/vdp/main.cpp "  if(v28()) {"
    "  if((v28() && vcounter() == 0x0e0) || (v30() && vcounter() == 0x0f0)) platform->event(Event::Step);")
mrr_observe(md/vdp/vdp.hpp "private:\n  //video RAM" [=[
  auto observationFlags() const -> unsigned {
    return (io.videoMode5 ? 1 : 0) | (io.displayEnable ? 2 : 0) | (io.interlaceMode ? 4 : 0);
  }
]=])
mrr_observe(sfc/ppu/ppu.cpp "#include \"main.cpp\"" "// Use the observed PPU timing translation unit.")
mrr_observe(sfc/ppu/main.cpp "  step(hperiod() - hcounter());"
    "  if(vcounter() == vdisp() - 1) platform->event(Event::Step);")
mrr_observe(gba/display/display.cpp "  if(++io.vcounter == 228) io.vcounter = 0;"
    "  if(io.vcounter == 159) platform->event(Event::Step);")
mrr_observe(gba/ppu/ppu.hpp "private:\n  //note: I/O register order" [=[
  auto observation(u8* out) const -> void {
    const auto put = [&](unsigned at, unsigned value, unsigned count = 2) {
      for(unsigned i = 0; i < count; ++i) out[at + i] = u8(value >> (8 * i));
    };
    out[0] = u8(Background::IO::mode);
    out[1] = (Background::IO::frame ? 1 : 0) | (io.forceBlank[3] ? 2 : 0) |
      (objects.io.enable[3] ? 4 : 0) | (objects.io.mapping ? 8 : 0);
    const std::array backgrounds{&bg0, &bg1, &bg2, &bg3};
    for(unsigned i = 0; i < backgrounds.size(); ++i) {
      const auto& reg = backgrounds[i]->io;
      const auto at = 4 + i * 28;
      out[at] = (reg.enable[3] ? 1 : 0) | (reg.colorMode ? 2 : 0) | (reg.affineWrap ? 4 : 0) |
        (reg.mosaic ? 8 : 0);
      out[at + 1] = u8(reg.priority);
      out[at + 2] = u8(reg.characterBase);
      out[at + 3] = u8(reg.screenBase);
      out[at + 4] = u8(reg.screenSize);
      put(at + 6, unsigned(reg.hoffset));
      put(at + 8, unsigned(reg.voffset));
      put(at + 10, unsigned(int(reg.pa)));
      put(at + 12, unsigned(int(reg.pb)));
      put(at + 14, unsigned(int(reg.pc)));
      put(at + 16, unsigned(int(reg.pd)));
      put(at + 18, unsigned(int(reg.x)), 4);
      put(at + 22, unsigned(int(reg.y)), 4);
    }
  }
]=])
set(crosshairs "#pragma once\nnamespace Resource::Sprite::SuperFamicom {\n")
foreach(color IN ITEMS Green Red)
    string(TOLOWER "${color}" lower)
    set(resource "${tree}/ares/ares/resource/sprite/sfc/crosshair-${lower}.png")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${resource}")
    file(READ "${resource}" pixels HEX)
    string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," pixels "${pixels}")
    string(APPEND crosshairs "inline constexpr unsigned char Crosshair${color}[] = {${pixels}};\n")
endforeach()
file(CONFIGURE OUTPUT "${overlay}/ares/resource/resource.hpp" CONTENT "${crosshairs}}\n" @ONLY)

set(ARES_NAME "ares")
set(ARES_VERSION "148")
set(ARES_LEGAL_COPYRIGHT_SHORT "ares team, Near et al")
set(ARES_WEBSITE "ares-emu.net")
file(WRITE "${overlay}/ares/resource/resource.cpp" "#include <ares/resource/resource.hpp>\n")
configure_file("${tree}/ares/ares/ares.cpp.in" "${CMAKE_CURRENT_BINARY_DIR}/ares.cpp" @ONLY)
file(GLOB ymfm CONFIGURE_DEPENDS "${tree}/thirdparty/ymfm/src/*.cpp")
add_library(mrr_ares_native SHARED
    "${MRR_SOURCE}/adapters/ares/AresBridge.cpp"
    "${MRR_SOURCE}/adapters/ares/NativeNes.cpp"
    "${MRR_SOURCE}/adapters/ares/NativeMasterSystem.cpp"
    "${MRR_SOURCE}/adapters/ares/NativeGenesis.cpp"
    "${MRR_SOURCE}/adapters/ares/NativeSnes.cpp"
    "${MRR_SOURCE}/adapters/ares/NativeGba.cpp"
    "${CMAKE_CURRENT_BINARY_DIR}/ares.cpp"
    "${tree}/ares/ares/memory/fixed-allocator.cpp"
    "${tree}/ares/fc/fc.cpp"
    "${tree}/ares/ms/ms.cpp"
    "${tree}/ares/md/md.cpp"
    "${tree}/ares/sfc/sfc.cpp"
    "${tree}/ares/gba/gba.cpp"
    "${tree}/ares/component/processor/wdc65816/wdc65816.cpp"
    "${tree}/ares/component/processor/spc700/spc700.cpp"
    "${tree}/ares/component/processor/arm7tdmi/arm7tdmi.cpp"
    "${tree}/ares/component/processor/gsu/gsu.cpp"
    "${tree}/ares/component/processor/hg51b/hg51b.cpp"
    "${tree}/ares/component/processor/upd96050/upd96050.cpp"
    "${tree}/ares/component/rtc/s3511a/s3511a.cpp"
    "${tree}/ares/component/processor/m68000/m68000.cpp"
    "${tree}/ares/component/processor/sh2/sh2.cpp"
    "${tree}/ares/component/processor/ssp1601/ssp1601.cpp"
    "${tree}/ares/component/audio/ym2612/ym2612.cpp"
    "${tree}/thirdparty/qon/qon.cpp"
    "${tree}/thirdparty/sljit/sljit_src/sljitLir.c"
    "${tree}/nall/nall/sljitAllocator.cpp"
    "${tree}/ares/component/processor/z80/z80.cpp"
    "${tree}/ares/component/audio/sn76489/sn76489.cpp"
    "${tree}/ares/component/processor/mos6502/mos6502.cpp"
    "${tree}/ares/component/audio/ym2149/ym2149.cpp"
    "${tree}/ares/component/audio/ym2413/ym2413.cpp"
    "${tree}/ares/component/eeprom/m24c/m24c.cpp"
    "${tree}/ares/component/flash/sst39sf0x0/sst39sf0x0.cpp"
    "${tree}/nall/nall/nall.cpp"
    "${tree}/libco/libco.c"
    ${ymfm})
target_include_directories(mrr_ares_native PRIVATE "${overlay}" "${tree}" "${tree}/ares"
    "${tree}/nall" "${tree}/thirdparty" "${tree}/thirdparty/ymfm/src" "${MRR_SOURCE}/include")
target_compile_definitions(mrr_ares_native PRIVATE MRR_ARES_EXPORTS MRR_NATIVE_SMS MRR_NATIVE_MD MRR_NATIVE_SNES MRR_NATIVE_GBA NOMINMAX
    SLJIT_HAVE_CONFIG_PRE=1 SLJIT_HAVE_CONFIG_POST=1)
target_compile_options(mrr_ares_native PRIVATE /clang:-Wno-deprecated-declarations /clang:-Wno-deprecated-literal-operator)
target_link_libraries(mrr_ares_native PRIVATE ws2_32 shlwapi winmm)

if(MRR_NATIVE_N64)
    mrr_observe(n64/vi/vi.cpp "        refreshed = true;\n        screen->frame();" "        platform->event(Event::Step);")
    mrr_observe(n64/rsp/rsp.cpp "#include \"dma.cpp\"" "// Observe actual RSP transfers through the pinned DMA implementation.")
    mrr_observe(n64/rsp/dma.cpp "  if(dma.busy.read) {"
        "  if(dma.busy.read) mrrN64Dma(dma.current.dramAddress, dma.current.pbusAddress, dma.current.length + 8, dma.current.pbusRegion);")
    # Overlay this source as a primary translation unit, too.
    mrr_observe(n64/vulkan/vulkan.cpp "      implementation->processor->enqueue_command(length * 2, buffer + queueOffset * 2);"
        "      mrrN64Rdp(buffer + queueOffset * 2, length * 2);")
    # Retain upstream's exact, pinned source list rather than globbing unrelated integrations.
    file(READ "${tree}/ares/n64/CMakeLists.txt" n64cmake)
    string(REGEX MATCH "set\\(\n  _parallel_rdp_sources\n([^)]*)\\)" parallelBlock "${n64cmake}")
    if(NOT parallelBlock)
        message(FATAL_ERROR "Pinned ares N64 source inventory changed")
    endif()
    string(REGEX MATCHALL "vulkan/[A-Za-z0-9_./-]+\\.(cpp|c|hpp)" parallelSources "${parallelBlock}")
    foreach(source IN LISTS parallelSources)
        if(source STREQUAL "vulkan/vulkan.cpp")
            target_sources(mrr_ares_native PRIVATE "${overlay}/n64/${source}")
        else()
            target_sources(mrr_ares_native PRIVATE "${tree}/ares/n64/${source}")
        endif()
    endforeach()
    target_sources(mrr_ares_native PRIVATE
        "${MRR_SOURCE}/adapters/ares/NativeN64.cpp"
        "${tree}/ares/n64/n64.cpp"
        "${tree}/ares/component/processor/sm5k/sm5k.cpp")
    target_compile_definitions(mrr_ares_native PRIVATE MRR_NATIVE_N64 VULKAN VK_USE_PLATFORM_WIN32_KHR)
    target_include_directories(mrr_ares_native PRIVATE "${MRR_SOURCE}/adapters/ares")
    target_compile_options(mrr_ares_native PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:/FIMrrN64Hooks.hpp>")
    foreach(dir IN ITEMS parallel-rdp volk vulkan vulkan-headers/include util)
        target_include_directories(mrr_ares_native PRIVATE "${tree}/ares/n64/vulkan/parallel-rdp/${dir}")
    endforeach()
endif()

if(MRR_NATIVE_PS1)
    mrr_observe(ps1/gpu/gpu.cpp "#include \"blitter.cpp\"" "// Observe pinned PS1 frame boundaries.")
    mrr_observe(ps1/gpu/renderer.cpp "  if constexpr(Accuracy::GPU::Threaded) {\n    fifo.await_write(render);" "  mrrPs1Render(&render);")
    mrr_observe(ps1/gpu/gp0.cpp "  if(io.mode == Mode::CopyToVRAM) {" "  mrrPs1Word(value);")
    mrr_observe(ps1/cpu/cpu.cpp "#include \"interpreter-gte.cpp\"" "// Read-only RTPS/RTPT observations.")
    mrr_observe(ps1/cpu/interpreter-gte.cpp "  RTP(v.a, 1);" "  MrrPs1GteScope observation;")
    mrr_observe(ps1/cpu/interpreter-gte.cpp "  RTP(v.a, 0);" "  MrrPs1GteScope observation;")
    mrr_observe(ps1/dma/dma.cpp "#include \"channel.cpp\"" "// Record actual ordering-table links.")
    mrr_observe(ps1/dma/channel.cpp "      chain.address = data >>  0;" "      if(id == 2) mrrPs1Dma(address - 4, data);")
    # Both blank and visible frame exits must publish one CPU snapshot.
    set(ps1blitter "${tree}/ares/ps1/gpu/blitter.cpp")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${ps1blitter}")
    file(READ "${ps1blitter}" code)
    string(REGEX MATCHALL "self.screen->frame\\(\\)" frameCalls "${code}")
    list(LENGTH frameCalls frameCount)
    if(NOT frameCount EQUAL 2)
        message(FATAL_ERROR "Pinned PS1 frame boundary changed")
    endif()
    string(REPLACE "self.screen->frame();" "platform->event(Event::Step);\n    self.screen->frame();" code "${code}")
    string(REPLACE "  if(blank = self.io.displayDisable) {" "  if(blank = self.io.displayDisable) {\n    mrrPs1Blank();" code "${code}")
    string(REPLACE "  self.vram.mutex.unlock();" "  mrrPs1Seal();\n  self.vram.mutex.unlock();" code "${code}")
    file(MAKE_DIRECTORY "${overlay}/ps1/gpu")
    file(CONFIGURE OUTPUT "${overlay}/ps1/gpu/blitter.cpp" CONTENT "${code}" @ONLY)
    target_sources(mrr_ares_native PRIVATE "${MRR_SOURCE}/adapters/ares/NativePs1.cpp"
        "${tree}/ares/ps1/ps1.cpp" "${tree}/ares/component/processor/m68hc05/m68hc05.cpp")
    target_compile_definitions(mrr_ares_native PRIVATE MRR_NATIVE_PS1)
    target_compile_options(mrr_ares_native PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:/FIMrrPs1Hooks.hpp>")
    target_include_directories(mrr_ares_native PRIVATE "${MRR_SOURCE}/adapters/ares")
endif()

if(CC65_SOURCE)
    file(GLOB common CONFIGURE_DEPENDS "${CC65_SOURCE}/src/common/*.c")
    add_library(cc65_common STATIC ${common})
    target_include_directories(cc65_common PUBLIC "${CC65_SOURCE}/src/common")
    target_compile_definitions(cc65_common PUBLIC "BUILD_ID=\"Git 55528249\""
        "CA65_INC=\"\"" "LD65_LIB=\"\"" "LD65_OBJ=\"\"" "LD65_CFG=\"\"" _CRT_SECURE_NO_WARNINGS)
    foreach(tool IN ITEMS ca65 ld65)
        file(GLOB sources CONFIGURE_DEPENDS "${CC65_SOURCE}/src/${tool}/*.c")
        add_executable(${tool} ${sources})
        target_link_libraries(${tool} PRIVATE cc65_common)
    endforeach()
endif()
