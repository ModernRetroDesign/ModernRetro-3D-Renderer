# SPDX-License-Identifier: MIT
# Isolated original audio demonstration; every prior cartridge remains unchanged.
if(NOT TARGET mrr_ares)
    return()
endif()
set(mrr_audio_source "${CMAKE_CURRENT_SOURCE_DIR}/homebrew/audio-demo")
set(mrr_audio_rom "${CMAKE_CURRENT_BINARY_DIR}/homebrew/audio.nes")
add_custom_command(OUTPUT "${mrr_audio_rom}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/homebrew/audio21"
    COMMAND "${MRR_ARES_SDK}/ca65.exe" -I "${mrr_audio_source}" -o "${CMAKE_CURRENT_BINARY_DIR}/homebrew/audio21/demo.o" "${mrr_audio_source}/demo.s"
    COMMAND "${MRR_ARES_SDK}/ld65.exe" -C "${mrr_audio_source}/nrom.cfg" -o "${mrr_audio_rom}" "${CMAKE_CURRENT_BINARY_DIR}/homebrew/audio21/demo.o"
    COMMAND ${CMAKE_COMMAND} "-DROM=${mrr_audio_rom}" -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/VerifyAudioHomebrew.cmake"
    DEPENDS "${mrr_audio_source}/demo.s" "${mrr_audio_source}/nrom.cfg" "${mrr_audio_source}/glyphs.chr" cmake/VerifyAudioHomebrew.cmake VERBATIM)
add_custom_target(mrr_audio_homebrew DEPENDS "${mrr_audio_rom}")
function(mrr_copy_audio_homebrew target)
    add_custom_target(${target}_audio_data
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:${target}>/assets/homebrew"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${mrr_audio_rom}" "$<TARGET_FILE_DIR:${target}>/assets/homebrew/audio.nes"
        DEPENDS mrr_audio_homebrew VERBATIM)
    add_dependencies(${target} ${target}_audio_data)
endfunction()
