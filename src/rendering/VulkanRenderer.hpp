#pragma once

#include <ModernRetro3dRenderer/Renderer.hpp>

#include <volk.h>

#include <atomic>
#include <memory>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>

struct SDL_Window;

namespace mrr {

void vkCheck(VkResult result, const char* operation);

std::unique_ptr<IRenderer> makeVulkanRenderer(SDL_Window& window);

// SDL owns the window and loader reference and outlives this renderer.
class VulkanRenderer final : public IRenderer {
public:
    explicit VulkanRenderer(SDL_Window& window) : window_(window) {}
    ~VulkanRenderer() override;
    void initialize();
    void resize() noexcept override { resizePending_ = true; }
    bool render(const RenderScene& scene, const Overlay& drawOverlay, RgbaImage* capture) override;
    TextureId uploadSpriteTexture(const RgbaImage& image) override;
    TextureId uploadDataTexture(const RgbaImage& image) override;
    void releaseSpriteTexture(TextureId id) override;
    bool updateSpriteTexture(TextureId id, std::span<const std::byte> rgba) override;
    MeshId uploadMesh(const MeshData& mesh) override;
    void releaseMesh(MeshId id) override;
    std::uint64_t atlasPreview(TextureId id) const noexcept override;
    std::optional<double> gpuFrameMilliseconds() const noexcept override { return gpuTimeMs_; }
    std::string_view deviceName() const noexcept override { return deviceName_; }
    bool validationEnabled() const noexcept override { return validation_; }
    GraphicsCapabilities graphicsCapabilities() const noexcept override { return capabilities_; }
    RenderTimings renderTimings() const noexcept override { return timings_; }
    bool reloadShaders() override;
    void graphicsControls(const RenderScene& scene) override { inspectGraphics(scene); }

private:
    struct SwapImage {
        VkImage image{};
        VkImageView colorView{};
        VkFramebuffer framebuffer{};
        VkSemaphore rendered{};
    };
    struct GpuImage { VkImage image{}; VkDeviceMemory memory{}; VkImageView view{}; VkDeviceSize bytes{}; };
    struct HostBuffer;
    struct SpriteTexture {
        GpuImage image;
        std::array<VkDescriptorSet, 2> descriptors{};
        VkDescriptorSet preview{};
        VkExtent2D size{};
        std::unique_ptr<HostBuffer> staging;
        std::vector<std::byte> pending;
        bool dirty{};
    };
    struct HostBuffer {
        explicit HostBuffer(VkDevice owner) : device(owner) {}
        ~HostBuffer();
        HostBuffer(const HostBuffer&) = delete;
        HostBuffer& operator=(const HostBuffer&) = delete;
        VkDevice device;
        VkBuffer buffer{};
        VkDeviceMemory memory{};
        VkDeviceSize size{};
        void* mapped{};
        bool coherent{};
    };
    struct GpuMesh {
        std::unique_ptr<HostBuffer> data;
        VkDeviceSize indexOffset;
        std::uint32_t indexCount;
        Bounds bounds;
    };

