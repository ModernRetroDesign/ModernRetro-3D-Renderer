set(MRR_ARES_SDK "" CACHE PATH "Windows x64 ares v148 and cc65 output from tools/build_ares.ps1")
if(NOT MRR_ARES_SDK)
    return()
endif()
if(NOT EXISTS "${MRR_ARES_SDK}/mrr-state-interface.txt")
    message(FATAL_ERROR "The ares integration SDK predates native save-state APIs. Rebuild the integration from the same pinned sources into a new SDK directory; do not upgrade the emulator.")
endif()
file(READ "${MRR_ARES_SDK}/mrr-state-interface.txt" ares_state_interface)
if(NOT ares_state_interface STREQUAL "mrr-ares-native-state-2\nares-v148-0aafd85789215e84e1e43415c07d4c88461b7899\n")
    message(FATAL_ERROR "Unsupported ares native state interface identity")
endif()
if(NOT EXISTS "${MRR_ARES_SDK}/mrr-progress-interface.txt")
    message(FATAL_ERROR "Rebuild the integration SDK from the same pinned ares source into a new directory for the additive progress/per-port interface. Do not upgrade the emulator.")
endif()
file(READ "${MRR_ARES_SDK}/mrr-progress-interface.txt" ares_progress_interface)
if(NOT ares_progress_interface STREQUAL "mrr-ares-progress-3\nares-v148-0aafd85789215e84e1e43415c07d4c88461b7899\n")
    message(FATAL_ERROR "Unsupported ares persistent-media interface identity")
endif()
if(NOT WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "The ares bridge currently targets Windows x64")
endif()
foreach(file IN ITEMS mrr_ares_native.dll mrr_ares_native.lib ca65.exe ld65.exe wla-z80.exe wla-68000.exe wlalink.exe LICENSE.Ares LICENSE.ymfm LICENSE.N64)
    if(NOT EXISTS "${MRR_ARES_SDK}/${file}")
        message(FATAL_ERROR "Missing ares SDK output: ${MRR_ARES_SDK}/${file}")
    endif()
endforeach()
add_library(mrr_ares_native SHARED IMPORTED)
set_target_properties(mrr_ares_native PROPERTIES
    IMPORTED_LOCATION "${MRR_ARES_SDK}/mrr_ares_native.dll"
    IMPORTED_IMPLIB "${MRR_ARES_SDK}/mrr_ares_native.lib")
add_library(mrr_ares STATIC adapters/ares/AresAdapter.cpp src/emulation/NesGraphics.cpp src/emulation/NesDemoDecoder.cpp
    src/emulation/AresGraphics.cpp src/emulation/RelayDecoder.cpp src/emulation/N64Graphics.cpp src/emulation/Ps1Graphics.cpp src/emulation/Ps1Projection.cpp src/emulation/Ps1DemoDecoder.cpp)
target_link_libraries(mrr_ares PUBLIC mrr_progress_store)
target_include_directories(mrr_ares PUBLIC adapters/ares)
if(EXISTS "${MRR_ARES_SDK}/mrr-presentation-interface.txt")
    file(READ "${MRR_ARES_SDK}/mrr-presentation-interface.txt" ares_presentation_interface)
    if(NOT ares_presentation_interface STREQUAL "mrr-ares-presentation-1\nares-v148-0aafd85789215e84e1e43415c07d4c88461b7899\n")
        message(FATAL_ERROR "Unsupported optional ares host publication observation interface")
    endif()
    target_compile_definitions(mrr_ares PRIVATE MRR_ARES_PRESENTATION_DIAGNOSTICS)
endif()
target_link_libraries(mrr_ares PUBLIC mrr_cartridge PRIVATE mrr_ares_native)
mrr_warnings(mrr_ares)

