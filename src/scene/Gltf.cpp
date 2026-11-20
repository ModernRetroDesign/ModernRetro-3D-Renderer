// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/Gltf.hpp>
#include <cmath>
#include <cstring>
#include <nlohmann/json.hpp>
#include <stdexcept>
namespace mrr {
GltfMesh readGltfMesh(std::string_view source,
                      const std::function<std::string(std::string_view)> &loadBuffer) {
    using Json = nlohmann::json;
    const auto require = [](bool valid, const char *message) {
        if (!valid) {
            throw std::runtime_error(message);
        }
    };
    const auto json = Json::parse(source);
    require(json.at("asset").at("version") == "2.0", "Expected glTF 2.0");
    require(json.value("extensionsRequired", Json::array()).empty(),
            "Required glTF extensions are unsupported");
    require(json.at("buffers").size() == 1 && json.at("meshes").size() == 1,
            "glTF requires one buffer and one mesh");
    require(json.at("meshes")[0].at("primitives").size() == 1, "glTF requires one triangle primitive");
    for (const auto &node : json.value("nodes", Json::array())) {
        require(!node.contains("matrix") && !node.contains("translation") && !node.contains("rotation") &&
                    !node.contains("scale") && !node.contains("skin"),
                "Bake glTF node transforms before import");
    }
    require(!json.contains("skins") && !json.contains("animations"), "Animated glTF data is unsupported");
    const auto &spec = json.at("buffers")[0];
    const auto uri = spec.at("uri").get<std::string>();
    require(!uri.empty() && uri.size() < 241 && uri.find(':') == std::string::npos &&
                uri.find('%') == std::string::npos && uri.find('\\') == std::string::npos,
            "Unsupported glTF buffer URI");
    const auto bytes = loadBuffer(uri);
    require(bytes.size() <= 4 * 1024 * 1024 && bytes.size() == spec.at("byteLength").get<std::size_t>(),
            "glTF buffer length differs");
    const auto &primitive = json.at("meshes")[0].at("primitives")[0];
    require(primitive.value("mode", 4) == 4 && !primitive.contains("targets"),
            "Expected static glTF triangles");
    struct Access {
        std::size_t offset, stride, count, components;
        unsigned type;
    };
    const auto accessor = [&](unsigned index, std::string_view type) {
        const auto &a = json.at("accessors").at(index);
        require(a.at("type").get<std::string>() == type && !a.contains("sparse") &&
                    !a.value("normalized", false),
                "Unsupported glTF accessor");
        const auto &view = json.at("bufferViews").at(a.at("bufferView").get<unsigned>());
        require(view.value("buffer", 0) == 0, "Unknown glTF buffer");
        const auto component = a.at("componentType").get<unsigned>();
        const std::size_t width = component == 5126 || component == 5125 ? 4
                                  : component == 5123                    ? 2
                                  : component == 5121                    ? 1
                                                                         : 0;
        require(width != 0, "Unsupported glTF component type");
        const std::size_t components = type == "VEC3" ? 3 : type == "VEC2" ? 2 : 1;
        const auto offset = a.value("byteOffset", std::size_t{});
        const auto viewOffset = view.value("byteOffset", std::size_t{});
        const auto length = view.at("byteLength").get<std::size_t>();
        const auto stride = view.value("byteStride", width * components);
        const auto count = a.at("count").get<std::size_t>();
        require(count > 0 && count <= 24576 && stride >= width * components && stride <= 256 &&
                    offset <= length && viewOffset <= bytes.size() && length <= bytes.size() - viewOffset &&
                    (count - 1) <= length / stride && (count - 1) * stride <= length - offset &&
                    width * components <= length - offset - (count - 1) * stride,
                "glTF accessor exceeds its buffer view");
        return Access{viewOffset + offset, stride, count, components, component};
    };
    const auto &attributes = primitive.at("attributes");
    const auto positions = accessor(attributes.at("POSITION").get<unsigned>(), "VEC3");
    const auto normals = accessor(attributes.at("NORMAL").get<unsigned>(), "VEC3");
    require(positions.type == 5126 && normals.type == 5126 && positions.count == normals.count &&
                positions.count <= 8192,
            "glTF vertices require matching float positions and normals");
    const auto readFloat = [&](const Access &a, unsigned vertex, unsigned component) {
        float value{};
        std::memcpy(&value, bytes.data() + a.offset + vertex * a.stride + component * sizeof(float),
                    sizeof(value));
        require(std::isfinite(value) && std::abs(value) < 100000, "Invalid glTF vertex component");
        return value;
    };
    std::optional<Access> uvs;
    if (attributes.contains("TEXCOORD_0")) {
        uvs = accessor(attributes.at("TEXCOORD_0").get<unsigned>(), "VEC2");
        require(uvs->type == 5126 && uvs->count == positions.count, "Invalid glTF UV accessor");
    }
    GltfMesh out;
    for (unsigned i = 0; i < positions.count; ++i) {
        MeshVertex v{{readFloat(positions, i, 0), readFloat(positions, i, 1), readFloat(positions, i, 2)},
                     {readFloat(normals, i, 0), readFloat(normals, i, 1), readFloat(normals, i, 2)},
                     {}};
        require(dot(v.normal, v.normal) > .00001F, "glTF normals must have nonzero length");
        if (uvs) {
            v.uv = {readFloat(*uvs, i, 0), readFloat(*uvs, i, 1)};
        }
        out.mesh.vertices.push_back(v);
    }
    const auto indices = accessor(primitive.at("indices").get<unsigned>(), "SCALAR");
    require(indices.type != 5126 && indices.count % 3 == 0, "Expected integer triangle indices");
    const unsigned width = indices.type == 5125 ? 4 : indices.type == 5123 ? 2 : 1;
    for (unsigned i = 0; i < indices.count; ++i) {
        unsigned value{};
        for (unsigned j = 0; j < width; ++j) {
            value |= unsigned(static_cast<unsigned char>(bytes[indices.offset + i * indices.stride + j]))
                     << (j * 8);
        }
        require(value < positions.count, "glTF index exceeds the vertex count");
        out.mesh.indices.push_back(static_cast<std::uint16_t>(value));
    }
    if (primitive.contains("material")) {
        const auto &material = json.at("materials").at(primitive.at("material").get<unsigned>());
        const auto pbr = material.value("pbrMetallicRoughness", Json::object());
        require(!pbr.contains("baseColorTexture") && !pbr.contains("metallicRoughnessTexture") &&
                    !material.contains("normalTexture") && !material.contains("occlusionTexture") &&
                    !material.contains("emissiveTexture"),
                "Supply glTF texture maps through the visual material profile");
        const auto base = pbr.value("baseColorFactor", std::array<float, 4>{1, 1, 1, 1});
        out.material.color = {base[0], base[1], base[2]};
        out.material.opacity = base[3];
        out.material.metallic = pbr.value("metallicFactor", 1.F);
        out.material.roughness = pbr.value("roughnessFactor", 1.F);
        out.material.doubleSided = material.value("doubleSided", false);
        out.material.alphaCutoff = material.value("alphaCutoff", .5F);
        const auto alpha = material.value("alphaMode", std::string("OPAQUE"));
        require(alpha == "OPAQUE" || alpha == "MASK" || alpha == "BLEND", "Invalid glTF alpha mode");
        out.material.alpha = alpha == "MASK"    ? Material::Alpha::mask
                             : alpha == "BLEND" ? Material::Alpha::blend
                                                : Material::Alpha::opaque;
        for (float v : {base[0], base[1], base[2], base[3], out.material.metallic, out.material.roughness,
                        out.material.alphaCutoff}) {
            require(std::isfinite(v) && v >= 0 && v <= 1, "Invalid glTF material factor");
        }
        const auto emission = material.value("emissiveFactor", std::array<float, 3>{0, 0, 0});
        for (float v : emission) {
            require(std::isfinite(v) && v >= 0 && v <= 1, "Invalid glTF emissive factor");
        }
        out.material.emissiveColor = {emission[0], emission[1], emission[2]};
        out.material.emission = out.material.emissiveColor == Vec3{} ? 0.F : 1.F;
    }
    return out;
}
} // namespace mrr
