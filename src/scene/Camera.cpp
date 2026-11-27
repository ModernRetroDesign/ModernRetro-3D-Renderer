#include <ModernRetro3dRenderer/Camera.hpp>

#include <algorithm>
#include <cmath>

namespace mrr {

Vec3 normalized(Vec3 v, Vec3 fallback) {
    const float squared = dot(v, v);
    return std::isfinite(squared) && squared > 1e-10F ? v * (1.0F / std::sqrt(squared)) : fallback;
}

CameraBasis cameraBasis(const CameraState& camera) {
    const auto forward = normalized(camera.target - camera.eye, {0, 0, -1});
    const auto fallback = std::abs(forward.y) < 0.99F ? Vec3{0, 1, 0} : Vec3{0, 0, -1};
    const auto crossUp = cross(forward, normalized(camera.up, fallback));
    const auto reliableUp = dot(crossUp, crossUp) > 0.0001F ? crossUp : cross(forward, fallback);
    const auto right = normalized(reliableUp, {1, 0, 0});
    return {right, cross(right, forward), forward};
}

Matrix multiply(const Matrix& a, const Matrix& b) {
    Matrix result{};
    for (std::size_t col = 0; col < 4; ++col) {
        for (std::size_t row = 0; row < 4; ++row) {
            for (std::size_t k = 0; k < 4; ++k) { result[col * 4 + row] += a[k * 4 + row] * b[col * 4 + k]; }
        }
    }
    return result;
}

Matrix modelFromTransform(const Transform& t) {
    const float cx=std::cos(t.rotation.x),sx=std::sin(t.rotation.x);
    const float cy=std::cos(t.rotation.y),sy=std::sin(t.rotation.y);
    const float cz=std::cos(t.rotation.z),sz=std::sin(t.rotation.z);
    const Matrix x{1,0,0,0,0,cx,sx,0,0,-sx,cx,0,0,0,0,1};
    const Matrix y{cy,0,-sy,0,0,1,0,0,sy,0,cy,0,0,0,0,1};
    const Matrix z{cz,sz,0,0,-sz,cz,0,0,0,0,1,0,0,0,0,1};
    auto r=multiply(multiply(y,x),z);
    for(unsigned i=0;i<3;++i){r[i]*=t.scale.x;r[4+i]*=t.scale.y;r[8+i]*=t.scale.z;}
    r[12]=t.position.x;r[13]=t.position.y;r[14]=t.position.z;return r;
}
Matrix clipFromWorld(const CameraState& camera, float aspect) {
    const auto [r, u, f] = cameraBasis(camera);
    const Matrix view{r.x, u.x, -f.x, 0, r.y, u.y, -f.y, 0, r.z, u.z, -f.z, 0,
                      -dot(r, camera.eye), -dot(u, camera.eye), dot(f, camera.eye), 1};
    const float near = std::isfinite(camera.nearPlane) && camera.nearPlane > 0 ? camera.nearPlane : 0.08F;
    const float far = std::isfinite(camera.farPlane) && camera.farPlane > near ? camera.farPlane : near + 100.0F;
    const float depth = 1.0F / (near - far);
    aspect = std::isfinite(aspect) && aspect > 0 ? aspect : 1;
    if (camera.projection == Projection::orthographic) {
        const float scale = 2.0F / (std::isfinite(camera.orthoHeight) ? std::max(camera.orthoHeight, 0.01F) : 8.0F);
        return multiply({scale / aspect, 0, 0, 0, 0, -scale, 0, 0,
                         0, 0, depth, 0, 0, 0, near * depth, 1}, view);
    }
    const float fov = std::isfinite(camera.verticalFov) ? std::clamp(camera.verticalFov, 0.01F, 3.10F) : 0.72F;
    const float scale = 1.0F / std::tan(fov * 0.5F);
    return multiply({scale / aspect, 0, 0, 0, 0, -scale, 0, 0,
                     0, 0, far * depth, -1, 0, 0, far * near * depth, 0}, view);
}

std::optional<Vec3> projectToNdc(const Matrix& m, Vec3 p) {
    const float w = m[3] * p.x + m[7] * p.y + m[11] * p.z + m[15];
    if (!std::isfinite(w) || w <= 1e-6F) { return std::nullopt; }
    return Vec3{(m[0] * p.x + m[4] * p.y + m[8] * p.z + m[12]) / w,
                (m[1] * p.x + m[5] * p.y + m[9] * p.z + m[13]) / w,
                (m[2] * p.x + m[6] * p.y + m[10] * p.z + m[14]) / w};
}

Viewport pixelViewport(const PixelSettings& settings, unsigned width, unsigned height) {
    const float w = static_cast<float>(width), h = static_cast<float>(height);
    if (!width || !height || !settings.preserveAspect || !settings.width || !settings.height) { return {0, 0, w, h}; }
    const float baseW = static_cast<float>(settings.width), baseH = static_cast<float>(settings.height);
    float scale = std::min(w / baseW, h / baseH);
    if (settings.integerScale && scale >= 1) { scale = std::floor(scale); }
    const float scaledW = std::clamp(std::round(baseW * scale), 1.0F, w);
    const float scaledH = std::clamp(std::round(baseH * scale), 1.0F, h);
    return {std::floor((w - scaledW) / 2), std::floor((h - scaledH) / 2), scaledW, scaledH};
}

}  // namespace mrr