set(nes_dir "${CMAKE_CURRENT_SOURCE_DIR}/homebrew/nes-demo")
set(nes_out "${CMAKE_CURRENT_BINARY_DIR}/homebrew")
set(nes_rom "${nes_out}/signalyard.nes")
add_custom_command(OUTPUT "${nes_rom}"
    BYPRODUCTS "${nes_out}/signalyard.o" "${nes_out}/signalyard.map" "${nes_out}/signalyard.sym"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${nes_out}"
    COMMAND "${MRR_ARES_SDK}/ca65.exe" -o "${nes_out}/signalyard.o" "${nes_dir}/demo.s"
    COMMAND "${MRR_ARES_SDK}/ld65.exe" -C "${nes_dir}/nrom.cfg" -m "${nes_out}/signalyard.map"
        -Ln "${nes_out}/signalyard.sym" -o "${nes_rom}.tmp" "${nes_out}/signalyard.o"
    COMMAND ${CMAKE_COMMAND} "-DROM=${nes_rom}.tmp" "-DSYMBOLS=${nes_out}/signalyard.sym"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/VerifyNesHomebrew.cmake"
    COMMAND ${CMAKE_COMMAND} -E rename "${nes_rom}.tmp" "${nes_rom}"
    DEPENDS "${nes_dir}/demo.s" "${nes_dir}/nrom.cfg" cmake/VerifyNesHomebrew.cmake
        "${MRR_ARES_SDK}/ca65.exe" "${MRR_ARES_SDK}/ld65.exe" VERBATIM)
add_custom_target(mrr_nes_homebrew DEPENDS "${nes_rom}")
set(composite_rom "${nes_out}/signalyard-composite.nes")
add_custom_command(OUTPUT "${composite_rom}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${nes_out}"
    COMMAND "${MRR_ARES_SDK}/ca65.exe" -D MRR_RECONSTRUCTION=1 -o "${nes_out}/composite.o" "${nes_dir}/demo.s"
    COMMAND "${MRR_ARES_SDK}/ld65.exe" -C "${nes_dir}/nrom.cfg" -m "${nes_out}/composite.map"
        -Ln "${nes_out}/composite.sym" -o "${composite_rom}" "${nes_out}/composite.o"
    COMMAND ${CMAKE_COMMAND} "-DROM=${composite_rom}" -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/VerifyCompositeHomebrew.cmake"
    DEPENDS "${nes_dir}/demo.s" "${nes_dir}/nrom.cfg" cmake/VerifyCompositeHomebrew.cmake VERBATIM)
add_custom_target(mrr_reconstruction_homebrew DEPENDS "${composite_rom}")


find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(MRR_ARES_LLVM_DIR "" CACHE PATH "LLVM 20.1.8 binaries for the GBA homebrew cross-compile")
find_program(relay_clang NAMES clang HINTS "${MRR_ARES_LLVM_DIR}" "${MRR_SAMEBOY_LLVM_DIR}" REQUIRED)
get_filename_component(relay_llvm "${relay_clang}" DIRECTORY)
execute_process(COMMAND "${relay_clang}" --version OUTPUT_VARIABLE llvm_version)
if(NOT llvm_version MATCHES "clang version 20\\.1\\.8")
    message(FATAL_ERROR "Use LLVM 20.1.8 for the reproducible GBA cartridge")
endif()
foreach(tool IN ITEMS ld.lld llvm-objcopy llvm-nm)
    if(NOT EXISTS "${relay_llvm}/${tool}.exe")
        message(FATAL_ERROR "Missing ${tool}.exe in the pinned LLVM binary directory")
    endif()
endforeach()
set(relay_source "${CMAKE_CURRENT_SOURCE_DIR}/homebrew")
set(cartridge_progress_dir "${nes_out}/cartridge-progress")
set(cartridge_progress_roms)
foreach(file IN ITEMS progress.nes progress.sms progress.md progress.sfc progress-sram.gba progress-flash64.gba progress-flash128.gba)
    list(APPEND cartridge_progress_roms "${cartridge_progress_dir}/${file}")
