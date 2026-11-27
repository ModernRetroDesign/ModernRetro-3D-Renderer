#pragma once

#include <ModernRetro3dRenderer/Renderer.hpp>
#include <ModernRetro3dRenderer/PipelineCache.hpp>
#include <ModernRetro3dRenderer/Recording.hpp>
#include "../application/PerformanceWorkspace.hpp"

#include <volk.h>

#include <atomic>
#include <memory>
#include <map>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>

struct SDL_Window;

namespace mrr {
class UICompositor;
namespace ui {class Shell;}

void vkCheck(VkResult result, const char* operation);

struct RendererOptions {
    std::filesystem::path cacheDirectory;
    bool persistentCache = true;
    bool requestValidation = false; // Explicit diagnostic request, independent of compiler debug information.
    OutputSettings output;
    bool observeColorReadback{};
    bool loadOutputPreferences{};
    bool applicationInterface{}; // Normal desktop UI; explicit off for independent acceptance fixtures.
    std::filesystem::path uiPreferenceDirectory;
};
std::unique_ptr<IRenderer> makeVulkanRenderer(SDL_Window& window, RendererOptions options = {});
std::vector<char*> rendererArguments(int &argc,char **argv,RendererOptions &);

// SDL owns the window and loader reference and outlives this renderer.
class VulkanRenderer final : public IRenderer {
public:
    explicit VulkanRenderer(SDL_Window& window, RendererOptions options = {});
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
    std::uint64_t texturePreview(TextureId id,SpriteFilter filter) const noexcept override;
    std::optional<double> gpuFrameMilliseconds() const noexcept override { return gpuTimeMs_; }
    std::string_view deviceName() const noexcept override { return deviceName_; }
    bool validationEnabled() const noexcept override { return validation_; }
    GraphicsCapabilities graphicsCapabilities() const noexcept override { return capabilities_; }
    RenderTimings renderTimings() const noexcept override { return timings_; }
    ResourceStatistics resourceStatistics() const noexcept override;
    PipelineCacheStatistics pipelineCacheStatistics() const override { return cacheStatistics_; }
    void clearPipelineCache() override { cacheClearPending_=true; }
    void observePerformance(const PerformanceFrame &f) override { performance_.frame=f; }
    void instanceBatching(bool enabled) override { instanceBatching_=enabled; }
    bool reloadShaders() override;
    void graphicsControls(const RenderScene& scene) override { inspectGraphics(scene);inspectDisplay(scene); }
    bool displayControls(DisplaySettings &) override;
    void recordTo(std::weak_ptr<recording::Session> sink) override { recordingSink_=std::move(sink); }
    void showRecordingControls() override { recordingPanelVisible_=true; }
    std::string presentationPreferences() const override;
    void restorePresentationPreferences(std::string_view) override;
    DisplayOutputCapabilities displayOutputCapabilities() const override { return displayOutput_; }
    std::shared_ptr<const scene_capture::Texture> captureTexture(TextureId) const override;
    std::shared_ptr<const MeshData> captureMesh(MeshId) const override;
    RenderScene presentationSnapshot(const RenderScene&) const override;
    std::array<unsigned,2> presentationSize() const noexcept override { return {extent_.width,extent_.height}; }

private:
    struct SwapImage {
        VkImage image{};
        VkImageView colorView{};
        VkFramebuffer framebuffer{};
        VkSemaphore rendered{};
    };
    struct GpuImage { VkImage image{}; VkDeviceMemory memory{}; VkImageView view{}; VkDeviceSize bytes{}; unsigned mipLevels=1; };
    struct HostBuffer;
    struct SpriteTexture {
        GpuImage image;
        std::array<VkDescriptorSet, 2> descriptors{};
        VkDescriptorSet preview{};
        VkDescriptorSet previewLinear{};
        VkExtent2D size{};
        std::unique_ptr<HostBuffer> staging;
        std::vector<std::byte> pending;
        bool dirty{};
        std::shared_ptr<const scene_capture::Texture> capture;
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
        std::vector<std::optional<Bounds>> jointBounds;
    };

