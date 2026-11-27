# Original M20 test content. No upstream source or existing fixture is changed.
if(NOT TARGET mrr_ares)
    return()
endif()
set(mrr_ui_source "${CMAKE_CURRENT_SOURCE_DIR}/homebrew/ui-demo")
set(mrr_ui_rom "${CMAKE_CURRENT_BINARY_DIR}/homebrew/interface.nes")
add_custom_command(OUTPUT "${mrr_ui_rom}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/homebrew/ui20"
    COMMAND "${MRR_ARES_SDK}/ca65.exe" -I "${mrr_ui_source}" -o "${CMAKE_CURRENT_BINARY_DIR}/homebrew/ui20/demo.o" "${mrr_ui_source}/demo.s"
    COMMAND "${MRR_ARES_SDK}/ld65.exe" -C "${mrr_ui_source}/nrom.cfg" -o "${mrr_ui_rom}" "${CMAKE_CURRENT_BINARY_DIR}/homebrew/ui20/demo.o"
    COMMAND ${CMAKE_COMMAND} "-DROM=${mrr_ui_rom}" -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/VerifyUIHomebrew.cmake"
    DEPENDS "${mrr_ui_source}/demo.s" "${mrr_ui_source}/nrom.cfg" "${mrr_ui_source}/glyphs.chr" cmake/VerifyUIHomebrew.cmake
    VERBATIM)
add_custom_target(mrr_ui_homebrew DEPENDS "${mrr_ui_rom}")
function(mrr_copy_ui_homebrew target)
    add_custom_target(${target}_ui_data
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:${target}>/assets/homebrew"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${mrr_ui_rom}" "$<TARGET_FILE_DIR:${target}>/assets/homebrew/interface.nes"
        DEPENDS mrr_ui_homebrew VERBATIM)
    add_dependencies(${target} ${target}_ui_data)
endfunction()
