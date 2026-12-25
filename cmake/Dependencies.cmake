include(FetchContent)

function(mrr_archive dependency url digest)
    if(MRR_ARCHIVE_DIR)
        set(url "${MRR_ARCHIVE_DIR}/${dependency}.tar.gz")
    endif()
    FetchContent_Declare(${dependency} URL "${url}" URL_HASH "SHA256=${digest}" ${ARGN})
endfunction()

mrr_archive(Json https://codeload.github.com/nlohmann/json/tar.gz/refs/tags/v3.12.0
    4b92eb0c06d10683f7447ce9406cb97cd4b453be18d7279320f7b2f025c10187)
set(JSON_BuildTests OFF)
set(JSON_Install OFF)
FetchContent_MakeAvailable(Json)

if(BUILD_TESTING)
    mrr_archive(Doctest https://codeload.github.com/doctest/doctest/tar.gz/refs/tags/v2.4.12
        73381c7aa4dee704bd935609668cf41880ea7f19fa0504a200e13b74999c2d70)
    set(DOCTEST_WITH_TESTS OFF)
    FetchContent_MakeAvailable(Doctest)
endif()

if(MRR_BUILD_APP)
    mrr_archive(SDL3 https://www.libsdl.org/release/SDL3-3.4.16.tar.gz
        7322236cd12090c3eb40b9728be4d49c76f66ad17d04369584d4ecad5cf77c68)
    mrr_archive(VulkanHeaders https://codeload.github.com/KhronosGroup/Vulkan-Headers/tar.gz/refs/tags/vulkan-sdk-1.4.321.0
        17f8ff30fd79fb7531efcb7c78c02c17a595208d482a150f06836b0ca97ef8f2)
    mrr_archive(Volk https://codeload.github.com/zeux/volk/tar.gz/refs/tags/vulkan-sdk-1.4.321.0
        021ed905eea6f3e2cc8a60a21459ee7b43f98f32052ca30f27a3be390b7a4862 SOURCE_SUBDIR unused)
    mrr_archive(ImGui https://codeload.github.com/ocornut/imgui/tar.gz/refs/tags/v1.91.9b
        8e1bbc76c71d74fef2fb85db7e7ca8eba13d6a86623c54992b60162db554ffdb SOURCE_SUBDIR unused)

    set(SDL_SHARED OFF)
    set(SDL_STATIC ON)
    set(SDL_TEST_LIBRARY OFF)
    set(SDL_TESTS OFF)
    # The pinned SDL version also gates its virtual gamepad driver on HIDAPI.
    set(SDL_HIDAPI ON)
    set(SDL_HIDAPI_LIBUSB OFF)
    foreach(subsystem IN ITEMS AUDIO GPU RENDER CAMERA HAPTIC SENSOR
            POWER TRAY DIRECTX OPENGL OPENGLES)
        set(SDL_${subsystem} OFF)
    endforeach()
    # Audio remastering/preview also works without a native emulator SDK.
    set(SDL_AUDIO ON)
    # Direct local game/project/firmware selection uses the pinned SDL native
    # dialog API. Do not link its unavailable stub into the application.
    set(SDL_DIALOG ON)
    FetchContent_MakeAvailable(SDL3 VulkanHeaders Volk ImGui)

    # Effective FetchContent locations may be shared source overrides outside
    # this build's _deps directory. Pass each actual source, never fabricate a tree.
    set(mrr_notice_source_arguments
        --json-source "${json_SOURCE_DIR}" --sdl3-source "${sdl3_SOURCE_DIR}"
        --vulkanheaders-source "${vulkanheaders_SOURCE_DIR}"
        --volk-source "${volk_SOURCE_DIR}" --imgui-source "${imgui_SOURCE_DIR}")

    add_library(mrr_volk STATIC "${volk_SOURCE_DIR}/volk.c")
    target_include_directories(mrr_volk SYSTEM PUBLIC "${volk_SOURCE_DIR}")
    target_compile_definitions(mrr_volk PUBLIC VK_NO_PROTOTYPES)
    target_link_libraries(mrr_volk PUBLIC Vulkan::Headers PRIVATE ${CMAKE_DL_LIBS})

    add_library(mrr_imgui STATIC
        "${imgui_SOURCE_DIR}/imgui.cpp" "${imgui_SOURCE_DIR}/imgui_draw.cpp"
        "${imgui_SOURCE_DIR}/imgui_widgets.cpp" "${imgui_SOURCE_DIR}/imgui_tables.cpp"
        "${imgui_SOURCE_DIR}/backends/imgui_impl_sdl3.cpp"
        "${imgui_SOURCE_DIR}/backends/imgui_impl_vulkan.cpp")
    target_include_directories(mrr_imgui SYSTEM PUBLIC "${imgui_SOURCE_DIR}")
    target_compile_definitions(mrr_imgui PRIVATE IMGUI_IMPL_VULKAN_USE_VOLK)
    target_link_libraries(mrr_imgui PRIVATE SDL3::SDL3 mrr_volk)

    if(MRR_GLSLANG)
        set(shader_compiler "${MRR_GLSLANG}")
        set(shader_compiler_dependency "${MRR_GLSLANG}")
    else()
        mrr_archive(Glslang https://codeload.github.com/KhronosGroup/glslang/tar.gz/refs/tags/15.1.0
            4bdcd8cdb330313f0d4deed7be527b0ac1c115ff272e492853a6e98add61b4bc)
        set(ENABLE_OPT OFF)
        set(ENABLE_HLSL OFF)
        set(ENABLE_SPVREMAPPER OFF)
        set(BUILD_EXTERNAL OFF)
        set(GLSLANG_TESTS OFF)
        FetchContent_MakeAvailable(Glslang)
        set(shader_compiler "$<TARGET_FILE:glslang-standalone>")
        set(shader_compiler_dependency glslang-standalone)
    endif()
endif()
