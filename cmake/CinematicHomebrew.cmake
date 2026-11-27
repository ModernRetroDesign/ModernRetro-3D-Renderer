# SPDX-License-Identifier: MIT
if(NOT TARGET mrr_ares)
    return()
endif()
set(mrr_cinematic_source "${CMAKE_CURRENT_SOURCE_DIR}/homebrew/cinematic-nes")
set(MRR_CINEMATIC_NES_ROM "${CMAKE_CURRENT_BINARY_DIR}/homebrew/cinematic.nes")
add_custom_command(OUTPUT "${MRR_CINEMATIC_NES_ROM}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/homebrew/cinematic22"
    COMMAND "${MRR_ARES_SDK}/ca65.exe" -I "${mrr_cinematic_source}" -o "${CMAKE_CURRENT_BINARY_DIR}/homebrew/cinematic22/demo.o" "${mrr_cinematic_source}/demo.s"
    COMMAND "${MRR_ARES_SDK}/ld65.exe" -C "${mrr_cinematic_source}/nrom.cfg" -o "${MRR_CINEMATIC_NES_ROM}" "${CMAKE_CURRENT_BINARY_DIR}/homebrew/cinematic22/demo.o"
    COMMAND ${CMAKE_COMMAND} "-DROM=${MRR_CINEMATIC_NES_ROM}" "-DEXPECTED=fa5cfe289fcb5e94e54aaba7b753f0611111dd96ac797b74e074b872185eec4e" -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/VerifyCinematicHomebrew.cmake"
    DEPENDS "${mrr_cinematic_source}/demo.s" "${mrr_cinematic_source}/nrom.cfg" "${mrr_cinematic_source}/glyphs.chr" "${mrr_cinematic_source}/movie.bin" cmake/VerifyCinematicHomebrew.cmake VERBATIM)
set(mrr_cinematic_roms "${MRR_CINEMATIC_NES_ROM}")
if(TARGET mrr_n64_homebrew)
    set(MRR_CINEMATIC_N64_ROM "${CMAKE_CURRENT_BINARY_DIR}/homebrew/cinematic64/ModernRetro3dRendererN64Cinematic.z64")
    add_custom_command(OUTPUT "${MRR_CINEMATIC_N64_ROM}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/homebrew/build_cinematic_n64.py"
            --zig "${MRR_N64_ZIG}" --objcopy "${relay_llvm}/llvm-objcopy.exe" --lld "${relay_llvm}/ld.lld.exe"
            --out "${CMAKE_CURRENT_BINARY_DIR}/homebrew/cinematic64" --digest 2d8621a350371b7215571856c964791c318b14a33b3024770e89136446ecd088
        DEPENDS homebrew/build_cinematic_n64.py homebrew/cinematic-n64/demo.c homebrew/cinematic-n64/start.S homebrew/cinematic-n64/cartridge.ld VERBATIM)
    list(APPEND mrr_cinematic_roms "${MRR_CINEMATIC_N64_ROM}")
endif()
add_custom_target(mrr_cinematic_homebrew DEPENDS ${mrr_cinematic_roms})
function(mrr_copy_cinematic_homebrew target)
    add_custom_target(mrr_cinematic_homebrew_data
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:${target}>/assets/homebrew"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different ${mrr_cinematic_roms} "$<TARGET_FILE_DIR:${target}>/assets/homebrew"
        DEPENDS mrr_cinematic_homebrew VERBATIM)
    add_dependencies(${target} mrr_cinematic_homebrew_data)
endfunction()
