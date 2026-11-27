#include "VulkanRenderer.hpp"
#include "UICompositor.hpp"
#include "../application/ApplicationUi.hpp"
#include "RendererBuild.hpp"
#include <ModernRetro3dRenderer/ArtDirection.hpp>
#include <ModernRetro3dRenderer/SceneCapture.hpp>
#include <ModernRetro3dRenderer/Startup.hpp>

#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>
#include <backends/imgui_impl_sdl3.h>
#include <backends/imgui_impl_vulkan.h>
#include <imgui.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <stdexcept>

namespace mrr {
std::shared_ptr<const scene_capture::Texture> VulkanRenderer::captureTexture(TextureId id) const {
    const auto it = textures_.find(id);
    if(it==textures_.end() || !it->second.capture)return {};
    const auto& texture=it->second;
    if(texture.pending.empty())return texture.capture;
    // The existing streaming buffer owns the latest accepted update. Copy only
    // on capture, not on every native frame; published snapshots stay immutable.
    auto copy=std::make_shared<scene_capture::Texture>();
    copy->linearData=texture.capture->linearData;
    copy->image={texture.size.width,texture.size.height,std::vector<std::uint8_t>(texture.pending.size())};
    std::memcpy(copy->image.rgba.data(),texture.pending.data(),texture.pending.size());
    return copy;
}
std::shared_ptr<const MeshData> VulkanRenderer::captureMesh(MeshId id) const {
    const auto it = meshes_.find(id);
    if (it == meshes_.end()) return {};
    const auto& gpu = it->second;
    auto data = std::make_shared<MeshData>();
    data->vertices.resize(std::size_t(gpu.indexOffset) / sizeof(MeshVertex));
    data->indices.resize(gpu.indexCount);
    std::memcpy(data->vertices.data(), gpu.data->mapped, std::size_t(gpu.indexOffset));
    std::memcpy(data->indices.data(), static_cast<const char*>(gpu.data->mapped) + gpu.indexOffset,
                data->indices.size() * sizeof(std::uint16_t));
    return data;
}
RenderScene VulkanRenderer::presentationSnapshot(const RenderScene& input) const {
    auto s = input;
    art::applyPresentation(s);
    if (!s.fixedPresentationSettings) {
        if (graphicsOverride_ == 1) s.graphics = userGraphics_;
        if (graphicsOverride_ == 2) s.graphics.enabled = false;
        if (overrideLights_) s.lights = userLights_;
        if (displayOverride_) s.display = userDisplay_;
    }
    if (!s.graphics.enabled && std::ranges::any_of(s.meshes, [](const auto& m){ return m.visible&&(bool(m.skin) || m.local.has_value()); })) {
        s.graphics = graphicsPreset(Quality::low);
        s.graphics.enabled = true;
        s.graphics.toneMap = ToneMap::none;
        s.graphics.ambient = {.35F,.35F,.35F};
    }
    s.fixedPresentationSettings = true;
    return s;
}
namespace {

constexpr const char* validationLayer = "VK_LAYER_KHRONOS_validation";
constexpr const char* swapchainExtension = VK_KHR_SWAPCHAIN_EXTENSION_NAME;

bool supportsExtension(const std::vector<VkExtensionProperties>& extensions, const char* name) {
    return std::ranges::any_of(extensions, [=](const auto& e) { return std::strcmp(e.extensionName, name) == 0; });
}

void imguiResult(VkResult result) { vkCheck(result, "Dear ImGui Vulkan backend"); }

}  // namespace

VulkanRenderer::VulkanRenderer(SDL_Window& window,RendererOptions options):window_(window),options_(std::move(options)){
    if(options_.loadOutputPreferences)loadOutputPreferences();validateOutput(options_.output);pendingOutput_=options_.output;
}

void vkCheck(VkResult result, const char* operation) {
    if (result != VK_SUCCESS) {
        throw std::runtime_error(std::string(operation) + " failed (VkResult " + std::to_string(result) + ")");
    }
}

std::unique_ptr<IRenderer> makeVulkanRenderer(SDL_Window& window,RendererOptions options) {
    auto renderer = std::make_unique<VulkanRenderer>(window,std::move(options));
    renderer->initialize();
    return renderer;
}

void VulkanRenderer::initialize() {
    startup::Scope initialization("renderer initialization");
    {startup::Scope phase("Vulkan instance creation");createInstance();}
    {startup::Scope phase("Vulkan surface creation");
    if (!SDL_Vulkan_CreateSurface(&window_, instance_, nullptr, &surface_)) {
        throw std::runtime_error(std::string("SDL could not create a Vulkan surface: ") + SDL_GetError());
    }}
    {startup::Scope phase("physical device selection");selectDevice();}
    {startup::Scope phase("logical device creation");createDevice();}
    prepareShaderSnapshot();initializePipelineCache();
    {startup::Scope phase("pipeline and renderer geometry initialization");
    renderPass_ = createRenderPass(VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
    createSpriteResources();
    createPipeline();
    createSpritePipelines();
    createGeometry();
    }
    {startup::Scope phase("swapchain initialization");
    if (!rebuildSwapchain()) { throw std::runtime_error("The initial window has no drawable area"); }}
    {startup::Scope phase("editor UI initialization");createOverlay();}
    {startup::Scope phase("built-in renderer assets");
    whiteTexture_ = uploadSpriteTexture({1, 1, {255, 255, 255, 255}});
    RgbaImage contact{32,32,std::vector<std::uint8_t>(32*32*4)};
    for (unsigned y=0;y<32;++y) {
        for (unsigned x=0;x<32;++x) {
            const float dx=(x+.5F)/16-1,dy=(y+.5F)/16-1;
            const float falloff=std::max(0.F,1-dx*dx-dy*dy);
            const float alpha=falloff*falloff;
            contact.rgba[(y*32+x)*4+3]=static_cast<std::uint8_t>(alpha*255);
        }
    }
    contactTexture_=uploadSpriteTexture(contact);
    }
    if (capabilities_.hdr && capabilities_.sampledDepth) {
        startup::Scope phase("advanced pipeline initialization");createAdvanced();
    }
}

VulkanRenderer::~VulkanRenderer() {
    if (device_) { vkDeviceWaitIdle(device_); }
    finishRecordingFrames();
    if(recordingOwned_){recordingOwned_->stop();recordingOwned_->wait();recordingOwned_.reset();}
    for(auto &slot:recordingReadbacks_)slot.buffer.reset();
    savePipelineCache();
    interface_.reset();
    applicationUi_.reset();
    if (device_) { destroyDisplay(); }
    if (device_) { destroyAdvanced(); }
    if (device_) { destroySpriteResources(); }
    if (overlayVulkan_) { ImGui_ImplVulkan_Shutdown(); }
    if (overlaySdl_) { ImGui_ImplSDL3_Shutdown(); }
    if (overlayContext_) { ImGui::DestroyContext(); }
    if (device_) {
        readback_.reset();
        meshes_.clear();
        vkDestroyQueryPool(device_, timestamps_, nullptr);
        destroySwapchain();
        vkDestroySemaphore(device_, imageAvailable_, nullptr);
        vkDestroyFence(device_, frameDone_, nullptr);
        vkDestroyCommandPool(device_, commands_, nullptr);
        vkDestroyBuffer(device_, geometry_, nullptr);
        vkFreeMemory(device_, geometryMemory_, nullptr);
        vkDestroyPipeline(device_, pipeline_, nullptr);
        vkDestroyPipelineLayout(device_, pipelineLayout_, nullptr);
        vkDestroyPipelineCache(device_,pipelineCache_,nullptr);
        vkDestroyRenderPass(device_, renderPass_, nullptr);
        vkDestroyRenderPass(device_, overlayLoadPass_, nullptr);
        vkDestroyDevice(device_, nullptr);
    }
    if (surface_) { SDL_Vulkan_DestroySurface(instance_, surface_, nullptr); }
    if (debugMessenger_) { vkDestroyDebugUtilsMessengerEXT(instance_, debugMessenger_, nullptr); }
    if (instance_) { vkDestroyInstance(instance_, nullptr); }
}

VKAPI_ATTR VkBool32 VKAPI_CALL VulkanRenderer::onValidation(VkDebugUtilsMessageSeverityFlagBitsEXT severity,
    VkDebugUtilsMessageTypeFlagsEXT, const VkDebugUtilsMessengerCallbackDataEXT* data, void* userdata) {
    if (severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) {
        static_cast<VulkanRenderer*>(userdata)->validationError_.store(true);
        SDL_LogError(SDL_LOG_CATEGORY_RENDER, "Vulkan validation error: %s", data->pMessage);
    } else {
        SDL_LogWarn(SDL_LOG_CATEGORY_RENDER, "Vulkan validation warning: %s", data->pMessage);
    }
    return VK_FALSE;
}

void VulkanRenderer::createInstance() {
    const auto getProc = reinterpret_cast<PFN_vkGetInstanceProcAddr>(SDL_Vulkan_GetVkGetInstanceProcAddr());
    if (!getProc) { throw std::runtime_error("SDL could not access the Vulkan loader"); }
    volkInitializeCustom(getProc);
    Uint32 count = 0;
    const auto* required = SDL_Vulkan_GetInstanceExtensions(&count);
    if (!required) { throw std::runtime_error(std::string("Vulkan extensions: ") + SDL_GetError()); }
    std::vector<const char*> extensions(required, required + count);
    vkCheck(vkEnumerateInstanceExtensionProperties(nullptr,&count,nullptr),"Enumerating display color-space extension");
    std::vector<VkExtensionProperties> displayExtensions(count);
    vkCheck(vkEnumerateInstanceExtensionProperties(nullptr,&count,displayExtensions.data()),"Reading display color-space extension");
    displayExtensions.resize(count);
    displayOutput_.colorSpaceExtension=supportsExtension(displayExtensions,VK_EXT_SWAPCHAIN_COLOR_SPACE_EXTENSION_NAME);
    if(displayOutput_.colorSpaceExtension)extensions.push_back(VK_EXT_SWAPCHAIN_COLOR_SPACE_EXTENSION_NAME);
    VkDebugUtilsMessengerCreateInfoEXT debug{};
    debug.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT;
#ifdef MRR_DEBUG_BUILD
    constexpr bool debugValidation=true;
#else
    constexpr bool debugValidation=false;
#endif
    if(debugValidation||options_.requestValidation) {
    vkCheck(vkEnumerateInstanceLayerProperties(&count, nullptr), "Enumerating Vulkan layers");
    std::vector<VkLayerProperties> layers(count);
    vkCheck(vkEnumerateInstanceLayerProperties(&count, layers.data()), "Reading Vulkan layers");
    layers.resize(count);
    validation_ = std::ranges::any_of(layers, [](const auto& layer) {
        return std::strcmp(layer.layerName, validationLayer) == 0;
    });
    if (validation_) {
        vkCheck(vkEnumerateInstanceExtensionProperties(nullptr, &count, nullptr), "Enumerating Vulkan extensions");
        std::vector<VkExtensionProperties> available(count);
        vkCheck(vkEnumerateInstanceExtensionProperties(nullptr, &count, available.data()), "Reading Vulkan extensions");
        available.resize(count);
        if (supportsExtension(available, VK_EXT_DEBUG_UTILS_EXTENSION_NAME)) {
            extensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
            debug.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |
                VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
            debug.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
                VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
            debug.pfnUserCallback = onValidation;
            debug.pUserData = this;
        }
    }
    }
    VkApplicationInfo application{};
    application.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    application.pApplicationName = "ModernRetro3dRenderer";
    application.applicationVersion = VK_MAKE_VERSION(0, 3, 0);
    std::uint32_t loaderVersion = VK_API_VERSION_1_0;
    if (vkEnumerateInstanceVersion) { vkCheck(vkEnumerateInstanceVersion(&loaderVersion), "Reading Vulkan loader version"); }
    application.apiVersion = std::min(loaderVersion, static_cast<std::uint32_t>(VK_API_VERSION_1_2));
    VkInstanceCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    info.pNext = debug.pfnUserCallback ? &debug : nullptr;
    info.pApplicationInfo = &application;
    info.enabledExtensionCount = static_cast<std::uint32_t>(extensions.size());
    info.ppEnabledExtensionNames = extensions.data();
    info.enabledLayerCount = validation_ ? 1U : 0U;
    info.ppEnabledLayerNames = validation_ ? &validationLayer : nullptr;
    vkCheck(vkCreateInstance(&info, nullptr, &instance_), "Creating Vulkan instance");
    volkLoadInstance(instance_);
    if (debug.pfnUserCallback) {
        vkCheck(vkCreateDebugUtilsMessengerEXT(instance_, &debug, nullptr, &debugMessenger_), "Creating debug messenger");
    }
}

void VulkanRenderer::selectDevice() {
    std::uint32_t count = 0;
    vkCheck(vkEnumeratePhysicalDevices(instance_, &count, nullptr), "Enumerating Vulkan devices");
    std::vector<VkPhysicalDevice> devices(count);
    vkCheck(vkEnumeratePhysicalDevices(instance_, &count, devices.data()), "Reading Vulkan devices");
    devices.resize(count);
    int bestScore = 0;
    for (const auto candidate : devices) {
        VkPhysicalDeviceProperties properties{};
        vkGetPhysicalDeviceProperties(candidate, &properties);
        const int score = properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU ? 3 :
            properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU ? 2 : 1;
        if (score <= bestScore) { continue; }

        vkCheck(vkEnumerateDeviceExtensionProperties(candidate, nullptr, &count, nullptr), "Enumerating device extensions");
        std::vector<VkExtensionProperties> extensions(count);
        vkCheck(vkEnumerateDeviceExtensionProperties(candidate, nullptr, &count, extensions.data()), "Reading device extensions");
        extensions.resize(count);
        if (!supportsExtension(extensions, swapchainExtension)) { continue; }

        vkGetPhysicalDeviceQueueFamilyProperties(candidate, &count, nullptr);
        std::vector<VkQueueFamilyProperties> queues(count);
        vkGetPhysicalDeviceQueueFamilyProperties(candidate, &count, queues.data());
        std::uint32_t family = 0;
        for (; family < count; ++family) {
            VkBool32 canPresent = VK_FALSE;
            vkCheck(vkGetPhysicalDeviceSurfaceSupportKHR(candidate, family, surface_, &canPresent), "Checking presentation support");
            if (canPresent && (queues[family].queueFlags & VK_QUEUE_GRAPHICS_BIT)) { break; }
        }
        if (family == count) { continue; }

        vkCheck(vkGetPhysicalDeviceSurfaceFormatsKHR(candidate, surface_, &count, nullptr), "Enumerating surface formats");
        std::vector<VkSurfaceFormatKHR> formats(count);
        vkCheck(vkGetPhysicalDeviceSurfaceFormatsKHR(candidate, surface_, &count, formats.data()), "Reading surface formats");
        formats.resize(count);
        VkSurfaceFormatKHR color{VK_FORMAT_UNDEFINED, VK_COLOR_SPACE_SRGB_NONLINEAR_KHR};
        for (const auto preferred : {VK_FORMAT_B8G8R8A8_SRGB, VK_FORMAT_R8G8B8A8_SRGB,
                                     VK_FORMAT_B8G8R8A8_UNORM, VK_FORMAT_R8G8B8A8_UNORM}) {
            const auto found = std::ranges::find_if(formats, [=](const auto& f) {
                return (f.format == preferred || f.format == VK_FORMAT_UNDEFINED) &&
                    f.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
            });
            if (found != formats.end()) { color.format = preferred; break; }
        }
        if(options_.output.mode==DisplayOutput::scRgb&&displayOutput_.colorSpaceExtension) {
            const auto display=SDL_GetDisplayForWindow(&window_);const auto props=display?SDL_GetDisplayProperties(display):0;
            if(props&&SDL_GetBooleanProperty(props,SDL_PROP_DISPLAY_HDR_ENABLED_BOOLEAN,false)) {
                const auto found=std::ranges::find_if(formats,[](const auto &f){return f.format==VK_FORMAT_R16G16B16A16_SFLOAT&&f.colorSpace==VK_COLOR_SPACE_EXTENDED_SRGB_LINEAR_EXT;});
                if(found!=formats.end())color=*found;
            }
        }
        if (color.format == VK_FORMAT_UNDEFINED) { continue; }

        VkFormat depth = VK_FORMAT_UNDEFINED;
        for (const auto preferred : {VK_FORMAT_D32_SFLOAT, VK_FORMAT_D16_UNORM, VK_FORMAT_D24_UNORM_S8_UINT}) {
            VkFormatProperties formatProperties{};
            vkGetPhysicalDeviceFormatProperties(candidate, preferred, &formatProperties);
            if (formatProperties.optimalTilingFeatures & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT) {
                depth = preferred;
                break;
            }
        }
        if (depth == VK_FORMAT_UNDEFINED) { continue; }

        physical_ = candidate;
        queueFamily_ = family;
        timestampBits_ = queues[family].timestampValidBits;
        timestampPeriod_ = properties.limits.timestampPeriod;
        surfaceFormat_ = color;
        depthFormat_ = depth;
        deviceName_ = properties.deviceName;
        bestScore = score;
    }
    if (!physical_) { throw std::runtime_error("No Vulkan GPU can render and present to this window"); }
    observeDisplayOutput();
    vkGetPhysicalDeviceMemoryProperties(physical_, &memoryProperties_);
    VkPhysicalDeviceProperties properties{};
    vkGetPhysicalDeviceProperties(physical_, &properties);
    capabilities_.apiVersion = properties.apiVersion;
    capabilities_.driverVersion = properties.driverVersion;
    capabilities_.maxImageDimension = properties.limits.maxImageDimension2D;
    capabilities_.maxSamplers = properties.limits.maxPerStageDescriptorSamplers;
    capabilities_.maxStorageBufferRange = properties.limits.maxStorageBufferRange;
    capabilities_.maxBoundDescriptorSets = properties.limits.maxBoundDescriptorSets;
    capabilities_.maxPushConstants = properties.limits.maxPushConstantsSize;
    capabilities_.timestamps = timestampBits_ != 0;
    VkPhysicalDeviceFeatures supportedFeatures{};
    vkGetPhysicalDeviceFeatures(physical_, &supportedFeatures);
    capabilities_.independentBlend = supportedFeatures.independentBlend != 0;
    VkFormatProperties format{};
    vkGetPhysicalDeviceFormatProperties(physical_, VK_FORMAT_R16G16B16A16_SFLOAT, &format);
    const auto hdrFlags = VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT |
        VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT | VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BLEND_BIT;
    capabilities_.hdr = (format.optimalTilingFeatures & hdrFlags) == hdrFlags &&
        properties.limits.maxColorAttachments >= 2 && capabilities_.maxSamplers >= 8;
    vkGetPhysicalDeviceFormatProperties(physical_, depthFormat_, &format);
    capabilities_.sampledDepth = (format.optimalTilingFeatures & VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT) != 0;
    std::uint32_t extensionCount{};
    vkCheck(vkEnumerateDeviceExtensionProperties(physical_, nullptr, &extensionCount, nullptr), "Counting optional GPU extensions");
    std::vector<VkExtensionProperties> extensions(extensionCount);
    vkCheck(vkEnumerateDeviceExtensionProperties(physical_, nullptr, &extensionCount, extensions.data()), "Reading optional GPU extensions");
    if (vkGetPhysicalDeviceFeatures2 && properties.apiVersion >= VK_API_VERSION_1_1) {
        VkPhysicalDeviceFeatures2 features{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2};
        VkPhysicalDeviceAccelerationStructureFeaturesKHR acceleration{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR};
        VkPhysicalDeviceRayQueryFeaturesKHR query{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_QUERY_FEATURES_KHR};
        VkPhysicalDeviceRayTracingPipelineFeaturesKHR pipeline{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_TRACING_PIPELINE_FEATURES_KHR};
        VkPhysicalDeviceBufferDeviceAddressFeatures address{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_BUFFER_DEVICE_ADDRESS_FEATURES};
        void** tail = &features.pNext;
        if (supportsExtension(extensions,VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME)) { *tail=&acceleration; tail=&acceleration.pNext; }
        if (supportsExtension(extensions,VK_KHR_RAY_QUERY_EXTENSION_NAME)) { *tail=&query; tail=&query.pNext; }
        if (supportsExtension(extensions,VK_KHR_RAY_TRACING_PIPELINE_EXTENSION_NAME)) { *tail=&pipeline; tail=&pipeline.pNext; }
        if (properties.apiVersion >= VK_API_VERSION_1_2 || supportsExtension(extensions,VK_KHR_BUFFER_DEVICE_ADDRESS_EXTENSION_NAME)) {
            *tail=&address;
        }
        vkGetPhysicalDeviceFeatures2(physical_, &features);
        capabilities_.accelerationStructure = acceleration.accelerationStructure != 0;
        capabilities_.rayQuery = query.rayQuery != 0;
        capabilities_.rayPipeline = pipeline.rayTracingPipeline != 0;
        capabilities_.bufferAddress = address.bufferDeviceAddress != 0;
    }
    capabilities_.deferredHostOperations = supportsExtension(extensions,VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME);
    if (vkGetPhysicalDeviceProperties2 && properties.apiVersion >= VK_API_VERSION_1_1) {
        VkPhysicalDeviceProperties2 properties2{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2};
        VkPhysicalDeviceAccelerationStructurePropertiesKHR acceleration{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_PROPERTIES_KHR};
        VkPhysicalDeviceRayTracingPipelinePropertiesKHR pipeline{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_TRACING_PIPELINE_PROPERTIES_KHR};
        if (capabilities_.accelerationStructure) { properties2.pNext=&acceleration; }
        if (capabilities_.rayPipeline) {
            pipeline.pNext=properties2.pNext;
            properties2.pNext=&pipeline;
        }
        vkGetPhysicalDeviceProperties2(physical_,&properties2);
        capabilities_.maxAccelerationStructureGeometries=acceleration.maxGeometryCount;
        capabilities_.maxRayRecursionDepth=pipeline.maxRayRecursionDepth;
    }
}

void VulkanRenderer::createDevice() {
    const float priority = 1;
    VkDeviceQueueCreateInfo queueInfo{};
    queueInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
    queueInfo.queueFamilyIndex = queueFamily_;
    queueInfo.queueCount = 1;
    queueInfo.pQueuePriorities = &priority;
    VkDeviceCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    info.queueCreateInfoCount = 1;
    info.pQueueCreateInfos = &queueInfo;
    info.enabledExtensionCount = 1;
    info.ppEnabledExtensionNames = &swapchainExtension;
    VkPhysicalDeviceFeatures enabledFeatures{};
    enabledFeatures.independentBlend = capabilities_.independentBlend;
    info.pEnabledFeatures = &enabledFeatures;
    vkCheck(vkCreateDevice(physical_, &info, nullptr, &device_), "Creating Vulkan device");
    volkLoadDevice(device_);
    vkGetDeviceQueue(device_, queueFamily_, 0, &queue_);

    VkCommandPoolCreateInfo pool{};
    pool.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    pool.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    pool.queueFamilyIndex = queueFamily_;
    vkCheck(vkCreateCommandPool(device_, &pool, nullptr, &commands_), "Creating command pool");
    VkCommandBufferAllocateInfo allocation{};
    allocation.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    allocation.commandPool = commands_;
    allocation.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    allocation.commandBufferCount = 1;
    vkCheck(vkAllocateCommandBuffers(device_, &allocation, &command_), "Allocating frame command buffer");
    VkFenceCreateInfo fence{};
    fence.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    fence.flags = VK_FENCE_CREATE_SIGNALED_BIT;
    vkCheck(vkCreateFence(device_, &fence, nullptr, &frameDone_), "Creating frame fence");
    VkSemaphoreCreateInfo semaphore{};
    semaphore.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
    vkCheck(vkCreateSemaphore(device_, &semaphore, nullptr, &imageAvailable_), "Creating image-available semaphore");
    if (timestampBits_) {
        VkQueryPoolCreateInfo queries{};
        queries.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO;
        queries.queryType = VK_QUERY_TYPE_TIMESTAMP;
        queries.queryCount = 2;
        vkCheck(vkCreateQueryPool(device_, &queries, nullptr, &timestamps_), "Creating frame timestamp queries");
    }
}

std::uint32_t VulkanRenderer::memoryType(std::uint32_t eligible, VkMemoryPropertyFlags required,
                                        VkMemoryPropertyFlags preferred) const {
    for (const auto requested : {required | preferred, required}) {
        for (std::uint32_t i = 0; i < memoryProperties_.memoryTypeCount; ++i) {
            if ((eligible & (1U << i)) && (memoryProperties_.memoryTypes[i].propertyFlags & requested) == requested) {
                return i;
            }
        }
    }
    throw std::runtime_error("No compatible Vulkan memory type");
}

void VulkanRenderer::createOverlay() {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    overlayContext_ = true;
    ImGui::GetIO().IniFilename = nullptr;
    ImGui::GetIO().LogFilename = nullptr;
    if (!ImGui_ImplSDL3_InitForVulkan(&window_)) { throw std::runtime_error("ImGui SDL3 initialization failed"); }
    overlaySdl_ = true;
    applicationUi_=std::make_unique<ui::Shell>(window_,options_.applicationInterface,options_.uiPreferenceDirectory);
    if(options_.applicationInterface) {
        VkPhysicalDeviceProperties properties{};vkGetPhysicalDeviceProperties(physical_,&properties);
        diagnostics::Summary summary;summary.buildSha256=renderer_build::source;
        summary.applicationVersion=renderer_build::version;
#ifdef MRR_DEBUG_BUILD
        summary.configuration=diagnostics::Build::debug;
#else
        summary.configuration=diagnostics::Build::release;
#endif
        summary.gpuVendor=properties.vendorID;summary.gpuDevice=properties.deviceID;summary.vulkanApi=properties.apiVersion;
        summary.validation=validation_;summary.stage=diagnostics::Stage::interfaceReady;
        applicationUi_->diagnosticSummary(std::move(summary));
    }
    ImGui_ImplVulkan_InitInfo info{};
    info.ApiVersion = VK_API_VERSION_1_0;
    info.Instance = instance_;
    info.PhysicalDevice = physical_;
    info.Device = device_;
    info.QueueFamily = queueFamily_;
    info.Queue = queue_;
    info.RenderPass = renderPass_;
    info.MinImageCount = 2;
    info.ImageCount = std::max(2U, static_cast<std::uint32_t>(swapImages_.size()));
    info.DescriptorPoolSize = IMGUI_IMPL_VULKAN_MINIMUM_IMAGE_SAMPLER_POOL_SIZE + 68;
    info.CheckVkResultFn = imguiResult;
    // The backend installs its state before allocating any Vulkan resources.
    overlayVulkan_ = true;
    if (!ImGui_ImplVulkan_Init(&info)) { throw std::runtime_error("ImGui Vulkan initialization failed"); }
    if (!ImGui_ImplVulkan_CreateFontsTexture()) { throw std::runtime_error("ImGui font upload failed"); }
    interface_=std::make_unique<UICompositor>();
}

bool VulkanRenderer::render(const RenderScene& originalScene, const Overlay& drawOverlay, RgbaImage* capture) {
    serviceCacheClear();
    const auto artStart=std::chrono::steady_clock::now();
    std::optional<RenderScene> styled;
    if(originalScene.art){styled=originalScene;art::applyPresentation(*styled);}
    const auto &inputScene=styled?*styled:originalScene;
    const auto artMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-artStart).count();
    const auto frameStart=std::chrono::steady_clock::now();
    const auto elapsed=[](auto start){return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();};
    if (resizePending_ && !rebuildSwapchain()) { return false; }
    const auto waitStart=std::chrono::steady_clock::now();
    vkCheck(vkWaitForFences(device_, 1, &frameDone_, VK_TRUE, UINT64_MAX), "Waiting for previous frame");
    const auto waitMs=elapsed(waitStart);
    finishRecordingFrames(); // Existing frame fence already proves completion; no extra recording wait.
    readGpuTime();
    readAdvancedTimings();
    if(!inputScene.pixels.width||!inputScene.pixels.height||inputScene.pixels.width>4096||inputScene.pixels.height>4096)throw std::runtime_error("Invalid logical display dimensions");
    const auto uiStart=std::chrono::steady_clock::now();
    UIContext uiContext;uiContext.width=extent_.width;uiContext.height=extent_.height;
    uiContext.worldViewport=pixelViewport(inputScene.pixels,extent_.width,extent_.height);
    const auto native=inputScene.originalFrame?inputScene.originalFrame:inputScene.sourceView;
    if(native){uiContext.originalTexture=native->texture;uiContext.originalWidth=native->width;uiContext.originalHeight=native->height;
        uiContext.sourceViewport=pixelViewport(PixelSettings{native->width,native->height,false,true,true},extent_.width,extent_.height);}
    else uiContext.sourceViewport=uiContext.worldViewport;
    uiContext.originalBehind=inputScene.sourceView&&inputScene.sourceView->mode==SourceViewMode::original;
    if(inputScene.sourceView&&inputScene.sourceView->mode==SourceViewMode::split){
        auto panel=pixelViewport(inputScene.pixels,extent_.width-extent_.width/2,extent_.height);panel.x+=float(extent_.width/2);
        uiContext.worldViewport=panel;uiContext.sourceViewport=panel;uiContext.presentationViewport=panel;
    }
    uiContext.cinematic=inputScene.cinematic;
    uiContext.gradedVideoPass=inputScene.cinematic&&inputScene.cinematic->texture&&textures_.contains(inputScene.cinematic->texture)&&inputScene.cinematic->artGrade&&*inputScene.cinematic->artGrade!=ColorGrade{};
    if(uiContext.gradedVideoPass)prepareVideoGrade(*inputScene.cinematic->artGrade);
    if(inputScene.cinematic&&inputScene.cinematic->texture){
        const auto& cinematic=*inputScene.cinematic;
        Viewport panel{0,0,float(extent_.width),float(extent_.height)};
        if(cinematic.compare){panel.x=float(extent_.width/2);panel.width=float(extent_.width-extent_.width/2);}
        uiContext.worldViewport=panel;uiContext.presentationViewport=panel;
        // The opaque video plus its opaque bars covers the entire replacement panel.
        // This confers no selective suppression authority over an uncovered native framebuffer.
        if(cinematic.opacity>=1)uiContext.originalBehind=false;
    }
    interface_->prepare(inputScene.ui,uiContext);
    double uiMs=elapsed(uiStart);
    std::optional<RenderScene> nativeFallback;
    if(interface_->fallback()&&native){nativeFallback=inputScene;nativeFallback->sourceView=*native;nativeFallback->sourceView->mode=SourceViewMode::original;}
    const auto& scene=nativeFallback?*nativeFallback:inputScene;
    const auto display=!scene.fixedPresentationSettings&&displayOverride_?userDisplay_:scene.display;
    validateDisplay(display);
    const bool crt=activeDisplay(display);
    const bool hdr=displayOutput_.activeHdr;
    if(crt||hdr)prepareDisplay();
    if(crt&&hdr)prepareOutputTarget();
    const auto& pixels = scene.pixels;
    if (!pixels.width || !pixels.height || pixels.width > 4096 || pixels.height > 4096) {
        throw std::runtime_error("Invalid logical display dimensions");
    }
    const bool showSource = scene.sourceView.has_value();
    const bool split = showSource && scene.sourceView->mode == SourceViewMode::split;
    const unsigned leftWidth = split ? extent_.width / 2 : extent_.width;
    Viewport sourcePanel{}, replacementPanel{};
    if (showSource) {
        const auto& video = *scene.sourceView;
        const PixelSettings display{video.width, video.height, false, true, !split};
        sourcePanel = pixelViewport(display, leftWidth, extent_.height);
        if (split) {
            const PixelSettings relative{video.width, video.height, false, true, false};
            replacementPanel = pixelViewport(relative, extent_.width - leftWidth, extent_.height);
            replacementPanel.x += static_cast<float>(leftWidth);
        }
    }
    const bool nativeAspect=!showSource&&scene.preserveWorldAspect&&pixels.preserveAspect;
    const bool offscreen = split || (!showSource && pixels.lowResolution) || nativeAspect;
    GraphicsSettings requested = !scene.fixedPresentationSettings && graphicsOverride_ == 1 ? userGraphics_ : scene.graphics;
    if (!scene.fixedPresentationSettings && graphicsOverride_ == 2) { requested.enabled = false; }
    const bool skinned=std::ranges::any_of(scene.meshes,[](const auto &m){return m.visible&&(bool(m.skin)||m.local.has_value());});
    if(skinned&&!requested.enabled) {
        requested=graphicsPreset(Quality::low);requested.enabled=true;
        requested.toneMap=ToneMap::none;requested.ambient={.35F,.35F,.35F};
    }
    const bool modern = advanced_ && requested.enabled && (!showSource || split) &&
        constrainGraphics(requested,capabilities_).enabled;
    advancedActive_=modern;
    if(skinned&&!modern&&(!showSource||split))throw std::runtime_error("Skeletal presentation requires the advanced Vulkan pipeline");
    if (!modern) {
        const auto frame=timings_.frame;
        timings_={};
        timings_.frame=frame;
    }
    if (offscreen && !modern) {
        if(nativeAspect)replacementPanel=pixelViewport(pixels,extent_.width,extent_.height);
        const auto target = (split||nativeAspect) && !pixels.lowResolution ?
            VkExtent2D{static_cast<unsigned>(replacementPanel.width), static_cast<unsigned>(replacementPanel.height)}
            : VkExtent2D{pixels.width, pixels.height};
        updateLowResolutionTarget(target);
    }
    if (capture) {
        if (!captureSupported_) { throw std::runtime_error("The Vulkan surface does not support GPU readback"); }
        const auto size = static_cast<VkDeviceSize>(extent_.width) * extent_.height * capturePixelBytes();
        if (!readback_ || readback_->size != size) { readback_ = makeHostBuffer(size, VK_BUFFER_USAGE_TRANSFER_DST_BIT); }
    }
    std::uint32_t imageIndex = 0;
    const auto acquireStart=std::chrono::steady_clock::now();
    const auto acquire = vkAcquireNextImageKHR(device_, swapchain_, UINT64_MAX, imageAvailable_, {}, &imageIndex);
    const auto acquireMs=elapsed(acquireStart);
    if (acquire == VK_ERROR_OUT_OF_DATE_KHR) { resize(); return false; }
    if (acquire == VK_SUBOPTIMAL_KHR) { resize(); }
    else { vkCheck(acquire, "Acquiring swapchain image"); }
    const auto& image = swapImages_[imageIndex];

    ImGui_ImplVulkan_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    applicationUi_->diagnosticDisplay(displayOutput_.activeHdr);
    applicationUi_->frame();
    ImGui::NewFrame();
    const auto uiBuildStart=std::chrono::steady_clock::now();
    interface_->build(*this);
    uiMs+=elapsed(uiBuildStart);
    if (drawOverlay) { drawOverlay(); }
    applicationUi_->draw();
    performance_.draw(*this);
    recordingPanel(scene);
    ImGui::Render();
    auto *recordingFrame=prepareRecordingFrame();
    const bool recordingEditor=recordingIncludeEditor_;
    if(recordingFrame&&crt&&display.policy==CrtPolicy::entirePresentation&&!recordingEditor) {
        if(auto sink=recordingFrame->sink.lock())sink->fail("Entire-presentation CRT cannot exclude baked editor pixels; use game/HUD policy");
        recordingFrame->pending=false;recordingFrame=nullptr;
    }
    if(recordingFrame&&!recordingEditor&&!overlayLoadPass_)overlayLoadPass_=createRenderPass(VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,true);
    std::optional<RenderScene> modernScene;
    if (modern) {
        modernScene = scene;
        modernScene->graphics = requested;
        if (!scene.fixedPresentationSettings && overrideLights_) { modernScene->lights = userLights_; }
        const auto size = pixels.lowResolution ? VkExtent2D{pixels.width,pixels.height} :
            (split||nativeAspect) ? VkExtent2D{std::max(1U,static_cast<unsigned>((nativeAspect?pixelViewport(pixels,extent_.width,extent_.height):replacementPanel).width)),
                               std::max(1U,static_cast<unsigned>((nativeAspect?pixelViewport(pixels,extent_.width,extent_.height):replacementPanel).height))} : extent_;
        prepareAdvanced(*modernScene,size);
    }

    const auto recordStart=std::chrono::steady_clock::now();
    timings_.submittedDraws=timings_.instances=0;
    timings_.submittedTriangles=0;
    timings_.spriteDraws=timings_.spriteInstances=timings_.spriteCulled=0;
    vkCheck(vkResetCommandBuffer(command_, 0), "Resetting frame command buffer");
    VkCommandBufferBeginInfo begin{};
    begin.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    vkCheck(vkBeginCommandBuffer(command_, &begin), "Recording frame");
    if (timestamps_) {
        vkCmdResetQueryPool(command_, timestamps_, 0, 2);
        vkCmdWriteTimestamp(command_, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, timestamps_, 0);
    }
    recordTextureUpdates();
    if (modern) { recordAdvanced(*modernScene); }
    else if (offscreen) { recordLowResolution(scene); }
    beginPass(crt||hdr?displayPass_:renderPass_, crt||hdr?displayFramebuffer_:image.framebuffer, extent_, showSource || offscreen ? Vec3{0.004F, 0.006F, 0.01F} : scene.clearColor);
    if (showSource) {
        const auto& video = *scene.sourceView;
        const auto texture = textures_.find(video.texture);
        if (texture != textures_.end()) {
            drawScreenImage(texture->second.descriptors[0], video.width, video.height, sourcePanel, unormSurface());
        }
    }
    if (modern) {
        if (!split) { replacementPanel = pixelViewport(pixels,extent_.width,extent_.height); }
        compositeAdvanced(replacementPanel);
        RenderScene foreground;
        foreground.camera = scene.camera;
        foreground.pixels = scene.pixels;
        for (const auto& sprite : scene.sprites) {
            if (sprite.space == SpriteSpace::screen) { foreground.sprites.push_back(sprite); }
        }
        const auto screenClip = screenProjection(scene.pixels,replacementPanel,extent_.width,extent_.height);
        setViewport(extent_);
        drawSprites(foreground,{},screenClip,replacementPanel);
    } else if (offscreen) {
        if (!split) { replacementPanel = pixelViewport(pixels, extent_.width, extent_.height); }
        drawScreenImage(lowResolutionColor_.descriptors[0], pixels.width, pixels.height, replacementPanel, false);
    } else if (!showSource) { drawScene(scene, extent_, pixelViewport(pixels, extent_.width, extent_.height)); }
    if(uiContext.gradedVideoPass&&!interface_->fallback())drawGradedVideo(*scene.cinematic);
    const bool editorIncluded=!(capture && scene.captureSceneOnly);
    const bool all=crt&&display.policy==CrtPolicy::entirePresentation;
    const bool hudAfter=crt&&display.policy==CrtPolicy::game;
    if(!hudAfter&&interface_->data()->CmdListsCount)ImGui_ImplVulkan_RenderDrawData(interface_->data(),command_);
    if(all&&editorIncluded)ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(),command_);
    if(crt) {
        vkCmdEndRenderPass(command_);
        sampleTarget(displayColor_.image);
        beginPass(hdr?displayPass_:renderPass_,hdr?outputFramebuffer_:image.framebuffer,extent_,{});
        const auto content=showSource?sourcePanel:pixelViewport(pixels,extent_.width,extent_.height);
        drawDisplay(display,showSource?scene.sourceView->height:pixels.height,content);
        if(hudAfter&&interface_->data()->CmdListsCount)ImGui_ImplVulkan_RenderDrawData(interface_->data(),command_);
    }
    const auto recordBarrier=[&] {
        const VkMemoryBarrier ready{VK_STRUCTURE_TYPE_MEMORY_BARRIER,nullptr,
            VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT|VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT|VK_ACCESS_TRANSFER_READ_BIT,
            VK_ACCESS_COLOR_ATTACHMENT_READ_BIT|VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT|VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT};
        vkCmdPipelineBarrier(command_,VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT|VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT|VK_PIPELINE_STAGE_TRANSFER_BIT,
            VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT|VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT,0,1,&ready,0,nullptr,0,nullptr);
    };
    if(!hdr&&recordingFrame&&!recordingEditor) {
        vkCmdEndRenderPass(command_);recordCapture(image.image,*recordingFrame->buffer,true);
        recordBarrier();
        beginPass(overlayLoadPass_,image.framebuffer,extent_,{});
    }
    auto &composition=crt?outputColor_:displayColor_;
    const bool preHdrCopy=hdr&&recordingFrame&&!recordingEditor&&editorIncluded&&!all;
    if(preHdrCopy) {
        // Convert the game/HUD to the actual output format, capture it, then append
        // editor text to the linear composition. Both remain visible in one presentation.
        vkCmdEndRenderPass(command_);sampleTarget(composition.image);
        beginPass(renderPass_,image.framebuffer,extent_,{});
        drawDisplay({},pixels.height,{0,0,float(extent_.width),float(extent_.height)},composition.descriptors[1],true);
        vkCmdEndRenderPass(command_);recordCapture(image.image,*recordingFrame->buffer);recordBarrier();
        resumeTarget(composition.image);
        if(!outputLoadPass_)outputLoadPass_=createRenderPass(VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,true);
        beginPass(outputLoadPass_,crt?outputFramebuffer_:displayFramebuffer_,extent_,{});
    }
    if(!all&&editorIncluded)ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(),command_);
    vkCmdEndRenderPass(command_);
    if(hdr) {
        sampleTarget(composition.image);beginPass(renderPass_,image.framebuffer,extent_,{});
        drawDisplay({},pixels.height,{0,0,float(extent_.width),float(extent_.height)},composition.descriptors[1],true);
        vkCmdEndRenderPass(command_);
        if(recordingFrame&&!preHdrCopy)recordCapture(image.image,*recordingFrame->buffer);
    } else if(recordingFrame&&recordingEditor)recordCapture(image.image,*recordingFrame->buffer);
    if (capture) { recordCapture(image.image); }
    if (timestamps_) { vkCmdWriteTimestamp(command_, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, timestamps_, 1); }
    vkCheck(vkEndCommandBuffer(command_), "Finishing frame recording");
    timings_.recording=elapsed(recordStart);
    timings_.artDirection=artMs;
    timings_.fenceWait=waitMs;timings_.acquire=acquireMs;

    const VkPipelineStageFlags waitStage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    VkSubmitInfo submit{};
    submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submit.waitSemaphoreCount = 1;
    submit.pWaitSemaphores = &imageAvailable_;
    submit.pWaitDstStageMask = &waitStage;
    submit.commandBufferCount = 1;
    submit.pCommandBuffers = &command_;
    submit.signalSemaphoreCount = 1;
    submit.pSignalSemaphores = &image.rendered;
    vkCheck(vkResetFences(device_, 1, &frameDone_), "Resetting frame fence");
    const auto submitStart=std::chrono::steady_clock::now();
    vkCheck(vkQueueSubmit(queue_, 1, &submit, frameDone_), "Submitting Vulkan frame");
    if(!startupSubmitted_) {startup::timeline().mark("first frame submission");startupSubmitted_=true;}
    timings_.submission=elapsed(submitStart);
    frameSubmitted_ = true;

    VkPresentInfoKHR present{};
    present.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
    present.waitSemaphoreCount = 1;
    present.pWaitSemaphores = &image.rendered;
    present.swapchainCount = 1;
    present.pSwapchains = &swapchain_;
    present.pImageIndices = &imageIndex;
    const auto presentStart=std::chrono::steady_clock::now();
    const auto result = vkQueuePresentKHR(queue_, &present);
    timings_.presentation=elapsed(presentStart);
    interface_->timings(timings_,inputScene.ui?uiMs:0);
    if(uiContext.gradedVideoPass&&!interface_->fallback())timings_.uiDraws+=scene.cinematic->fadeBlack>0?3:2;
    if (validationError_.load()) { throw std::runtime_error("Vulkan validation reported an error"); }
    if (result == VK_ERROR_OUT_OF_DATE_KHR) { if(recordingFrame)recordingFrame->pending=false;resize(); return false; }
    if (result == VK_SUBOPTIMAL_KHR) { resize(); }
    else { vkCheck(result, "Presenting Vulkan frame"); }
    ++recordingPublication_;
    if(recordingFrame){recordingFrame->presented=true;recordingFrame->time=recording::Clock::now();recordingFrame->publication=recordingPublication_;}
    if(!startupPresented_) {
        startup::timeline().mark("first present API return");startupPresented_=true;notePipelineCache();
    }
    if (capture) { finishCapture(*capture); }
    performance_.rendered(timings_,elapsed(frameStart));
    return true;
}

