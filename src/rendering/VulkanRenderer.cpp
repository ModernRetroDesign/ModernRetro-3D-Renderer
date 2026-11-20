#include "VulkanRenderer.hpp"

#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>
#include <backends/imgui_impl_sdl3.h>
#include <backends/imgui_impl_vulkan.h>
#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <stdexcept>

namespace mrr {
namespace {

constexpr const char* validationLayer = "VK_LAYER_KHRONOS_validation";
constexpr const char* swapchainExtension = VK_KHR_SWAPCHAIN_EXTENSION_NAME;

bool supportsExtension(const std::vector<VkExtensionProperties>& extensions, const char* name) {
    return std::ranges::any_of(extensions, [=](const auto& e) { return std::strcmp(e.extensionName, name) == 0; });
}

void imguiResult(VkResult result) { vkCheck(result, "Dear ImGui Vulkan backend"); }

}  // namespace

void vkCheck(VkResult result, const char* operation) {
    if (result != VK_SUCCESS) {
        throw std::runtime_error(std::string(operation) + " failed (VkResult " + std::to_string(result) + ")");
    }
}

std::unique_ptr<IRenderer> makeVulkanRenderer(SDL_Window& window) {
    auto renderer = std::make_unique<VulkanRenderer>(window);
    renderer->initialize();
    return renderer;
}

void VulkanRenderer::initialize() {
    createInstance();
    if (!SDL_Vulkan_CreateSurface(&window_, instance_, nullptr, &surface_)) {
        throw std::runtime_error(std::string("SDL could not create a Vulkan surface: ") + SDL_GetError());
    }
    selectDevice();
    createDevice();
    VkPipelineCacheCreateInfo cache{VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO};
    vkCheck(vkCreatePipelineCache(device_,&cache,nullptr,&pipelineCache_),"Creating shared pipeline cache");
    renderPass_ = createRenderPass(VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
    createSpriteResources();
    createPipeline();
    createSpritePipelines();
    createGeometry();
    if (!rebuildSwapchain()) { throw std::runtime_error("The initial window has no drawable area"); }
    createOverlay();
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
    if (capabilities_.hdr && capabilities_.sampledDepth) { createAdvanced(); }
}

VulkanRenderer::~VulkanRenderer() {
    if (device_) { vkDeviceWaitIdle(device_); }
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
    VkDebugUtilsMessengerCreateInfoEXT debug{};
    debug.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT;
#ifdef MRR_DEBUG_BUILD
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
#endif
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
    info.DescriptorPoolSize = IMGUI_IMPL_VULKAN_MINIMUM_IMAGE_SAMPLER_POOL_SIZE + 32;
    info.CheckVkResultFn = imguiResult;
    // The backend installs its state before allocating any Vulkan resources.
    overlayVulkan_ = true;
    if (!ImGui_ImplVulkan_Init(&info)) { throw std::runtime_error("ImGui Vulkan initialization failed"); }
    if (!ImGui_ImplVulkan_CreateFontsTexture()) { throw std::runtime_error("ImGui font upload failed"); }
}

bool VulkanRenderer::render(const RenderScene& scene, const Overlay& drawOverlay, RgbaImage* capture) {
    if (resizePending_ && !rebuildSwapchain()) { return false; }
    vkCheck(vkWaitForFences(device_, 1, &frameDone_, VK_TRUE, UINT64_MAX), "Waiting for previous frame");
    readGpuTime();
    readAdvancedTimings();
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
    const bool offscreen = split || (!showSource && pixels.lowResolution);
    GraphicsSettings requested = graphicsOverride_ == 1 ? userGraphics_ : scene.graphics;
    if (graphicsOverride_ == 2) { requested.enabled = false; }
    const bool modern = advanced_ && requested.enabled && (!showSource || split) &&
        constrainGraphics(requested,capabilities_).enabled;
    advancedActive_=modern;
    if (!modern) {
        const auto frame=timings_.frame;
        timings_={};
        timings_.frame=frame;
    }
    if (offscreen && !modern) {
        const auto target = split && !pixels.lowResolution ?
            VkExtent2D{static_cast<unsigned>(replacementPanel.width), static_cast<unsigned>(replacementPanel.height)}
            : VkExtent2D{pixels.width, pixels.height};
        updateLowResolutionTarget(target);
    }
    if (capture) {
        if (!captureSupported_) { throw std::runtime_error("The Vulkan surface does not support GPU readback"); }
        const auto size = static_cast<VkDeviceSize>(extent_.width) * extent_.height * 4;
        if (!readback_ || readback_->size != size) { readback_ = makeHostBuffer(size, VK_BUFFER_USAGE_TRANSFER_DST_BIT); }
    }
    std::uint32_t imageIndex = 0;
    const auto acquire = vkAcquireNextImageKHR(device_, swapchain_, UINT64_MAX, imageAvailable_, {}, &imageIndex);
    if (acquire == VK_ERROR_OUT_OF_DATE_KHR) { resize(); return false; }
    if (acquire == VK_SUBOPTIMAL_KHR) { resize(); }
    else { vkCheck(acquire, "Acquiring swapchain image"); }
    const auto& image = swapImages_[imageIndex];

    ImGui_ImplVulkan_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();
    if (drawOverlay) { drawOverlay(); }
    ImGui::Render();
    std::optional<RenderScene> modernScene;
    if (modern) {
        modernScene = scene;
        modernScene->graphics = requested;
        if (overrideLights_) { modernScene->lights = userLights_; }
        const auto size = pixels.lowResolution ? VkExtent2D{pixels.width,pixels.height} :
            split ? VkExtent2D{std::max(1U,static_cast<unsigned>(replacementPanel.width)),
                               std::max(1U,static_cast<unsigned>(replacementPanel.height))} : extent_;
        prepareAdvanced(*modernScene,size);
    }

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
    beginPass(renderPass_, image.framebuffer, extent_, showSource || offscreen ? Vec3{0.004F, 0.006F, 0.01F} : scene.clearColor);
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
    if (!(capture && scene.captureSceneOnly)) { ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), command_); }
    vkCmdEndRenderPass(command_);
    if (capture) { recordCapture(image.image); }
    if (timestamps_) { vkCmdWriteTimestamp(command_, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, timestamps_, 1); }
    vkCheck(vkEndCommandBuffer(command_), "Finishing frame recording");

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
    vkCheck(vkQueueSubmit(queue_, 1, &submit, frameDone_), "Submitting Vulkan frame");
    frameSubmitted_ = true;

    VkPresentInfoKHR present{};
    present.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
    present.waitSemaphoreCount = 1;
    present.pWaitSemaphores = &image.rendered;
    present.swapchainCount = 1;
    present.pSwapchains = &swapchain_;
    present.pImageIndices = &imageIndex;
    const auto result = vkQueuePresentKHR(queue_, &present);
    if (validationError_.load()) { throw std::runtime_error("Vulkan validation reported an error"); }
    if (result == VK_ERROR_OUT_OF_DATE_KHR) { resize(); return false; }
    if (result == VK_SUBOPTIMAL_KHR) { resize(); }
    else { vkCheck(result, "Presenting Vulkan frame"); }
    if (capture) { finishCapture(*capture); }
    return true;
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
