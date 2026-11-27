// SPDX-License-Identifier: MIT
#include "VulkanRenderer.hpp"
#include <ModernRetro3dRenderer/DisplayJson.hpp>
#include "../project/ProjectIo.hpp"
#include <ModernRetro3dRenderer/Startup.hpp>
#include <SDL3/SDL.h>
#include <imgui.h>
namespace mrr {
std::string VulkanRenderer::presentationPreferences() const {
    recording::Options limits;limits.file="preset.avi";limits.width=limits.height=1;
    limits.rate=recordingRate_?60U:30U;limits.maximumSeconds=unsigned(recordingSeconds_);
    limits.maximumBytes=std::uint64_t(recordingMiB_)*1024*1024;recording::validate(limits);
    nlohmann::json result{{"format","mrr-presentation-preferences"},{"version",1},
        {"display",userDisplay_},{"overrideDisplay",displayOverride_},
        {"recording",{{"rate",limits.rate},{"seconds",recordingSeconds_},{"MiB",recordingMiB_},
            {"audio",recordingAudio_},{"editor",recordingIncludeEditor_}}}};
    const auto session=recordingOwned_?recordingOwned_:recordingSink_.lock();
    if(session) {
        const auto s=session->statistics();
        if(s.phase==recording::Phase::completed&&project::digest(s.sha256))
            result["recordingReference"]={{"path",session->options().file.generic_string()},{"sha256",s.sha256},{"bytes",s.bytes}};
    } else if(!recordingReference_.empty())result["recordingReference"]=nlohmann::json::parse(recordingReference_);
    return result.dump();
}
void VulkanRenderer::restorePresentationPreferences(std::string_view text) {
    if(text.size()>16384)throw std::runtime_error("Presentation preference byte bound");
    unsigned nodes{};auto j=nlohmann::json::parse(text,[&](int depth,auto,auto&){
        if(depth>3||++nodes>160)throw std::runtime_error("Presentation preference structure bound");return true;});
    if(!j.is_object()||(j.size()!=5&&j.size()!=6)||j.at("format")!="mrr-presentation-preferences"||j.at("version")!=1)
        throw std::runtime_error("Unsupported presentation preferences");
    auto display=parseDisplay(j.at("display").dump());const auto override=j.at("overrideDisplay").get<bool>();
    const auto &r=j.at("recording");if(!r.is_object()||r.size()!=5)throw std::runtime_error("Recording preference fields");
    for(auto key:{"rate","seconds","MiB"})if(!r.at(key).is_number_unsigned()||r.at(key).get<std::uint64_t>()>2047)
        throw std::runtime_error("Recording preference integer bound");
    recording::Options limits;limits.file="preset.avi";limits.width=limits.height=1;
    limits.rate=r.at("rate");limits.maximumSeconds=r.at("seconds");limits.maximumBytes=r.at("MiB").get<std::uint64_t>()*1024*1024;recording::validate(limits);
    const auto audio=r.at("audio").get<bool>(),editor=r.at("editor").get<bool>();
    std::string reference;
    if(j.contains("recordingReference")) {
        const auto &ref=j.at("recordingReference");
        if(!ref.is_object()||ref.size()!=3||ref.at("path").get<std::string>().size()>1024||
           !project::digest(ref.at("sha256").get<std::string>())||!ref.at("bytes").is_number_unsigned()||
           ref.at("bytes").get<std::uint64_t>()>2ULL*1024*1024*1024)
            throw std::runtime_error("Invalid private recording reference");
        reference=ref.dump();
    } else if(j.size()!=5)throw std::runtime_error("Unknown presentation preference field");
    userDisplay_=display;displayOverride_=override;recordingRate_=limits.rate==60?1:0;
    recordingSeconds_=int(limits.maximumSeconds);recordingMiB_=r.at("MiB");recordingAudio_=audio;recordingIncludeEditor_=editor;
    recordingReference_=std::move(reference);
}
void VulkanRenderer::prepareDisplay() {
    if(!displayPass_)displayPass_=createRenderPass(VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
    if(!displayPipeline_) {
        startup::Scope phase("CRT pipeline initialization");
        const VkPushConstantRange range{VK_SHADER_STAGE_FRAGMENT_BIT,0,80};
        VkPipelineLayoutCreateInfo layout{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
        layout.setLayoutCount=1;layout.pSetLayouts=&spriteSetLayout_;
        layout.pushConstantRangeCount=1;layout.pPushConstantRanges=&range;
        vkCheck(vkCreatePipelineLayout(device_,&layout,nullptr,&displayLayout_),"Creating display layout");
        std::array<VkShaderModule,2> modules{};
        try {
            const std::array names{"crt.vert.spv","crt.frag.spv"};
            std::array<VkPipelineShaderStageCreateInfo,2> stages{};
            for(unsigned i=0;i<2;++i) {
                const auto words=shaderWords(names[i]);VkShaderModuleCreateInfo info{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
                info.codeSize=words.size_bytes();info.pCode=words.data();
                vkCheck(vkCreateShaderModule(device_,&info,nullptr,&modules[i]),"Creating CRT shader");
                stages[i]={VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,nullptr,0,
                    i?VK_SHADER_STAGE_FRAGMENT_BIT:VK_SHADER_STAGE_VERTEX_BIT,modules[i],"main",nullptr};
            }
            const VkPipelineVertexInputStateCreateInfo input{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
            displayPipeline_=makePipeline(displayLayout_,stages,input,false,false,false);
        } catch(...) {for(auto m:modules)vkDestroyShaderModule(device_,m,nullptr);throw;}
        for(auto m:modules)vkDestroyShaderModule(device_,m,nullptr);
    }
    if(displaySize_.width==extent_.width&&displaySize_.height==extent_.height)return;
    vkDestroyFramebuffer(device_,displayFramebuffer_,nullptr);displayFramebuffer_={};
    destroySpriteTexture(displayColor_);destroyImage(displayDepth_);displaySize_={};
    makeImage(displayColor_.image,extent_,surfaceFormat_.format,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_SAMPLED_BIT,VK_IMAGE_ASPECT_COLOR_BIT);
    makeImage(displayDepth_,extent_,depthFormat_,VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,VK_IMAGE_ASPECT_DEPTH_BIT);
    bindSpriteImage(displayColor_);
    const VkImageView attachments[]{displayColor_.image.view,displayDepth_.view};
    VkFramebufferCreateInfo info{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
    info.renderPass=displayPass_;info.attachmentCount=2;info.pAttachments=attachments;
    info.width=extent_.width;info.height=extent_.height;info.layers=1;
    vkCheck(vkCreateFramebuffer(device_,&info,nullptr,&displayFramebuffer_),"Creating CRT target");displaySize_=extent_;
}
void VulkanRenderer::drawDisplay(const DisplaySettings &s,unsigned logicalHeight,Viewport content,VkDescriptorSet source,bool output) {
    const std::array<std::array<float,4>,5> data{{
        {s.scanlines*(s.reducedFlicker?.35F:1),s.mask,s.curvature,s.glow},
        {s.softness,s.bleed,s.vignette,s.convergence},
        {s.brightness,float(s.logicalScanlines?logicalHeight:extent_.height),float(s.pattern),unormSurface()?1.F:0.F},
        {s.interlaced?1.F:0.F,s.logicalScanlines?content.y:0.F,
         s.logicalScanlines?content.height:float(extent_.height),float(extent_.height)},
        {displayOutput_.activeHdr?options_.output.peakNits/options_.output.paperWhiteNits:1.F,
         output?1.F:0.F,options_.output.paperWhiteNits/80.F,options_.output.peakNits/80.F}}};
    setViewport(extent_);vkCmdBindPipeline(command_,VK_PIPELINE_BIND_POINT_GRAPHICS,displayPipeline_);
    const auto descriptor=source?source:displayColor_.descriptors[1];
    vkCmdBindDescriptorSets(command_,VK_PIPELINE_BIND_POINT_GRAPHICS,displayLayout_,0,1,&descriptor,0,nullptr);
    vkCmdPushConstants(command_,displayLayout_,VK_SHADER_STAGE_FRAGMENT_BIT,0,80,data.data());
    vkCmdDraw(command_,3,1,0,0);++timings_.submittedDraws;
}
void VulkanRenderer::destroyDisplay() noexcept {
    vkDestroyFramebuffer(device_,outputFramebuffer_,nullptr);outputFramebuffer_={};
    destroySpriteTexture(outputColor_);destroyImage(outputDepth_);outputSize_={};
    vkDestroyRenderPass(device_,outputLoadPass_,nullptr);outputLoadPass_={};
    vkDestroyFramebuffer(device_,displayFramebuffer_,nullptr);displayFramebuffer_={};
    destroySpriteTexture(displayColor_);destroyImage(displayDepth_);
    vkDestroyPipeline(device_,displayPipeline_,nullptr);displayPipeline_={};
    vkDestroyPipelineLayout(device_,displayLayout_,nullptr);displayLayout_={};
    vkDestroyRenderPass(device_,displayPass_,nullptr);displayPass_={};displaySize_={};
}
bool VulkanRenderer::displayControls(DisplaySettings &s) {
    bool changed=ImGui::Checkbox("Enable CRT display",&s.enabled);
    int preset=int(s.preset);
    if(ImGui::Combo("CRT preset",&preset,"Clean CRT\0Consumer CRT\0Arcade Monitor\0Professional RGB Monitor\0Subtle Retro\0Custom\0")) {s=displayPreset(CrtPreset(preset));changed=true;}
    ImGui::TextWrapped("Artistic display simulations, not calibrated physical replicas. Static effects; no flashing or temporal interlace.");
    int policy=int(s.policy);
    if(ImGui::Combo("Apply CRT to",&policy,"Game content\0Game and authored HUD\0Entire captured presentation\0")){s.policy=CrtPolicy(policy);changed=true;}
    ImGui::TextWrapped("Native baked HUD and screen sprites remain part of the game image. Game-only excludes the separately authored HUD. Entire presentation also treats editor text.");
    int mask=int(s.pattern);if(ImGui::Combo("Mask pattern",&mask,"Shadow mask\0Aperture grille\0")){s.pattern=CrtMask(mask);changed=true;}
    bool custom{};
    for(auto [name,value]:{std::pair{"Scanlines",&s.scanlines},{"Mask",&s.mask},{"Curvature",&s.curvature},
        {"Phosphor glow",&s.glow},{"Softness",&s.softness},{"Color bleed",&s.bleed},
        {"Vignette",&s.vignette},{"Channel convergence",&s.convergence}})custom|=ImGui::SliderFloat(name,value,0,1);
    custom|=ImGui::SliderFloat("Brightness compensation",&s.brightness,.5F,1.6F);
    if(custom)s.preset=CrtPreset::custom;
    changed|=custom;changed|=ImGui::Checkbox("Reduce scanline contrast",&s.reducedFlicker);
    changed|=ImGui::Checkbox("Scanlines follow logical source rows",&s.logicalScanlines);
    changed|=ImGui::Checkbox("Static interlaced row treatment",&s.interlaced);
    ImGui::TextWrapped("Integer scaling remains controlled by Pixel Settings. Pixel-perfect geometry can still have display filtering. Disable CRT for unfiltered pixels.");
    if(ImGui::Button("Reset display defaults")){s={};changed=true;}
    return changed;
}
void VulkanRenderer::inspectDisplay(const RenderScene &scene) {
    if(!graphicsPanel_)return;
    if(ImGui::Begin("Display")) {
        ImGui::TextUnformatted(displayOutput_.activeHdr?"Active display output: scRGB floating-point linear":"Active display output: SDR 8-bit sRGB");
        ImGui::TextWrapped("%s",displayOutput_.reason.c_str());
        ImGui::Text("OS HDR %s | surface HDR10 %s | scRGB %s",displayOutput_.osHdrKnown?(displayOutput_.osHdrEnabled?"on":"off"):"unknown",displayOutput_.hdr10Pair?"exposed":"not exposed",displayOutput_.scRgbPair?"exposed":"not exposed");
        ImGui::TextWrapped("RGBA16F scene lighting alone is an intermediate. HDR10/PQ output is not implemented. scRGB requires OS HDR and an actual supported surface pair. Physical luminance calibration remains unverified.");
        int requested=int(pendingOutput_.mode);
        if(ImGui::Combo("Next launch output",&requested,"SDR\0scRGB HDR (opt-in)\0"))pendingOutput_.mode=DisplayOutput(requested);
        ImGui::SliderFloat("Paper white (nits)",&pendingOutput_.paperWhiteNits,80,400);
        ImGui::SliderFloat("Peak limit (nits)",&pendingOutput_.peakNits,pendingOutput_.paperWhiteNits,4000);
        ImGui::TextWrapped("These are numeric presentation limits, not a physical calibration. In HDR, PNG/AVI exports normalize at paper white, clip brighter highlights, and encode 8-bit sRGB. Original native PNG pixels remain available.");
        if(ImGui::Button("Save output for next launch"))try{saveOutputPreferences();}catch(const std::exception &e){outputPreferenceMessage_=e.what();}
        ImGui::TextWrapped("%s",outputPreferenceMessage_.c_str());
        if(ImGui::Button("Refresh display capability observations"))observeDisplayOutput();
        if(scene.fixedPresentationSettings)ImGui::TextWrapped("Captured presentation settings are edited in the scene project.");
        ImGui::BeginDisabled(scene.fixedPresentationSettings);
        if(ImGui::Checkbox("Override profile display",&displayOverride_)&&displayOverride_)userDisplay_=scene.display;
        ImGui::BeginDisabled(!displayOverride_);displayControls(userDisplay_);ImGui::EndDisabled();
        ImGui::Checkbox("Store for current game/profile",&displayPerTarget_);
        ImGui::TextWrapped("Context: %s",scene.displayContext.empty()?"application defaults":scene.displayContext.c_str());
        try {
            const auto context=displayPerTarget_?scene.displayContext:std::string{};
            auto directory=[&] {
                char *raw=SDL_GetPrefPath("ModernRetro3dRenderer","ModernRetro3dRenderer");
                if(!raw)throw std::runtime_error("Display preferences directory unavailable");
                const std::u8string text(reinterpret_cast<const char8_t*>(raw));SDL_free(raw);
                return std::filesystem::path(text)/"display";
            };
            auto filename=[&] {return context.empty()?std::string("defaults.json"):project::sha256(context)+".json";};
            if(ImGui::Button("Save display preferences")) {
                const auto root=directory();project::safeRoot(root.parent_path());std::filesystem::create_directories(root);project::safeRoot(root);
                project::atomicJson(root,filename(),{{"format","mrr-display-preferences"},{"version",1},{"context",context},{"settings",userDisplay_},{"override",displayOverride_}});
                displayMessage_="Saved local display preferences.";
            }
            ImGui::SameLine();
            if(ImGui::Button("Load display preferences")) {
                const auto root=directory();project::safeRoot(root);auto j=nlohmann::json::parse(project::readFile(project::confined(root,filename()),16384));
                if(j.at("format")!="mrr-display-preferences"||j.at("version")!=1||j.at("context")!=context)throw std::runtime_error("Display preference identity mismatch");
                auto settings=parseDisplay(j.at("settings").dump());const auto enabled=j.at("override").get<bool>();
                userDisplay_=settings;displayOverride_=enabled;displayMessage_="Loaded local display preferences.";
            }
        }catch(const std::exception &e){displayMessage_=e.what();}
        ImGui::TextWrapped("%s",displayMessage_.c_str());
        if(ImGui::Button("Open video recording"))showRecordingControls();
        ImGui::EndDisabled();
    }ImGui::End();
}
} // namespace mrr