    void createInstance();
    void selectDevice();
    void createDevice();
    VkRenderPass createRenderPass(VkImageLayout colorFinal,bool load=false);
    void createPipeline();
    void prepareShaderSnapshot();
    std::span<const std::uint32_t> shaderWords(std::string_view) const;
    void initializePipelineCache();
    void savePipelineCache() noexcept;
    void serviceCacheClear();
    void notePipelineCache();
    void createSpriteResources();
    void createSpritePipelines();
    void destroySpriteResources() noexcept;
    VkPipeline makePipeline(VkPipelineLayout layout, std::span<const VkPipelineShaderStageCreateInfo> stages,
        const VkPipelineVertexInputStateCreateInfo& vertexInput, bool testDepth, bool writeDepth, bool blend,
        VkRenderPass pass = {}, unsigned colorCount = 1, bool overwriteAuxiliary = false);
    TextureId uploadTexture(const RgbaImage&, VkFormat);
    struct Advanced;
    std::shared_ptr<Advanced> advanced_;
    GraphicsCapabilities capabilities_;
    RenderTimings timings_;
    ResourceStatistics resources_;
    PerformanceWorkspace performance_;
    std::unique_ptr<UICompositor> interface_;
    bool instanceBatching_=true;
    GraphicsSettings userGraphics_ = graphicsPreset(Quality::high);
    int graphicsOverride_{};
    bool graphicsPanel_ = true;
    bool advancedActive_{};
    bool overrideLights_{};
    std::vector<Light> userLights_;
    void inspectGraphics(const RenderScene&);
    void inspectDisplay(const RenderScene&);
    void observeDisplayOutput();
    void loadOutputPreferences();
    void saveOutputPreferences();
    DisplayOutputCapabilities displayOutput_;
    OutputSettings pendingOutput_;
    std::string outputPreferenceMessage_;
    void prepareDisplay();
    void drawDisplay(const DisplaySettings &,unsigned logicalHeight,Viewport content,VkDescriptorSet source={},bool output=false);
    void prepareOutputTarget();
    void sampleTarget(GpuImage &);
    void resumeTarget(GpuImage &);
    SpriteTexture outputColor_;
    GpuImage outputDepth_;
    VkFramebuffer outputFramebuffer_{};
    VkExtent2D outputSize_{};
    VkRenderPass outputLoadPass_{};
    std::size_t capturePixelBytes() const { return surfaceFormat_.format==VK_FORMAT_R16G16B16A16_SFLOAT?8:4; }
    std::unique_ptr<std::array<std::uint8_t,65536>> scRgbReadbackLookup_;
    void destroyDisplay() noexcept;
    SpriteTexture displayColor_;
    GpuImage displayDepth_;
    VkFramebuffer displayFramebuffer_{};
    VkExtent2D displaySize_{};
    VkRenderPass displayPass_{};
    VkPipelineLayout displayLayout_{};
    VkPipeline displayPipeline_{};
    DisplaySettings userDisplay_;
    bool displayOverride_{},displayPerTarget_=true;
    std::string displayContext_,displayMessage_;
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
    VkImageView makeImageView(VkImage image, VkFormat format, VkImageAspectFlags aspect,unsigned mipLevels=1) const;
    void makeImage(GpuImage& target, VkExtent2D size, VkFormat format, VkImageUsageFlags usage, VkImageAspectFlags aspect,unsigned mipLevels=1);
    void destroyImage(GpuImage& image) noexcept;
    std::unique_ptr<HostBuffer> makeHostBuffer(VkDeviceSize size, VkBufferUsageFlags usage) const;
    void bindSpriteImage(SpriteTexture& texture);
    void destroySpriteTexture(SpriteTexture& texture) noexcept;
    void updateLowResolutionTarget(VkExtent2D size);
    void destroyLowResolutionTarget() noexcept;
    void recordLowResolution(const RenderScene& scene);
    void drawScreenImage(VkDescriptorSet descriptor, unsigned width, unsigned height, Viewport viewport, bool encode);
    void prepareVideoGrade(const ColorGrade &);
    void drawGradedVideo(const VideoPresentation &);
    void recordTextureUpdates();
    void beginPass(VkRenderPass pass, VkFramebuffer framebuffer, VkExtent2D extent, Vec3 clear) const;
    void recordCapture(VkImage image);
    void recordCapture(VkImage image,HostBuffer&,bool resumeColor=false);
    void readCapture(HostBuffer &,VkExtent2D,RgbaImage &);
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
    struct RecordingReadback {
        std::unique_ptr<HostBuffer> buffer;
        std::weak_ptr<recording::Session> sink;
        VkExtent2D extent{};
        recording::Clock::time_point time;
        std::uint64_t publication{};
        bool pending{},presented{};
    };
    std::array<RecordingReadback,2> recordingReadbacks_;
    unsigned recordingSlot_{};
    std::uint64_t recordingPublication_{};
    std::weak_ptr<recording::Session> recordingSink_;
    std::shared_ptr<recording::Session> recordingOwned_;
    VkRenderPass overlayLoadPass_{};
    bool recordingPanelVisible_{},recordingIncludeEditor_{},recordingAudio_=true;
    int recordingRate_{},recordingSeconds_=30,recordingMiB_=1024;
    char recordingFolder_[1024]="out/recordings";
    std::string recordingMessage_;
    std::string recordingReference_;
    void recordingPanel(const RenderScene &);
    RecordingReadback *prepareRecordingFrame();
    void finishRecordingFrames() noexcept;

    VkRenderPass renderPass_{};
    VkPipelineLayout pipelineLayout_{};
    VkPipeline pipeline_{};
    VkPipelineCache pipelineCache_{};
    RendererOptions options_;
    PipelineCacheStatistics cacheStatistics_;
    render_cache::Identity cacheIdentity_;
    std::unique_ptr<render_cache::Store> cacheStore_;
    std::map<std::string,std::vector<std::uint32_t>,std::less<>> shaderSnapshot_;
    bool cacheClearPending_{}, cacheWriteSuppressed_{};
    bool startupSubmitted_{}, startupPresented_{};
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
    VkDescriptorSetLayout videoGradeSetLayout_{};
    VkDescriptorPool videoGradePool_{};
    VkDescriptorSet videoGradeSet_{};
    VkPipelineLayout videoGradeLayout_{};
    VkPipeline videoGradePipeline_{};
    std::unique_ptr<HostBuffer> videoGradeBuffer_;
    std::unordered_map<TextureId, SpriteTexture> textures_;
    TextureId nextTexture_ = 1;
    TextureId whiteTexture_{};
    TextureId contactTexture_{};
    std::vector<std::pair<float, const SpriteInstance*>> transparentSprites_;
    std::vector<const SpriteInstance*> screenSprites_;
    VkPipeline boundSpritePipeline_{};
    VkDescriptorSet boundSpriteDescriptor_{};

    VkRenderPass lowResolutionPass_{};
    SpriteTexture lowResolutionColor_;
    GpuImage lowResolutionDepth_;
    VkFramebuffer lowResolutionFramebuffer_{};
    VkExtent2D lowResolutionSize_{};

    bool overlayContext_{}, overlaySdl_{}, overlayVulkan_{};
    std::unique_ptr<ui::Shell> applicationUi_;
};

}  // namespace mrr