endforeach()
add_custom_command(OUTPUT ${cartridge_progress_roms}
    COMMAND "${Python3_EXECUTABLE}" "${relay_source}/build_cartridge_progress.py"
        --sdk "${MRR_ARES_SDK}" --llvm "${relay_llvm}" --out "${cartridge_progress_dir}"
    DEPENDS homebrew/build_cartridge_progress.py homebrew/cartridge-progress/nes.s homebrew/cartridge-progress/sms.asm
        homebrew/cartridge-progress/md.asm homebrew/cartridge-progress/gba.S homebrew/cartridge-progress/gba.c
        homebrew/cartridge-progress/gba.ld homebrew/nes-demo/nrom.cfg homebrew/cartridge-progress/snes.asm homebrew/snes-demo/lorom.cfg
    VERBATIM)
add_custom_target(mrr_cartridge_progress_roms DEPENDS ${cartridge_progress_roms})
function(mrr_relay_rom core file digest)
    set(artifact "${nes_out}/${file}")
    set(code "${relay_source}/${core}-demo/demo.asm")
    set(tool_inputs "${MRR_ARES_SDK}/wlalink.exe")
    set(extra)
    if(core STREQUAL "gba")
        set(code "${relay_source}/gba-demo/demo.c" "${relay_source}/gba-demo/start.S" "${relay_source}/gba-demo/cartridge.ld")
        set(tool_inputs "${relay_clang}" "${relay_llvm}/ld.lld.exe" "${relay_llvm}/llvm-objcopy.exe" "${relay_llvm}/llvm-nm.exe")
        set(extra --llvm "${relay_llvm}")
    elseif(core MATCHES "^snes")
        if(core STREQUAL "snes-mode7")
            set(code "${relay_source}/snes-demo/mode7.asm")
        endif()
        set(tool_inputs "${MRR_ARES_SDK}/ca65.exe" "${MRR_ARES_SDK}/ld65.exe")
    elseif(core STREQUAL "sms")
        list(APPEND tool_inputs "${MRR_ARES_SDK}/wla-z80.exe")
    elseif(core STREQUAL "md")
        list(APPEND tool_inputs "${MRR_ARES_SDK}/wla-68000.exe")
    endif()
    add_custom_command(OUTPUT "${artifact}"
        COMMAND "${Python3_EXECUTABLE}" "${relay_source}/build_console_demo.py" "${core}" "${MRR_ARES_SDK}" "${artifact}"
            --digest "${digest}" ${extra}
        DEPENDS "${relay_source}/build_console_demo.py" "${relay_source}/console_tiles.py"
            ${code} ${tool_inputs} ${ARGN} VERBATIM)
    set(relay_roms ${relay_roms} "${artifact}" PARENT_SCOPE)
endfunction()
mrr_relay_rom(sms relay.sms 72b1e85b6844a7eae310ea1c8ae176e991692b9ef4ce019bfb072238f0785ecc)
mrr_relay_rom(md relay.md 78aab756f71b4e0b6c3dfb4985a193bf5e236d5b7342ca065ee0ffc25212d67a)
mrr_relay_rom(snes relay.sfc 7a82ec929fcb698cd4f6ac9fdc3c6ec9c5ecbab6351a95e9d30c729e25c65f95 "${relay_source}/snes-demo/lorom.cfg")
mrr_relay_rom(snes-mode7 mode7.sfc b3d141087111ca1d2d613db35fd2e20ad16888022ddfbaf88388dc71772aab6a "${relay_source}/snes-demo/lorom.cfg")
mrr_relay_rom(gba relay.gba 8f192294bfd6243ee09bcda00bc9ee26b4b33af5c0a966a332d4904f4cd4cd18)
add_custom_target(mrr_relay_homebrew DEPENDS ${relay_roms})

