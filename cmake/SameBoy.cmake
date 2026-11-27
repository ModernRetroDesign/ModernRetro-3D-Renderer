# The Windows DLL and public headers come from the pinned upstream make lib build.
set(MRR_SAMEBOY_ROOT "" CACHE PATH "SameBoy v1.0.5 source tree with completed native library and boot ROM builds")
set(MRR_RGBDS_DIR "" CACHE PATH "Directory containing RGBDS v1.0.4 tools")
set(MRR_SAMEBOY_LLVM_DIR "" CACHE PATH "Directory containing the Clang executable used to build SameBoy")
if(NOT MRR_SAMEBOY_ROOT)
    return()
endif()
if(NOT WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "The SameBoy integration currently targets Windows x64")
endif()

set(sameboy_version "1.0.5")
file(STRINGS "${MRR_SAMEBOY_ROOT}/version.mk" sameboy_version_line REGEX "^VERSION := ")
if(NOT sameboy_version_line STREQUAL "VERSION := ${sameboy_version}")
    message(FATAL_ERROR "The SameBoy adapter requires upstream v${sameboy_version}")
endif()
set(native "${MRR_SAMEBOY_ROOT}/build")
foreach(file IN ITEMS lib/libsameboy.dll lib/libsameboy.lib include/sameboy/gb.h)
    if(NOT EXISTS "${native}/${file}")
        message(FATAL_ERROR "Missing SameBoy make lib output: ${native}/${file}")
    endif()
endforeach()

function(mrr_boot_image model expected)
    set(path "${native}/bin/BootROMs/${model}_boot.bin")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${path}")
    file(SHA256 "${path}" actual)
    if(NOT actual STREQUAL expected)
        message(FATAL_ERROR "The ${model} boot ROM differs from the pinned SameBoy build")
    endif()
    file(READ "${path}" hex HEX)
    string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," bytes "${hex}")
    set(${model}_boot "${bytes}" PARENT_SCOPE)
endfunction()
mrr_boot_image(dmg 6f64da4cecd7e54e2f928eb3e3ba7810a7a567d0d247cc71737d1771e073a916)
mrr_boot_image(cgb f767b8e7e510a255f81328c89dba6e0c996b370e1bc86aebb8584a7da47a5bba)
configure_file(cmake/SameBoyBoot.hpp.in generated/SameBoyBoot.hpp @ONLY)

add_library(mrr_sameboy_native SHARED IMPORTED)
set_target_properties(mrr_sameboy_native PROPERTIES
    IMPORTED_LOCATION "${native}/lib/libsameboy.dll"
    IMPORTED_IMPLIB "${native}/lib/libsameboy.lib"
    INTERFACE_INCLUDE_DIRECTORIES "${native}/include")

find_program(sameboy_clang NAMES clang HINTS "${MRR_SAMEBOY_LLVM_DIR}" REQUIRED)
set(sameboy_bridge "${CMAKE_CURRENT_BINARY_DIR}/generated/SameBoyBridge.obj")
add_custom_command(OUTPUT "${sameboy_bridge}"
    COMMAND "${sameboy_clang}" --target=x86_64-pc-windows-msvc -std=gnu11 -O2 -Wall -Wextra
        -I "${native}/include" -c "${CMAKE_CURRENT_SOURCE_DIR}/adapters/sameboy/SameBoyBridge.c" -o "${sameboy_bridge}"
    DEPENDS adapters/sameboy/SameBoyBridge.c adapters/sameboy/SameBoyBridge.h "${native}/include/sameboy/gb.h" VERBATIM)
