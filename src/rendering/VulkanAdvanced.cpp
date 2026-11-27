// SPDX-License-Identifier: MIT
#include "VulkanRenderer.hpp"
#include <ModernRetro3dRenderer/Character.hpp>
#include <ModernRetro3dRenderer/Startup.hpp>
#include "advanced_frag.hpp"
#include "advanced_vert.hpp"
#include "post_frag.hpp"
#include "post_vert.hpp"
#include "shadow_frag.hpp"
#include "shadow_vert.hpp"
#include "sky_frag.hpp"
#include <SDL3/SDL.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <fstream>
#include <imgui.h>
#include <iostream>
#include <numbers>

namespace mrr {
namespace {
using V4 = std::array<float, 4>;
constexpr unsigned drawLimit = 8192;
constexpr unsigned skinMatrixLimit = 65536;
constexpr VkFormat hdrFormat = VK_FORMAT_R16G16B16A16_SFLOAT;
constexpr auto shaderStages = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
struct GpuLight {
    V4 positionType, directionRange, colorIntensity, coneShadow;
};
struct GpuFrame {
    Matrix viewProjection, inverseViewProjection;
    std::array<Matrix, 3> shadow;
    V4 eye, ambient, fog, fogColor, settings, shadowSettings;
    std::array<GpuLight, 8> lights{};
    V4 environment, zenith, horizon, sun, moon, sky, wind, weather, underwater, effects, windConfig;
    V4 gradeLift, gradeGamma, gradeGain;
    V4 gradePaletteSettings;
    std::array<V4,256> gradePalette;
};
struct GpuDraw {
    Matrix model;
    V4 color, surface, options, uv, uvTransform, style, emissiveColor, skin;
    V4 environment, optics, animation;
};
static_assert(sizeof(GpuDraw) == 240);
struct AdvancedPush {
    Matrix clip;
    V4 config;
};
static_assert(sizeof(AdvancedPush) == 80);
V4 vector(Vec3 v, float w) {
    return {v.x, v.y, v.z, w};
}
Matrix identity() {
    return {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
}
Matrix localMatrix(const Transform &t) {
    const float cx = std::cos(t.rotation.x), sx = std::sin(t.rotation.x);
    const float cy = std::cos(t.rotation.y), sy = std::sin(t.rotation.y);
    const float cz = std::cos(t.rotation.z), sz = std::sin(t.rotation.z);
    const Matrix x{1, 0, 0, 0, 0, cx, sx, 0, 0, -sx, cx, 0, 0, 0, 0, 1};
    const Matrix y{cy, 0, -sy, 0, 0, 1, 0, 0, sy, 0, cy, 0, 0, 0, 0, 1};
    const Matrix z{cz, sz, 0, 0, -sz, cz, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    // Build rotation directly to retain the project's Y-X-Z convention.
    auto r = multiply(multiply(y, x), z);
    for (unsigned i = 0; i < 3; ++i) {
        r[i] *= t.scale.x;
        r[4 + i] *= t.scale.y;
        r[8 + i] *= t.scale.z;
    }
    r[12] = t.position.x;
    r[13] = t.position.y;
    r[14] = t.position.z;
    return r;
}
Matrix inverse(Matrix value) {
    double a[4][8]{};
    for (unsigned r = 0; r < 4; ++r) {
        for (unsigned c = 0; c < 4; ++c) {
            a[r][c] = value[c * 4 + r];
            a[r][c + 4] = r == c ? 1 : 0;
        }
    }
    for (unsigned i = 0; i < 4; ++i) {
        unsigned pivot = i;
        for (unsigned j = i + 1; j < 4; ++j) {
            if (std::abs(a[j][i]) > std::abs(a[pivot][i])) {
                pivot = j;
            }
        }
        if (std::abs(a[pivot][i]) < 1e-12) {
            throw std::runtime_error("Singular graphics camera");
        }
        for (unsigned c = 0; c < 8; ++c) {
            std::swap(a[i][c], a[pivot][c]);
        }
        const double divisor = a[i][i];
        for (auto &v : a[i]) {
            v /= divisor;
        }
        for (unsigned r = 0; r < 4; ++r) {
            if (r == i) {
                continue;
            }
            const double factor = a[r][i];
            for (unsigned c = 0; c < 8; ++c) {
                a[r][c] -= factor * a[i][c];
            }
        }
    }
    for (unsigned r = 0; r < 4; ++r) {
        for (unsigned c = 0; c < 4; ++c) {
            value[c * 4 + r] = static_cast<float>(a[r][c + 4]);
        }
    }
    return value;
}
void flush(VkDevice device, VkDeviceMemory memory, bool coherent) {
    if (coherent) {
        return;
    }
    const VkMappedMemoryRange range{VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE, nullptr, memory, 0, VK_WHOLE_SIZE};
    vkCheck(vkFlushMappedMemoryRanges(device, 1, &range), "Publishing advanced frame data");
}
} // namespace

struct VulkanRenderer::Advanced {
    struct Target {
        GpuImage color, normal, depth;
        VkFramebuffer framebuffer{};
        VkExtent2D size{};
    };
    struct Draw {
        GpuDraw data{};
        VkDescriptorSet material{};
        VkBuffer buffer{};
        VkDeviceSize indexOffset{};
        unsigned count{}, first{};
        bool blend{}, depthWrite = true, castShadow{}, shadowOnly{}, depthTest = true;
        Bounds bounds{{-.5F, -.5F, -.5F}, {.5F, .5F, .5F}};
        bool visible{};
        bool background{};
        float distance{};
        std::optional<Rect2D> clipRect;
        int layer{};
        bool sprite{}, optics{};
    };
    VkRenderPass scenePass{}, shadowPass{}, bloomPass{};
    VkDescriptorSetLayout materialSet{}, frameSet{};
    VkDescriptorPool pool{};
    VkPipelineLayout layout{};
    std::array<VkPipeline, 6> scenePipelines{};
    VkPipeline shadowPipeline{}, bloomPipeline{}, postPipeline{}, skyPipeline{};
    VkSampler shadowSampler{};
    Target scene;
    std::array<Target, 2> bloom;
    GpuImage shadowImage;
    VkFramebuffer shadowFramebuffer{};
    unsigned shadowResolution{};
    std::unique_ptr<HostBuffer> frameBuffer, drawBuffer, skinBuffer, quad;
    std::vector<Draw> draws;
    VkDescriptorSet frameDescriptor{}, postDescriptor{}, brightDescriptor{};
    std::array<VkDescriptorSet, 2> blurDescriptors{};
    GpuFrame frame{};
    GraphicsSettings settings;
    VkQueryPool queries{};
    bool submitted{};
};

void VulkanRenderer::createAdvanced() {
    advanced_ = std::make_shared<Advanced>();
    auto &resources = *advanced_;
    const VkDescriptorSetLayoutBinding maps{0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 4,
                                            VK_SHADER_STAGE_FRAGMENT_BIT, nullptr};
    VkDescriptorSetLayoutCreateInfo layout{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    layout.bindingCount = 1;
    layout.pBindings = &maps;
    vkCheck(vkCreateDescriptorSetLayout(device_, &layout, nullptr, &resources.materialSet),
            "Creating material descriptor layout");
    const VkDescriptorSetLayoutBinding frameBindings[]{
        {0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, shaderStages, nullptr},
        {1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, shaderStages, nullptr},
        {2, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
        {3, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
        {4, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_VERTEX_BIT, nullptr}};
    layout.bindingCount = 5;
    layout.pBindings = frameBindings;
    vkCheck(vkCreateDescriptorSetLayout(device_, &layout, nullptr, &resources.frameSet),
            "Creating lighting descriptor layout");
    const VkDescriptorPoolSize capacities[]{{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, drawLimit * 4 + 32},
                                            {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1},
                                            {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 2}};
    VkDescriptorPoolCreateInfo pool{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    pool.maxSets = drawLimit + 8;
    pool.poolSizeCount = 3;
    pool.pPoolSizes = capacities;
    vkCheck(vkCreateDescriptorPool(device_, &pool, nullptr, &resources.pool), "Creating transient material pool");
    const VkDescriptorSetLayout sets[]{resources.materialSet, resources.frameSet};
    const VkPushConstantRange push{shaderStages, 0, sizeof(AdvancedPush)};
    VkPipelineLayoutCreateInfo pipelineLayout{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    pipelineLayout.setLayoutCount = 2;
    pipelineLayout.pSetLayouts = sets;
    pipelineLayout.pushConstantRangeCount = 1;
    pipelineLayout.pPushConstantRanges = &push;
    vkCheck(vkCreatePipelineLayout(device_, &pipelineLayout, nullptr, &resources.layout),
            "Creating advanced pipeline layout");
    resources.frameBuffer = makeHostBuffer(sizeof(GpuFrame), VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
    resources.drawBuffer = makeHostBuffer(drawLimit * sizeof(GpuDraw), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
    resources.skinBuffer = makeHostBuffer(skinMatrixLimit * sizeof(Matrix), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
    const std::array<MeshVertex, 4> quad{{{{0, 0, 0}, {0, 0, 1}, {0, 0}},
                                          {{1, 0, 0}, {0, 0, 1}, {1, 0}},
                                          {{1, 1, 0}, {0, 0, 1}, {1, 1}},
                                          {{0, 1, 0}, {0, 0, 1}, {0, 1}}}};
    const std::array<std::uint16_t, 6> indices{0, 1, 2, 0, 2, 3};
    resources.quad = makeHostBuffer(sizeof(quad) + sizeof(indices),
                            VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT);
    std::memcpy(resources.quad->mapped, quad.data(), sizeof(quad));
    std::memcpy(static_cast<char *>(resources.quad->mapped) + sizeof(quad), indices.data(), sizeof(indices));
    flush(device_, resources.quad->memory, resources.quad->coherent);
    const auto makePass = [&](unsigned colors, bool depth, VkFormat format) {
        std::vector<VkAttachmentDescription> attachments;
        std::vector<VkAttachmentReference> refs;
        for (unsigned i = 0; i < colors; ++i) {
            attachments.push_back({0, format, VK_SAMPLE_COUNT_1_BIT, VK_ATTACHMENT_LOAD_OP_CLEAR,
                                   VK_ATTACHMENT_STORE_OP_STORE, VK_ATTACHMENT_LOAD_OP_DONT_CARE,
                                   VK_ATTACHMENT_STORE_OP_DONT_CARE, VK_IMAGE_LAYOUT_UNDEFINED,
                                   VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL});
            refs.push_back({i, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL});
        }
        const VkAttachmentReference depthRef{colors, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
        if (depth) {
            attachments.push_back({0, depthFormat_, VK_SAMPLE_COUNT_1_BIT, VK_ATTACHMENT_LOAD_OP_CLEAR,
                                   VK_ATTACHMENT_STORE_OP_STORE, VK_ATTACHMENT_LOAD_OP_DONT_CARE,
                                   VK_ATTACHMENT_STORE_OP_DONT_CARE, VK_IMAGE_LAYOUT_UNDEFINED,
                                   VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL});
        }
        VkSubpassDescription subpass{};
        subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
        subpass.colorAttachmentCount = colors;
        subpass.pColorAttachments = refs.data();
        subpass.pDepthStencilAttachment = depth ? &depthRef : nullptr;
        const VkSubpassDependency dependencies[]{
            {VK_SUBPASS_EXTERNAL, 0, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
             VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT,
             VK_ACCESS_SHADER_READ_BIT,
             VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT, 0},
            {0, VK_SUBPASS_EXTERNAL,
             VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,
             VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
             VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
             VK_ACCESS_SHADER_READ_BIT, 0}};
        VkRenderPassCreateInfo info{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
        info.attachmentCount = static_cast<unsigned>(attachments.size());
        info.pAttachments = attachments.data();
        info.subpassCount = 1;
        info.pSubpasses = &subpass;
        info.dependencyCount = 2;
        info.pDependencies = dependencies;
        VkRenderPass pass{};
        vkCheck(vkCreateRenderPass(device_, &info, nullptr, &pass), "Creating advanced render pass");
        return pass;
    };
    resources.scenePass = makePass(2, true, hdrFormat);
    resources.shadowPass = makePass(0, true, hdrFormat);
    resources.bloomPass = makePass(1, false, hdrFormat);
    const VkVertexInputBindingDescription binding{0, sizeof(MeshVertex), VK_VERTEX_INPUT_RATE_VERTEX};
    const VkVertexInputAttributeDescription attrs[]{
        {0, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(MeshVertex, position)},
        {1, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(MeshVertex, normal)},
        {2, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(MeshVertex, uv)},
        {3, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(MeshVertex, color)},
        {4, 0, VK_FORMAT_R32G32B32A32_UINT, offsetof(MeshVertex, joints)},
        {5, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(MeshVertex, weights)}};
    VkPipelineVertexInputStateCreateInfo vertices{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    vertices.vertexBindingDescriptionCount = 1;
    vertices.pVertexBindingDescriptions = &binding;
    vertices.vertexAttributeDescriptionCount = 6;
    vertices.pVertexAttributeDescriptions = attrs;
    const auto pipeline = [&](std::span<const std::uint32_t> vert, std::span<const std::uint32_t> frag,
                              VkRenderPass pass, unsigned colors, bool depth, bool write, bool blend,
                              bool input, bool overwriteAuxiliary=false) {
        std::array<VkShaderModule, 2> modules{};
        try {
            const char *names[]{vert.data() == advanced_vert ? "advanced.vert.spv"
                                : vert.data() == shadow_vert ? "shadow.vert.spv"
                                                             : "post.vert.spv",
                                frag.data() == advanced_frag ? "advanced.frag.spv"
                                : frag.data() == shadow_frag ? "shadow.frag.spv"
                                : frag.data() == sky_frag ? "sky.frag.spv"
                                                             : "post.frag.spv"};
            for (unsigned i = 0; i < 2; ++i) {
                const auto code = shaderWords(names[i]);
                startup::Scope modulePhase("advanced shader module creation");
                VkShaderModuleCreateInfo info{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
                info.codeSize = code.size_bytes();
                info.pCode = code.data();
                vkCheck(vkCreateShaderModule(device_, &info, nullptr, &modules[i]),
                        "Creating advanced shader module");
            }
            const VkPipelineShaderStageCreateInfo stages[]{
                {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_VERTEX_BIT,
                 modules[0], "main", nullptr},
                {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0,
                 VK_SHADER_STAGE_FRAGMENT_BIT, modules[1], "main", nullptr}};
            VkPipelineVertexInputStateCreateInfo empty{
                VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
            const auto result =
                makePipeline(resources.layout, stages, input ? vertices : empty, depth, write, blend, pass, colors,overwriteAuxiliary);
            for (auto module : modules) {
                vkDestroyShaderModule(device_, module, nullptr);
            }
            return result;
        } catch (...) {
            for (auto module : modules) {
                vkDestroyShaderModule(device_, module, nullptr);
            }
            throw;
        }
    };
    resources.scenePipelines[0] = pipeline(advanced_vert, advanced_frag, resources.scenePass, 2, true, true, false, true);
    resources.scenePipelines[1] = pipeline(advanced_vert, advanced_frag, resources.scenePass, 2, true, false, true, true);
    resources.scenePipelines[2] = pipeline(advanced_vert, advanced_frag, resources.scenePass, 2, true, false, false, true);
    resources.scenePipelines[3] = pipeline(advanced_vert, advanced_frag, resources.scenePass, 2, false, false, true, true);
    resources.scenePipelines[4] = pipeline(advanced_vert, advanced_frag, resources.scenePass, 2, false, false, false, true);
    if(capabilities_.independentBlend)
        resources.scenePipelines[5] = pipeline(advanced_vert, advanced_frag, resources.scenePass, 2, true, false, true, true,true);
    resources.shadowPipeline = pipeline(shadow_vert, shadow_frag, resources.shadowPass, 0, true, true, false, true);
    resources.bloomPipeline = pipeline(post_vert, post_frag, resources.bloomPass, 1, false, false, false, false);
    resources.postPipeline = pipeline(post_vert, post_frag, renderPass_, 1, false, false, false, false);
    resources.skyPipeline = pipeline(post_vert, sky_frag, resources.scenePass, 2, false, false, false, false);
    VkSamplerCreateInfo sampler{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
    sampler.magFilter = sampler.minFilter = VK_FILTER_NEAREST;
    sampler.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    sampler.addressModeU = sampler.addressModeV = sampler.addressModeW =
        VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    vkCheck(vkCreateSampler(device_, &sampler, nullptr, &resources.shadowSampler), "Creating depth sampler");
    if (timestampBits_) {
        VkQueryPoolCreateInfo query{VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO};
        query.queryType = VK_QUERY_TYPE_TIMESTAMP;
        query.queryCount = 6;
        vkCheck(vkCreateQueryPool(device_, &query, nullptr, &resources.queries),
                "Creating render pass timestamp queries");
    }
}
void VulkanRenderer::destroyAdvanced() noexcept {
    if (!advanced_) {
        return;
    }
    auto &resources = *advanced_;
    const auto target = [&](Advanced::Target &t) {
        vkDestroyFramebuffer(device_, t.framebuffer, nullptr);
        destroyImage(t.color);
        destroyImage(t.normal);
        destroyImage(t.depth);
        t = {};
    };
    target(resources.scene);
    for (auto &b : resources.bloom) {
        target(b);
    }
    vkDestroyFramebuffer(device_, resources.shadowFramebuffer, nullptr);
    destroyImage(resources.shadowImage);
    for (auto p : resources.scenePipelines) {
        vkDestroyPipeline(device_, p, nullptr);
    }
    for (auto p : {resources.shadowPipeline, resources.bloomPipeline, resources.postPipeline,resources.skyPipeline}) {
        vkDestroyPipeline(device_, p, nullptr);
    }
    vkDestroyPipelineLayout(device_, resources.layout, nullptr);
    for (auto p : {resources.scenePass, resources.shadowPass, resources.bloomPass}) {
        vkDestroyRenderPass(device_, p, nullptr);
    }
    vkDestroySampler(device_, resources.shadowSampler, nullptr);
    vkDestroyDescriptorPool(device_, resources.pool, nullptr);
    vkDestroyDescriptorSetLayout(device_, resources.materialSet, nullptr);
    vkDestroyDescriptorSetLayout(device_, resources.frameSet, nullptr);
    vkDestroyQueryPool(device_, resources.queries, nullptr);
    advanced_.reset();
}
void VulkanRenderer::prepareAdvanced(const RenderScene &scene, VkExtent2D size) {
    const auto start = std::chrono::steady_clock::now();
    auto &resources = *advanced_;
    resources.settings = constrainGraphics(scene.graphics, capabilities_);
    const auto &settings = resources.settings;
    if (size.width > 4096 || size.height > 4096) {
        throw std::runtime_error("Advanced render target exceeds 4096");
    }
    vkCheck(vkResetDescriptorPool(device_, resources.pool, 0), "Recycling frame descriptors");
    const auto framebuffer = [&](VkRenderPass pass, std::span<const VkImageView> views, VkExtent2D extent,
                                 VkFramebuffer &out) {
        VkFramebufferCreateInfo info{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
        info.renderPass = pass;
        info.attachmentCount = static_cast<unsigned>(views.size());
        info.pAttachments = views.data();
        info.width = extent.width;
        info.height = extent.height;
        info.layers = 1;
        vkCheck(vkCreateFramebuffer(device_, &info, nullptr, &out), "Creating advanced framebuffer");
    };
    const auto target = [&](Advanced::Target &t, VkExtent2D extent, bool depth) {
        if (t.size.width == extent.width && t.size.height == extent.height) {
            return;
        }
        vkDestroyFramebuffer(device_, t.framebuffer, nullptr);
        t.framebuffer = {};
        destroyImage(t.color);
        destroyImage(t.normal);
        destroyImage(t.depth);
        makeImage(t.color, extent, hdrFormat,
                  VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                  VK_IMAGE_ASPECT_COLOR_BIT);
        if (depth) {
            makeImage(t.normal, extent, hdrFormat,
                      VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                      VK_IMAGE_ASPECT_COLOR_BIT);
            makeImage(t.depth, extent, depthFormat_,
                      VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                      VK_IMAGE_ASPECT_DEPTH_BIT);
            const std::array views{t.color.view, t.normal.view, t.depth.view};
            framebuffer(resources.scenePass, views, extent, t.framebuffer);
        } else {
            const std::array views{t.color.view};
            framebuffer(resources.bloomPass, views, extent, t.framebuffer);
        }
        t.size = extent;
    };
    target(resources.scene, size, true);
    for (auto &b : resources.bloom) {
        target(b, {std::max(1U, size.width / 2), std::max(1U, size.height / 2)}, false);
    }
    if (resources.shadowResolution != settings.shadowResolution) {
        vkDestroyFramebuffer(device_, resources.shadowFramebuffer, nullptr);
        resources.shadowFramebuffer = {};
        destroyImage(resources.shadowImage);
        const VkExtent2D shadowSize{settings.shadowResolution * 3, settings.shadowResolution};
        makeImage(resources.shadowImage, shadowSize, depthFormat_,
                  VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                  VK_IMAGE_ASPECT_DEPTH_BIT);
        const std::array views{resources.shadowImage.view};
        framebuffer(resources.shadowPass, views, shadowSize, resources.shadowFramebuffer);
        resources.shadowResolution = settings.shadowResolution;
    }
    const auto descriptor = [&](VkDescriptorSetLayout layout) {
        VkDescriptorSetAllocateInfo info{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
        info.descriptorPool = resources.pool;
        info.descriptorSetCount = 1;
        info.pSetLayouts = &layout;
        VkDescriptorSet result{};
        vkCheck(vkAllocateDescriptorSets(device_, &info, &result), "Allocating advanced frame descriptor");
        return result;
    };
    const auto bindImages = [&](std::array<VkDescriptorImageInfo, 4> images) {
        const auto set = descriptor(resources.materialSet);
        VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
        write.dstSet = set;
        write.descriptorCount = 4;
        write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        write.pImageInfo = images.data();
        vkUpdateDescriptorSets(device_, 1, &write, 0, nullptr);
        return set;
    };
    const auto imageInfo = [&](TextureId id, SpriteFilter filter) {
        auto found = textures_.find(id);
        if (found == textures_.end()) {
            found = textures_.find(whiteTexture_);
        }
        return VkDescriptorImageInfo{samplers_[filter == SpriteFilter::linear ? 1 : 0],
                                     found->second.image.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    };
    resources.draws.clear();
    unsigned skinCount{};
    std::map<const std::vector<Matrix> *,unsigned> palettes;
    // Pool resets occur only after the frame fence. Reuse descriptors inside
    // this frame; image contents/layouts never depend on individual draw colors.
    std::map<std::array<TextureId,5>,VkDescriptorSet> materialSets;
    const auto material = [&](const Material &m) {
        const auto known=[&](TextureId id){return textures_.contains(id)?id:whiteTexture_;};
        const std::array<TextureId,5> key{known(m.texture),known(m.normalTexture),known(m.ormTexture),known(m.emissiveTexture),static_cast<TextureId>(m.filter)};
        auto [entry,inserted]=materialSets.emplace(key,VkDescriptorSet{});
        if(inserted)entry->second=bindImages({imageInfo(key[0], m.filter), imageInfo(key[1], m.filter),
                           imageInfo(key[2], m.filter), imageInfo(key[3], m.filter)});
        return entry->second;
    };
    const auto addMesh = [&](const MeshInstance &mesh, bool shadowOnly) {
        if (resources.draws.size() == drawLimit) {
            throw std::runtime_error("Advanced draw limit exceeded");
        }
        const auto found = meshes_.find(mesh.mesh);
        if (mesh.mesh && found == meshes_.end()) {
            return;
        }
        const auto &m = mesh.material;
        validateMaterial(m);
        const auto &scale = mesh.transform.scale;
        if (std::abs(scale.x * scale.y * scale.z) < 1e-9F) {
            return;
        }
        Advanced::Draw draw;
        draw.data.model = localMatrix(mesh.transform);
        if(mesh.local)draw.data.model=multiply(draw.data.model,*mesh.local);
        draw.data.skin={};
        if(mesh.skin) {
            if(found==meshes_.end()||mesh.skin->empty()||mesh.skin->size()>128||
               found->second.jointBounds.size()>mesh.skin->size())throw std::runtime_error("Invalid GPU skin palette");
            auto [it,inserted]=palettes.emplace(mesh.skin.get(),skinCount);
            if(inserted) {
                if(mesh.skin->size()>skinMatrixLimit-skinCount)throw std::runtime_error("GPU skin matrix budget exceeded");
                for(const auto &jointMatrix:*mesh.skin)for(float v:jointMatrix)if(!std::isfinite(v)||std::abs(v)>1e8F)throw std::runtime_error("Invalid GPU skin matrix");
                std::memcpy(static_cast<Matrix*>(resources.skinBuffer->mapped)+skinCount,mesh.skin->data(),mesh.skin->size()*sizeof(Matrix));
                skinCount+=unsigned(mesh.skin->size());
            }
            draw.data.skin={float(it->second),float(mesh.skin->size()),0,0};
        }
        draw.data.color = vector(m.color, m.opacity);
        const auto emission=m.emission*(m.emissionPulse>0?.5F+.5F*float(std::sin(scene.presentationSeconds*m.emissionPulse*2*std::numbers::pi)):1.F);
        draw.data.surface = {m.metallic, m.roughness, m.occlusion, emission};
        if(scene.atmosphere.enabled) {
            const auto& e=m.environment;
            draw.optics=capabilities_.independentBlend && settings.quality!=Quality::low && !scene.preserveMeshOrder &&
                e.refraction>0 && m.alpha==Material::Alpha::blend &&
                (e.surface==EnvironmentSurface::water || e.surface==EnvironmentSurface::glass || e.surface==EnvironmentSurface::ice);
            draw.data.environment={float(e.surface),e.waveAmplitude,e.waveFrequency,e.waveSpeed};
            draw.data.optics={e.refraction,e.reflection,e.wind,e.wetness};
            draw.data.animation={e.phase,draw.optics?1.F:0.F,e.shoreline?1.F:0.F,e.weatherResponsive?1.F:0.F};
        }
        draw.data.emissiveColor = vector(m.emissiveColor == Vec3{} ? m.color : m.emissiveColor, 1);
        draw.data.options = {m.normalScale, m.alphaCutoff, static_cast<float>(m.alpha), 0};
        draw.data.uv = {0, 0, 1, 1};
        draw.data.uvTransform = {m.uvScale.x * mesh.uvRepeat[0], m.uvScale.y * mesh.uvRepeat[1], m.uvOffset.x,
                                 m.uvOffset.y};
        unsigned flags = (m.normalTexture && textures_.contains(m.normalTexture) ? 1U : 0U) |
                         (m.ormTexture && textures_.contains(m.ormTexture) ? 2U : 0U) |
                         (m.emissiveTexture && textures_.contains(m.emissiveTexture) ? 4U : 0U) |
                         (m.doubleSided ? 8U : 0U);
        draw.data.style = {2, 1, static_cast<float>(flags), m.castShadow ? 1.F : 0.F};
        draw.material = material(m);
        draw.buffer = found == meshes_.end() ? geometry_ : found->second.data->buffer;
        draw.indexOffset = found == meshes_.end() ? indexOffset_ : found->second.indexOffset;
        draw.first = found == meshes_.end() && mesh.primitive == Primitive::crystal ? 36 : 0;
        draw.count = found == meshes_.end() ? (mesh.primitive == Primitive::crystal ? 24 : 36)
                                            : found->second.indexCount;
        draw.blend = m.alpha == Material::Alpha::blend;
        draw.depthWrite = !draw.blend;
        if(scene.preserveMeshOrder){draw.depthWrite=false;draw.depthTest=false;}
        draw.castShadow = m.castShadow;
        draw.shadowOnly = shadowOnly;
        if (found != meshes_.end()) {
            draw.bounds = found->second.bounds;
            if(mesh.skin) {
                bool first=true;
                for(unsigned j=0;j<found->second.jointBounds.size();++j) {
                    const auto &b=found->second.jointBounds[j];if(!b)continue;
                    for(unsigned corner=0;corner<8;++corner) {
                        auto v=character::transformPoint((*mesh.skin)[j],{corner&1?b->max.x:b->min.x,corner&2?b->max.y:b->min.y,corner&4?b->max.z:b->min.z});
                        if(first){draw.bounds={v,v};first=false;}
                        draw.bounds.min={std::min(draw.bounds.min.x,v.x),std::min(draw.bounds.min.y,v.y),std::min(draw.bounds.min.z,v.z)};
                        draw.bounds.max={std::max(draw.bounds.max.x,v.x),std::max(draw.bounds.max.y,v.y),std::max(draw.bounds.max.z,v.z)};
                    }
                }
            }
        }
        draw.distance = dot(mesh.transform.position - scene.camera.eye, cameraBasis(scene.camera).forward);
        if(scene.atmosphere.enabled) {
            const auto& e=m.environment;
            const float extent=e.waveAmplitude*2+e.wind*2;
            const Vec3 margin{extent/std::abs(scale.x),extent/std::abs(scale.y),extent/std::abs(scale.z)};
            draw.bounds.min=draw.bounds.min-margin;draw.bounds.max=draw.bounds.max+margin;
        }
        resources.draws.push_back(draw);
    };
    for (const auto &mesh : scene.meshes) {
        if(mesh.visible)addMesh(mesh, false);
    }
    auto sprites = scene.sprites;
    for (const auto &sprite : scene.sprites) {
        if (sprite.style.shadow != SpriteShadow::contact || sprite.space != SpriteSpace::world ||
            !sprite.visible) {
            continue;
        }
        SpriteInstance contact;
        contact.texture = contactTexture_;
        contact.position = {sprite.position.x, sprite.style.shadowGround + .025F, sprite.position.z};
        contact.pitch = std::numbers::pi_v<float> / 2;
        contact.pivot = {.5F, .5F};
        contact.size = {sprite.size.x * 1.2F * sprite.style.shadowSize,
                        sprite.size.x * 1.2F * sprite.style.shadowSize};
        contact.billboard = Billboard::fixed;
        contact.tint = {1, 1, 1, sprite.style.shadowOpacity};
        contact.style.blend = SpriteBlend::alpha;
        contact.style.depthWrite = false;
        sprites.push_back(contact);
    }
    const auto backgroundStart = sprites.size();
    sprites.insert(sprites.end(), scene.backgrounds.begin(), scene.backgrounds.end());
    unsigned particles{};
    for (std::size_t spriteIndex = 0; spriteIndex < sprites.size(); ++spriteIndex) {
        const auto &sprite = sprites[spriteIndex];
        const bool background = spriteIndex >= backgroundStart;
        if (!sprite.visible || (!background && sprite.space != SpriteSpace::world) ||
            !textures_.contains(sprite.texture)) {
            continue;
        }
        if (sprite.particle && particles++ >= settings.particleBudget) {
            continue;
        }
        if (resources.draws.size() == drawLimit) {
            throw std::runtime_error("Advanced draw limit exceeded");
        }
        Advanced::Draw draw;
        draw.background = background;
        draw.clipRect=sprite.clipRect;draw.layer=sprite.layer;draw.sprite=true;
        draw.data.model = spriteTransform(spritePlane(sprite, scene.camera, false));
        draw.data.color = sprite.tint;
        draw.data.surface = {0, .8F, 1,
                             sprite.style.lighting == SpriteLighting::emissive ? sprite.style.emission : 0};
        draw.data.emissiveColor = {sprite.tint[0], sprite.tint[1], sprite.tint[2], 1};
        draw.data.options = {1, sprite.style.alphaCutoff,
                             sprite.style.blend == SpriteBlend::cutout ? 1.F : 2.F, 1};
        draw.data.uv = {sprite.uv.u0, sprite.uv.v0, sprite.uv.u1, sprite.uv.v1};
        draw.data.uvTransform = {1, 1, 0, 0};
        draw.data.style = {static_cast<float>(sprite.style.lighting), sprite.style.fog ? 1.F : 0.F, 8, 0};
        if(scene.atmosphere.enabled) {
            const auto& e=sprite.environment;
            validateEnvironment(e);
            draw.data.environment={float(e.surface),e.waveAmplitude,e.waveFrequency,e.waveSpeed};
            draw.data.optics={0,e.reflection,e.wind,e.wetness};draw.data.animation={e.phase,0,0,0};
        }
        if (background) {
            draw.data.style = {0, 0, 8, 0};
        }
        Material m{{1, 1, 1}};
        m.texture = sprite.texture;
        m.filter = sprite.style.filter;
        draw.material = material(m);
        draw.buffer = resources.quad->buffer;
        draw.indexOffset = 4 * sizeof(MeshVertex);
        draw.count = 6;
        draw.blend = sprite.style.blend == SpriteBlend::alpha;
        draw.depthWrite = sprite.style.depthWrite;
        draw.depthTest = sprite.style.depthTest && !background;
        draw.castShadow = sprite.style.shadow == SpriteShadow::billboard && !background;
        draw.bounds = {{0, 0, 0}, {1, 1, 0}};
        if(scene.atmosphere.enabled && sprite.environment.wind>0) {
            // Billboard local axes need conservative margins for world-space wind displacement.
            const float margin=2*sprite.environment.wind/std::max(.01F,std::min(sprite.size.x,sprite.size.y));
            draw.bounds={{-margin,-margin,-margin},{1+margin,1+margin,margin}};
        }
        draw.distance = dot(sprite.position - scene.camera.eye, cameraBasis(scene.camera).forward);
        resources.draws.push_back(draw);
        if (sprite.style.shadow == SpriteShadow::proxy && !background) {
            const auto primitive =
                sprite.style.proxyShape == ShadowProxy::crystal ? Primitive::crystal : Primitive::box;
            MeshInstance proxy{primitive,
                               {sprite.position + Vec3{0, sprite.style.proxyScale.y * .5F, 0},
                                {0, sprite.yaw, 0},
                                sprite.style.proxyScale},
                               {{1, 1, 1}},
                               sprite.source};
            addMesh(proxy, true);
        }
    }
    if(!scene.preserveMeshOrder) std::stable_sort(resources.draws.begin(), resources.draws.end(), [](const auto &l, const auto &r) {
        if(l.layer!=r.layer)return l.layer<r.layer;
        if (l.blend != r.blend) {
            return !l.blend;
        }
        return l.blend && l.distance > r.distance;
    });
    const auto viewProjection = clipFromWorld(scene.camera, float(size.width) / size.height);
    auto *output = static_cast<GpuDraw *>(resources.drawBuffer->mapped);
    for (auto &draw : resources.draws) {
        *output++ = draw.data;
        draw.visible = visibleBounds(multiply(viewProjection, draw.data.model), draw.bounds);
    }
    flush(device_, resources.drawBuffer->memory, resources.drawBuffer->coherent);
    flush(device_, resources.skinBuffer->memory, resources.skinBuffer->coherent);
    resources.frame = {};
    resources.frame.viewProjection = viewProjection;
    resources.frame.inverseViewProjection = inverse(resources.frame.viewProjection);
    resources.frame.eye = vector(scene.camera.eye, 1);
    resources.frame.gradeLift=vector(settings.gradeLift,0);
    resources.frame.gradeGamma=vector(settings.gradeGamma,0);
    resources.frame.gradeGain=vector(settings.gradeGain,0);
    resources.frame.gradePaletteSettings={float(settings.gradePalette.size()),!settings.gradePalette.empty()&&scene.pixels.lowResolution?1.F:0.F,0,0};
    for(std::size_t i=0;i<settings.gradePalette.size();++i)resources.frame.gradePalette[i]=vector(settings.gradePalette[i],0);
    resources.frame.ambient = vector(settings.ambient, 1);
    resources.frame.fog = {settings.fog ? settings.fogDensity : 0, settings.fogStart, 0, 0};
    resources.frame.fogColor = vector(settings.fogColor, 1);
    resources.frame.settings = {0, settings.pbr ? 1.F : 0.F, settings.reflections ? settings.reflectionIntensity : 0,
                        static_cast<float>(settings.debug)};
    resources.frame.shadowSettings = {settings.shadowBias, settings.normalBias, settings.shadows ? 1.F : 0.F,
                              textures_.contains(scene.environment) ? 1.F : 0.F};
    if(scene.atmosphere.enabled) {
        const auto& a=scene.atmosphere;
        validateEnvironment(a);
        resources.frame.environment={1,float(std::fmod(a.seconds,4096.)),float(a.skyMode),a.sky?1.F:0.F};
        resources.frame.zenith=vector(a.zenith,1);resources.frame.horizon=vector(a.horizon,1);
        resources.frame.sun=vector(a.sunDirection,a.sunIntensity);resources.frame.moon=vector(a.moonDirection,a.moonIntensity);
        resources.frame.sky={a.stars,a.clouds,a.cloudScale,a.haze};resources.frame.wind=vector(a.windDirection,a.windSpeed);
        resources.frame.weather={a.gust,a.lightning,a.underwater?1.F:0.F,a.snowCover};
        resources.frame.windConfig={a.gust,a.turbulence,float(a.windSeed&65535U),0};
        resources.frame.underwater=vector(a.underwaterColor,a.underwaterDensity);
        resources.frame.effects={a.distortion,a.caustics,a.heightFog,a.fogHeight};
    }
    for (auto &matrix : resources.frame.shadow) {
        matrix = identity();
    }
    std::vector<Light> lights = scene.lights;
    if (lights.empty()) {
        Light sun;
        sun.shadow = true;
        lights.push_back(sun);
    }
    bool directionalUsed{}, spotUsed{};
    for (unsigned i = 0; i < std::min(settings.maxLights, static_cast<unsigned>(lights.size())); ++i) {
        const auto &light = lights[i];
        validateLight(light);
        int slot = -1;
        if (settings.shadows && light.shadow && light.type == LightType::directional && !directionalUsed) {
            slot = 0;
            directionalUsed = true;
            for (unsigned cascade = 0; cascade < settings.shadowCascades; ++cascade) {
                const float radius = settings.shadowDistance * (cascade == 0 && settings.shadowCascades > 1 ? .4F : 1);
                const auto direction = normalized(light.direction, {0, -1, 0});
                const auto center = scene.camera.target;
                CameraState camera{center - direction * radius,
                                   center,
                                   Projection::orthographic,
                                   .7F,
                                   radius * 2,
                                   .1F,
                                   radius * 4};
                if (std::abs(direction.y) > .95F) {
                    camera.up = {0, 0, 1};
                }
                resources.frame.shadow[cascade] = clipFromWorld(camera, 1);
            }
        } else if (settings.shadows && light.shadow && light.type == LightType::spot && !spotUsed) {
            slot = 2;
            spotUsed = true;
            CameraState camera{light.position,
                               light.position + light.direction,
                               Projection::perspective,
                               light.outerCone * 2,
                               8,
                               .1F,
                               light.range};
            if (std::abs(normalized(light.direction, {0, -1, 0}).y) > .95F) {
                camera.up = {0, 0, 1};
            }
            resources.frame.shadow[2] = clipFromWorld(camera, 1);
        }
        resources.frame.lights[i] = {
            vector(light.position, static_cast<float>(light.type)),
            vector(light.direction, light.range),
            vector(light.color, light.intensity),
            {std::cos(light.innerCone), std::cos(light.outerCone), static_cast<float>(slot),
             light.type == LightType::directional ? static_cast<float>(settings.shadowCascades) : 1.F}};
        resources.frame.settings[0] += 1;
    }
    std::memcpy(resources.frameBuffer->mapped, &resources.frame, sizeof(resources.frame));
    flush(device_, resources.frameBuffer->memory, resources.frameBuffer->coherent);
    resources.frameDescriptor = descriptor(resources.frameSet);
    const VkDescriptorBufferInfo buffers[]{{resources.frameBuffer->buffer, 0, sizeof(GpuFrame)},
                                           {resources.drawBuffer->buffer, 0, resources.drawBuffer->size},
                                           {resources.skinBuffer->buffer, 0, resources.skinBuffer->size}};
    const VkDescriptorImageInfo images[]{
        {resources.shadowSampler, resources.shadowImage.view, VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL},
        imageInfo(scene.environment, SpriteFilter::linear)};
    std::array<VkWriteDescriptorSet, 5> writes{};
    for (unsigned i = 0; i < 5; ++i) {
        auto &w = writes[i];
        w.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        w.dstSet = resources.frameDescriptor;
        w.dstBinding = i;
        w.descriptorCount = 1;
        w.descriptorType = i == 0   ? VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER
                           : i == 1 || i == 4 ? VK_DESCRIPTOR_TYPE_STORAGE_BUFFER
                                    : VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        if (i < 2 || i == 4) {
            w.pBufferInfo = &buffers[i == 4 ? 2 : i];
        } else {
            w.pImageInfo = &images[i - 2];
        }
    }
    vkUpdateDescriptorSets(device_, 5, writes.data(), 0, nullptr);
    const auto sampled = [&](VkImageView view, bool depth = false) {
        return VkDescriptorImageInfo{depth ? resources.shadowSampler : samplers_[1], view,
                                     depth ? VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL
                                           : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    };
    const auto white = imageInfo(whiteTexture_, SpriteFilter::nearest);
    resources.brightDescriptor = bindImages({sampled(resources.scene.color.view), white, white, white});
    for (unsigned i = 0; i < 2; ++i) {
        resources.blurDescriptors[i] = bindImages({sampled(resources.bloom[i].color.view), white, white, white});
    }
    resources.postDescriptor = bindImages({sampled(resources.scene.color.view), sampled(resources.scene.normal.view),
                                   sampled(resources.scene.depth.view, true), sampled(resources.bloom[0].color.view)});
    timings_.preparation =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    timings_.draws = static_cast<unsigned>(resources.draws.size());
    timings_.materialDescriptors=unsigned(materialSets.size());timings_.materialReuses=timings_.draws-timings_.materialDescriptors;
    timings_.lights = static_cast<unsigned>(resources.frame.settings[0]);
    timings_.targetBytes = resources.scene.color.bytes + resources.scene.normal.bytes + resources.scene.depth.bytes +
                           resources.bloom[0].color.bytes + resources.bloom[1].color.bytes + resources.shadowImage.bytes;
}

void VulkanRenderer::recordAdvanced(const RenderScene &scene) {
    auto &resources = *advanced_;
    const auto timestamp = [&](unsigned index) {
        if (resources.queries) {
            vkCmdWriteTimestamp(command_, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, resources.queries, index);
        }
    };
    if (resources.queries) {
        vkCmdResetQueryPool(command_, resources.queries, 0, 6);
    }
    timestamp(0);
    for(const auto& d:resources.draws)if(d.sprite&&!d.visible)++timings_.spriteCulled;
    bool sceneClipping=false,clipApplied=false;
    VkPipeline lastPipeline{};VkBuffer lastBuffer{};VkDeviceSize lastIndexOffset{};VkDescriptorSet lastMaterial{};
    const auto begin = [&](VkRenderPass pass, VkFramebuffer fb, VkExtent2D size,
                           std::span<const VkClearValue> clear) {
        VkRenderPassBeginInfo info{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
        info.renderPass = pass;
        info.framebuffer = fb;
        info.renderArea.extent = size;
        info.clearValueCount = static_cast<unsigned>(clear.size());
        info.pClearValues = clear.data();
        vkCmdBeginRenderPass(command_, &info, VK_SUBPASS_CONTENTS_INLINE);
        lastPipeline={};lastBuffer={};lastMaterial={};
        clipApplied=false;
        setViewport(size);
    };
    const auto draw = [&](unsigned index,unsigned instances, const Matrix &clip, VkPipeline pipeline) {
        const auto &draw = resources.draws[index];
        if(sceneClipping&&(draw.clipRect||clipApplied)){
            const auto size=resources.scene.size;
            auto rectangle=Rect2D{0,0,float(size.width),float(size.height)};
            if(draw.clipRect){auto c=*draw.clipRect;rectangle=intersectRect(rectangle,{c.x*size.width/scene.pixels.width,c.y*size.height/scene.pixels.height,c.width*size.width/scene.pixels.width,c.height*size.height/scene.pixels.height});}
            if(!validRect(rectangle))return;
            const int x=int(std::floor(rectangle.x)),y=int(std::floor(rectangle.y));
            const VkRect2D scissor{{x,y},{unsigned(std::ceil(rectangle.x+rectangle.width))-unsigned(x),unsigned(std::ceil(rectangle.y+rectangle.height))-unsigned(y)}};
            vkCmdSetScissor(command_,0,1,&scissor);clipApplied=draw.clipRect.has_value();
        }
        if(lastPipeline!=pipeline){vkCmdBindPipeline(command_, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);lastPipeline=pipeline;}
        const VkDeviceSize offset{};
        if(lastBuffer!=draw.buffer||lastIndexOffset!=draw.indexOffset){vkCmdBindVertexBuffers(command_, 0, 1, &draw.buffer, &offset);
            vkCmdBindIndexBuffer(command_, draw.buffer, draw.indexOffset, VK_INDEX_TYPE_UINT16);lastBuffer=draw.buffer;lastIndexOffset=draw.indexOffset;}
        const VkDescriptorSet sets[]{draw.material, resources.frameDescriptor};
        if(lastMaterial!=draw.material){vkCmdBindDescriptorSets(command_, VK_PIPELINE_BIND_POINT_GRAPHICS, resources.layout, 0, 2, sets, 0, nullptr);lastMaterial=draw.material;}
        const AdvancedPush push{clip, {static_cast<float>(index), 0, 0, 0}};
        vkCmdPushConstants(command_, resources.layout, shaderStages, 0, sizeof(push), &push);
        vkCmdDrawIndexed(command_, draw.count, instances, draw.first, 0, 0);
        ++timings_.submittedDraws;timings_.instances+=instances;
        timings_.submittedTriangles+=std::uint64_t(draw.count/3)*instances;
        if(sceneClipping&&draw.sprite){++timings_.spriteDraws;timings_.spriteInstances+=instances;}
    };
    // Only consecutive compatible draws merge. Do not reorder transparency or
    // source-order PS1 geometry; every instance retains its own material/pose row.
    const auto emit=[&](const Matrix &clip,auto eligible,auto pipeline){
        for(unsigned i=0;i<resources.draws.size();) {
            const auto &first=resources.draws[i];if(!eligible(first)){++i;continue;}
            const auto state=pipeline(first);unsigned count=1;
            if(instanceBatching_&&!scene.preserveMeshOrder)while(i+count<resources.draws.size()) {
                const auto &next=resources.draws[i+count];
                if(!eligible(next)||pipeline(next)!=state||first.buffer!=next.buffer||first.indexOffset!=next.indexOffset||first.first!=next.first||first.count!=next.count||first.material!=next.material||first.clipRect!=next.clipRect)break;
                ++count;
            }
            draw(i,count,clip,state);i+=count;
        }
    };
    VkClearValue depth{};
    depth.depthStencil = {1, 0};
    const VkExtent2D shadowSize{resources.shadowResolution * 3, resources.shadowResolution};
    begin(resources.shadowPass, resources.shadowFramebuffer, shadowSize, std::span(&depth, 1));
    if (resources.settings.shadows) {
        for (unsigned slot = 0; slot < 3; ++slot) {
            if (resources.frame.shadow[slot] == identity()) {
                continue;
            }
            const VkViewport viewport{float(slot * resources.shadowResolution), 0, float(resources.shadowResolution),
                                      float(resources.shadowResolution),        0, 1};
            const VkRect2D scissor{{static_cast<int>(slot * resources.shadowResolution), 0},
                                   {resources.shadowResolution, resources.shadowResolution}};
            vkCmdSetViewport(command_, 0, 1, &viewport);
            vkCmdSetScissor(command_, 0, 1, &scissor);
            emit(resources.frame.shadow[slot],[&](const auto &item){return item.castShadow&&visibleBounds(multiply(resources.frame.shadow[slot],item.data.model),item.bounds);},[&](const auto &){return resources.shadowPipeline;});
        }
    }
    vkCmdEndRenderPass(command_);
    timestamp(1);
    sceneClipping=true;
    std::array<VkClearValue, 3> clears{};
    clears[0].color = {{scene.clearColor.x, scene.clearColor.y, scene.clearColor.z, 1}};
    clears[1].color = {{.5F, .5F, 1, 1}};
    clears[2].depthStencil = {1, 0};
    begin(resources.scenePass, resources.scene.framebuffer, resources.scene.size, clears);
    if(scene.atmosphere.enabled && scene.atmosphere.sky) {
        vkCmdBindPipeline(command_,VK_PIPELINE_BIND_POINT_GRAPHICS,resources.skyPipeline);
        vkCmdBindDescriptorSets(command_,VK_PIPELINE_BIND_POINT_GRAPHICS,resources.layout,1,1,&resources.frameDescriptor,0,nullptr);
        vkCmdDraw(command_,3,1,0,0);
        ++timings_.submittedDraws;timings_.submittedTriangles+=1;
    }
    const auto screenClip =
        screenProjection(scene.pixels, {0, 0, float(resources.scene.size.width), float(resources.scene.size.height)},
                         resources.scene.size.width, resources.scene.size.height);
    emit(screenClip,[](const auto &d){return d.background;},[&](const auto &d){return resources.scenePipelines[d.blend?3:4];});
    emit(resources.frame.viewProjection,[&](const auto &d){return !d.shadowOnly&&d.visible&&(!d.blend||scene.preserveMeshOrder)&&!d.background;},[&](const auto &d){return resources.scenePipelines[d.depthTest?(d.depthWrite?0:2):(d.blend?3:4)];});
    timestamp(2);
    emit(resources.frame.viewProjection,[&](const auto &d){return !scene.preserveMeshOrder&&!d.shadowOnly&&d.visible&&d.blend&&!d.background;},[&](const auto &d){return resources.scenePipelines[d.optics?5:(d.depthTest?1:3)];});
    vkCmdEndRenderPass(command_);
    timestamp(3);
    const auto bloom = [&](Advanced::Target &target, VkDescriptorSet descriptor, int pass) {
        VkClearValue clear{};
        clear.color = {{0, 0, 0, 1}};
        begin(resources.bloomPass, target.framebuffer, target.size, std::span(&clear, 1));
        const VkDescriptorSet sets[]{descriptor, resources.frameDescriptor};
        vkCmdBindPipeline(command_, VK_PIPELINE_BIND_POINT_GRAPHICS, resources.bloomPipeline);
        vkCmdBindDescriptorSets(command_, VK_PIPELINE_BIND_POINT_GRAPHICS, resources.layout, 0, 2, sets, 0, nullptr);
        AdvancedPush push{};
        push.clip[8] = resources.settings.bloom ? resources.settings.bloomThreshold : 10000;
        push.clip[10] = resources.settings.bloomRadius;
        push.clip[12] = static_cast<float>(pass);
        vkCmdPushConstants(command_, resources.layout, shaderStages, 0, sizeof(push), &push);
        vkCmdDraw(command_, 3, 1, 0, 0);
        vkCmdEndRenderPass(command_);
    };
    bloom(resources.bloom[0], resources.brightDescriptor, 1);
    if (resources.settings.bloom) {
        for (unsigned i = 0; i < resources.settings.bloomIterations; ++i) {
            bloom(resources.bloom[1], resources.blurDescriptors[0], 2);
            bloom(resources.bloom[0], resources.blurDescriptors[1], 3);
        }
    }
    timestamp(4);
    resources.submitted = true;
}
void VulkanRenderer::compositeAdvanced(Viewport viewport) {
    auto &resources = *advanced_;
    const auto &settings = resources.settings;
    const VkViewport v{viewport.x, viewport.y, viewport.width, viewport.height, 0, 1};
    const VkRect2D scissor{{static_cast<int>(viewport.x), static_cast<int>(viewport.y)},
                           {static_cast<unsigned>(viewport.width), static_cast<unsigned>(viewport.height)}};
    vkCmdSetViewport(command_, 0, 1, &v);
    vkCmdSetScissor(command_, 0, 1, &scissor);
    vkCmdBindPipeline(command_, VK_PIPELINE_BIND_POINT_GRAPHICS, resources.postPipeline);
    const VkDescriptorSet sets[]{resources.postDescriptor, resources.frameDescriptor};
    vkCmdBindDescriptorSets(command_, VK_PIPELINE_BIND_POINT_GRAPHICS, resources.layout, 0, 2, sets, 0, nullptr);
    AdvancedPush push{};
    push.clip = {settings.exposure,
                 settings.contrast,
                 settings.saturation,
                 static_cast<float>(settings.toneMap),
                 settings.tint.x,
                 settings.tint.y,
                 settings.tint.z,
                 unormSurface() ? 1.F : 0.F,
                 settings.bloomThreshold,
                 settings.bloom ? settings.bloomIntensity : 0,
                 settings.bloomRadius,
                 0,
                 0,
                 settings.ssr && settings.reflections ? settings.reflectionIntensity : 0,
                 0,
                 0};
    vkCmdPushConstants(command_, resources.layout, shaderStages, 0, sizeof(push), &push);
    vkCmdDraw(command_, 3, 1, 0, 0);
    if (resources.queries) {
        vkCmdWriteTimestamp(command_, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, resources.queries, 5);
    }
}
void VulkanRenderer::readAdvancedTimings() {
    if (!advanced_ || !advanced_->queries || !advanced_->submitted) {
        return;
    }
    auto &resources = *advanced_;
    std::array<std::uint64_t, 6> times{};
    const auto result = vkGetQueryPoolResults(device_, resources.queries, 0, 6, sizeof(times), times.data(),
                                              sizeof(times[0]), VK_QUERY_RESULT_64_BIT);
    if (result == VK_NOT_READY) {
        return;
    }
    vkCheck(result, "Reading render pass timings");
    const auto mask = timestampBits_ < 64 ? (std::uint64_t{1} << timestampBits_) - 1 : UINT64_MAX;
    const auto delta = [&](unsigned lo, unsigned hi) {
        return double((times[hi] - times[lo]) & mask) * timestampPeriod_ / 1e6;
    };
    timings_.shadow = delta(0, 1);
    timings_.opaque = delta(1, 2);
    timings_.transparent = delta(2, 3);
    timings_.post = delta(3, 5);
    resources.submitted = false;
}
void VulkanRenderer::reloadAdvanced() {
    vkCheck(vkDeviceWaitIdle(device_), "Waiting for shader reload");
    auto old = advanced_;
    advanced_.reset();
    try {
        createAdvanced();
    } catch (...) {
        destroyAdvanced();
        advanced_ = std::move(old);
        throw;
    }
    auto replacement = advanced_;
    advanced_ = std::move(old);
    destroyAdvanced();
    advanced_ = std::move(replacement);
}
bool VulkanRenderer::reloadShaders() {
    if (!advanced_) {
        return false;
    }
    auto previousShaders=shaderSnapshot_;const auto previousDigest=cacheStatistics_.shaderDigest;
    try {
        prepareShaderSnapshot();
        if(cacheIdentity_.shaders!=cacheStatistics_.shaderDigest)initializePipelineCache();
        reloadAdvanced();
        return true;
    } catch (const std::exception &error) {
        shaderSnapshot_=std::move(previousShaders);cacheStatistics_.shaderDigest=previousDigest;
        cacheWriteSuppressed_=true;
        std::cerr << "Shader reload failed: " << error.what() << '\n';
        return false;
    }
}
void VulkanRenderer::inspectGraphics(const RenderScene &scene) {
    if (!graphicsPanel_) {
        return;
    }
    ImGui::SetNextWindowPos({750, 18}, ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize({380, 540}, ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Graphics")) {
        ImGui::TextUnformatted(deviceName_.c_str());
        ImGui::Text("Vulkan %u.%u  |  Max image %u", VK_API_VERSION_MAJOR(capabilities_.apiVersion),
                    VK_API_VERSION_MINOR(capabilities_.apiVersion), capabilities_.maxImageDimension);
        ImGui::Text("HDR intermediate %s  |  Sampled depth %s  |  Timestamps %s", capabilities_.hdr ? "Yes" : "No",
                    capabilities_.sampledDepth ? "Yes" : "No", capabilities_.timestamps ? "Yes" : "No");
        constexpr const char *policies[]{"Profile / scene", "User override", "Legacy presentation"};
        ImGui::Combo("Settings source", &graphicsOverride_, policies, 3);
        auto &settings = userGraphics_;
        int quality = static_cast<int>(settings.quality);
        constexpr const char *presets[]{"Low", "Medium", "High", "Ultra"};
        if (ImGui::Combo("Quality", &quality, presets, 4)) {
            settings = graphicsPreset(static_cast<Quality>(quality));
            graphicsOverride_ = 1;
        }
        ImGui::TextUnformatted(graphicsOverride_ == 1   ? "User settings"
                               : scene.graphics.enabled ? "Profile advanced path"
                                                        : "Legacy forward path");
        ImGui::TextUnformatted(advancedActive_ ? "Active renderer  Advanced forward" : "Active renderer  Source / legacy");
        ImGui::Checkbox("Advanced", &settings.enabled);
        ImGui::Checkbox("PBR", &settings.pbr);
        ImGui::SameLine();
        ImGui::Checkbox("Shadows", &settings.shadows);
        ImGui::Checkbox("Bloom", &settings.bloom);
        ImGui::SameLine();
        ImGui::Checkbox("Distance fog", &settings.fog);
        ImGui::Checkbox("Environment reflections", &settings.reflections);
        ImGui::Checkbox("Screen-space reflections", &settings.ssr);
        ImGui::SliderFloat("Exposure", &settings.exposure, .05F, 5);
        ImGui::SliderFloat("Contrast", &settings.contrast, 0, 2);
        ImGui::SliderFloat("Saturation", &settings.saturation, 0, 2);
        int tone = static_cast<int>(settings.toneMap);
        constexpr const char *operators[]{"Off", "Reinhard", "Filmic"};
        if (ImGui::Combo("Tone map", &tone, operators, 3)) {
            settings.toneMap = static_cast<ToneMap>(tone);
        }
        ImGui::SliderFloat("Bloom threshold", &settings.bloomThreshold, 0, 5);
        ImGui::SliderFloat("Bloom intensity", &settings.bloomIntensity, 0, 1);
        ImGui::SliderFloat("Bloom radius", &settings.bloomRadius, .5F, 8);
        ImGui::SliderFloat("Fog density", &settings.fogDensity, 0, .2F);
        ImGui::SliderFloat("Shadow bias", &settings.shadowBias, 0, .02F, "%.4f");
        ImGui::SliderFloat("Normal bias", &settings.normalBias, 0, .1F);
        ImGui::SliderFloat("Shadow distance", &settings.shadowDistance, 2, 100);
        int resolution = static_cast<int>(std::log2(settings.shadowResolution)) - 7;
        constexpr const char *resolutions[]{"128", "256", "512", "1024", "2048"};
        if (ImGui::Combo("Shadow resolution", &resolution, resolutions, 5)) {
            settings.shadowResolution = 128U << resolution;
        }
        int cascades = static_cast<int>(settings.shadowCascades);
        if (ImGui::SliderInt("Directional ranges", &cascades, 1, 2)) {
            settings.shadowCascades = static_cast<unsigned>(cascades);
        }
        int particles = static_cast<int>(settings.particleBudget);
        if (ImGui::SliderInt("Particle budget", &particles, 0, 4096)) {
            settings.particleBudget = static_cast<unsigned>(particles);
        }
        ImGui::ColorEdit3("Fog color", &settings.fogColor.x);
        ImGui::ColorEdit3("Ambient", &settings.ambient.x);
        int debug = static_cast<int>(settings.debug);
        constexpr const char *views[]{"Shaded",        "Normals", "Roughness",         "Metallic",
                                      "Albedo",        "Depth",   "Shadow visibility", "Light influence",
                                      "HDR brightness"};
        if (ImGui::Combo("Debug view", &debug, views, 9)) {
            settings.debug = static_cast<DebugView>(debug);
            graphicsOverride_ = 1;
        }
        ImGui::Text("Ray query %s  |  AS %s  |  Pipeline %s",
                    capabilities_.rayQuery ? "Supported" : "Unavailable",
                    capabilities_.accelerationStructure ? "Supported" : "Unavailable",
                    capabilities_.rayPipeline ? "Supported" : "Unavailable");
        ImGui::TextUnformatted("Ray tracing renderer unavailable. Raster shadows are active.");
        if (ImGui::Button("Save user settings")) {
            try {
                saveGraphics("graphics-settings.json", settings);
            } catch (const std::exception &e) {
                std::cerr << e.what() << '\n';
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Load settings")) {
            try {
                settings = loadGraphics("graphics-settings.json");
                graphicsOverride_ = 1;
            } catch (const std::exception &e) {
                std::cerr << e.what() << '\n';
            }
        }
        ImGui::Text("Draws %u  |  Lights %u  |  Targets %.1f MiB", timings_.draws, timings_.lights,
                    timings_.targetBytes / 1048576.0);
        if (ImGui::Button("Reload advanced shaders")) {
            reloadShaders();
        }
        if (timings_.frame) {
            ImGui::Text("GPU frame %.3f ms", *timings_.frame);
        }
        if (timings_.shadow) {
            ImGui::Text("Shadow %.3f  Opaque %.3f  Alpha %.3f  Post %.3f ms", *timings_.shadow,
                        *timings_.opaque, *timings_.transparent, *timings_.post);
        }
        ImGui::Text("CPU preparation %.3f ms", timings_.preparation);
        if (ImGui::CollapsingHeader("Scene lights")) {
            if (ImGui::Checkbox("Override scene lights", &overrideLights_) && overrideLights_) {
                userLights_ = scene.lights;
                if (userLights_.empty()) {
                    Light light;
                    light.shadow = true;
                    userLights_.push_back(light);
                }
            }
            if (overrideLights_) {
                for (unsigned i = 0; i < userLights_.size(); ++i) {
                    auto &light = userLights_[i];
                    ImGui::PushID(static_cast<int>(i));
                    ImGui::Text("Light %u", i);
                    ImGui::ColorEdit3("Color", &light.color.x);
                    ImGui::SliderFloat("Intensity", &light.intensity, 0, 300);
                    if (light.type != LightType::directional) {
                        ImGui::DragFloat3("Position", &light.position.x, .1F, -100, 100);
                        ImGui::SliderFloat("Range", &light.range, .2F, 100);
                    }
                    if (light.type != LightType::point) {
                        if (ImGui::DragFloat3("Direction", &light.direction.x, .01F, -1, 1)) {
                            light.direction = normalized(light.direction, {0, -1, 0});
                        }
                        ImGui::Checkbox("Cast shadow", &light.shadow);
                    }
                    if (light.type == LightType::spot) {
                        ImGui::SliderFloat("Outer cone", &light.outerCone, .05F, 1.5F);
                        light.innerCone = std::min(light.innerCone, light.outerCone - .01F);
                        ImGui::SliderFloat("Inner cone", &light.innerCone, 0, light.outerCone - .01F);
                    }
                    ImGui::PopID();
                }
            } else {
                for (const auto &light : scene.lights) {
                    ImGui::Text("Type %u  Intensity %.2f  Range %.1f", static_cast<unsigned>(light.type),
                                light.intensity, light.range);
                }
            }
        }
        if (ImGui::CollapsingHeader("Materials")) {
            for (unsigned i = 0; i < std::min(16U, static_cast<unsigned>(scene.meshes.size())); ++i) {
                const auto &m = scene.meshes[i].material;
                ImGui::Text("#%u  metal %.2f  rough %.2f  AO %.2f  emission %.2f", i, m.metallic, m.roughness,
                            m.occlusion, m.emission);
            }
        }
    }
    ImGui::End();
}
} // namespace mrr
