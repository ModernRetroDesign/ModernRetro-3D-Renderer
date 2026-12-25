// SPDX-License-Identifier: MIT
#define SDL_MAIN_HANDLED
#include "OfflineViewer.hpp"
#include "../application/ApplicationUi.hpp"
#ifdef MRR_CAPTURE_TESTING
#include "../../tests/InterfaceGpu.hpp"
#endif
#include "../application/SpriteAssets.hpp"
#include "../rendering/VulkanRenderer.hpp"
#include "SceneCaptureJson.hpp"
#include <ModernRetro3dRenderer/Gltf.hpp>
#include <ModernRetro3dRenderer/OfflineScene.hpp>
#include <ModernRetro3dRenderer/Startup.hpp>
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <backends/imgui_impl_sdl3.h>
#include <cmath>
#include <cstring>
#include <imgui.h>
#include <iostream>
#ifdef MRR_CAPTURE_TESTING
#include "../../tests/SceneCaptureGpu.hpp"
#include "../../tests/RendererCacheGpu.hpp"
#include "../../tests/RendererDisplayGpu.hpp"
#include "../../tests/RendererRecordingGpu.hpp"
#include "../../tests/RendererOutputGpu.hpp"
#endif
namespace mrr::scene_capture {
namespace {
using Clock = std::chrono::steady_clock;
bool vectorControl(const char *label, Json &j) {
    float v[3]{j.at("x").get<float>(), j.at("y").get<float>(), j.at("z").get<float>()};
    if (!ImGui::DragFloat3(label, v, .025F))
        return false;
    j = {{"x", v[0]}, {"y", v[1]}, {"z", v[2]}};
    return true;
}
bool scalar(const char *label, Json &j, float min, float max) {
    float v = j.get<float>();
    if (!ImGui::SliderFloat(label, &v, min, max))
        return false;
    j = v;
    return true;
}
bool boolean(const char *label, Json &j) {
    auto value = j.get<bool>();
    if (!ImGui::Checkbox(label, &value))
        return false;
    j = value;
    return true;
}
struct EndScope {
    void (*end)();
    ~EndScope() { end(); }
};
std::size_t instanceIndex(const Packet &packet, std::size_t selected) {
    const auto &object = packet.objects.at(selected);
    if (object.contains("instanceIndex"))
        return object.at("instanceIndex").get<std::size_t>();
    // Early v1 evidence used opaque IDs with a global counter. Its sealed row
    // order, kind and source association are validated by the loader.
    std::size_t index{};
    for (std::size_t i = 0; i < selected; ++i)
        if (packet.objects[i].at("kind") == object.at("kind"))
            ++index;
    return index;
}
struct Editor {
    static bool matches(const std::unique_ptr<Loaded> &gpu, Snapshot p) {
        return gpu && gpu->packet()->origin.id == p->origin.id &&
               ((!p->resourceDigest.empty() && p->resourceDigest == gpu->packet()->resourceDigest) ||
                (gpu->packet()->textures == p->textures && gpu->packet()->meshes == p->meshes));
    }
    std::unique_ptr<Workspace> workspace;
    std::unique_ptr<Loaded> uploaded, originalUploaded;
    IRenderer &renderer;
    std::string message;
    char capturePath[1024]{}, projectPath[1024]{}, outputPath[1024] = "out/offline-screenshots", note[1024]{};
    int selected = -1, mode = 0;
    bool photoMode{},photoSelectPending{};
    std::vector<PhotoMove> photoMovesPending;
    std::string photoSavePending,photoExportPending;
    std::optional<std::size_t> photoRestorePending,photoDeletePending;
    char bookmarkName[97]="Viewpoint";
    std::optional<std::size_t> bookmarkRestorePending;
    char assetPath[1024]{};
    bool importTexturePending{}, importMeshPending{};
    bool compositionPending{};
    std::optional<bool> openPending;
    std::string restorePending;
    bool comparePending{}, screenshotPending{}, guides{}, uiVisible = true, includeGuides{}, native{},
                                                          showUI = true;
    float split = .5F;
    float comparisonZoom = 1;
    int screenshotWidth{}, screenshotHeight{};
    bool presentationReady = true;
    bool exitRequested{}, exitReady{};
    std::string qualificationFailure;
    bool wireframe = true, bounds = true, axes = true, ids = true, frustum{};
    RgbaImage comparisonA, comparisonB, comparisonImage, lastScreenshot;
    TextureId comparisonTexture{}, preview{};
    explicit Editor(IRenderer &r) : renderer(r) {}
    ~Editor() {
        if (comparisonTexture)
            renderer.releaseSpriteTexture(comparisonTexture);
        if (preview)
            renderer.releaseSpriteTexture(preview);
    }
    void open(bool create) {
        startup::Scope phase("offline project and capture validation and upload");
        if (workspace && workspace->session().dirty())
            throw std::runtime_error(
                "Save the current project before opening another; current edits were retained");
        auto candidate = create ? Workspace::create(projectPath, capturePath) : Workspace::open(projectPath);
        auto resources = std::make_unique<Loaded>(renderer, candidate->base());
        if (workspace)
            workspace->session().close(project::Close::save);
        uploaded = std::move(resources);
        originalUploaded.reset();
        workspace = std::move(candidate);
        selected = workspace->base()->objects.empty() ? -1 : 0;
        message = "Opened immutable presentation without game media or native execution.";
    }
    void requestExit() {
        if (!workspace) {
            exitReady = true;
            return;
        }
        if (!workspace->session().dirty()) {
            try {
                workspace->session().close(project::Close::save);
                exitReady = true;
                return;
            } catch (const std::exception &e) {
                message = e.what();
            }
        }
        exitRequested = true;
    }
    void drawExit() {
        if (!exitRequested)
            return;
        ImGui::OpenPopup("Unsaved captured project###Unsaved offline project");
        if (ImGui::BeginPopupModal("Unsaved captured project###Unsaved offline project", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::TextUnformatted("Save the current project before closing?");
            ImGui::TextWrapped("%s", message.c_str());
            for (auto [name, action] : {std::pair{"Save and close", project::Close::save},
                                        std::pair{"Discard unsaved edits", project::Close::discard},
                                        std::pair{"Cancel", project::Close::cancel}}) {
                if (ImGui::Button(name)) {
                    try {
                        if (action == project::Close::cancel) {
                            exitRequested = false;
                            ImGui::CloseCurrentPopup();
                        } else if (workspace->session().close(action)) {
                            exitRequested = false;
                            exitReady = true;
                            ImGui::CloseCurrentPopup();
                        }
                    } catch (const std::exception &e) {
                        message = e.what();
                    }
                }
                ImGui::SameLine();
            }
            ImGui::NewLine();
            ImGui::EndPopup();
        }
    }
    RenderScene scene(bool original = false) {
        auto packet = original ? workspace->base() : workspace->draft();
        auto *gpu = matches(uploaded, packet)           ? uploaded.get()
                    : matches(originalUploaded, packet) ? originalUploaded.get()
                                                        : nullptr;
        if (!gpu)
            throw std::runtime_error(
                "Draft resources have not been activated; previous presentation retained");
        auto s = gpu->resolve(packet);
        // Both comparison renders use the current editor camera; source camera evidence is immutable.
        s.camera = workspace->draft()->scene.camera;
        s.captureSceneOnly = true;
        if (!showUI)
            s.ui.reset();
        if (native && s.originalFrame)
            s.sourceView = s.originalFrame;
        return s;
    }
    void synchronizeResources() {
        auto packet = workspace->resources();
        if (matches(uploaded, packet))
            return;
        if (matches(originalUploaded, packet))
            return;
        auto candidate = std::make_unique<Loaded>(renderer, packet);
        if (!originalUploaded)
            originalUploaded = std::move(uploaded);
        uploaded = std::move(candidate);
    }
    void restoreRevision(std::string id) {
        auto &session = workspace->session();
        auto document = session.vault().revision(id);
        if (document.id != session.document().id || document.target != session.document().target ||
            !document.authoring.contains("offlineScene") ||
            document.files.at("private/offline/base.mrrscene").sha256 != workspace->base()->fileDigest)
            throw std::runtime_error(
                "Saved authoring revision does not contain this immutable capture and target");
        auto source = workspace->base();
        const auto &state = document.authoring.at("offlineScene");
        if (state.contains("resourceFile")) {
            const auto &file = document.files.at(state.at("resourceFile").get<std::string>());
            session.vault().verify(file);
            source = read(session.vault().blob(file));
        }
        (void)derive(source, state.at("scene"));
        std::unique_ptr<Loaded> candidate;
        if (!matches(uploaded, source) && !matches(originalUploaded, source))
            candidate = std::make_unique<Loaded>(renderer, source);
        session.edit("Restore saved authoring revision", [&](auto &d) { d = document; });
        if (candidate) {
            if (!originalUploaded)
                originalUploaded = std::move(uploaded);
            uploaded = std::move(candidate);
        }
        message = "Restored authoring revision; native gameplay was not loaded or executed.";
    }
    void importAsset(bool texture) {
        if (!workspace || selected < 0)
            throw std::runtime_error("Select a captured object first");
        const auto &object = workspace->base()->objects.at(std::size_t(selected));
        const auto id = object.at("id").get<std::string>();
        const auto index = instanceIndex(*workspace->base(), std::size_t(selected));
        const auto path = std::filesystem::absolute(assetPath);
        project::safeRoot(path.parent_path());
        const auto checked = project::confined(path.parent_path(), path.filename().generic_string());
        const auto bytes = project::readFile(checked, 64ULL * 1024 * 1024);
        auto identity = project::sha256(bytes);
        Snapshot replacement;
        if (texture) {
            if (bytes.size() < 24)
                throw std::runtime_error("PNG header is truncated");
            auto be = [&](std::size_t at) {
                unsigned n{};
                for (unsigned i = 0; i < 4; ++i)
                    n = (n << 8) | static_cast<unsigned char>(bytes[at + i]);
                return n;
            };
            SpriteAtlas atlas;
            atlas.texture = checked;
            atlas.width = be(16);
            atlas.height = be(20);
            if (!atlas.width || !atlas.height || atlas.width > 4096 || atlas.height > 4096)
                throw std::runtime_error("Replacement PNG exceeds renderer bounds");
            auto source = workspace->draft();
            TextureId local{};
            if (object.at("kind") == "mesh")
                local = source->scene.meshes.at(index).material.texture;
            else if (object.at("kind") == "sprite")
                local = source->scene.sprites.at(index).texture;
            else
                local = source->scene.backgrounds.at(index).texture;
            if (!local)
                throw std::runtime_error("Selected instance has no texture slot to replace");
            replacement =
                replaceTexture(source, local, {loadAtlasImage(atlas), source->textures.at(local)->linearData},
                               "png-sha256:" + identity);
        } else {
            if (object.at("kind") != "mesh")
                throw std::runtime_error("Select a mesh for static glTF replacement");
            if (bytes.size() > 4 * 1024 * 1024)
                throw std::runtime_error("glTF JSON metadata exceeds the bounded import size");
            std::size_t nodes{};
            (void)Json::parse(bytes, [&](int depth, Json::parse_event_t, Json &value) {
                if (depth > 40 || ++nodes > 500000 ||
                    (value.is_string() && value.get_ref<const std::string &>().size() > 65536))
                    throw std::runtime_error("glTF JSON nesting/node/string budget exceeded");
                return true;
            });
            Json closure = Json::array();
            auto mesh = readGltfMesh(bytes, [&](std::string_view relative) {
                auto file = project::confined(checked.parent_path(), project::safeRelative(relative));
                auto data = project::readFile(file, 64ULL * 1024 * 1024);
                closure.push_back({{"relative", relative}, {"sha256", project::sha256(data)}});
                return data;
            });
            identity = project::sha256(identity + closure.dump());
            replacement = replaceMesh(workspace->draft(), index, std::move(mesh.mesh), mesh.material,
                                      "gltf-sha256:" + identity);
        }
        std::unique_ptr<Loaded> candidate;
        workspace->replace(replacement, identity,
                           [&](auto p) { candidate = std::make_unique<Loaded>(renderer, p); });
        if (!originalUploaded)
            originalUploaded = std::move(uploaded);
        uploaded = std::move(candidate);
        message = "Validated replacement activated; original immutable capture retained. Shared texture "
                  "changes affect every captured use.";
    }
    void compose() { compositionPending = true; }
    void composeNow() {
        if (comparisonA.rgba.empty())
            return;
        auto metrics = compatibility::compareImages(comparisonA, comparisonB);
        if (!metrics.unavailable.empty())
            throw std::runtime_error(metrics.unavailable);
        if (mode == 1)
            comparisonImage = metrics.sideBySide;
        else if (mode == 2) {
            comparisonImage = comparisonB;
            auto column = unsigned(split * float(comparisonB.width));
            for (unsigned y = 0; y < comparisonB.height; ++y)
                for (unsigned x = 0; x < column; ++x)
                    for (unsigned c = 0; c < 4; ++c)
                        comparisonImage.rgba[(std::size_t(y) * comparisonB.width + x) * 4 + c] =
                            comparisonA.rgba[(std::size_t(y) * comparisonA.width + x) * 4 + c];
        } else if (mode == 3)
            comparisonImage = metrics.overlay;
        else if (mode == 4)
            comparisonImage = metrics.difference;
        else
            comparisonImage = mode == 5 ? comparisonA : comparisonB;
        const auto candidate = renderer.uploadSpriteTexture(comparisonImage);
        if (comparisonTexture)
            renderer.releaseSpriteTexture(comparisonTexture);
        comparisonTexture = candidate;
    }
    void drawGuides(const RenderScene &resolved) {
        if (!guides || !workspace)
            return;
        const auto size = ImGui::GetIO().DisplaySize;
        auto vp = pixelViewport(resolved.pixels, unsigned(size.x), unsigned(size.y));
        if (resolved.sourceView) {
            if (resolved.sourceView->mode == SourceViewMode::original)
                return;
            PixelSettings display{resolved.sourceView->width, resolved.sourceView->height, false, true,
                                  false};
            const auto half = unsigned(size.x) / 2;
            vp = pixelViewport(display, unsigned(size.x) - half, unsigned(size.y));
            vp.x += float(half);
        }
        const auto aspect =
            resolved.pixels.lowResolution ? float(resolved.pixels.width) / float(resolved.pixels.height)
            : resolved.graphics.enabled && !resolved.preserveWorldAspect && !resolved.sourceView
                ? size.x / size.y
                : vp.width / vp.height;
        const auto clip = clipFromWorld(resolved.camera, aspect);
        auto *draw = ImGui::GetBackgroundDrawList();
        auto project = [&](Vec3 p) -> std::optional<ImVec2> {
            auto v = projectToNdc(clip, p);
            if (!v || v->z < 0 || v->z > 1)
                return {};
            return ImVec2{vp.x + (v->x + 1) * vp.width * .5F, vp.y + (v->y + 1) * vp.height * .5F};
        };
        auto line = [&](Vec3 a, Vec3 b, ImU32 color) {
            auto x = project(a), y = project(b);
            if (x && y)
                draw->AddLine(*x, *y, color);
        };
        if (axes) {
            line({0, 0, 0}, {2, 0, 0}, IM_COL32(255, 80, 80, 255));
            line({0, 0, 0}, {0, 2, 0}, IM_COL32(80, 255, 80, 255));
            line({0, 0, 0}, {0, 0, 2}, IM_COL32(80, 140, 255, 255));
        }
        if (frustum) {
            const auto &camera = workspace->base()->scene.camera;
            const auto basis = cameraBasis(camera);
            Vec3 corners[8];
            for (unsigned plane = 0; plane < 2; ++plane) {
                const auto distance = plane ? camera.farPlane : camera.nearPlane;
                const auto height = camera.projection == Projection::orthographic
                                        ? camera.orthoHeight * .5F
                                        : std::tan(camera.verticalFov * .5F) * distance;
                for (unsigned i = 0; i < 4; ++i)
                    corners[plane * 4 + i] = camera.eye + basis.forward * distance +
                                             basis.right * ((i & 1 ? 1.F : -1.F) * height * aspect) +
                                             basis.up * ((i & 2 ? 1.F : -1.F) * height);
            }
            for (unsigned plane = 0; plane < 2; ++plane)
                for (auto pair : {std::pair{0U, 1U}, std::pair{1U, 3U}, std::pair{3U, 2U}, std::pair{2U, 0U}})
                    line(corners[plane * 4 + pair.first], corners[plane * 4 + pair.second],
                         IM_COL32(220, 130, 255, 210));
            for (unsigned i = 0; i < 4; ++i)
                line(corners[i], corners[i + 4], IM_COL32(220, 130, 255, 210));
        }
        const auto snapshot = workspace->draft();
        unsigned budget = 24000;
        for (std::size_t index = 0; index < snapshot->scene.meshes.size() && budget; ++index) {
            const auto &instance = snapshot->scene.meshes[index];
            if (!instance.mesh || !snapshot->meshes.contains(instance.mesh))
                continue;
            const auto &mesh = *snapshot->meshes.at(instance.mesh);
            auto model = modelFromTransform(instance.transform);
            if (instance.local)
                model = multiply(model, *instance.local);
            auto transform = [](const Matrix &m, Vec3 p) {
                return Vec3{m[0] * p.x + m[4] * p.y + m[8] * p.z + m[12],
                            m[1] * p.x + m[5] * p.y + m[9] * p.z + m[13],
                            m[2] * p.x + m[6] * p.y + m[10] * p.z + m[14]};
            };
            std::vector<Vec3> points;
            points.reserve(mesh.vertices.size());
            for (const auto &vertex : mesh.vertices) {
                auto p = vertex.position;
                float weight{};
                Vec3 posed{};
                if (instance.skin)
                    for (unsigned k = 0; k < 4; ++k)
                        if (vertex.weights[k] > 0 && vertex.joints[k] < instance.skin->size()) {
                            posed =
                                posed + transform(instance.skin->at(vertex.joints[k]), p) * vertex.weights[k];
                            weight += vertex.weights[k];
                        }
                if (weight > 0)
                    p = posed;
                points.push_back(transform(model, p));
            }
            if (wireframe)
                for (std::size_t t = 0; t + 2 < mesh.indices.size() && budget >= 3; t += 3) {
                    for (unsigned k = 0; k < 3; ++k)
                        line(points[mesh.indices[t + k]], points[mesh.indices[t + (k + 1) % 3]],
                             IM_COL32(90, 240, 220, 200));
                    budget -= 3;
                }
            if (!points.empty()) {
                auto low = points.front(), high = low;
                for (auto p : points) {
                    low = {std::min(low.x, p.x), std::min(low.y, p.y), std::min(low.z, p.z)};
                    high = {std::max(high.x, p.x), std::max(high.y, p.y), std::max(high.z, p.z)};
                }
                if (bounds) {
                    Vec3 corners[8];
                    for (unsigned i = 0; i < 8; ++i)
                        corners[i] = {i & 1 ? high.x : low.x, i & 2 ? high.y : low.y, i & 4 ? high.z : low.z};
                    for (unsigned i = 0; i < 8; ++i)
                        for (unsigned bit : {1U, 2U, 4U})
                            if (!(i & bit))
                                line(corners[i], corners[i | bit], IM_COL32(255, 200, 80, 230));
                }
                if (ids)
                    if (auto at = project((low + high) * .5F)) {
                        auto label = "mesh/" + std::to_string(index);
                        draw->AddText(*at, IM_COL32_WHITE, label.c_str());
                    }
            }
        }
    }
    void screenshot(SDL_Window &window, RenderScene scene) {
        if (!presentationReady)
            throw std::runtime_error("Resolve the inactive draft before capturing evidence");
        if (screenshotWidth < 0 || screenshotHeight < 0 || screenshotWidth > 4096 || screenshotHeight > 4096)
            throw std::runtime_error("Captured screenshot dimensions must be 0 through 4096");
        RgbaImage image;
        if (native) {
            const auto source = workspace->base();
            if (!source->scene.originalFrame)
                throw std::runtime_error("Captured native framebuffer is unavailable");
            image = source->textures.at(source->scene.originalFrame->texture)->image;
        } else {
            int oldWidth{}, oldHeight{};
            SDL_GetWindowSize(&window, &oldWidth, &oldHeight);
            struct Restore {
                SDL_Window &window;
                IRenderer &renderer;
                int width, height;
                bool resized;
                ~Restore() {
                    if (resized) {
                        SDL_SetWindowSize(&window, width, height);
                        renderer.resize();
                    }
                }
            } restore{window, renderer, oldWidth, oldHeight, screenshotWidth > 0 || screenshotHeight > 0};
            if (restore.resized) {
                SDL_SetWindowSize(&window, screenshotWidth ? screenshotWidth : oldWidth,
                                  screenshotHeight ? screenshotHeight : oldHeight);
                SDL_PumpEvents();
                renderer.resize();
            }
            scene.captureSceneOnly = !includeGuides;
            bool shown{};
            for (unsigned retry = 0; retry < 8 && !shown; ++retry)
                shown = renderer.render(
                    scene,
                    [&] {
                        if (includeGuides)
                            drawGuides(scene);
                    },
                    &image);
            if (!shown)
                throw std::runtime_error("Screenshot deferred; no file saved");
            if ((screenshotWidth && image.width != unsigned(screenshotWidth)) ||
                (screenshotHeight && image.height != unsigned(screenshotHeight)))
                throw std::runtime_error("Display cannot provide the requested actual render dimensions; no "
                                         "resampled image saved");
        }
        std::filesystem::path dir = outputPath;
        preparePrivateDirectory(dir);
        auto file = dir / ("scene-" + std::to_string(Clock::now().time_since_epoch().count()) + ".png");
        workspace->screenshot(file, image,
                              native ? "original native framebuffer, fixed source camera"
                                     : "captured presentation, actual render dimensions");
        message = "Saved screenshot: " + file.string();
        const auto candidate = renderer.uploadSpriteTexture(image);
        if (preview)
            renderer.releaseSpriteTexture(preview);
        preview = candidate;
        lastScreenshot = std::move(image);
    }
    void draw() {
        if (!uiVisible)
            return;
        if(ui::applicationUiEnabled()) {
            const auto* viewport=ImGui::GetMainViewport();const float scale=ui::applicationUiScale();
            ImGui::SetNextWindowPos(viewport->GetWorkCenter(),ImGuiCond_FirstUseEver,{.5F,.5F});
            ImGui::SetNextWindowSize({std::min(viewport->WorkSize.x*.94F,640.F*scale),
                                      std::min(viewport->WorkSize.y*.94F,700.F*scale)},ImGuiCond_FirstUseEver);
            ImGui::SetNextWindowSizeConstraints({std::min(320.F,viewport->WorkSize.x),std::min(240.F,viewport->WorkSize.y)},viewport->WorkSize);
        } else ImGui::SetNextWindowSize({640, 700}, ImGuiCond_FirstUseEver);
        const bool expanded = ImGui::Begin("Captured Scene Editor###Offline scene inspector", &uiVisible);
        EndScope window{ImGui::End};
        if (!expanded)
            return;
        ImGui::TextUnformatted("Renderer presentation only | no emulator loaded | private by default");
        ImGui::InputText("Scene capture", capturePath, sizeof capturePath);
        ImGui::InputText("Project folder", projectPath, sizeof projectPath);
        if (ImGui::Button("Import capture into new project"))
            openPending = true;
        ImGui::SameLine();
        if (ImGui::Button("Open project"))
            openPending = false;
        ImGui::TextWrapped("%s", message.c_str());
        if (!workspace)
            return;
        auto &session = workspace->session();
        if (ImGui::Button("Save")) {
            session.save();
            message = "Project saved.";
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(!session.canUndo());
        if (ImGui::Button("Undo"))
            session.undo();
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(!session.canRedo());
        if (ImGui::Button("Redo"))
            session.redo();
        ImGui::EndDisabled();
        if (session.recovery().interrupted) {
            ImGui::TextUnformatted("Interrupted session: recovery is available.");
            for (const auto &id : session.recovery().candidates)
                if (ImGui::Button(("Recover " + id.substr(0, 12)).c_str()))
                    session.recover(id);
        }
        auto state = workspace->state();
        auto draft = state.at("scene");
        if(ImGui::Button(photoMode?"Exit Captured Photo Mode":"Enter Captured Photo Mode")) {
            photoMode=!photoMode;
            photoSelectPending=true;if(photoMode){guides=false;mode=0;}
        }
        if(photoMode)ImGui::TextWrapped("Captured Photo Mode | static captured geometry only | edits stay in project history | Print Screen saves a photo");
        ImGui::SameLine();if(ImGui::Button("Video recording"))renderer.showRecordingControls();
        if(ImGui::Button("Store recording/display preset in project"))
            workspace->edit("Store presentation preset",[&](auto &s){s["presentationPreset"]=Json::parse(renderer.presentationPreferences());});
        ImGui::SameLine();
        if(state.contains("presentationPreset")&&ImGui::Button("Restore project presentation preset"))
            renderer.restorePresentationPreferences(state.at("presentationPreset").dump());
        bool changed{};
        if (ImGui::BeginTabBar("Offline tools")) {
            EndScope bar{ImGui::EndTabBar};
            if (ImGui::BeginTabItem("Scene / assets")) {
                EndScope tab{ImGui::EndTabItem};
                ImGui::Text("%zu captured instances; unknown semantics stay unknown",
                            workspace->base()->objects.size());
                ImGui::BeginChild("Captured scene hierarchy", {0, 180}, true);
                for (auto kind : {"mesh", "sprite", "background"})
                    if (ImGui::TreeNode(kind)) {
                        for (std::size_t i = 0; i < workspace->base()->objects.size(); ++i) {
                            const auto &entry = workspace->base()->objects[i];
                            if (entry.at("kind") != kind)
                                continue;
                            const auto id = entry.at("id").get<std::string>();
                            const auto label = id + " | source " + entry.at("source").dump();
                            if (ImGui::Selectable(label.c_str(), selected == int(i)))
                                selected = int(i);
                        }
                        ImGui::TreePop();
                    }
                ImGui::EndChild();
                if (selected >= 0 && std::size_t(selected) < workspace->base()->objects.size()) {
                    const auto &o = workspace->base()->objects[std::size_t(selected)];
                    ImGui::TextWrapped("%s", o.dump(2).c_str());
                    ImGui::InputText("Authorized local asset", assetPath, sizeof assetPath);
                    if (ImGui::Button("Apply PNG to shared captured texture"))
                        importTexturePending = true;
                    ImGui::SameLine();
                    if (ImGui::Button("Apply static glTF mesh"))
                        importMeshPending = true;
                    auto id = o.at("id").get<std::string>();
                    auto index = instanceIndex(*workspace->base(), std::size_t(selected));
                    const auto kind = o.at("kind").get<std::string>();
                    const auto list = kind == "mesh"     ? "meshes"
                                      : kind == "sprite" ? "sprites"
                                                         : "backgrounds";
                    auto &item = draft.at(list).at(index);
                    if (kind == "mesh") {
                        int mesh = item["mesh"].get<int>();
                        if (ImGui::InputInt("Captured mesh replacement", &mesh)) {
                            item["mesh"] = std::max(mesh, 0);
                            changed = true;
                        }
                        if (mesh > 0 && workspace->base()->meshes.contains(MeshId(mesh))) {
                            const auto &geometry = *workspace->base()->meshes.at(MeshId(mesh));
                            ImGui::Text("%zu vertices / %zu indices; mesh resource %d",
                                        geometry.vertices.size(), geometry.indices.size(), mesh);
                            if (ImGui::TreeNode("Captured vertices / UV / normals / weights")) {
                                for (std::size_t i = 0;
                                     i < std::min(std::size_t(64), geometry.vertices.size()); ++i) {
                                    const auto &v = geometry.vertices[i];
                                    ImGui::Text("%zu | P %.3f %.3f %.3f | N %.3f %.3f %.3f | UV %.3f %.3f | "
                                                "W %.3f %.3f %.3f %.3f",
                                                i, v.position.x, v.position.y, v.position.z, v.normal.x,
                                                v.normal.y, v.normal.z, v.uv[0], v.uv[1], v.weights[0],
                                                v.weights[1], v.weights[2], v.weights[3]);
                                }
                                ImGui::TextUnformatted("Bounded preview: first 64 vertices; full geometry "
                                                       "remains in the capture.");
                                ImGui::TreePop();
                            }
                        }
                        changed |= vectorControl("Position", item["transform"]["position"]);
                        bool visible=item.value("visible",true);
                        if(ImGui::Checkbox("Visible in presentation",&visible)) {
                            if(visible)item.erase("visible");else item["visible"]=false;changed=true;
                        }
                        changed |= vectorControl("Rotation", item["transform"]["rotation"]);
                        changed |= vectorControl("Scale", item["transform"]["scale"]);
                        auto &m = item["material"];
                        changed |= vectorControl("Color", m["color"]);
                        changed |= scalar("Roughness", m["roughness"], 0, 1);
                        changed |= scalar("Metallic", m["metallic"], 0, 1);
                        changed |= scalar("Emission", m["emission"], 0, 50);
                        changed |= scalar("Opacity", m["opacity"], 0, 1);
                        for (const auto *slot :
                             {"texture", "normalTexture", "ormTexture", "emissiveTexture"}) {
                            int t = m[slot].get<int>();
                            if (ImGui::InputInt(slot, &t)) {
                                m[slot] = std::max(t, 0);
                                changed = true;
                            }
                            if (t > 0 && workspace->base()->textures.contains(TextureId(t))) {
                                auto texture = uploaded->texture(TextureId(t));
                                ImGui::Image(ImTextureID(renderer.atlasPreview(texture)), {96, 96});
                            }
                        }
                    } else {
                        changed |= boolean("Visible in presentation",item["visible"]);
                        changed |= vectorControl("Position", item["position"]);
                        changed |= scalar("Yaw", item["yaw"], -3.14F, 3.14F);
                        changed |= scalar("Pitch", item["pitch"], -3.14F, 3.14F);
                        changed |= scalar("Roll", item["roll"], -3.14F, 3.14F);
                    }
                    if (ImGui::Button("Frame selected")) {
                        const auto size = renderer.presentationSize();
                        const auto aspect = size[1] ? float(size[0]) / float(size[1]) : 1.F;
                        draft["camera"] =
                            frameObject(derive(workspace->resources(), draft), std::size_t(selected),
                                        draft["camera"].get<CameraState>(), aspect);
                        changed = true;
                    }
                    ImGui::InputTextMultiline("Review evidence", note, sizeof note);
                    for (auto status :
                         {"reviewed", "replaced", "intentionally-original", "unknown", "missing"}) {
                        if (ImGui::Button(status))
                            workspace->review(id, status, note);
                        ImGui::SameLine();
                    }
                    ImGui::NewLine();
                    if (!state["comparisons"].empty() &&
                        ImGui::Button("Verify reviewed captured result (current comparison)"))
                        workspace->verifyOffline(id, unsigned(state["comparisons"].size()), note);
                    ImGui::TextWrapped(
                        "Assignment never grants verification. Source ID is not a proven semantic identity.");
                }
            }
            if (ImGui::BeginTabItem(photoMode?"Captured Photo Mode":"Camera / presentation",nullptr,photoSelectPending?ImGuiTabItemFlags_SetSelected:ImGuiTabItemFlags_None)) {
                photoSelectPending=false;
                EndScope tab{ImGui::EndTabItem};
                auto &c = draft["camera"];
                changed |= vectorControl("Eye", c["eye"]);
                changed |= vectorControl("Target", c["target"]);
                int projection = c["projection"].get<int>();
                if (ImGui::Combo("Projection", &projection, "Perspective\0Orthographic\0")) {
                    c["projection"] = projection;
                    changed = true;
                }
                changed |= scalar("Field of view", c["verticalFov"], .1F, 2.9F);
                changed |= scalar("Ortho height", c["orthoHeight"], .01F, 10000);
                if (ImGui::Button("Reset captured camera")) {
                    c = presentation(workspace->base())["camera"];
                    changed = true;
                }
                ImGui::SameLine();
                ImGui::InputText("Viewpoint name",bookmarkName,sizeof bookmarkName);
                if (ImGui::Button("Save named viewpoint")) {
                    if(changed){workspace->edit("Edit photo presentation",[&](auto &s){s["scene"]=draft;});changed=false;}
                    workspace->saveBookmark(bookmarkName);
                }
                for (std::size_t i = 0; i < state["bookmarks"].size(); ++i) {
                    const auto &bookmark=state["bookmarks"][i];ImGui::PushID(int(i));
                    const auto label=bookmark.contains("name")?bookmark.at("name").get<std::string>():"Legacy camera "+std::to_string(i+1);
                    ImGui::TextUnformatted(label.c_str());
                    if (ImGui::Button("Restore viewpoint")) {
                        bookmarkRestorePending=i;
                    }
                    ImGui::SameLine();if(ImGui::Button("Delete viewpoint")){workspace->deleteBookmark(i);ImGui::PopID();break;}
                    ImGui::SameLine();if(ImGui::Button("Export viewpoint metadata")) {
                        auto root=std::filesystem::absolute(outputPath);preparePrivateDirectory(root);
                        auto path=root/("viewpoint-"+std::to_string(Clock::now().time_since_epoch().count())+".json");
                        workspace->exportBookmark(i,path);message="Exported private viewpoint metadata: "+path.string();
                    }
                    ImGui::PopID();
                }
                for(auto [name,action]:{std::pair{"Orbit left",PhotoMove::orbitLeft},{"Orbit right",PhotoMove::orbitRight},
                    {"Orbit up",PhotoMove::orbitUp},{"Orbit down",PhotoMove::orbitDown},{"Pan left",PhotoMove::panLeft},
                    {"Pan right",PhotoMove::panRight},{"Pan up",PhotoMove::panUp},{"Pan down",PhotoMove::panDown},
                    {"Zoom in",PhotoMove::zoomIn},{"Zoom out",PhotoMove::zoomOut},{"Roll left",PhotoMove::rollLeft},{"Roll right",PhotoMove::rollRight}})
                    if(ImGui::Button(name)){c=photoCamera(c.get<CameraState>(),action);changed=true;}
                ImGui::Checkbox("Show captured UI", &showUI);
                ImGui::Checkbox("Show native framebuffer (fixed source camera)", &native);
                ImGui::Checkbox("Inspection guides", &guides);
                ImGui::Checkbox("Wireframe (captured custom meshes)", &wireframe);
                ImGui::SameLine();
                ImGui::Checkbox("Bounds", &bounds);
                ImGui::SameLine();
                ImGui::Checkbox("Axes", &axes);
                ImGui::SameLine();
                ImGui::Checkbox("Object IDs", &ids);
                ImGui::Checkbox("Captured presentation camera frustum", &frustum);
                if(selected>=0&&std::size_t(selected)<workspace->base()->objects.size()&&ImGui::Button("Frame selected in Captured Photo Mode")) {
                    const auto size=renderer.presentationSize();
                    c=frameObject(derive(workspace->resources(),draft),std::size_t(selected),c.get<CameraState>(),size[1]?float(size[0])/size[1]:1.F);
                    changed=true;
                }
                int quality=int(draft["graphics"]["quality"].get<Quality>());
                if(ImGui::Combo("Photo graphics preset",&quality,"Low\0Medium\0High\0Ultra\0")){draft["graphics"]=graphicsPreset(Quality(quality));changed=true;}
                changed |= vectorControl("Clear color", draft["clearColor"]);
                changed |= scalar("Exposure", draft["graphics"]["exposure"], .05F, 8);
                changed |= scalar("Saturation", draft["graphics"]["saturation"], 0, 3);
                changed |= scalar("Contrast",draft["graphics"]["contrast"],0,3);
                changed |= scalar("Presentation fog density",draft["graphics"]["fogDensity"],0,1);
                changed |= boolean("Advanced presentation", draft["graphics"]["enabled"]);
                changed |= vectorControl("Art grade lift", draft["graphics"]["gradeLift"]);
                changed |= vectorControl("Art grade gamma", draft["graphics"]["gradeGamma"]);
                changed |= vectorControl("Art grade gain", draft["graphics"]["gradeGain"]);
                changed |= boolean("Atmosphere preview", draft["atmosphere"]["enabled"]);
                changed |= boolean("Sky preview", draft["atmosphere"]["sky"]);
                changed |= scalar("Cloud coverage", draft["atmosphere"]["clouds"], 0, 1);
                changed |= scalar("Presentation wind", draft["atmosphere"]["windSpeed"], 0, 20);
                changed |= scalar("Height fog", draft["atmosphere"]["heightFog"], 0, 1);
                for (auto &light : draft["lights"]) {
                    ImGui::PushID(&light);
                    changed |= vectorControl("Light position", light["position"]);
                    changed |= vectorControl("Light color", light["color"]);
                    changed |= scalar("Intensity", light["intensity"], 0, 50);
                    ImGui::PopID();
                }
                if(ImGui::CollapsingHeader("Photo display simulation")) {
                    auto settings=draft.contains("display")?draft.at("display").get<DisplaySettings>():DisplaySettings{};
                    if(renderer.displayControls(settings)) {
                        if(settings==DisplaySettings{})draft.erase("display");else draft["display"]=settings;
                        changed=true;
                    }
                }
                ImGui::TextWrapped("Depth of field is unavailable in the existing renderer. Object visibility is controlled per captured object in the inventory; unknown objects are not labeled as characters.");
                if(photoMode&&ImGui::Button("Capture photo"))screenshotPending=true;
                ImGui::TextWrapped("Free camera reveals only captured geometry. Native screenshots retain "
                                   "their source camera; no unseen world is generated.");
            }
            if (ImGui::BeginTabItem("Compare / screenshot")) {
                EndScope tab{ImGui::EndTabItem};
                ImGui::Checkbox("Include inspection guides in screenshot", &includeGuides);
                ImGui::InputText("Screenshot folder", outputPath, sizeof outputPath);
                ImGui::InputInt("Captured output width (0 = window)", &screenshotWidth);
                ImGui::InputInt("Captured output height (0 = window)", &screenshotHeight);
                ImGui::TextUnformatted("Optional output is rendered at the requested size, up to 4096 x "
                                       "4096; no image upscaling.");
                if (ImGui::Button("Screenshot (Print Screen)"))
                    screenshotPending = true;
                if (ImGui::Button("Compare aligned capture and draft"))
                    comparePending = true;
                if (ImGui::Combo("View", &mode,
                                 "Edited\0Side by side\0Adjustable split\0Overlay\0Difference\0Captured\0"))
                    compose();
                if (ImGui::SliderFloat("Split", &split, 0, 1) && mode == 2)
                    compose();
                if (comparisonTexture) {
                    ImGui::SliderFloat("Inspect zoom", &comparisonZoom, .25F, 4);
                    auto available = ImGui::GetContentRegionAvail().x;
                    ImGui::BeginChild("Comparison inspection canvas", {0, 320}, true,
                                      ImGuiWindowFlags_HorizontalScrollbar);
                    ImGui::Image(ImTextureID(renderer.atlasPreview(comparisonTexture)),
                                 {available * comparisonZoom, available * comparisonZoom *
                                                                  float(comparisonImage.height) /
                                                                  float(comparisonImage.width)});
                    ImGui::EndChild();
                }
                if (preview) {
                    ImGui::TextUnformatted("Last screenshot (saved)");
                    ImGui::Image(ImTextureID(renderer.atlasPreview(preview)),
                                 {240, 240.F * float(lastScreenshot.height) / float(lastScreenshot.width)});
                }
                auto current = project::sha256(draft.dump());
                for (const auto &r : state["comparisons"])
                    ImGui::TextWrapped("Comparison %llu | %s | mean %.6f | max %.6f",
                                       r["sequence"].get<unsigned long long>(),
                                       r["draft"].get<std::string>() == current &&
                                               r["resources"].get<std::string>() ==
                                                   workspace->resources()->resourceDigest
                                           ? "current"
                                           : "historical (draft or resources changed)",
                                       r["meanAbsolute"].get<double>(), r["maximum"].get<double>());
            }
            if (ImGui::BeginTabItem("Coverage / usage")) {
                EndScope tab{ImGui::EndTabItem};
                ImGui::TextWrapped("%s", workspace->coverage().dump(2).c_str());
                ImGui::InputText("Additional scene capture", capturePath, sizeof capturePath);
                if (ImGui::Button("Add explicit captured inventory"))
                    workspace->addInventory(capturePath);
                if (ImGui::Button("Inspect protected dependency graph"))
                    message = workspace->usage().dump(2);
                if (ImGui::Button("Save usage report to project")) {
                    workspace->recordUsage();
                    message = "Saved private asset usage evidence; no assets were deleted.";
                }
            }
            if (ImGui::BeginTabItem("Evidence / limits")) {
                EndScope tab{ImGui::EndTabItem};
                ImGui::TextWrapped("%s", Json(workspace->base()->origin).dump(2).c_str());
                ImGui::TextWrapped("Static UI/video surfaces only; no dynamic media playback, audio, "
                                   "emulator states or whole-world recovery. Capture resources are private "
                                   "and excluded from remaster packages.");
            }
            if (ImGui::BeginTabItem("Authoring revisions")) {
                EndScope tab{ImGui::EndTabItem};
                ImGui::TextUnformatted(
                    "Restore saved authoring only; the original capture and native gameplay are unchanged.");
                unsigned count{};
                for (const auto &entry : std::filesystem::directory_iterator(
                         project::confined(session.vault().root(), "manual"))) {
                    if (++count > 256) {
                        ImGui::TextUnformatted(
                            "History listing reached 256 entries; older revisions remain protected.");
                        break;
                    }
                    const auto id = entry.path().stem().string();
                    if (entry.path().extension() != ".json" || id.size() != 64)
                        continue;
                    if (ImGui::Button(("Restore authoring " + id.substr(0, 16) + "##" + id).c_str()))
                        restorePending = id;
                }
            }
        }
        if(bookmarkRestorePending) {
            const auto selectedBookmark=*bookmarkRestorePending;bookmarkRestorePending.reset();
            workspace->restoreBookmark(selectedBookmark);changed=false;
        }
        if (changed)
            workspace->edit("Edit captured presentation", [&](auto &s) { s["scene"] = draft; });
    }
};
} // namespace
int viewerMain(int argc, char **argv) {
    try {
        startup::timeline().reset("offline scene inspector");
        RendererOptions rendererOptions;
        rendererOptions.loadOutputPreferences=true;
        auto filteredArguments=rendererArguments(argc,argv,rendererOptions);argv=filteredArguments.data();
        for(int n=1;n<argc;++n)if(std::string_view(argv[n])=="--smoke")rendererOptions.loadOutputPreferences=false;
        bool cacheProbe{},clearCache{},displayProbe{},recordingProbe{},recordingResizeProbe{},outputProbe{},interfaceProbe{},readOnlyInterface{};
        std::filesystem::path cacheReport;
#ifdef MRR_CAPTURE_TESTING
        displayProbe=argc>=4&&std::string_view(argv[1])=="--renderer-display-probe";
        recordingProbe=argc>=4&&std::string_view(argv[1])=="--renderer-recording-probe";
        recordingResizeProbe=argc>=4&&std::string_view(argv[1])=="--renderer-recording-resize-probe";
        outputProbe=argc>=4&&std::string_view(argv[1])=="--renderer-output-probe";
        interfaceProbe=argc>=4&&std::string_view(argv[1])=="--renderer-interface-probe";
        cacheProbe=interfaceProbe||outputProbe||displayProbe||recordingProbe||recordingResizeProbe||(argc>=4&&std::string_view(argv[1])=="--renderer-cache-probe");
        if(cacheProbe) {
            rendererOptions.loadOutputPreferences=false;
            rendererOptions.observeColorReadback=outputProbe;
            if(argc>7 || std::strlen(argv[2])>1024 || std::strlen(argv[3])>1024)
                throw std::runtime_error("Invalid bounded renderer probe arguments");
            cacheReport=std::filesystem::absolute(argv[2]);rendererOptions.cacheDirectory=std::filesystem::absolute(argv[3]);
            if(interfaceProbe){rendererOptions.uiPreferenceDirectory=rendererOptions.cacheDirectory;rendererOptions.cacheDirectory/="pipeline-cache";}
            for(int n=4;n<argc;++n) {
                if(std::string_view(argv[n])=="--no-cache")rendererOptions.persistentCache=false;
                else if(std::string_view(argv[n])=="--clear-cache")clearCache=true;
                else if(std::string_view(argv[n])=="--validation")rendererOptions.requestValidation=true;
                else if(interfaceProbe&&std::string_view(argv[n])=="--read-only-ui")readOnlyInterface=true;
                else throw std::runtime_error("Unknown renderer probe option");
            }
        }
#endif
        const auto sdlBegin=startup::Clock::now();
        SDL_SetMainReady();
        if (!SDL_Init(SDL_INIT_VIDEO|SDL_INIT_GAMEPAD))
            throw std::runtime_error(SDL_GetError());
        struct Quit {
            ~Quit() { SDL_Quit(); }
        } quit;
        rendererOptions.applicationInterface=interfaceProbe||!cacheProbe;
        for(int n=1;n<argc;++n)if(std::string_view(argv[n])=="--qualify"||std::string_view(argv[n])=="--smoke"||std::string_view(argv[n])=="--render-frames")rendererOptions.applicationInterface=false;
        const bool interactive=rendererOptions.applicationInterface&&!cacheProbe;
        const auto flags=SDL_WINDOW_VULKAN|SDL_WINDOW_RESIZABLE|
            (interactive?SDL_WINDOW_HIGH_PIXEL_DENSITY|SDL_WINDOW_MAXIMIZED:0);
        std::unique_ptr<SDL_Window, decltype(&SDL_DestroyWindow)> window(
            SDL_CreateWindow("Captured Scene Viewer", 1100, 760, flags),
            SDL_DestroyWindow);
        if (!window)
            throw std::runtime_error(SDL_GetError());
        if(interactive)SDL_SetWindowMinimumSize(window.get(),480,360);
        startup::timeline().interval("SDL video and window initialization",sdlBegin,startup::Clock::now(),false);
        auto renderer = makeVulkanRenderer(*window,rendererOptions);
        if(rendererOptions.applicationInterface)ui::applicationActions({ui::Action::capture,ui::Action::recording});
#ifdef MRR_CAPTURE_TESTING
        if(cacheProbe) {
            bool interfacePassed=true;
            if(interfaceProbe)interfacePassed=renderer_tests::interfaceFixture(*renderer,*window,cacheReport,readOnlyInterface);
            else if(outputProbe)renderer_tests::outputFixture(*renderer,*window,cacheReport);
            else if(recordingProbe)renderer_tests::recordingFixture(*renderer,*window,cacheReport);
            else if(recordingResizeProbe)renderer_tests::recordingResizeFixture(*renderer,*window,cacheReport);
            else if(displayProbe)renderer_tests::displayFixture(*renderer,*window,cacheReport);
            else renderer_tests::cacheFixture(*renderer,cacheReport,clearCache);
            renderer.reset();
            startup::timeline().exportNew(cacheReport);
            if(!interfacePassed)throw std::runtime_error("Actual rendered high-contrast palette or primary interface failed qualification");
            return 0;
        }
        if (argc == 3 && std::string_view(argv[1]) == "--qualify")
            return qualifyGpu(*renderer, argv[2]);
#endif
        static_cast<void>(cacheProbe);static_cast<void>(clearCache);static_cast<void>(displayProbe);
        static_cast<void>(recordingProbe);
        static_cast<void>(recordingResizeProbe);
        static_cast<void>(outputProbe);
        Editor editor(*renderer);
        unsigned frames{}, limit{};
        unsigned recordingSeconds = 120;
        std::filesystem::path recordingFile;
        std::shared_ptr<recording::Session> offlineRecording;
        for (int i = 1; i < argc; ++i) {
            std::string key = argv[i];
            if (key == "--smoke") {
                limit = 3;
                continue;
            }
            if (i + 1 >= argc)
                throw std::runtime_error("Missing captured-scene option value");
            const auto value = argv[++i];
            if (std::strlen(value) >= 1024)
                throw std::runtime_error("Captured-scene path too long");
            if (key == "--restore-revision")
                editor.restorePending = value;
            else if(key=="--record-offline")recordingFile=std::filesystem::absolute(value);
            else if(key=="--recording-seconds") {
                std::size_t used{};
                const auto seconds=std::stoul(value,&used);
                if(used!=std::strlen(value)||seconds<1||seconds>120)
                    throw std::runtime_error("Captured recording duration must be 1..120 seconds");
                recordingSeconds=unsigned(seconds);
            }
            else if(key=="--render-frames") {
                const auto count=std::stoul(value);if(count<3||count>3600)throw std::runtime_error("Captured render frame limit must be 3..3600");limit=unsigned(count);
            }
            else if(key=="--photo-mode") {
                if(std::string_view(value)!="yes")throw std::runtime_error("Expected --photo-mode yes");
                editor.photoMode=true;editor.photoSelectPending=true;
            } else if(key=="--photo-move") {
                const std::array<std::string_view,12> names{"orbit-left","orbit-right","orbit-up","orbit-down","pan-left","pan-right","pan-up","pan-down","zoom-in","zoom-out","roll-left","roll-right"};
                const auto found=std::ranges::find(names,value);if(found==names.end()||editor.photoMovesPending.size()>=64)throw std::runtime_error("Unknown or excessive photo camera action");
                editor.photoMovesPending.push_back(PhotoMove(found-names.begin()));
            } else if(key=="--photo-save-viewpoint")editor.photoSavePending=value;
            else if(key=="--photo-export-viewpoint")editor.photoExportPending=value;
            else if(key=="--photo-restore-viewpoint"||key=="--photo-delete-viewpoint") {
                const auto index=std::stoul(value);if(index>=32)throw std::runtime_error("Photo viewpoint index bound");
                if(key=="--photo-restore-viewpoint")editor.photoRestorePending=index;else editor.photoDeletePending=index;
            }
            else if (key == "--select-object") {
                const auto selected = std::stoul(value);
                if (selected > 8191)
                    throw std::runtime_error("Selected instance outside bounded inventory");
                editor.selected = int(selected);
            } else if (key == "--apply-png" || key == "--apply-gltf") {
                std::memcpy(editor.assetPath, value, std::strlen(value) + 1);
                editor.importTexturePending = key == "--apply-png";
                editor.importMeshPending = key == "--apply-gltf";
            } else if (key == "--compare-current") {
                if (std::string_view(value) != "yes")
                    throw std::runtime_error("Expected --compare-current yes");
                editor.comparePending = true;
            } else if (key == "--screenshot-size") {
                const std::string dimensions = value;
                const auto separator = dimensions.find('x');
                if (separator == std::string::npos)
                    throw std::runtime_error("Expected captured WIDTHxHEIGHT");
                const auto width = std::stoul(dimensions.substr(0, separator)),
                           height = std::stoul(dimensions.substr(separator + 1));
                if (!width || !height || width > 4096 || height > 4096)
                    throw std::runtime_error("Captured screenshot size outside 1 through 4096");
                editor.screenshotWidth = int(width);
                editor.screenshotHeight = int(height);
                editor.screenshotPending = true;
            } else if(key=="--screenshot-folder") {
                std::memcpy(editor.outputPath,value,std::strlen(value)+1);
            } else if (key == "--capture")
                std::memcpy(editor.capturePath, value, std::strlen(value) + 1);
            else if (key == "--project")
                std::memcpy(editor.projectPath, value, std::strlen(value) + 1);
            else
                throw std::runtime_error("Unknown captured-scene option");
        }
        if (editor.projectPath[0]) {
            const auto selected = editor.selected;
            editor.open(editor.capturePath[0] != 0);
            if (selected >= 0)
                editor.selected = selected;
        }
        if (limit && editor.workspace) {
            const auto &evidence = editor.workspace->base()->origin.observationEvidence;
            if (evidence.contains("viewportWidth")) {
                const auto width = evidence.at("viewportWidth").get<unsigned>(),
                           height = evidence.at("viewportHeight").get<unsigned>();
                if (!width || !height || width > 4096 || height > 4096)
                    throw std::runtime_error("Verification viewport exceeds bounds");
                SDL_SetWindowSize(window.get(), int(width), int(height));
                renderer->resize();
                SDL_PumpEvents();
            }
        }
        if(!editor.photoMovesPending.empty()||!editor.photoSavePending.empty()||editor.photoRestorePending||editor.photoDeletePending||!editor.photoExportPending.empty()) {
            if(!editor.workspace)throw std::runtime_error("Open a scene capture/project before photo actions");
            if(editor.photoRestorePending)editor.workspace->restoreBookmark(*editor.photoRestorePending);
            if(!editor.photoMovesPending.empty())editor.workspace->edit("Photo camera actions",[&](auto &state){
                auto camera=state["scene"]["camera"].template get<CameraState>();
                for(auto action:editor.photoMovesPending)camera=photoCamera(camera,action);state["scene"]["camera"]=camera;});
            if(!editor.photoSavePending.empty())editor.workspace->saveBookmark(editor.photoSavePending);
            if(!editor.photoExportPending.empty()) {
                const auto file=std::filesystem::absolute(editor.photoExportPending);preparePrivateDirectory(file.parent_path());
                editor.workspace->exportBookmark(editor.photoRestorePending.value_or(0),file);
            }
            if(editor.photoDeletePending)editor.workspace->deleteBookmark(*editor.photoDeletePending);
        }
        if(rendererOptions.applicationInterface&&!cacheProbe)ui::focusApplicationWorkspace("Captured Scene Editor###Offline scene inspector");
        bool running = true;
        if(!recordingFile.empty()&&!editor.workspace)throw std::runtime_error("Captured recording requires a loaded capture/project");
        while (running && (!limit || frames < limit)) {
            ui::applicationGameActive(true); // Return to the scene editor, including its empty document; no emulator.
            SDL_Event event;
            while (SDL_PollEvent(&event)) {
                ImGui_ImplSDL3_ProcessEvent(&event);
                if(ui::routeApplicationUi(event))continue;
                if (event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED)
                    editor.requestExit();
                if (event.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED||event.type==SDL_EVENT_WINDOW_HDR_STATE_CHANGED||event.type==SDL_EVENT_WINDOW_DISPLAY_CHANGED)
                    renderer->resize();
                if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat) {
                    if (event.key.scancode == SDL_SCANCODE_PRINTSCREEN)
                        editor.screenshotPending = true;
                    if (event.key.scancode == SDL_SCANCODE_F10)
                        editor.uiVisible = !editor.uiVisible;
                }
            }
            if(auto action=ui::takeApplicationAction()) {
                if(*action==ui::Action::recording){renderer->showRecordingControls();ui::focusApplicationWorkspace("Local video recording");}
                if(*action==ui::Action::capture){editor.uiVisible=true;ui::focusApplicationWorkspace("Captured Scene Editor###Offline scene inspector");}
            }
            RenderScene scene;
            if (editor.openPending) {
                const auto create = *editor.openPending;
                editor.openPending.reset();
                try {
                    editor.open(create);
                } catch (const std::exception &e) {
                    editor.message = e.what();
                    if (limit)
                        editor.qualificationFailure = e.what();
                }
            }
            scene.camera.eye = {0, 2, 6};
            scene.camera.target = {0, 0, 0};
            scene.clearColor = {.03F, .04F, .06F};
            if (editor.workspace) {
                try {
                    if (!editor.restorePending.empty()) {
                        auto revision = std::exchange(editor.restorePending, {});
                        editor.restoreRevision(revision);
                    }
                    if (std::exchange(editor.importTexturePending, false))
                        editor.importAsset(true);
                    if (std::exchange(editor.importMeshPending, false))
                        editor.importAsset(false);
                    editor.synchronizeResources();
                    scene = editor.scene();
                    editor.presentationReady = true;
                    if (std::exchange(editor.compositionPending, false))
                        editor.composeNow();
                } catch (const std::exception &e) {
                    editor.message = e.what();
                    if (limit)
                        editor.qualificationFailure = e.what();
                    scene = editor.uploaded->scene();
                    scene.captureSceneOnly = true;
                    editor.presentationReady = false;
                }
                if (limit && frames == 1) {
                    RgbaImage verified;
                    bool presented{};
                    for (unsigned retry = 0; retry < 8 && !presented; ++retry)
                        presented = renderer->render(scene, {}, &verified);
                    if (!presented)
                        throw std::runtime_error("Captured-scene verification render deferred");
                    const auto digest = project::sha256(
                        {reinterpret_cast<const char *>(verified.rgba.data()), verified.rgba.size()});
                    const auto &evidence = editor.workspace->base()->origin.observationEvidence;
                    std::string expected;
                    const auto document = editor.workspace->state();
                    if (document.at("scene") == presentation(editor.workspace->base()) &&
                        editor.workspace->resources()->resourceDigest ==
                            editor.workspace->base()->resourceDigest &&
                        evidence.contains("expectedReadbackSha256"))
                        expected = evidence.at("expectedReadbackSha256").get<std::string>();
                    for (const auto &result : document.at("comparisons"))
                        if (result.at("view") == "capture-versus-draft" &&
                            result.at("draft").get<std::string>() ==
                                project::sha256(document.at("scene").dump()) &&
                            result.at("resources").get<std::string>() ==
                                editor.workspace->resources()->resourceDigest)
                            expected = result.at("editedPixels").get<std::string>();
                    if (!expected.empty() && digest != expected)
                        throw std::runtime_error("Fresh-process original presentation readback differs");
                    const auto root = editor.workspace->session().vault().root();
                    const auto suffix = std::to_string(Clock::now().time_since_epoch().count());
                    const auto png = std::filesystem::exists(root / "offline.png")
                                         ? "offline-" + suffix + ".png"
                                         : "offline.png";
                    const auto report = std::filesystem::exists(root / "offline-verification.json")
                                            ? "offline-verification-" + suffix + ".json"
                                            : "offline-verification.json";
                    editor.workspace->screenshot(root / png, verified, "fresh-process offline scene");
                    project::atomicJson(root, report,
                                        {{"status", "passed"},
                                         {"capture", editor.workspace->base()->origin.id},
                                         {"readbackSha256", digest},
                                         {"expectedPixelsAvailable", !expected.empty()},
                                         {"scope",expected.empty()?"rendered-without-reference":"exact-reference-pixel-comparison"},
                                         {"outputFormat",renderer->displayOutputCapabilities().selectedFormat},
                                         {"outputColorSpace",renderer->displayOutputCapabilities().selectedColorSpace},
                                         {"png", png},
                                         {"width", verified.width},
                                         {"height", verified.height},
                                         {"nativeStateCalls", 0},
                                         {"nativeExecutionCalls", 0},
                                         {"nativeBackendLinked", false},
                                         {"validation", renderer->validationEnabled()},
                                         {"sourceFrame", editor.workspace->base()->origin.observationFrame}});
                }
                if (std::exchange(editor.comparePending, false)) {
                    try {
                        if (!editor.presentationReady)
                            throw std::runtime_error(
                                "Resolve the inactive draft before recording comparisons");
                        auto original = editor.scene(true);
                        if (!renderer->render(original, {}, &editor.comparisonA) ||
                            !renderer->render(scene, {}, &editor.comparisonB))
                            throw std::runtime_error("Comparison render deferred; no evidence recorded");
                        Json camera = editor.native
                                          ? Json{{"kind", "fixed-native-framebuffer"},
                                                 {"videoFrame", editor.workspace->base()->origin.videoFrame},
                                                 {"cameraConfidence",
                                                  editor.workspace->base()->origin.cameraConfidence}}
                                          : editor.workspace->state()["scene"]["camera"];
                        editor.workspace->comparison(editor.comparisonA, editor.comparisonB, camera,
                                                     editor.native ? "native-fixed-source-camera"
                                                                   : "capture-versus-draft");
                        editor.compose();
                        editor.message = "Comparison recorded for this capture, resources, camera and draft.";
                    } catch (const std::exception &e) {
                        editor.message = e.what();
                    }
                }
                if (std::exchange(editor.screenshotPending, false)) {
                    try {
                        editor.screenshot(*window, scene);
                    } catch (const std::exception &e) {
                        editor.message = e.what();
                    }
                }
                try {
                    editor.workspace->session().tick(Clock::now());
                } catch (const std::exception &e) {
                    editor.message = e.what();
                }
            }
            bool displayed{};
            try {
                displayed=renderer->render(scene, [&] {
                    try {
                        editor.drawGuides(scene);
                        editor.drawExit();
                        editor.draw();
                    } catch (const std::exception &e) {
                        editor.message = e.what();
                    }
                });
            } catch (const std::exception &e) {
                editor.message = e.what();
                if(limit)editor.qualificationFailure=e.what();
            }
            if(displayed&&!recordingFile.empty()&&!offlineRecording) {
                preparePrivateDirectory(recordingFile.parent_path());recording::Options options;
                options.file=recordingFile;const auto size=renderer->presentationSize();options.width=size[0];options.height=size[1];options.audio=false;
                options.maximumSeconds=recordingSeconds;
                offlineRecording=std::make_shared<recording::Session>(options);renderer->recordTo(offlineRecording);
            }
            ++frames;
            if (editor.exitReady)
                running = false;
            SDL_Delay(8);
        }
        if(offlineRecording) {
            offlineRecording->stop();offlineRecording->wait();
            if(offlineRecording->statistics().phase!=recording::Phase::completed)
                throw std::runtime_error("Captured recording failed: "+offlineRecording->statistics().message);
        }
        if (limit && !editor.qualificationFailure.empty())
            throw std::runtime_error("Captured-scene qualification action rejected: " + editor.qualificationFailure);
        if (editor.workspace && !editor.exitReady)
            editor.workspace->session().close(project::Close::save);
        std::cout
            << "Captured Scene Viewer closed; native backend initialization/execution interfaces are not linked.\n";
        return 0;
    } catch (const std::exception &e) {
        std::cerr << "Captured Scene Viewer: " << e.what() << '\n';
        return 1;
    }
}
} // namespace mrr::scene_capture