set_source_files_properties("${sameboy_bridge}" PROPERTIES EXTERNAL_OBJECT TRUE GENERATED TRUE)
add_library(mrr_sameboy STATIC adapters/sameboy/SameBoyAdapter.cpp src/emulation/HomebrewDecoder.cpp "${sameboy_bridge}")
target_include_directories(mrr_sameboy PUBLIC adapters/sameboy PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
target_link_libraries(mrr_sameboy PUBLIC mrr_cartridge mrr_progress_store PRIVATE mrr_sameboy_native)
target_compile_definitions(mrr_sameboy PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
mrr_warnings(mrr_sameboy)

find_program(rgbasm NAMES rgbasm HINTS "${MRR_RGBDS_DIR}" REQUIRED)
find_program(rgblink NAMES rgblink HINTS "${MRR_RGBDS_DIR}" REQUIRED)
find_program(rgbfix NAMES rgbfix HINTS "${MRR_RGBDS_DIR}" REQUIRED)
execute_process(COMMAND "${rgbasm}" --version OUTPUT_VARIABLE rgbds_version OUTPUT_STRIP_TRAILING_WHITESPACE)
if(NOT rgbds_version STREQUAL "rgbasm v1.0.4")
    message(FATAL_ERROR "Use RGBDS v1.0.4 to reproduce the published homebrew ROM")
endif()
set(homebrew_output "${CMAKE_CURRENT_BINARY_DIR}/homebrew")
set(homebrew_rom "${homebrew_output}/skydock.gb")
set(homebrew_source "${CMAKE_CURRENT_SOURCE_DIR}/homebrew/gb-demo/demo.asm")
add_custom_command(OUTPUT "${homebrew_rom}"
    BYPRODUCTS "${homebrew_output}/skydock.o" "${homebrew_output}/skydock.map" "${homebrew_output}/skydock.sym"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${homebrew_output}"
    COMMAND "${rgbasm}" -Wall -Werror -o "${homebrew_output}/skydock.o" "${homebrew_source}"
    COMMAND "${rgblink}" -p 0 -m "${homebrew_output}/skydock.map" -n "${homebrew_output}/skydock.sym"
        -o "${homebrew_rom}.tmp" "${homebrew_output}/skydock.o"
    COMMAND "${rgbfix}" -f hg -p 0 -t MRR5-SKYDOCK "${homebrew_rom}.tmp"
    COMMAND "${CMAKE_COMMAND}" "-DROM=${homebrew_rom}.tmp" "-DSYMBOLS=${homebrew_output}/skydock.sym"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/VerifyHomebrew.cmake"
    COMMAND "${CMAKE_COMMAND}" -E rename "${homebrew_rom}.tmp" "${homebrew_rom}"
    DEPENDS "${homebrew_source}" cmake/VerifyHomebrew.cmake VERBATIM)
add_custom_target(mrr_homebrew_rom DEPENDS "${homebrew_rom}")

set(gb_progress_rom "${homebrew_output}/progress.gb")
add_custom_command(OUTPUT "${gb_progress_rom}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${homebrew_output}"
    COMMAND "${rgbasm}" -Wall -Werror -o "${homebrew_output}/progress.o"
        "${CMAKE_CURRENT_SOURCE_DIR}/homebrew/gb-progress/progress.asm"
    COMMAND "${rgblink}" -p 0 -o "${gb_progress_rom}" "${homebrew_output}/progress.o"
    COMMAND "${rgbfix}" -f hg -p 0 -t MRR26-PROGRESS -m 3 -r 2 "${gb_progress_rom}"
    DEPENDS homebrew/gb-progress/progress.asm VERBATIM)
add_custom_target(mrr_gb_progress_rom DEPENDS "${gb_progress_rom}")

function(mrr_copy_sameboy target)
    add_custom_target(${target}_sameboy_data
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:${target}>/assets/homebrew"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${native}/lib/libsameboy.dll" "$<TARGET_FILE_DIR:${target}>"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${homebrew_rom}" "$<TARGET_FILE_DIR:${target}>/assets/homebrew/skydock.gb"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${MRR_SAMEBOY_ROOT}/LICENSE" "$<TARGET_FILE_DIR:${target}>/LICENSE.SameBoy"
        VERBATIM)
    add_dependencies(${target}_sameboy_data mrr_homebrew_rom)
    add_dependencies(${target} ${target}_sameboy_data)
endfunction()