set(MRR_N64_ZIG "" CACHE FILEPATH "Pinned Zig 0.14.1 executable for original N64 MIPS homebrew")
if(MRR_N64_ZIG)
    set(n64_controller_dir "${nes_out}/n64-controllers")
    set(n64_controller_rom "${n64_controller_dir}/ModernRetro3dRendererN64Demo.z64")
    add_custom_command(OUTPUT "${n64_controller_rom}"
        COMMAND "${Python3_EXECUTABLE}" "${relay_source}/build_n64_demo.py" --zig "${MRR_N64_ZIG}"
            --objcopy "${relay_llvm}/llvm-objcopy.exe" --lld "${relay_llvm}/ld.lld.exe" --out "${n64_controller_dir}" --controllers
        DEPENDS homebrew/build_n64_demo.py homebrew/n64-demo/demo.c homebrew/n64-demo/start.S homebrew/n64-demo/cartridge.ld
        VERBATIM)
    add_custom_target(mrr_n64_controller_rom DEPENDS "${n64_controller_rom}")
    set(n64_profile "${CMAKE_CURRENT_SOURCE_DIR}/profiles/games/n64-demo.json")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${n64_profile}")
    file(READ "${n64_profile}" n64_game_json)
    string(JSON n64_digest GET "${n64_game_json}" romHashes 0)
    set(n64_out "${nes_out}/n64")
    set(n64_rom "${n64_out}/ModernRetro3dRendererN64Demo.z64")
    add_custom_command(OUTPUT "${n64_rom}"
        COMMAND "${Python3_EXECUTABLE}" "${relay_source}/build_n64_demo.py" --zig "${MRR_N64_ZIG}"
            --objcopy "${relay_llvm}/llvm-objcopy.exe" --lld "${relay_llvm}/ld.lld.exe" --out "${n64_out}" --digest "${n64_digest}"
        DEPENDS "${relay_source}/build_n64_demo.py" "${relay_source}/n64-demo/demo.c"
            "${relay_source}/n64-demo/start.S" "${relay_source}/n64-demo/cartridge.ld" "${n64_profile}" VERBATIM)
    add_custom_target(mrr_n64_homebrew DEPENDS "${n64_rom}")
    set(ps1_profile "${CMAKE_CURRENT_SOURCE_DIR}/profiles/games/ps1-demo.json")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${ps1_profile}")
    file(READ "${ps1_profile}" ps1_game_json)
    string(JSON ps1_digest GET "${ps1_game_json}" romHashes 0)
    set(ps1_out "${nes_out}/ps1")
    set(ps1_rom "${ps1_out}/ModernRetro3dRendererPS1Demo.exe")
    add_custom_command(OUTPUT "${ps1_rom}"
        COMMAND "${Python3_EXECUTABLE}" "${relay_source}/build_ps1_demo.py" --zig "${MRR_N64_ZIG}"
            --objcopy "${relay_llvm}/llvm-objcopy.exe" --lld "${relay_llvm}/ld.lld.exe" --out "${ps1_out}" --digest "${ps1_digest}"
        DEPENDS "${relay_source}/build_ps1_demo.py" "${relay_source}/ps1-demo/demo.c" "${relay_source}/ps1-demo/hardware.h"
            "${relay_source}/ps1-demo/graphics.h" "${relay_source}/ps1-demo/start.S" "${relay_source}/ps1-demo/executable.ld" "${ps1_profile}" VERBATIM)
    add_custom_target(mrr_ps1_homebrew DEPENDS "${ps1_rom}")
    set(ps1_progress_rom "${nes_out}/ps1-progress/OriginalCardProgress.exe")
    add_custom_command(OUTPUT "${ps1_progress_rom}"
        COMMAND "${Python3_EXECUTABLE}" "${relay_source}/build_ps1_progress.py" --zig "${MRR_N64_ZIG}"
            --objcopy "${relay_llvm}/llvm-objcopy.exe" --lld "${relay_llvm}/ld.lld.exe"
            --out "${nes_out}/ps1-progress"
        DEPENDS homebrew/build_ps1_progress.py homebrew/ps1-progress/progress.c
            homebrew/ps1-demo/start.S homebrew/ps1-demo/executable.ld VERBATIM)
    add_custom_target(mrr_ps1_progress_rom DEPENDS "${ps1_progress_rom}")
    set(ps1_progress_port2_rom "${nes_out}/ps1-progress-port2/OriginalCardProgress.exe")
    add_custom_command(OUTPUT "${ps1_progress_port2_rom}"
        COMMAND "${Python3_EXECUTABLE}" "${relay_source}/build_ps1_progress.py" --zig "${MRR_N64_ZIG}"
            --objcopy "${relay_llvm}/llvm-objcopy.exe" --lld "${relay_llvm}/ld.lld.exe"
            --card-port 1 --out "${nes_out}/ps1-progress-port2"
        DEPENDS homebrew/build_ps1_progress.py homebrew/ps1-progress/progress.c
            homebrew/ps1-demo/start.S homebrew/ps1-demo/executable.ld VERBATIM)
    add_custom_target(mrr_ps1_progress_port2_rom DEPENDS "${ps1_progress_port2_rom}")
    set(ps1_disc_dir "${nes_out}/ps1-discs")
    set(ps1_disc_cue1 "${ps1_disc_dir}/original-disc-1.cue")
    set(ps1_disc_cue2 "${ps1_disc_dir}/original-disc-2.cue")
    add_custom_command(OUTPUT "${ps1_disc_cue1}" "${ps1_disc_cue2}"
        "${ps1_disc_dir}/original-disc-1.bin" "${ps1_disc_dir}/original-disc-2.bin"
        "${ps1_disc_dir}/OriginalDiscProgress.exe"
        COMMAND "${Python3_EXECUTABLE}" "${relay_source}/build_ps1_discs.py" --zig "${MRR_N64_ZIG}"
            --objcopy "${relay_llvm}/llvm-objcopy.exe" --lld "${relay_llvm}/ld.lld.exe" --out "${ps1_disc_dir}"
        DEPENDS homebrew/build_ps1_discs.py homebrew/ps1-disc/disc.c homebrew/ps1-progress/progress.c
            homebrew/ps1-demo/start.S homebrew/ps1-demo/executable.ld VERBATIM)
    add_custom_target(mrr_ps1_disc_homebrew DEPENDS "${ps1_disc_cue1}" "${ps1_disc_cue2}")
