// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/Graphics3D.hpp>
#include <ModernRetro3dRenderer/GameAnalysis.hpp>
#include <algorithm>
#include <set>
#include <stdexcept>

namespace mrr {
GeometryPresentation::~GeometryPresentation() {
    clear();
}
void GeometryPresentation::clear() {
    cachedFrame_.reset();cachedSuppression_.clear();cachedInstances_.clear();
    for (const auto &[key, handle] : meshes_) {
        (void)key;
        renderer_.releaseMesh(handle);
    }
    meshes_.clear();
    for (const auto &[key, handle] : textures_) {
        (void)key;
        renderer_.releaseSpriteTexture(handle);
    }
    textures_.clear();
}
void GeometryPresentation::append(RenderScene &scene,std::shared_ptr<const Graphics3DFrame> frame,std::span<const ObjectId> replaced,bool order) {
    if(!frame||!usableGeometry(*frame))return;
    if(cachedFrame_==frame&&cachedOrder_==order&&std::ranges::equal(cachedSuppression_,replaced)) {
        ++statistics_.immutableHits;scene.preserveMeshOrder=order;
        scene.meshes.insert(scene.meshes.end(),cachedInstances_.begin(),cachedInstances_.end());return;
    }
    RenderScene prepared;append(prepared,*frame,replaced,order);
    cachedFrame_=std::move(frame);cachedOrder_=order;cachedSuppression_.assign(replaced.begin(),replaced.end());cachedInstances_=std::move(prepared.meshes);
    scene.preserveMeshOrder=order;scene.meshes.insert(scene.meshes.end(),cachedInstances_.begin(),cachedInstances_.end());
}
void GeometryPresentation::append(RenderScene &scene, const Graphics3DFrame &frame, std::span<const ObjectId> replaced,
                                  bool preserveSourceOrder) {
    cachedFrame_.reset();cachedInstances_.clear();cachedSuppression_.clear();
    if (!usableGeometry(frame))
        return;
    const auto &draws = preserveSourceOrder ? frame.sourceOrderDraws : frame.draws;
    if (draws.size() > 256 || frame.textures.size() > 64)
        throw std::runtime_error("Source graphics cache budget exceeded");
    scene.preserveMeshOrder = preserveSourceOrder;
    const auto suppressed=[&](const GeometryDraw& draw) {
        return draw.source && std::ranges::find(replaced, draw.source) != replaced.end();
    };
    // Content-qualified keys handle changed geometry and source-name reuse in
    // one frame, while rigid transforms continue to reuse existing buffers.
    std::vector<std::string> meshKeys;
    std::set<std::string> wantedMeshes, wantedTextures;
    for (const auto &draw : draws) {
        statistics_.hashedBytes+=draw.mesh.vertices.size()*sizeof(MeshVertex)+draw.mesh.indices.size()*sizeof(std::uint16_t);
        const auto digest = analysis::contentDigest(std::as_bytes(std::span(draw.mesh.vertices))) ^
                            analysis::contentDigest(std::as_bytes(std::span(draw.mesh.indices)));
        meshKeys.push_back(draw.geometry + "/content/" + std::to_string(digest));
        if (draw.visible && !suppressed(draw))
            wantedMeshes.insert(meshKeys.back());
    }
    std::map<std::string, std::pair<std::string, const RgbaImage *>> imageSources;
    const auto image = [&](const std::string &name, const RgbaImage &pixels) {
        if (!pixels.width)
            return;
        if (!pixels.height || pixels.width > 2048 || pixels.height > 2048 ||
            pixels.rgba.size() != std::size_t(pixels.width) * pixels.height * 4)
            throw std::runtime_error("Malformed captured image");
        const auto digest = analysis::contentDigest(std::as_bytes(std::span(pixels.rgba))) ^
                            (std::uint64_t(pixels.width) << 32) ^ pixels.height;
        const auto key = name + "/content/" + std::to_string(digest);
        statistics_.hashedBytes+=pixels.rgba.size();
        if (imageSources.contains(name) && imageSources.at(name).first != key)
            throw std::runtime_error("Conflicting captured texture identity in one frame");
        imageSources[name] = {key, &pixels};
        wantedTextures.insert(key);
    };
    image(frame.textureIdentity, frame.texture);
    for (const auto &texture : frame.textures)
        image(texture.identity, texture.image);
    if (meshes_.size() >= 32)
        std::erase_if(meshes_, [&](const auto &entry) {
            if (wantedMeshes.contains(entry.first))
                return false;
            renderer_.releaseMesh(entry.second);
            return true;
        });
    if (textures_.size() >= 16)
        std::erase_if(textures_, [&](const auto &entry) {
            if (wantedTextures.contains(entry.first))
                return false;
            renderer_.releaseSpriteTexture(entry.second);
            return true;
        });
    for (const auto &[name, source] : imageSources) {
        (void)name;
        if(textures_.contains(source.first))++statistics_.textureHits;
        if (!textures_.contains(source.first) && textures_.size() < 64)
            textures_.emplace(source.first, renderer_.uploadSpriteTexture(*source.second));
    }
    for (unsigned i = 0; i < draws.size(); ++i) {
        const auto &draw = draws[i];
        if (!draw.visible || suppressed(draw))
            continue;
        auto resource = meshes_.find(meshKeys[i]);
        if(resource!=meshes_.end())++statistics_.meshHits;
        if (resource == meshes_.end()) {
            if (meshes_.size() >= 256)
                continue;
            resource = meshes_.emplace(meshKeys[i], renderer_.uploadMesh(draw.mesh)).first;
        }
        auto material = draw.material;
        if (const auto texture = imageSources.find(draw.texture); texture != imageSources.end()) {
            if (const auto resourceTexture = textures_.find(texture->second.first); resourceTexture != textures_.end())
                material.texture = resourceTexture->second;
        }
        scene.meshes.push_back({Primitive::box, draw.model, material, draw.source, resource->second});
    }
}
} // namespace mrr
