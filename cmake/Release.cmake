# SPDX-License-Identifier: MIT
if(NOT TARGET ModernRetro3dRenderer)
    return()
endif()
if(NOT WIN32)
    message(STATUS "mrr_release currently packages the Windows runtime only")
    return()
endif()

# Packaging reuses the project's existing optional Python build/QA tool.
# Normal application builds still stage notices/public data through CMake alone.
find_package(Python3 COMPONENTS Interpreter QUIET)
if(NOT Python3_Interpreter_FOUND)
    message(STATUS "Python3 unavailable: the optional mrr_release target is not registered")
    return()
endif()

set(release_arguments)
set(release_dependencies ModernRetro3dRenderer)
foreach(tool IN ITEMS mrr_profile_check mrr_profile_workbench mrr_profile_exchange mrr_compatibility_runner mrr_character_bake mrr_art_batch mrr_scene_viewer)
    if(TARGET ${tool})
        list(APPEND release_arguments --tool "$<TARGET_FILE_NAME:${tool}>")
        list(APPEND release_dependencies ${tool})
    endif()
endforeach()
if(TARGET mrr_ares)
    list(APPEND release_arguments --ares)
    foreach(rom IN ITEMS signalyard.nes signalyard-composite.nes interface.nes audio.nes relay.sms relay.md relay.sfc mode7.sfc relay.gba)
        list(APPEND release_arguments --homebrew "${rom}")
    endforeach()
    if(TARGET mrr_n64_homebrew)
        list(APPEND release_arguments --homebrew ModernRetro3dRendererN64Demo.z64)
    endif()
    if(TARGET mrr_ps1_homebrew)
        list(APPEND release_arguments --homebrew ModernRetro3dRendererPS1Demo.exe)
    endif()
endif()
if(TARGET mrr_sameboy)
    list(APPEND release_arguments --sameboy --homebrew skydock.gb)
endif()
if(TARGET mrr_cinematic_homebrew)
    list(APPEND release_arguments --homebrew cinematic.nes)
    if(TARGET mrr_n64_homebrew)
        list(APPEND release_arguments --homebrew ModernRetro3dRendererN64Cinematic.z64)
    endif()
endif()
if(MRR_FFMPEG_ROOT)
    list(APPEND release_arguments --ffmpeg-sdk "${MRR_FFMPEG_ROOT}")
endif()

add_custom_target(mrr_release
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/release_package.py" notices
        --source "${CMAKE_CURRENT_SOURCE_DIR}" ${mrr_notice_source_arguments}
        --output "${CMAKE_CURRENT_SOURCE_DIR}/THIRD_PARTY_NOTICES.txt" --check
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/release_package.py" package
        --source "${CMAKE_CURRENT_SOURCE_DIR}" --runtime "$<TARGET_FILE_DIR:ModernRetro3dRenderer>"
        --output "${CMAKE_CURRENT_BINARY_DIR}/packages/$<CONFIG>"
        --manifest "${CMAKE_CURRENT_SOURCE_DIR}/cmake/ReleaseFiles.txt" --version "${PROJECT_VERSION}"
        ${release_arguments}
    DEPENDS ${release_dependencies}
    COMMENT "Verifying notices and building a fresh allowlisted local runtime archive"
    VERBATIM)
