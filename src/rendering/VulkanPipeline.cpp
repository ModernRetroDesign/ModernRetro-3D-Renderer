#include "VulkanRenderer.hpp"
#include <ModernRetro3dRenderer/PrimitiveGeometry.hpp>
#include <ModernRetro3dRenderer/Startup.hpp>

#include "scene_frag.hpp"
#include "scene_vert.hpp"
#include "sprite_frag.hpp"
#include "sprite_vert.hpp"
#include "video_vert.hpp"
#include "video_frag.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <span>

namespace mrr {
namespace {

struct Rotation { Vec3 v; float w; };

Rotation rotation(Vec3 angles) {
    const float sx = std::sin(angles.x * .5F), cx = std::cos(angles.x * .5F);
    const float sy = std::sin(angles.y * .5F), cy = std::cos(angles.y * .5F);
    const float sz = std::sin(angles.z * .5F), cz = std::cos(angles.z * .5F);
    const float w = cy * cx * cz + sy * sx * sz;
    const float sign = w < 0 ? -1.F : 1.F;
    return {Vec3{cy * sx * cz + sy * cx * sz, sy * cx * cz - cy * sx * sz,
                 cy * cx * sz - sy * sx * cz} * sign, std::abs(w)};
}

Vec3 rotate(Rotation q, Vec3 p) {
    const auto t = cross(q.v, p) * 2;
    return p + t * q.w + cross(q.v, t);
}

Matrix model(const Transform& transform, Rotation q) {
    const auto p = transform.position;
    const auto scale = transform.scale;
    const auto x = rotate(q, {scale.x, 0, 0}), y = rotate(q, {0, scale.y, 0}), z = rotate(q, {0, 0, scale.z});
    return {x.x, x.y, x.z, 0, y.x, y.y, y.z, 0, z.x, z.y, z.z, 0, p.x, p.y, p.z, 1};
}

using Vertex = MeshVertex;
struct PushConstants {
    Matrix clipFromLocal;
    std::array<float, 4> color;
    std::array<float, 4> surface;
    std::array<float, 4> inverseScale;
    std::array<float, 4> fogColor;
};
static_assert(sizeof(PushConstants) == 128);
constexpr std::uint32_t boxIndices = 36, crystalIndices = 24;
constexpr auto drawStages = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;

// Shader modules only need to survive until pipeline creation completes.
struct ShaderModules {
    VkDevice device;
    std::array<VkShaderModule, 2> handles{};
    ~ShaderModules() {
        for (auto handle : handles) { vkDestroyShaderModule(device, handle, nullptr); }
    }
    void set(std::size_t index, std::span<const std::uint32_t> code) {
        startup::Scope phase("shader module creation");
        VkShaderModuleCreateInfo info{};
        info.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
        info.codeSize = code.size_bytes();
        info.pCode = code.data();
        vkCheck(vkCreateShaderModule(device, &info, nullptr, &handles[index]), "Creating shader module");
    }
};

}  // namespace

VkRenderPass VulkanRenderer::createRenderPass(VkImageLayout colorFinal,bool load) {
    const VkAttachmentDescription attachments[]{
        {0, surfaceFormat_.format, VK_SAMPLE_COUNT_1_BIT, load?VK_ATTACHMENT_LOAD_OP_LOAD:VK_ATTACHMENT_LOAD_OP_CLEAR, VK_ATTACHMENT_STORE_OP_STORE,
            VK_ATTACHMENT_LOAD_OP_DONT_CARE, VK_ATTACHMENT_STORE_OP_DONT_CARE,
            load?VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL:VK_IMAGE_LAYOUT_UNDEFINED, colorFinal},
        {0, depthFormat_, VK_SAMPLE_COUNT_1_BIT, VK_ATTACHMENT_LOAD_OP_CLEAR, VK_ATTACHMENT_STORE_OP_DONT_CARE,
            VK_ATTACHMENT_LOAD_OP_DONT_CARE, VK_ATTACHMENT_STORE_OP_DONT_CARE,
            load?VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL:VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL}
    };
    const VkAttachmentReference color{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    const VkAttachmentReference depth{1, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
    VkSubpassDescription subpass{};
    subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    subpass.colorAttachmentCount = 1;
    subpass.pColorAttachments = &color;
    subpass.pDepthStencilAttachment = &depth;
    const auto stages = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
    // Dependencies remain identical for compatibility with existing framebuffers/pipelines.
    // The recording copy -> load ordering uses an explicit barrier between passes.
    const VkSubpassDependency before{VK_SUBPASS_EXTERNAL, 0, stages, stages, 0,
        VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT, 0};
    VkRenderPassCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    info.attachmentCount = 2;
    info.pAttachments = attachments;
    info.subpassCount = 1;
    info.pSubpasses = &subpass;
    info.dependencyCount = 1;
    info.pDependencies = &before;
    VkRenderPass pass{};
    vkCheck(vkCreateRenderPass(device_, &info, nullptr, &pass), "Creating scene render pass");
    return pass;
}

void VulkanRenderer::createPipeline() {
    ShaderModules shaders{device_};
    shaders.set(0, shaderWords("scene.vert.spv"));
    shaders.set(1, shaderWords("scene.frag.spv"));
    const VkPipelineShaderStageCreateInfo stages[]{
        {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_VERTEX_BIT,
            shaders.handles[0], "main", nullptr},
        {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_FRAGMENT_BIT,
            shaders.handles[1], "main", nullptr}
    };
    const VkVertexInputBindingDescription binding{0, sizeof(Vertex), VK_VERTEX_INPUT_RATE_VERTEX};
    const VkVertexInputAttributeDescription attributes[]{
        {0, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(Vertex, position)},
        {1, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(Vertex, normal)},
        {2, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(Vertex, uv)},
        {3, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(Vertex, color)}
    };
    VkPipelineVertexInputStateCreateInfo vertexInput{};
    vertexInput.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    vertexInput.vertexBindingDescriptionCount = 1;
    vertexInput.pVertexBindingDescriptions = &binding;
    vertexInput.vertexAttributeDescriptionCount = 4;
    vertexInput.pVertexAttributeDescriptions = attributes;
    const VkPushConstantRange range{drawStages, 0, sizeof(PushConstants)};
    VkPipelineLayoutCreateInfo layout{};
    layout.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    layout.setLayoutCount = 1;
    layout.pSetLayouts = &spriteSetLayout_;
    layout.pushConstantRangeCount = 1;
    layout.pPushConstantRanges = &range;
    vkCheck(vkCreatePipelineLayout(device_, &layout, nullptr, &pipelineLayout_), "Creating pipeline layout");

    pipeline_ = makePipeline(pipelineLayout_, stages, vertexInput, true, true, false);
}

void VulkanRenderer::createSpritePipelines() {
    ShaderModules shaders{device_};
    shaders.set(0, shaderWords("sprite.vert.spv"));
    shaders.set(1, shaderWords("sprite.frag.spv"));
    const VkPipelineShaderStageCreateInfo stages[]{
        {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_VERTEX_BIT,
            shaders.handles[0], "main", nullptr},
        {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_FRAGMENT_BIT,
            shaders.handles[1], "main", nullptr}
    };
    const VkPushConstantRange range{drawStages, 0, 112};
    VkPipelineLayoutCreateInfo layout{};
    layout.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    layout.setLayoutCount = 1;
    layout.pSetLayouts = &spriteSetLayout_;
    layout.pushConstantRangeCount = 1;
    layout.pPushConstantRanges = &range;
    vkCheck(vkCreatePipelineLayout(device_, &layout, nullptr, &spriteLayout_), "Creating sprite pipeline layout");

    VkPipelineVertexInputStateCreateInfo vertices{};
    vertices.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    for (unsigned i = 0; i < 4; ++i) {
        spritePipelines_[i] = makePipeline(spriteLayout_, stages, vertices, true, (i & 1) != 0, (i & 2) != 0);
    }
    spritePipelines_[4] = makePipeline(spriteLayout_, stages, vertices, false, false, false);
    spritePipelines_[5] = makePipeline(spriteLayout_, stages, vertices, false, false, true);
    ShaderModules video{device_};video.set(0,shaderWords("video.vert.spv"));video.set(1,shaderWords("video.frag.spv"));
    const VkPipelineShaderStageCreateInfo videoStages[]{
        {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,nullptr,0,VK_SHADER_STAGE_VERTEX_BIT,video.handles[0],"main",nullptr},
        {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,nullptr,0,VK_SHADER_STAGE_FRAGMENT_BIT,video.handles[1],"main",nullptr}};
    const std::array videoLayouts{spriteSetLayout_,videoGradeSetLayout_};layout.setLayoutCount=unsigned(videoLayouts.size());layout.pSetLayouts=videoLayouts.data();
    vkCheck(vkCreatePipelineLayout(device_,&layout,nullptr,&videoGradeLayout_),"Creating video grade pipeline layout");
    videoGradePipeline_=makePipeline(videoGradeLayout_,videoStages,vertices,false,false,true);
}

VkPipeline VulkanRenderer::makePipeline(VkPipelineLayout layout, std::span<const VkPipelineShaderStageCreateInfo> stages,
    const VkPipelineVertexInputStateCreateInfo& vertexInput, bool testDepth, bool writeDepth, bool alphaBlend,
    VkRenderPass pass, unsigned colorCount, bool overwriteAuxiliary) {
    VkPipelineInputAssemblyStateCreateInfo assembly{};
    assembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkPipelineViewportStateCreateInfo viewport{};
    viewport.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    viewport.viewportCount = 1;
    viewport.scissorCount = 1;
    VkPipelineRasterizationStateCreateInfo raster{};
    raster.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    raster.polygonMode = VK_POLYGON_MODE_FILL;
    raster.cullMode = VK_CULL_MODE_NONE;
    raster.lineWidth = 1;
    VkPipelineMultisampleStateCreateInfo samples{};
    samples.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    samples.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineDepthStencilStateCreateInfo depth{};
    depth.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
    depth.depthTestEnable = testDepth;
    depth.depthWriteEnable = writeDepth;
    depth.depthCompareOp = VK_COMPARE_OP_LESS;
    VkPipelineColorBlendAttachmentState color{};
    color.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
        VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    color.blendEnable = alphaBlend;
    color.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
    color.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    color.colorBlendOp = VK_BLEND_OP_ADD;
    color.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
    color.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    color.alphaBlendOp = VK_BLEND_OP_ADD;
    VkPipelineColorBlendStateCreateInfo blend{};
    blend.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    std::array colors{color,color};
    if(overwriteAuxiliary) colors[1].blendEnable=VK_FALSE;
    blend.attachmentCount = colorCount;
    blend.pAttachments = colors.data();
    const VkDynamicState states[]{VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dynamic{};
    dynamic.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    dynamic.dynamicStateCount = 2;
    dynamic.pDynamicStates = states;

    VkGraphicsPipelineCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    info.stageCount = static_cast<std::uint32_t>(stages.size());
    info.pStages = stages.data();
    info.pVertexInputState = &vertexInput;
    info.pInputAssemblyState = &assembly;
    info.pViewportState = &viewport;
    info.pRasterizationState = &raster;
    info.pMultisampleState = &samples;
    info.pDepthStencilState = &depth;
    info.pColorBlendState = &blend;
    info.pDynamicState = &dynamic;
    info.layout = layout;
    info.renderPass = pass ? pass : renderPass_;
    VkPipeline pipeline{};
    const auto creationStarted=startup::Clock::now();
    const auto result=vkCreateGraphicsPipelines(device_,pipelineCache_,1,&info,nullptr,&pipeline);
    cacheStatistics_.pipelineMilliseconds+=std::chrono::duration<double,std::milli>(startup::Clock::now()-creationStarted).count();
    if(result==VK_SUCCESS)++cacheStatistics_.pipelines;
    if (result!=VK_SUCCESS) { vkDestroyPipeline(device_,pipeline,nullptr); }
    vkCheck(result,"Creating graphics pipeline");
    return pipeline;
}

void VulkanRenderer::createGeometry() {
    auto box=primitiveGeometry(Primitive::box);
    auto crystal=primitiveGeometry(Primitive::crystal);
    auto vertices=std::move(box.vertices);auto indices=std::move(box.indices);
    const auto base=static_cast<std::uint16_t>(vertices.size());
    vertices.insert(vertices.end(),crystal.vertices.begin(),crystal.vertices.end());
    for(auto index:crystal.indices)indices.push_back(static_cast<std::uint16_t>(base+index));

    indexOffset_ = vertices.size() * sizeof(Vertex);
    VkBufferCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    info.size = indexOffset_ + indices.size() * sizeof(std::uint16_t);
    info.usage = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT;
    info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    vkCheck(vkCreateBuffer(device_, &info, nullptr, &geometry_), "Creating demo geometry buffer");
    VkMemoryRequirements requirements{};
    vkGetBufferMemoryRequirements(device_, geometry_, &requirements);
    VkMemoryAllocateInfo allocation{};
    allocation.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    allocation.allocationSize = requirements.size;
    allocation.memoryTypeIndex = memoryType(requirements.memoryTypeBits,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT, VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    vkCheck(vkAllocateMemory(device_, &allocation, nullptr, &geometryMemory_), "Allocating demo geometry");
    vkCheck(vkBindBufferMemory(device_, geometry_, geometryMemory_, 0), "Binding demo geometry");

    void* mapped = nullptr;
    vkCheck(vkMapMemory(device_, geometryMemory_, 0, VK_WHOLE_SIZE, 0, &mapped), "Mapping demo geometry");
    std::memcpy(mapped, vertices.data(), static_cast<std::size_t>(indexOffset_));
    std::memcpy(static_cast<std::byte*>(mapped) + indexOffset_, indices.data(), indices.size() * sizeof(std::uint16_t));
    VkResult flushed = VK_SUCCESS;
    if (!(memoryProperties_.memoryTypes[allocation.memoryTypeIndex].propertyFlags & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)) {
        const VkMappedMemoryRange range{VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE, nullptr, geometryMemory_, 0, VK_WHOLE_SIZE};
        flushed = vkFlushMappedMemoryRanges(device_, 1, &range);
    }
    vkUnmapMemory(device_, geometryMemory_);
    vkCheck(flushed, "Flushing demo geometry");
}

void VulkanRenderer::setViewport(VkExtent2D extent) const {
    const VkViewport viewport{0, 0, static_cast<float>(extent.width), static_cast<float>(extent.height), 0, 1};
    const VkRect2D scissor{{0, 0}, extent};
    vkCmdSetViewport(command_, 0, 1, &viewport);
    vkCmdSetScissor(command_, 0, 1, &scissor);
}

bool VulkanRenderer::unormSurface() const noexcept {
    return surfaceFormat_.format == VK_FORMAT_B8G8R8A8_UNORM || surfaceFormat_.format == VK_FORMAT_R8G8B8A8_UNORM;
}

void VulkanRenderer::drawScene(const RenderScene& scene, VkExtent2D size, Viewport screen) {
    setViewport(size);
    const auto world = clipFromWorld(scene.camera, static_cast<float>(size.width) / static_cast<float>(size.height));
    const auto screenClip = screenProjection(scene.pixels, screen, size.width, size.height);
    if (!scene.backgrounds.empty()) {
        boundSpritePipeline_ = {};
        boundSpriteDescriptor_ = {};
        const VkRect2D scissor{{static_cast<std::int32_t>(screen.x), static_cast<std::int32_t>(screen.y)},
                              {static_cast<std::uint32_t>(screen.width), static_cast<std::uint32_t>(screen.height)}};
        vkCmdSetScissor(command_, 0, 1, &scissor);
        for (const auto& sprite : scene.backgrounds) {
            const auto texture = textures_.find(sprite.texture);
            if (!sprite.visible || texture == textures_.end()) { continue; }
            const auto plane = spritePlane(sprite, scene.camera, scene.pixels.snapScreenSprites);
            const auto descriptor = texture->second.descriptors[sprite.style.filter == SpriteFilter::linear ? 1 : 0];
            drawSprite(sprite, multiply(screenClip, spriteTransform(plane)), descriptor, unormSurface());
        }
        setViewport(size);
    }
    drawMeshes(scene, world);
    drawSprites(scene, world, screenClip, screen);
}

void VulkanRenderer::drawMeshes(const RenderScene& scene, const Matrix& clip) const {
    vkCmdBindPipeline(command_, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline_);
    const VkDeviceSize offset = 0;
    const bool unorm = unormSurface();
    VkDescriptorSet boundTexture{};
    VkBuffer boundBuffer{};
    for (const auto& instance : scene.meshes) {
        if(!instance.visible)continue;
        const auto mesh = meshes_.find(instance.mesh);
        if (instance.mesh && mesh == meshes_.end()) { continue; }
        const bool external = mesh != meshes_.end();
        const auto buffer = external ? mesh->second.data->buffer : geometry_;
        if (buffer != boundBuffer) {
            vkCmdBindVertexBuffers(command_, 0, 1, &buffer, &offset);
            vkCmdBindIndexBuffer(command_, buffer, external ? mesh->second.indexOffset : indexOffset_, VK_INDEX_TYPE_UINT16);
            boundBuffer = buffer;
        }
        auto texture = textures_.find(instance.material.texture);
        if (texture == textures_.end()) { texture = textures_.find(whiteTexture_); }
        const auto descriptor = texture->second.descriptors[instance.material.filter == SpriteFilter::linear ? 1 : 0];
        if (descriptor != boundTexture) {
            vkCmdBindDescriptorSets(command_, VK_PIPELINE_BIND_POINT_GRAPHICS, pipelineLayout_, 0, 1, &descriptor, 0, nullptr);
            boundTexture = descriptor;
        }
        const auto& transform = instance.transform;
        const auto q = rotation(transform.rotation);
        const auto color = instance.material.color;
        const auto scale = transform.scale;
        const unsigned flags = (unorm ? 1U : 0U) |
            ((std::clamp(instance.uvRepeat[0], 1U, 8U) - 1) << 1) |
            ((std::clamp(instance.uvRepeat[1], 1U, 8U) - 1) << 4);
        const PushConstants push{multiply(clip, model(transform, q)),
            {color.x, color.y, color.z, static_cast<float>(flags)},
            {q.v.x, q.v.y, instance.material.pattern, instance.material.emission},
            {1 / scale.x, 1 / scale.y, 1 / scale.z, instance.material.lighting},
            {scene.clearColor.x, scene.clearColor.y, scene.clearColor.z, q.v.z}};
        vkCmdPushConstants(command_, pipelineLayout_, drawStages, 0, sizeof(push), &push);
        const bool crystal = instance.primitive == Primitive::crystal;
        const auto count = external ? mesh->second.indexCount : crystal ? crystalIndices : boxIndices;
        vkCmdDrawIndexed(command_, count, 1, !external && crystal ? boxIndices : 0, 0, 0);
    }
}

MeshId VulkanRenderer::uploadMesh(const MeshData& mesh) {
    if(std::ranges::any_of(mesh.vertices,[](const auto &v){return std::ranges::any_of(v.weights,[](float w){return w>0;});})&&!advanced_)
        throw std::runtime_error("Skeletal meshes require the advanced Vulkan pipeline; previous presentation retained");
    const auto vertices = std::span(mesh.vertices);
    const auto indices = std::span(mesh.indices);
    if (vertices.size() < 3 || vertices.size() > 8192 || indices.empty() || indices.size() > 24'576 ||
        indices.size() % 3 || std::ranges::any_of(indices, [&](auto index) { return index >= vertices.size(); })) {
        throw std::runtime_error("Invalid replacement mesh topology");
    }
    if (meshes_.size() >= 64 || !nextMesh_) { throw std::runtime_error("Replacement mesh cache is full"); }
    std::vector<std::optional<Bounds>> jointBounds;
    for(const auto &v:vertices) {
        float sum{};
        for(unsigned k=0;k<4;++k) {
            const float w=v.weights[k];
            if(!std::isfinite(w)||w<0||v.joints[k]>=128) throw std::runtime_error("Invalid GPU skin influence");
            sum+=w;if(!w)continue;
            if(jointBounds.size()<=v.joints[k])jointBounds.resize(v.joints[k]+1);
            auto &b=jointBounds[v.joints[k]];
            if(!b)b=Bounds{v.position,v.position};
            b->min={std::min(b->min.x,v.position.x),std::min(b->min.y,v.position.y),std::min(b->min.z,v.position.z)};
            b->max={std::max(b->max.x,v.position.x),std::max(b->max.y,v.position.y),std::max(b->max.z,v.position.z)};
        }
        if(sum!=0&&std::abs(sum-1)>.002F)throw std::runtime_error("Unnormalized GPU skin weights");
    }
    auto data = makeHostBuffer(vertices.size_bytes() + indices.size_bytes(),
                               VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT);
    std::memcpy(data->mapped, vertices.data(), vertices.size_bytes());
    std::memcpy(static_cast<char*>(data->mapped) + vertices.size_bytes(), indices.data(), indices.size_bytes());
    if (!data->coherent) {
        const VkMappedMemoryRange range{VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE, nullptr, data->memory, 0, VK_WHOLE_SIZE};
        vkCheck(vkFlushMappedMemoryRanges(device_, 1, &range), "Flushing replacement mesh upload");
    }
    const auto id = nextMesh_++;
    Bounds bounds{vertices.front().position,vertices.front().position};
    for (const auto& vertex : vertices) {
        bounds.min={std::min(bounds.min.x,vertex.position.x),std::min(bounds.min.y,vertex.position.y),std::min(bounds.min.z,vertex.position.z)};
        bounds.max={std::max(bounds.max.x,vertex.position.x),std::max(bounds.max.y,vertex.position.y),std::max(bounds.max.z,vertex.position.z)};
    }
    meshes_.emplace(id, GpuMesh{std::move(data), vertices.size_bytes(), static_cast<std::uint32_t>(indices.size()),bounds,std::move(jointBounds)});
    ++resources_.meshUploads;
    return id;
}

void VulkanRenderer::releaseMesh(MeshId id) {
    if (!meshes_.contains(id)) { return; }
    vkCheck(vkDeviceWaitIdle(device_), "Waiting to release replacement mesh");
    meshes_.erase(id);
    ++resources_.releasedMeshes;
}

}  // namespace mrr
