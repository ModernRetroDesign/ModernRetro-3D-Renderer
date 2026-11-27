// SPDX-License-Identifier: MIT
#include "RendererCacheGpu.hpp"
#include <ModernRetro3dRenderer/Startup.hpp>
#include <ModernRetro3dRenderer/OfflineScene.hpp>
#include <set>
#include <cstring>
namespace mrr::renderer_tests {
void cacheFixture(IRenderer &renderer,const std::filesystem::path &report,bool clear) {
    startup::Scope phase("original fixture rendering and readback");
    if(std::filesystem::exists(report))throw std::runtime_error("Cache fixture report already exists");
    project::safeRoot(report.parent_path());
    RenderScene scene;scene.camera.eye={4,3,6};scene.camera.target={0,0,0};
    scene.clearColor={.025F,.035F,.05F};scene.captureSceneOnly=true;
    scene.graphics=graphicsPreset(Quality::medium);scene.fixedPresentationSettings=true;
    MeshInstance box{};box.primitive=Primitive::box;box.transform.position={-.7F,0,0};
    box.material.color={.8F,.08F,.12F};box.material.metallic=.2F;box.material.roughness=.35F;
    scene.meshes.push_back(box);box.primitive=Primitive::crystal;box.transform.position={.9F,.15F,0};
    box.material.color={.07F,.55F,.8F};box.material.metallic=.7F;scene.meshes.push_back(box);
    box.primitive=Primitive::box;box.transform.position={0,-.9F,0};box.transform.scale={6,.2F,6};
    box.material.color={.15F,.19F,.21F};box.material.metallic=0;box.material.roughness=.9F;
    scene.meshes.push_back(box);Light light;light.shadow=true;scene.lights.push_back(light);
    RgbaImage image;
    bool rendered{};for(unsigned n=0;n<8&&!rendered;++n)rendered=renderer.render(scene,{},&image);
    if(!rendered)throw std::runtime_error("Cache fixture presentation deferred");
    std::set<std::uint32_t> colors;
    for(std::size_t n=0;n<image.rgba.size();n+=4) {
        std::uint32_t color{};std::memcpy(&color,image.rgba.data()+n,4);colors.insert(color);
    }
    if(colors.size()<16)throw std::runtime_error("Cache fixture did not render usable original geometry");
    scene_capture::writeScreenshot(report.parent_path()/(report.stem().string()+".png"),image);
    startup::timeline().note("controlled original fixture",{{"width",image.width},{"height",image.height},
        {"pixelSha256",project::sha256({reinterpret_cast<const char*>(image.rgba.data()),image.rgba.size()})},
        {"nativeBackendCalls",0},{"nativeStateCalls",0},{"validation",renderer.validationEnabled()},
        {"cacheClearRequested",clear}});
    if(clear) {renderer.clearPipelineCache();renderer.render(scene,{},nullptr);}
}
} // namespace mrr::renderer_tests
