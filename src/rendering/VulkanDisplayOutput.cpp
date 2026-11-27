// SPDX-License-Identifier: MIT
#include "VulkanRenderer.hpp"
#include "../project/ProjectIo.hpp"
#include <ModernRetro3dRenderer/Startup.hpp>
#include <SDL3/SDL.h>
#include <nlohmann/json.hpp>
#include <cmath>
#include <cstring>
namespace mrr {
std::vector<char*> rendererArguments(int &argc,char **argv,RendererOptions &options) {
    if(argc<1||argc>256)throw std::runtime_error("Renderer argument count bound");
    std::vector<char*> filtered;filtered.reserve(std::size_t(argc)+1);filtered.push_back(argv[0]);
    for(int n=1;n<argc;++n) {
        if(std::string_view(argv[n])=="--ui-preferences") {
            if(++n>=argc||std::string_view(argv[n]).empty()||std::strlen(argv[n])>2048)throw std::runtime_error("Expected a bounded private UI preference directory");
            std::u8string path;for(const unsigned char byte:std::string_view(argv[n]))path.push_back(static_cast<char8_t>(byte));
            options.uiPreferenceDirectory=std::filesystem::absolute(std::filesystem::path(path));
            options.cacheDirectory=options.uiPreferenceDirectory/"pipeline-cache";
            options.loadOutputPreferences=false;
        } else if(std::string_view(argv[n])=="--display-output") {
            if(++n>=argc)throw std::runtime_error("Expected --display-output sdr or scrgb");
            const auto value=std::string_view(argv[n]);
            if(value=="sdr")options.output.mode=DisplayOutput::sdr;
            else if(value=="scrgb")options.output.mode=DisplayOutput::scRgb;
            else throw std::runtime_error("Only SDR and opt-in scRGB output are implemented");
            options.loadOutputPreferences=false;
        } else if(std::string_view(argv[n])=="--paper-white-nits"||std::string_view(argv[n])=="--peak-nits") {
            const auto key=std::string_view(argv[n]);if(++n>=argc)throw std::runtime_error("Missing output luminance value");
            const std::string text=argv[n];if(text.size()>32)throw std::runtime_error("Output luminance argument bound");
            std::size_t used{};const auto value=std::stof(text,&used);if(used!=text.size())throw std::runtime_error("Invalid output luminance value");
            if(key=="--paper-white-nits")options.output.paperWhiteNits=value;else options.output.peakNits=value;
            options.loadOutputPreferences=false;
        } else filtered.push_back(argv[n]);
    }
    validateOutput(options.output);argc=int(filtered.size());filtered.push_back(nullptr);return filtered;
}
namespace {
std::filesystem::path outputRoot() {
    char *raw=SDL_GetPrefPath("ModernRetro3dRenderer","ModernRetro3dRenderer");
    if(!raw)throw std::runtime_error("Display output preference directory unavailable");
    const std::u8string text(reinterpret_cast<const char8_t*>(raw));SDL_free(raw);
    auto root=std::filesystem::path(text);project::safeRoot(root);return root;
}
}
void VulkanRenderer::loadOutputPreferences() {
    try {
        auto root=outputRoot();auto path=project::confined(root,"display-output.json");if(!std::filesystem::exists(path))return;
        unsigned nodes{};auto j=nlohmann::json::parse(project::readFile(path,4096),[&](int depth,auto,auto&){
            if(depth>1||++nodes>32)throw std::runtime_error("Display output preference structure bound");return true;});
        if(j.size()!=5||j.at("format")!="mrr-display-output-preferences"||j.at("version")!=1||!j.at("mode").is_number_unsigned()||j.at("mode").get<std::uint64_t>()>1)
            throw std::runtime_error("Unsupported display output preferences");
        OutputSettings s;s.mode=j.at("mode").get<DisplayOutput>();s.paperWhiteNits=j.at("paperWhiteNits");s.peakNits=j.at("peakNits");validateOutput(s);options_.output=s;
    }catch(const std::exception &e){options_.output={};outputPreferenceMessage_=std::string("Invalid output preference ignored; SDR retained: ")+e.what();}
}
void VulkanRenderer::saveOutputPreferences() {
    validateOutput(pendingOutput_);auto root=outputRoot();
    project::atomicJson(root,"display-output.json",{{"format","mrr-display-output-preferences"},{"version",1},
        {"mode",pendingOutput_.mode},{"paperWhiteNits",pendingOutput_.paperWhiteNits},{"peakNits",pendingOutput_.peakNits}});
    outputPreferenceMessage_="Output preference saved for next launch. Restart required; current output is unchanged.";
}
void VulkanRenderer::prepareOutputTarget() {
    if(outputSize_.width==extent_.width&&outputSize_.height==extent_.height)return;
    vkDestroyFramebuffer(device_,outputFramebuffer_,nullptr);outputFramebuffer_={};
    destroySpriteTexture(outputColor_);destroyImage(outputDepth_);outputSize_={};
    makeImage(outputColor_.image,extent_,surfaceFormat_.format,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_SAMPLED_BIT,VK_IMAGE_ASPECT_COLOR_BIT);
    makeImage(outputDepth_,extent_,depthFormat_,VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,VK_IMAGE_ASPECT_DEPTH_BIT);bindSpriteImage(outputColor_);
    const VkImageView views[]{outputColor_.image.view,outputDepth_.view};
    VkFramebufferCreateInfo info{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};info.renderPass=displayPass_;info.attachmentCount=2;
    info.pAttachments=views;info.width=extent_.width;info.height=extent_.height;info.layers=1;
    vkCheck(vkCreateFramebuffer(device_,&info,nullptr,&outputFramebuffer_),"Creating HDR composition target");outputSize_=extent_;
}
void VulkanRenderer::sampleTarget(GpuImage &image) {
    VkImageMemoryBarrier b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};b.srcAccessMask=VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;b.dstAccessMask=VK_ACCESS_SHADER_READ_BIT;
    b.oldLayout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;b.newLayout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    b.srcQueueFamilyIndex=b.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;b.image=image.image;b.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
    vkCmdPipelineBarrier(command_,VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,0,0,nullptr,0,nullptr,1,&b);
}
void VulkanRenderer::resumeTarget(GpuImage &image) {
    VkImageMemoryBarrier b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};b.srcAccessMask=VK_ACCESS_SHADER_READ_BIT;b.dstAccessMask=VK_ACCESS_COLOR_ATTACHMENT_READ_BIT|VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    b.oldLayout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;b.newLayout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    b.srcQueueFamilyIndex=b.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;b.image=image.image;b.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
    const VkMemoryBarrier depth{VK_STRUCTURE_TYPE_MEMORY_BARRIER,nullptr,VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT};
    vkCmdPipelineBarrier(command_,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT|VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,
        VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT|VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT,0,1,&depth,0,nullptr,1,&b);
}
void VulkanRenderer::observeDisplayOutput() {
    const bool extension=displayOutput_.colorSpaceExtension;displayOutput_={};auto &out=displayOutput_;out.colorSpaceExtension=extension;
    const auto display=SDL_GetDisplayForWindow(&window_);const auto dp=display?SDL_GetDisplayProperties(display):0;
    const auto wp=SDL_GetWindowProperties(&window_);
    out.osHdrKnown=dp&&SDL_HasProperty(dp,SDL_PROP_DISPLAY_HDR_ENABLED_BOOLEAN);
    out.osHdrEnabled=out.osHdrKnown&&SDL_GetBooleanProperty(dp,SDL_PROP_DISPLAY_HDR_ENABLED_BOOLEAN,false);
    out.windowHdrKnown=wp&&SDL_HasProperty(wp,SDL_PROP_WINDOW_HDR_ENABLED_BOOLEAN);
    out.windowHdrEnabled=out.windowHdrKnown&&SDL_GetBooleanProperty(wp,SDL_PROP_WINDOW_HDR_ENABLED_BOOLEAN,false);
    if(wp&&SDL_HasProperty(wp,SDL_PROP_WINDOW_SDR_WHITE_LEVEL_FLOAT)) {
        const auto value=SDL_GetFloatProperty(wp,SDL_PROP_WINDOW_SDR_WHITE_LEVEL_FLOAT,1);
        if(std::isfinite(value)&&value>0){out.sdrWhiteKnown=true;out.sdrWhiteLevel=value;}
    }
    if(wp&&SDL_HasProperty(wp,SDL_PROP_WINDOW_HDR_HEADROOM_FLOAT)) {
        const auto value=SDL_GetFloatProperty(wp,SDL_PROP_WINDOW_HDR_HEADROOM_FLOAT,1);
        if(std::isfinite(value)&&value>0){out.headroomKnown=true;out.hdrHeadroom=value;}
    }
    std::uint32_t count{};vkCheck(vkGetPhysicalDeviceSurfaceFormatsKHR(physical_,surface_,&count,nullptr),"Enumerating actual display output pairs");
    if(count>256)throw std::runtime_error("Display output format diagnostics exceed bound");
    std::vector<VkSurfaceFormatKHR> formats(count);vkCheck(vkGetPhysicalDeviceSurfaceFormatsKHR(physical_,surface_,&count,formats.data()),"Reading actual display output pairs");
    formats.resize(count);
    for(const auto &f:formats) {
        out.surfacePairs.push_back({unsigned(f.format),unsigned(f.colorSpace)});
        out.hdr10Pair|=(f.format==VK_FORMAT_A2B10G10R10_UNORM_PACK32||f.format==VK_FORMAT_A2R10G10B10_UNORM_PACK32)&&f.colorSpace==VK_COLOR_SPACE_HDR10_ST2084_EXT;
        out.scRgbPair|=f.format==VK_FORMAT_R16G16B16A16_SFLOAT&&f.colorSpace==VK_COLOR_SPACE_EXTENDED_SRGB_LINEAR_EXT;
    }
    out.selectedFormat=unsigned(surfaceFormat_.format);out.selectedColorSpace=unsigned(surfaceFormat_.colorSpace);
    out.activeHdr=surfaceFormat_.format==VK_FORMAT_R16G16B16A16_SFLOAT&&surfaceFormat_.colorSpace==VK_COLOR_SPACE_EXTENDED_SRGB_LINEAR_EXT;
    out.reason=out.activeHdr?"Opt-in scRGB floating-point output selected; physical luminance calibration remains unverified":!out.osHdrKnown?"OS HDR status unavailable; SDR retained":!out.osHdrEnabled?"OS HDR disabled; SDR retained":
        options_.output.mode==DisplayOutput::scRgb&&!out.scRgbPair?"Requested scRGB surface pair unavailable; SDR retained (HDR10 is not implemented)":
        !out.hdr10Pair&&!out.scRgbPair?"No HDR10/scRGB surface pair exposed; SDR retained":
        "HDR surface pairs exposed; SDR selected. scRGB requires an explicit output request.";
    startup::timeline().note("display output",{{"colorSpaceExtension",extension},{"OSHdrKnown",out.osHdrKnown},{"OSHdrEnabled",out.osHdrEnabled},
        {"windowHdrKnown",out.windowHdrKnown},{"windowHdrEnabled",out.windowHdrEnabled},{"hdr10Pair",out.hdr10Pair},{"scRgbPair",out.scRgbPair},
        {"sdrWhiteLevel",out.sdrWhiteKnown?nlohmann::json(out.sdrWhiteLevel):nlohmann::json()},
        {"hdrHeadroom",out.headroomKnown?nlohmann::json(out.hdrHeadroom):nlohmann::json()},
        {"selectedFormat",out.selectedFormat},{"selectedColorSpace",out.selectedColorSpace},{"surfacePairs",out.surfacePairs},
        {"activeHDR",out.activeHdr},{"reason",out.reason},{"physicalHDRTesting","unverified"},
        {"requestedOutput",options_.output.mode==DisplayOutput::scRgb?"scRGB":"SDR"},
        {"paperWhiteNits",options_.output.paperWhiteNits},{"peakNits",options_.output.peakNits},
        {"capturePolicy","8-bit SDR sRGB; normalize at paper white and clip brighter values. Original native PNG is unchanged."},
        {"intermediateIsNotMonitorOutput",true}});
}
} // namespace mrr