ResourceStatistics VulkanRenderer::resourceStatistics()const noexcept {
    auto out=resources_;out.meshes=unsigned(meshes_.size());out.textures=unsigned(textures_.size());
    for(auto &[id,m]:meshes_){(void)id;out.meshBytes+=m.data->size;}
    for(auto &[id,t]:textures_){(void)id;out.textureBytes+=t.image.bytes;}
    return out;
}

void VulkanRenderer::beginPass(VkRenderPass renderPass, VkFramebuffer framebuffer, VkExtent2D extent, Vec3 color) const {
    const bool encode = unormSurface();
    const auto toAttachment = [encode](float channel) {
        if (!encode) { return channel; }
        return channel < 0.0031308F ? channel * 12.92F : 1.055F * std::pow(channel, 1.0F / 2.4F) - 0.055F;
    };
    VkClearValue clear[2]{};
    clear[0].color = {{toAttachment(color.x), toAttachment(color.y), toAttachment(color.z), 1}};
    clear[1].depthStencil = {1, 0};
    VkRenderPassBeginInfo info{};
    info.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    info.renderPass = renderPass;
    info.framebuffer = framebuffer;
    info.renderArea.extent = extent;
    info.clearValueCount = 2;
    info.pClearValues = clear;
    vkCmdBeginRenderPass(command_, &info, VK_SUBPASS_CONTENTS_INLINE);
}

void VulkanRenderer::readGpuTime() {
    if (!timestamps_ || !frameSubmitted_) { return; }
    std::uint64_t times[2]{};
    const auto result = vkGetQueryPoolResults(device_, timestamps_, 0, 2, sizeof(times), times, sizeof(times[0]), VK_QUERY_RESULT_64_BIT);
    if (result == VK_NOT_READY) { return; }
    vkCheck(result, "Reading frame timestamp queries");
    const auto mask = timestampBits_ < 64 ? (std::uint64_t{1} << timestampBits_) - 1 : UINT64_MAX;
    gpuTimeMs_ = static_cast<double>((times[1] - times[0]) & mask) * timestampPeriod_ / 1'000'000.0;
    timings_.frame = gpuTimeMs_;
}

}  // namespace mrr
