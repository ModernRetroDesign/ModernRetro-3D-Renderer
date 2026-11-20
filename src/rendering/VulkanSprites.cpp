#include "VulkanRenderer.hpp"

#include <backends/imgui_impl_vulkan.h>

#include <algorithm>
#include <cstring>
#include <stdexcept>

namespace mrr {
namespace {
constexpr std::uint32_t atlasLimit = 32;
constexpr VkFormat spriteFormat = VK_FORMAT_R8G8B8A8_SRGB;

void transition(VkCommandBuffer command, VkImage image, VkImageLayout from, VkImageLayout to,
                VkPipelineStageFlags srcStage, VkPipelineStageFlags dstStage,
                VkAccessFlags srcAccess, VkAccessFlags dstAccess) {
    VkImageMemoryBarrier barrier{};
    barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    barrier.srcAccessMask = srcAccess;
    barrier.dstAccessMask = dstAccess;
    barrier.oldLayout = from;
    barrier.newLayout = to;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image = image;
    barrier.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    vkCmdPipelineBarrier(command, srcStage, dstStage, 0, 0, nullptr, 0, nullptr, 1, &barrier);
}

struct SpritePush {
    Matrix clip;
    std::array<float, 4> uv, tint, options;
};
static_assert(sizeof(SpritePush) == 112);
}  // namespace

void VulkanRenderer::createSpriteResources() {
    const VkDescriptorSetLayoutBinding binding{0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr};
    VkDescriptorSetLayoutCreateInfo layout{};
    layout.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    layout.bindingCount = 1;
    layout.pBindings = &binding;
    vkCheck(vkCreateDescriptorSetLayout(device_, &layout, nullptr, &spriteSetLayout_), "Creating sprite descriptor layout");
    const VkDescriptorPoolSize capacity{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 2 * (atlasLimit + 1)};
    VkDescriptorPoolCreateInfo pool{};
    pool.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    pool.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
    pool.maxSets = capacity.descriptorCount;
    pool.poolSizeCount = 1;
    pool.pPoolSizes = &capacity;
    vkCheck(vkCreateDescriptorPool(device_, &pool, nullptr, &spritePool_), "Creating sprite descriptor pool");

    for (unsigned i = 0; i < samplers_.size(); ++i) {
        VkSamplerCreateInfo info{};
        info.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
        info.magFilter = info.minFilter = i == 0 ? VK_FILTER_NEAREST : VK_FILTER_LINEAR;
        info.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
        info.addressModeU = info.addressModeV = info.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        vkCheck(vkCreateSampler(device_, &info, nullptr, &samplers_[i]), "Creating sprite sampler");
    }
}

void VulkanRenderer::destroySpriteResources() noexcept {
    destroyLowResolutionTarget();
    for (auto& [id, texture] : textures_) { destroySpriteTexture(texture); }
    textures_.clear();
    for (const auto pipeline : spritePipelines_) { vkDestroyPipeline(device_, pipeline, nullptr); }
    vkDestroyPipelineLayout(device_, spriteLayout_, nullptr);
    for (const auto sampler : samplers_) { vkDestroySampler(device_, sampler, nullptr); }
    vkDestroyDescriptorPool(device_, spritePool_, nullptr);
    vkDestroyDescriptorSetLayout(device_, spriteSetLayout_, nullptr);
    vkDestroyRenderPass(device_, lowResolutionPass_, nullptr);
}

VulkanRenderer::HostBuffer::~HostBuffer() {
    if (mapped) { vkUnmapMemory(device, memory); }
    vkDestroyBuffer(device, buffer, nullptr);
    vkFreeMemory(device, memory, nullptr);
}

std::unique_ptr<VulkanRenderer::HostBuffer> VulkanRenderer::makeHostBuffer(VkDeviceSize size, VkBufferUsageFlags usage) const {
    auto host = std::make_unique<HostBuffer>(device_);
    host->size = size;
    VkBufferCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    info.size = size;
    info.usage = usage;
    info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    vkCheck(vkCreateBuffer(device_, &info, nullptr, &host->buffer), "Creating host transfer buffer");
    VkMemoryRequirements requirements{};
    vkGetBufferMemoryRequirements(device_, host->buffer, &requirements);
    const auto index = memoryType(requirements.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT, VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    VkMemoryAllocateInfo memory{};
    memory.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    memory.allocationSize = requirements.size;
    memory.memoryTypeIndex = index;
    vkCheck(vkAllocateMemory(device_, &memory, nullptr, &host->memory), "Allocating host transfer buffer");
    vkCheck(vkBindBufferMemory(device_, host->buffer, host->memory, 0), "Binding host transfer buffer");
    vkCheck(vkMapMemory(device_, host->memory, 0, VK_WHOLE_SIZE, 0, &host->mapped), "Mapping host transfer buffer");
    host->coherent = (memoryProperties_.memoryTypes[index].propertyFlags & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT) != 0;
    return host;
}

void VulkanRenderer::makeImage(GpuImage& target, VkExtent2D size, VkFormat format,
                               VkImageUsageFlags usage, VkImageAspectFlags aspect) {
    VkImageCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    info.imageType = VK_IMAGE_TYPE_2D;
    info.format = format;
    info.extent = {size.width, size.height, 1};
    info.mipLevels = info.arrayLayers = 1;
    info.samples = VK_SAMPLE_COUNT_1_BIT;
    info.tiling = VK_IMAGE_TILING_OPTIMAL;
    info.usage = usage;
    info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    vkCheck(vkCreateImage(device_, &info, nullptr, &target.image), "Creating image");
    VkMemoryRequirements requirements{};
    vkGetImageMemoryRequirements(device_, target.image, &requirements);
    target.bytes = requirements.size;
    VkMemoryAllocateInfo memory{};
    memory.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    memory.allocationSize = requirements.size;
    memory.memoryTypeIndex = memoryType(requirements.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    vkCheck(vkAllocateMemory(device_, &memory, nullptr, &target.memory), "Allocating image");
    vkCheck(vkBindImageMemory(device_, target.image, target.memory, 0), "Binding image");
    target.view = makeImageView(target.image, format, aspect);
}

void VulkanRenderer::destroyImage(GpuImage& image) noexcept {
    vkDestroyImageView(device_, image.view, nullptr);
    vkDestroyImage(device_, image.image, nullptr);
    vkFreeMemory(device_, image.memory, nullptr);
    image = {};
}

void VulkanRenderer::bindSpriteImage(SpriteTexture& texture) {
    const VkDescriptorSetLayout layouts[]{spriteSetLayout_, spriteSetLayout_};
    VkDescriptorSetAllocateInfo allocation{};
    allocation.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocation.descriptorPool = spritePool_;
    allocation.descriptorSetCount = 2;
    allocation.pSetLayouts = layouts;
    vkCheck(vkAllocateDescriptorSets(device_, &allocation, texture.descriptors.data()), "Allocating sprite descriptor sets");
    for (std::size_t i = 0; i < samplers_.size(); ++i) {
        const VkDescriptorImageInfo image{samplers_[i], texture.image.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        VkWriteDescriptorSet write{};
        write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        write.dstSet = texture.descriptors[i];
        write.descriptorCount = 1;
        write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        write.pImageInfo = &image;
        vkUpdateDescriptorSets(device_, 1, &write, 0, nullptr);
    }
}

void VulkanRenderer::destroySpriteTexture(SpriteTexture& texture) noexcept {
    if (texture.preview) { ImGui_ImplVulkan_RemoveTexture(texture.preview); }
    if (texture.descriptors[0]) { vkFreeDescriptorSets(device_, spritePool_, 2, texture.descriptors.data()); }
    destroyImage(texture.image);
    texture = {};
}

TextureId VulkanRenderer::uploadSpriteTexture(const RgbaImage& pixels) {
    return uploadTexture(pixels, spriteFormat);
}
TextureId VulkanRenderer::uploadDataTexture(const RgbaImage& pixels) {
    return uploadTexture(pixels, VK_FORMAT_R8G8B8A8_UNORM);
}
TextureId VulkanRenderer::uploadTexture(const RgbaImage& pixels, VkFormat format) {
    if (pixels.width == 0 || pixels.height == 0 || pixels.width > 4096 || pixels.height > 4096 ||
        pixels.rgba.size() != static_cast<std::size_t>(pixels.width) * pixels.height * 4) {
        throw std::runtime_error("Invalid RGBA sprite texture dimensions or byte count");
    }
    if (textures_.size() == atlasLimit || !nextTexture_) { throw std::runtime_error("Sprite texture cache is full"); }
    vkCheck(vkDeviceWaitIdle(device_), "Waiting to upload sprite atlas");
    const auto id = nextTexture_++;
    auto& texture = textures_.try_emplace(id).first->second;
    try {
        auto staging = makeHostBuffer(pixels.rgba.size(), VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
        std::memcpy(staging->mapped, pixels.rgba.data(), pixels.rgba.size());
        if (!staging->coherent) {
            const VkMappedMemoryRange range{VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE, nullptr, staging->memory, 0, VK_WHOLE_SIZE};
            vkCheck(vkFlushMappedMemoryRanges(device_, 1, &range), "Flushing sprite atlas upload");
        }
        makeImage(texture.image, {pixels.width, pixels.height}, format,
                  VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_COLOR_BIT);
        texture.size = {pixels.width, pixels.height};
        vkCheck(vkResetCommandBuffer(command_, 0), "Resetting upload command buffer");
        VkCommandBufferBeginInfo begin{};
        begin.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
        begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        vkCheck(vkBeginCommandBuffer(command_, &begin), "Recording sprite atlas upload");
        transition(command_, texture.image.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                   VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, VK_ACCESS_TRANSFER_WRITE_BIT);
        VkBufferImageCopy copy{};
        copy.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
        copy.imageExtent = {pixels.width, pixels.height, 1};
        vkCmdCopyBufferToImage(command_, staging->buffer, texture.image.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);
        transition(command_, texture.image.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                   VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT);
        vkCheck(vkEndCommandBuffer(command_), "Finishing sprite atlas upload");
        VkSubmitInfo submit{};
        submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
        submit.commandBufferCount = 1;
        submit.pCommandBuffers = &command_;
        vkCheck(vkQueueSubmit(queue_, 1, &submit, {}), "Submitting sprite atlas upload");
        vkCheck(vkQueueWaitIdle(queue_), "Completing sprite atlas upload");
        bindSpriteImage(texture);
        texture.preview = ImGui_ImplVulkan_AddTexture(samplers_[0], texture.image.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    } catch (...) {
        destroySpriteTexture(texture);
        textures_.erase(id);
        throw;
    }
    return id;
}

bool VulkanRenderer::updateSpriteTexture(TextureId id, std::span<const std::byte> rgba) {
    const auto found = textures_.find(id);
    if (found == textures_.end()) { return false; }
    auto& texture = found->second;
    if (rgba.size() != static_cast<std::size_t>(texture.size.width) * texture.size.height * 4) { return false; }
    texture.pending.assign(rgba.begin(), rgba.end());
    texture.dirty = true;
    return true;
}

void VulkanRenderer::recordTextureUpdates() {
    for (auto& [id, texture] : textures_) {
        if (!texture.dirty) { continue; }
        if (!texture.staging) {
            texture.staging = makeHostBuffer(texture.pending.size(), VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
        }
        const auto& staging = *texture.staging;
        std::memcpy(staging.mapped, texture.pending.data(), texture.pending.size());
        if (!staging.coherent) {
            const VkMappedMemoryRange range{VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE, nullptr, staging.memory, 0, VK_WHOLE_SIZE};
            vkCheck(vkFlushMappedMemoryRanges(device_, 1, &range), "Flushing streaming texture");
        }
        transition(command_, texture.image.image, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                   VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
                   VK_ACCESS_SHADER_READ_BIT, VK_ACCESS_TRANSFER_WRITE_BIT);
        VkBufferImageCopy copy{};
        copy.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
        copy.imageExtent = {texture.size.width, texture.size.height, 1};
        vkCmdCopyBufferToImage(command_, staging.buffer, texture.image.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);
        transition(command_, texture.image.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                   VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                   VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT);
        texture.dirty = false;
    }
}

void VulkanRenderer::releaseSpriteTexture(TextureId id) {
    const auto found = textures_.find(id);
    if (found == textures_.end()) { return; }
    vkCheck(vkDeviceWaitIdle(device_), "Waiting to release sprite atlas");
    destroySpriteTexture(found->second);
    textures_.erase(found);
}

std::uint64_t VulkanRenderer::atlasPreview(TextureId id) const noexcept {
    const auto found = textures_.find(id);
    if (found == textures_.end()) { return 0; }
    return static_cast<std::uint64_t>((ImTextureID)found->second.preview);
}

void VulkanRenderer::updateLowResolutionTarget(VkExtent2D size) {
    if (size.width == lowResolutionSize_.width && size.height == lowResolutionSize_.height) { return; }
    destroyLowResolutionTarget();
    if (!lowResolutionPass_) { lowResolutionPass_ = createRenderPass(VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL); }
    makeImage(lowResolutionColor_.image, size, surfaceFormat_.format,
              VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_COLOR_BIT);
    makeImage(lowResolutionDepth_, size, depthFormat_, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, VK_IMAGE_ASPECT_DEPTH_BIT);
    bindSpriteImage(lowResolutionColor_);
    const VkImageView views[]{lowResolutionColor_.image.view, lowResolutionDepth_.view};
    VkFramebufferCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
    info.renderPass = lowResolutionPass_;
    info.attachmentCount = 2;
    info.pAttachments = views;
    info.width = size.width;
    info.height = size.height;
    info.layers = 1;
    vkCheck(vkCreateFramebuffer(device_, &info, nullptr, &lowResolutionFramebuffer_), "Creating low-resolution framebuffer");
    lowResolutionSize_ = size;
}

void VulkanRenderer::destroyLowResolutionTarget() noexcept {
    vkDestroyFramebuffer(device_, lowResolutionFramebuffer_, nullptr);
    lowResolutionFramebuffer_ = {};
    destroySpriteTexture(lowResolutionColor_);
    destroyImage(lowResolutionDepth_);
    lowResolutionSize_ = {};
}

void VulkanRenderer::recordLowResolution(const RenderScene& scene) {
    beginPass(lowResolutionPass_, lowResolutionFramebuffer_, lowResolutionSize_, scene.clearColor);
    drawScene(scene, lowResolutionSize_, {0, 0, static_cast<float>(lowResolutionSize_.width),
                                        static_cast<float>(lowResolutionSize_.height)});
    vkCmdEndRenderPass(command_);
    transition(command_, lowResolutionColor_.image.image, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
               VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
               VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT);
}

void VulkanRenderer::drawScreenImage(VkDescriptorSet descriptor, unsigned width, unsigned height, Viewport viewport, bool encode) {
    setViewport(extent_);
    boundSpritePipeline_ = {};
    boundSpriteDescriptor_ = {};
    PixelSettings pixels;
    pixels.width = width;
    pixels.height = height;
    const auto matrix = screenProjection(pixels, viewport, extent_.width, extent_.height);
    SpriteInstance quad;
    quad.space = SpriteSpace::screen;
    quad.pivot = {0, 0};
    quad.size = {static_cast<float>(pixels.width), static_cast<float>(pixels.height)};
    drawSprite(quad, multiply(matrix, spriteTransform(spritePlane(quad, {}, false))), descriptor, encode);
}

void VulkanRenderer::drawSprites(const RenderScene& scene, const Matrix& worldClip, const Matrix& screenClip, Viewport screen) {
    boundSpritePipeline_ = {};
    boundSpriteDescriptor_ = {};
    transparentSprites_.clear();
    const auto emit = [&](const SpriteInstance& sprite) {
        const auto texture = textures_.find(sprite.texture);
        if (texture == textures_.end()) { return; }
        const auto& clip = sprite.space == SpriteSpace::world ? worldClip : screenClip;
        const auto plane = spritePlane(sprite, scene.camera, scene.pixels.snapScreenSprites);
        const auto descriptor = texture->second.descriptors[sprite.style.filter == SpriteFilter::linear ? 1 : 0];
        drawSprite(sprite, multiply(clip, spriteTransform(plane)), descriptor, unormSurface());
    };
    const auto forward = cameraBasis(scene.camera).forward;
    for (const auto& sprite : scene.sprites) {
        if (!sprite.visible || sprite.space != SpriteSpace::world) { continue; }
        if (sprite.style.blend == SpriteBlend::cutout) { emit(sprite); }
        else {
            const auto plane = spritePlane(sprite, scene.camera, false);
            const auto center = plane.origin + (plane.right + plane.down) * 0.5F;
            transparentSprites_.emplace_back(dot(center - scene.camera.eye, forward), &sprite);
        }
    }
    std::sort(transparentSprites_.begin(), transparentSprites_.end(), [](const auto& a, const auto& b) {
        return a.first == b.first ? a.second < b.second : a.first > b.first;
    });
    for (const auto& [depth, sprite] : transparentSprites_) { emit(*sprite); }
    const VkRect2D screenClipRect{{static_cast<std::int32_t>(screen.x), static_cast<std::int32_t>(screen.y)},
                                  {static_cast<std::uint32_t>(screen.width), static_cast<std::uint32_t>(screen.height)}};
    vkCmdSetScissor(command_, 0, 1, &screenClipRect);
    for (const auto& sprite : scene.sprites) {
        if (sprite.visible && sprite.space == SpriteSpace::screen) { emit(sprite); }
    }
}

void VulkanRenderer::drawSprite(const SpriteInstance& sprite, const Matrix& clip, VkDescriptorSet descriptor, bool encode) {
    const bool alpha = sprite.style.blend == SpriteBlend::alpha;
    const bool worldDepth = sprite.space == SpriteSpace::world && sprite.style.depthTest;
    const unsigned variant = worldDepth ? 2U * alpha + sprite.style.depthWrite : 4U + alpha;
    const auto pipeline = spritePipelines_[variant];
    if (pipeline != boundSpritePipeline_) {
        vkCmdBindPipeline(command_, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
        boundSpritePipeline_ = pipeline;
    }
    if (descriptor != boundSpriteDescriptor_) {
        vkCmdBindDescriptorSets(command_, VK_PIPELINE_BIND_POINT_GRAPHICS, spriteLayout_, 0, 1, &descriptor, 0, nullptr);
        boundSpriteDescriptor_ = descriptor;
    }
    const auto& uv = sprite.uv;
    const SpritePush push{clip, {uv.u0, uv.v0, uv.u1, uv.v1}, sprite.tint,
                          {sprite.style.alphaCutoff, encode ? 1.0F : 0.0F, 0, 0}};
    vkCmdPushConstants(command_, spriteLayout_, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(push), &push);
    vkCmdDraw(command_, 6, 1, 0, 0);
}

void VulkanRenderer::recordCapture(VkImage image) {
    transition(command_, image, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
               VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
               VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_ACCESS_TRANSFER_READ_BIT);
    VkBufferImageCopy copy{};
    copy.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    copy.imageExtent = {extent_.width, extent_.height, 1};
    vkCmdCopyImageToBuffer(command_, image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, readback_->buffer, 1, &copy);
    transition(command_, image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
               VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, VK_ACCESS_TRANSFER_READ_BIT, 0);
    const VkBufferMemoryBarrier host{VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER, nullptr,
        VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_HOST_READ_BIT, VK_QUEUE_FAMILY_IGNORED, VK_QUEUE_FAMILY_IGNORED,
        readback_->buffer, 0, VK_WHOLE_SIZE};
    vkCmdPipelineBarrier(command_, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_HOST_BIT, 0, 0, nullptr, 1, &host, 0, nullptr);
}

void VulkanRenderer::finishCapture(RgbaImage& result) {
    vkCheck(vkWaitForFences(device_, 1, &frameDone_, VK_TRUE, UINT64_MAX), "Waiting for Vulkan capture");
    if (!readback_->coherent) {
        const VkMappedMemoryRange range{VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE, nullptr, readback_->memory, 0, VK_WHOLE_SIZE};
        vkCheck(vkInvalidateMappedMemoryRanges(device_, 1, &range), "Invalidating Vulkan capture buffer");
    }
    result.width = extent_.width;
    result.height = extent_.height;
    result.rgba.resize(static_cast<std::size_t>(readback_->size));
    std::memcpy(result.rgba.data(), readback_->mapped, result.rgba.size());
    if (surfaceFormat_.format == VK_FORMAT_B8G8R8A8_SRGB || surfaceFormat_.format == VK_FORMAT_B8G8R8A8_UNORM) {
        for (std::size_t i = 0; i < result.rgba.size(); i += 4) { std::swap(result.rgba[i], result.rgba[i + 2]); }
    }
}

}  // namespace mrr
