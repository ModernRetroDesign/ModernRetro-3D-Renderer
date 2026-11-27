// SPDX-License-Identifier: MIT
#include "VulkanRenderer.hpp"
#include <ModernRetro3dRenderer/Startup.hpp>
#include <ModernRetro3dRenderer/RemasterProject.hpp>
#include "RendererBuild.hpp"
#include "scene_vert.hpp"
#include "scene_frag.hpp"
#include "sprite_vert.hpp"
#include "sprite_frag.hpp"
#include "advanced_vert.hpp"
#include "advanced_frag.hpp"
#include "shadow_vert.hpp"
#include "shadow_frag.hpp"
#include "post_vert.hpp"
#include "post_frag.hpp"
#include "sky_vert.hpp"
#include "sky_frag.hpp"
#include "video_vert.hpp"
#include "video_frag.hpp"
#include "crt_vert.hpp"
#include "crt_frag.hpp"
#include <SDL3/SDL.h>
#include <algorithm>
#include <fstream>

namespace mrr {
namespace {
double elapsed(startup::Clock::time_point begin) {
    return std::chrono::duration<double,std::milli>(startup::Clock::now()-begin).count();
}
nlohmann::json report(const PipelineCacheStatistics &s) {
    return {{"status",s.status},{"reason",s.reason},{"persistent",s.persistent},
            {"candidateBytes",s.candidateBytes},{"acceptedBytes",s.acceptedBytes},
            {"storedBytes",s.storedBytes},{"writtenBytes",s.writtenBytes},
            {"acceptedByCreatePipelineCache",s.accepted},{"usedPrevious",s.previous},
            {"saved",s.saved},{"key",s.key},{"shaderDigest",s.shaderDigest},
            {"shaderBytes",s.shaderBytes},{"shaderInitializationMs",s.shaderMilliseconds},
            {"pipelineCount",s.pipelines},{"pipelineCreationMs",s.pipelineMilliseconds},
            {"cacheLoadMs",s.loadMilliseconds},{"cacheSerializationMs",s.serializationMilliseconds},
            {"cacheWriteMs",s.saveMilliseconds},
            {"driverEntryHits","unavailable; accepting initial data does not prove an entry hit"}};
}
}
void VulkanRenderer::prepareShaderSnapshot() {
    startup::Scope phase("shader selection and content identity");const auto begin=startup::Clock::now();
    std::map<std::string,std::vector<std::uint32_t>,std::less<>> candidate;
    std::uint64_t total{};
    const auto append=[&](const char *name,std::span<const std::uint32_t> embedded,bool external=false) {
        std::vector<std::uint32_t> words;
        const auto path=std::filesystem::path(SDL_GetBasePath())/"shaders"/name;
        if(external && std::filesystem::exists(path)) {
            const auto bytes=std::filesystem::file_size(path);
            if(bytes<20 || bytes>4*1024*1024 || bytes%4)throw std::runtime_error("Invalid shader byte count");
            words.resize(std::size_t(bytes/4));std::ifstream input(path,std::ios::binary);
            input.read(reinterpret_cast<char*>(words.data()),std::streamsize(bytes));
            if(!input || input.peek()!=EOF || words[0]!=0x07230203)throw std::runtime_error("Invalid or changing SPIR-V shader");
        } else words.assign(embedded.begin(),embedded.end());
        total+=words.size()*4;
        if(total>32ULL*1024*1024)throw std::runtime_error("Project shader snapshot byte budget");
        candidate.emplace(name,std::move(words));
    };
    append("scene.vert.spv",scene_vert);append("scene.frag.spv",scene_frag);
    append("sprite.vert.spv",sprite_vert);append("sprite.frag.spv",sprite_frag);
    append("advanced.vert.spv",advanced_vert,true);append("advanced.frag.spv",advanced_frag,true);
    append("shadow.vert.spv",shadow_vert,true);append("shadow.frag.spv",shadow_frag,true);
    append("post.vert.spv",post_vert,true);append("post.frag.spv",post_frag,true);
    append("sky.vert.spv",sky_vert);append("sky.frag.spv",sky_frag,true);
    append("video.vert.spv",video_vert);append("video.frag.spv",video_frag);
    append("crt.vert.spv",crt_vert);append("crt.frag.spv",crt_frag);
    nlohmann::json hashes=nlohmann::json::object();
    for(const auto &[name,words]:candidate)
        hashes[name]=project::sha256({reinterpret_cast<const char*>(words.data()),words.size()*4});
    const auto digest=project::sha256(hashes.dump());
    shaderSnapshot_=std::move(candidate);cacheStatistics_.shaderDigest=digest;
    cacheStatistics_.shaderBytes=total;cacheStatistics_.shaderMilliseconds=elapsed(begin);
}
std::span<const std::uint32_t> VulkanRenderer::shaderWords(std::string_view name) const {
    const auto it=shaderSnapshot_.find(name);
    if(it==shaderSnapshot_.end())throw std::runtime_error("Unregistered project shader");
    return it->second;
}
void VulkanRenderer::notePipelineCache() {
    startup::timeline().note("project pipeline cache",report(cacheStatistics_));
}
void VulkanRenderer::initializePipelineCache() {
    startup::Scope phase("project pipeline cache loading");const auto begin=startup::Clock::now();
    if(pipelineCache_) {savePipelineCache();vkDestroyPipelineCache(device_,pipelineCache_,nullptr);pipelineCache_={};}
    VkPhysicalDeviceProperties properties{};vkGetPhysicalDeviceProperties(physical_,&properties);
    cacheIdentity_.applicationBuild=std::string(renderer_build::version)+"/"+renderer_build::revision+"/"+
        MRR_RENDERER_CONFIGURATION+"/"+renderer_build::compiler+"/"+renderer_build::source;
    cacheIdentity_.rendererBuild="mrr-project-vulkan-layout-1";
    cacheIdentity_.shaders=cacheStatistics_.shaderDigest;
    cacheIdentity_.layout=project::sha256(std::string(renderer_build::source)+"/"+
        std::to_string(surfaceFormat_.format)+"/"+std::to_string(depthFormat_)+"/vulkan-shader-target-1.0");
    cacheIdentity_.vendor=properties.vendorID;cacheIdentity_.device=properties.deviceID;
    cacheIdentity_.driver=properties.driverVersion;cacheIdentity_.api=properties.apiVersion;
    std::copy(std::begin(properties.pipelineCacheUUID),std::end(properties.pipelineCacheUUID),cacheIdentity_.uuid.begin());
    cacheStatistics_.persistent=options_.persistentCache;
    cacheStatistics_.accepted=false;cacheStatistics_.saved=false;
    cacheStatistics_.candidateBytes=cacheStatistics_.acceptedBytes=0;
    cacheStatistics_.key=render_cache::Store::key(cacheIdentity_);
    render_cache::Loaded loaded;
    if(options_.persistentCache) {
        try {
            auto directory=options_.cacheDirectory;
            if(directory.empty()) {
                if(char *path=SDL_GetPrefPath("ModernRetro3dRenderer","ModernRetro3dRenderer")) {
                    const std::u8string text(reinterpret_cast<const char8_t*>(path));SDL_free(path);
                    directory=std::filesystem::path(text)/"cache"/"vulkan";
                } else throw std::runtime_error("Application cache directory unavailable");
            }
            cacheStore_=std::make_unique<render_cache::Store>(directory);
            loaded=cacheStore_->load(cacheIdentity_);
        } catch(const std::exception &e) {loaded.status="unavailable";loaded.reason=e.what();cacheStore_.reset();}
    } else {loaded.status="disabled";loaded.reason="Persistent project pipeline cache disabled";cacheStore_.reset();}
    cacheStatistics_.status=loaded.status;cacheStatistics_.reason=loaded.reason;
    cacheStatistics_.previous=loaded.previous;cacheStatistics_.candidateBytes=loaded.data.size();
    VkPipelineCacheCreateInfo info{VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO};
    info.initialDataSize=loaded.data.size();info.pInitialData=loaded.data.empty()?nullptr:loaded.data.data();
    auto result=vkCreatePipelineCache(device_,&info,nullptr,&pipelineCache_);
    if(result!=VK_SUCCESS && !loaded.data.empty()) {
        cacheStatistics_.status="driver-rejected-fallback";
        cacheStatistics_.reason="Driver rejected validated data; creating an empty project cache";
        info.initialDataSize=0;info.pInitialData=nullptr;
        result=vkCreatePipelineCache(device_,&info,nullptr,&pipelineCache_);
    } else if(result==VK_SUCCESS && !loaded.data.empty()) {
        cacheStatistics_.accepted=true;cacheStatistics_.acceptedBytes=loaded.data.size();
    }
    vkCheck(result,"Creating project pipeline cache");
    cacheStatistics_.loadMilliseconds=elapsed(begin);
    startup::timeline().note("project pipeline cache",report(cacheStatistics_));
}
void VulkanRenderer::savePipelineCache() noexcept {
    if(!device_ || !pipelineCache_ || !cacheStore_ || !options_.persistentCache || cacheWriteSuppressed_)return;
    try {
        startup::Scope phase("project pipeline cache shutdown storage");const auto begin=startup::Clock::now();
        std::size_t size{};vkCheck(vkGetPipelineCacheData(device_,pipelineCache_,&size,nullptr),"Sizing project pipeline cache");
        if(size<32 || size>render_cache::Store::payloadLimit)throw std::runtime_error("Driver cache payload exceeds storage budget");
        std::vector<std::uint8_t> bytes(size);
        vkCheck(vkGetPipelineCacheData(device_,pipelineCache_,&size,bytes.data()),"Reading project pipeline cache");
        bytes.resize(size);cacheStatistics_.serializationMilliseconds=elapsed(begin);
        const auto writing=startup::Clock::now();const auto saved=cacheStore_->save(cacheIdentity_,bytes);
        cacheStatistics_.saveMilliseconds=elapsed(writing);cacheStatistics_.saved=saved.saved;
        cacheStatistics_.writtenBytes=saved.bytes;cacheStatistics_.storedBytes=bytes.size();cacheStatistics_.reason=saved.reason;
        startup::timeline().note("project pipeline cache",report(cacheStatistics_));
    } catch(const std::exception &e) {
        cacheStatistics_.saved=false;
        try {cacheStatistics_.reason=e.what();startup::timeline().note("project pipeline cache",report(cacheStatistics_));}catch(...){}
    } catch(...) {}
}
void VulkanRenderer::serviceCacheClear() {
    if(!cacheClearPending_)return;cacheClearPending_=false;
    if(!cacheStore_) {cacheStatistics_.reason="No writable application cache directory";return;}
    const auto cleared=cacheStore_->clear();cacheStatistics_.reason=cleared.reason;
    if(cleared.saved) {
        cacheWriteSuppressed_=true;cacheStatistics_.status="cleared";cacheStatistics_.saved=false;
        // Existing pipeline/cache handles remain valid. Do not recreate the disk cache on exit.
    }
    startup::timeline().note("project pipeline cache",report(cacheStatistics_));
}
} // namespace mrr