    void createInstance();
    void selectDevice();
    void createDevice();
    VkRenderPass createRenderPass(VkImageLayout colorFinal);
    void createPipeline();
    void createSpriteResources();
    void createSpritePipelines();
    void destroySpriteResources() noexcept;
    VkPipeline makePipeline(VkPipelineLayout layout, std::span<const VkPipelineShaderStageCreateInfo> stages,
        const VkPipelineVertexInputStateCreateInfo& vertexInput, bool testDepth, bool writeDepth, bool blend,
        VkRenderPass pass = {}, unsigned colorCount = 1);
    TextureId uploadTexture(const RgbaImage&, VkFormat);
    struct Advanced;
    std::shared_ptr<Advanced> advanced_;
    GraphicsCapabilities capabilities_;
    RenderTimings timings_;
    GraphicsSettings userGraphics_ = graphicsPreset(Quality::high);
    int graphicsOverride_{};
    bool graphicsPanel_ = true;
    bool advancedActive_{};
    bool overrideLights_{};
    std::vector<Light> userLights_;
    void inspectGraphics(const RenderScene&);
    void createAdvanced();
    void destroyAdvanced() noexcept;
    void prepareAdvanced(const RenderScene&, VkExtent2D);
    void recordAdvanced(const RenderScene&);
    void compositeAdvanced(Viewport);
    void readAdvancedTimings();
    void reloadAdvanced();
    void createGeometry();
    void createOverlay();
    bool rebuildSwapchain();
    void destroySwapchain() noexcept;
    VkImageView makeImageView(VkImage image, VkFormat format, VkImageAspectFlags aspect) const;
    void makeImage(GpuImage& target, VkExtent2D size, VkFormat format, VkImageUsageFlags usage, VkImageAspectFlags aspect);
    void destroyImage(GpuImage& image) noexcept;
    std::unique_ptr<HostBuffer> makeHostBuffer(VkDeviceSize size, VkBufferUsageFlags usage) const;
    void bindSpriteImage(SpriteTexture& texture);
    void destroySpriteTexture(SpriteTexture& texture) noexcept;
    void updateLowResolutionTarget(VkExtent2D size);
    void destroyLowResolutionTarget() noexcept;
    void recordLowResolution(const RenderScene& scene);
    void drawScreenImage(VkDescriptorSet descriptor, unsigned width, unsigned height, Viewport viewport, bool encode);
    void recordTextureUpdates();
    void beginPass(VkRenderPass pass, VkFramebuffer framebuffer, VkExtent2D extent, Vec3 clear) const;
    void recordCapture(VkImage image);
    void finishCapture(RgbaImage& image);
    void readGpuTime();
    std::uint32_t memoryType(std::uint32_t eligible, VkMemoryPropertyFlags required,
                             VkMemoryPropertyFlags preferred = 0) const;
    void drawScene(const RenderScene& scene, VkExtent2D size, Viewport screen);
    void drawMeshes(const RenderScene& scene, const Matrix& clip) const;
    void drawSprites(const RenderScene& scene, const Matrix& worldClip, const Matrix& screenClip, Viewport screen);
    void drawSprite(const SpriteInstance& sprite, const Matrix& clip, VkDescriptorSet descriptor, bool encode);
    void setViewport(VkExtent2D extent) const;
    bool unormSurface() const noexcept;
    static VKAPI_ATTR VkBool32 VKAPI_CALL onValidation(VkDebugUtilsMessageSeverityFlagBitsEXT severity,
        VkDebugUtilsMessageTypeFlagsEXT type, const VkDebugUtilsMessengerCallbackDataEXT* data, void* userdata);

    SDL_Window& window_;
    VkInstance instance_{};
    VkDebugUtilsMessengerEXT debugMessenger_{};
    VkSurfaceKHR surface_{};
    VkPhysicalDevice physical_{};
    VkDevice device_{};
    std::uint32_t queueFamily_{};
    std::uint32_t timestampBits_{};
    float timestampPeriod_{};
    VkQueue queue_{};
    VkPhysicalDeviceMemoryProperties memoryProperties_{};
    VkSurfaceFormatKHR surfaceFormat_{};
    VkFormat depthFormat_ = VK_FORMAT_UNDEFINED;
    std::string deviceName_;
    bool validation_{};
    std::atomic_bool validationError_{};

    VkSwapchainKHR swapchain_{};
    VkExtent2D extent_{};
    std::vector<SwapImage> swapImages_;
    GpuImage swapDepth_;
    bool resizePending_ = true;
    bool captureSupported_{};
    std::unique_ptr<HostBuffer> readback_;

    VkRenderPass renderPass_{};
    VkPipelineLayout pipelineLayout_{};
    VkPipeline pipeline_{};
    VkPipelineCache pipelineCache_{};
    VkBuffer geometry_{};
    VkDeviceMemory geometryMemory_{};
    VkDeviceSize indexOffset_{};
    std::unordered_map<MeshId, GpuMesh> meshes_;
    MeshId nextMesh_ = 1;
    VkCommandPool commands_{};
    VkCommandBuffer command_{};
    VkFence frameDone_{};
    VkSemaphore imageAvailable_{};
    VkQueryPool timestamps_{};
    bool frameSubmitted_{};
    std::optional<double> gpuTimeMs_;

    VkDescriptorSetLayout spriteSetLayout_{};
    VkDescriptorPool spritePool_{};
    std::array<VkSampler, 2> samplers_{};
    VkPipelineLayout spriteLayout_{};
    std::array<VkPipeline, 6> spritePipelines_{};
    std::unordered_map<TextureId, SpriteTexture> textures_;
    TextureId nextTexture_ = 1;
    TextureId whiteTexture_{};
    TextureId contactTexture_{};
    std::vector<std::pair<float, const SpriteInstance*>> transparentSprites_;
    VkPipeline boundSpritePipeline_{};
    VkDescriptorSet boundSpriteDescriptor_{};

    VkRenderPass lowResolutionPass_{};
    SpriteTexture lowResolutionColor_;
    GpuImage lowResolutionDepth_;
    VkFramebuffer lowResolutionFramebuffer_{};
    VkExtent2D lowResolutionSize_{};

    bool overlayContext_{}, overlaySdl_{}, overlayVulkan_{};
};

}  // namespace mrr
