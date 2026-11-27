cmake_minimum_required(VERSION 3.28)
project(AresStateProbe LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreadedDLL)
if(PROBE_INTEGRATED)
  add_subdirectory("${MRR_SOURCE}/cmake/AresNative" native)
  target_sources(mrr_ares_native PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/Probe.cpp")
  target_include_directories(mrr_ares_native PRIVATE "${JSON_INCLUDE}")
  target_compile_definitions(mrr_ares_native PRIVATE PROBE_INTEGRATED)
  return()
endif()
set(tree "${ARES_SOURCE}")
set(ARES_NAME ares)
set(ARES_VERSION "diagnostic-${PROBE_REVISION}")
set(ARES_LEGAL_COPYRIGHT_SHORT "ares team, Near et al")
set(ARES_WEBSITE ares-emu.net)
file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/generated/ares/resource")
# Build-generated resources only; neither upstream header nor core source is edited.
# The two selected cores do not reference the other systems' sprite resources.
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/generated/ares/resource/resource.cpp" "")
configure_file("${tree}/ares/ares/ares.cpp.in" "${CMAKE_CURRENT_BINARY_DIR}/ares.cpp" @ONLY)
file(READ "${tree}/ares/n64/CMakeLists.txt" inventory)
string(REGEX MATCH "set\\(\n  _parallel_rdp_sources\n([^)]*)\\)" block "${inventory}")
if(NOT block)
  message(FATAL_ERROR "No official paraLLEl source inventory")
endif()
string(REGEX MATCHALL "vulkan/[A-Za-z0-9_./-]+\\.(cpp|c|hpp)" parallel "${block}")
list(TRANSFORM parallel PREPEND "${tree}/ares/n64/")
add_library(ares_state_probe SHARED Probe.cpp
  "${CMAKE_CURRENT_BINARY_DIR}/ares.cpp"
  "${tree}/ares/ares/memory/fixed-allocator.cpp"
  "${tree}/ares/n64/n64.cpp" "${tree}/ares/ps1/ps1.cpp"
  "${tree}/ares/component/processor/sm5k/sm5k.cpp"
  "${tree}/ares/component/processor/m68hc05/m68hc05.cpp"
  "${tree}/nall/nall/nall.cpp" "${tree}/libco/libco.c"
  "${tree}/thirdparty/sljit/sljit_src/sljitLir.c"
  "${tree}/nall/nall/sljitAllocator.cpp"
  "${MRR_SOURCE}/adapters/ares/N64Media.cpp" ${parallel})
if(EXISTS "${tree}/ares/component/eeprom/parallel-flash/parallel-flash.cpp")
  target_sources(ares_state_probe PRIVATE "${tree}/ares/component/eeprom/parallel-flash/parallel-flash.cpp")
endif()
if(EXISTS "${tree}/ares/component/arcade/dip-switches.cpp")
  target_sources(ares_state_probe PRIVATE "${tree}/ares/component/arcade/dip-switches.cpp")
endif()
# Existing pinned MIA metadata derivation, with no file loading or patch support.
target_include_directories(ares_state_probe PRIVATE
  "${CMAKE_CURRENT_BINARY_DIR}/generated" "${tree}" "${tree}/ares"
  "${tree}/nall" "${tree}/thirdparty" "${JSON_INCLUDE}"
  "${MRR_SOURCE}/adapters/ares" "${PINNED_MEDIA_INCLUDE}")
foreach(dir IN ITEMS parallel-rdp volk vulkan vulkan-headers/include util)
  target_include_directories(ares_state_probe PRIVATE "${tree}/ares/n64/vulkan/parallel-rdp/${dir}")
endforeach()
target_compile_definitions(ares_state_probe PRIVATE NOMINMAX VULKAN VK_USE_PLATFORM_WIN32_KHR
  SLJIT_HAVE_CONFIG_PRE=1 SLJIT_HAVE_CONFIG_POST=1)
target_compile_options(ares_state_probe PRIVATE /clang:-Wno-deprecated-declarations /clang:-Wno-deprecated-literal-operator)
target_link_libraries(ares_state_probe PRIVATE ws2_32 shlwapi winmm)
if(PROBE_OUTPUT_NAME)
  set_target_properties(ares_state_probe PROPERTIES OUTPUT_NAME "${PROBE_OUTPUT_NAME}")
endif()