endif()

function(mrr_copy_ares target)
    add_custom_target(${target}_ares_data
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:${target}>/assets/homebrew"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${nes_rom}" "$<TARGET_FILE_DIR:${target}>/assets/homebrew/signalyard.nes"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${composite_rom}" "$<TARGET_FILE_DIR:${target}>/assets/homebrew/signalyard-composite.nes"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different ${relay_roms} "$<TARGET_FILE_DIR:${target}>/assets/homebrew"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${MRR_ARES_SDK}/mrr_ares_native.dll"
            "${MRR_ARES_SDK}/LICENSE.Ares" "${MRR_ARES_SDK}/LICENSE.ymfm" "${MRR_ARES_SDK}/LICENSE.N64" "$<TARGET_FILE_DIR:${target}>"
        VERBATIM)
    add_dependencies(${target}_ares_data mrr_nes_homebrew mrr_relay_homebrew mrr_reconstruction_homebrew)
    # These targets share the configuration's output directory. Serialize their
    # runtime copies so a newly rebuilt DLL is never replaced concurrently.
    get_property(prior_data GLOBAL PROPERTY MRR_ARES_DATA_TARGET)
    if(prior_data)
        add_dependencies(${target}_ares_data ${prior_data})
    endif()
    set_property(GLOBAL PROPERTY MRR_ARES_DATA_TARGET ${target}_ares_data)
    add_dependencies(${target} ${target}_ares_data)
    if(TARGET mrr_n64_homebrew)
        add_dependencies(${target}_ares_data mrr_n64_homebrew)
        add_custom_command(TARGET ${target}_ares_data POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "${n64_rom}" "$<TARGET_FILE_DIR:${target}>/assets/homebrew")
    endif()
    if(TARGET mrr_ps1_homebrew)
        add_dependencies(${target}_ares_data mrr_ps1_homebrew)
        add_custom_command(TARGET ${target}_ares_data POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "${ps1_rom}" "$<TARGET_FILE_DIR:${target}>/assets/homebrew")
    endif()
endfunction()
