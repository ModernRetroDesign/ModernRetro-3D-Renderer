cmake_minimum_required(VERSION 3.28)
project(Ps1PresentationProbe LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreadedDLL)
set(ARES_NAME ares)
set(ARES_VERSION "v148-presentation-diagnostic")
set(ARES_LEGAL_COPYRIGHT_SHORT "ares team, Near et al")
set(ARES_WEBSITE ares-emu.net)
file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/generated/ares/resource")
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/generated/ares/resource/resource.cpp" "")
configure_file("${ARES_SOURCE}/ares/ares/ares.cpp.in" "${CMAKE_CURRENT_BINARY_DIR}/ares.cpp" @ONLY)
add_library(ps1_presentation_probe SHARED Probe.cpp "${CMAKE_CURRENT_BINARY_DIR}/ares.cpp"
    "${ARES_SOURCE}/ares/ares/memory/fixed-allocator.cpp" "${ARES_SOURCE}/ares/ps1/ps1.cpp"
    "${ARES_SOURCE}/ares/component/processor/m68hc05/m68hc05.cpp"
    "${ARES_SOURCE}/nall/nall/nall.cpp" "${ARES_SOURCE}/libco/libco.c"
    "${ARES_SOURCE}/thirdparty/sljit/sljit_src/sljitLir.c" "${ARES_SOURCE}/nall/nall/sljitAllocator.cpp")
if(MATCH_FRONTEND_VIDEO_HEADER)
    # Reuse only the already-reviewed frontend video-mode header. No GPU/CPU
    # algorithm, hardware timing or instrumentation overlay is copied.
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/video-match/ares")
    configure_file("${MATCH_FRONTEND_VIDEO_HEADER}" "${CMAKE_CURRENT_BINARY_DIR}/video-match/ares/ares.hpp" COPYONLY)
    target_include_directories(ps1_presentation_probe BEFORE PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/video-match")
endif()
target_include_directories(ps1_presentation_probe PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated"
    "${ARES_SOURCE}" "${ARES_SOURCE}/ares" "${ARES_SOURCE}/nall" "${ARES_SOURCE}/thirdparty" "${JSON_INCLUDE}")
target_compile_definitions(ps1_presentation_probe PRIVATE NOMINMAX SLJIT_HAVE_CONFIG_PRE=1 SLJIT_HAVE_CONFIG_POST=1)
target_compile_options(ps1_presentation_probe PRIVATE /clang:-Wno-deprecated-declarations /clang:-Wno-deprecated-literal-operator)
target_link_libraries(ps1_presentation_probe PRIVATE ws2_32 shlwapi winmm)
