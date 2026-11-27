// SPDX-License-Identifier: MIT
#include "PresentationCaptureUi.hpp"
#include <SDL3/SDL.h>
#include <cstring>
#include <imgui.h>
#include <utility>
namespace mrr::scene_capture {
void CaptureUi::outputDirectory(const std::filesystem::path &path) {
    const auto text = path.string();
    if (text.size() >= sizeof directory_)
        throw std::runtime_error("Capture directory is too long");
    std::memcpy(directory_, text.c_str(), text.size() + 1);
}
bool routeCaptureKey(const SDL_Event &event, CaptureUi &ui) {
    if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat &&
        event.key.scancode == SDL_SCANCODE_PRINTSCREEN) {
        ui.screenshot();
        return true;
    }
    return false;
}
CaptureUi::~CaptureUi() {
    if (renderer_ && preview_)
        try {
            renderer_->releaseSpriteTexture(preview_);
        } catch (...) {
        }
}
void CaptureUi::draw() {
    if (auto result = writer_.poll())
        message_ = result->empty() ? "Immutable private scene saved." : *result;
    if (!ImGui::CollapsingHeader("Scene Capture / screenshots"))
        return;
    ImGui::TextWrapped("Captures may contain private game-derived presentation. They are not emulator states "
                       "and are excluded from remaster packages.");
    ImGui::InputText("Private capture folder", directory_, sizeof directory_);
    ImGui::BeginDisabled(writer_.busy());
    if (ImGui::Button("Capture current presentation"))
        captureRequested_ = true;
    ImGui::EndDisabled();
    if (writer_.busy()) {
        ImGui::TextUnformatted("Writing one bounded capture...");
        ImGui::SameLine();
        if (ImGui::Button("Cancel capture"))
            writer_.cancel();
    }
    ImGui::Checkbox("Native framebuffer screenshot", &nativeScreenshot_);
    ImGui::Checkbox("Include presented UI", &includeUI_);
    if (ImGui::Button("Screenshot (Print Screen)"))
        screenshotRequested_ = true;
    if (!last_.empty() && std::filesystem::is_regular_file(last_) &&
        ImGui::Button("Open saved scene in Captured Scene Viewer")) {
        const auto executable = (std::filesystem::path(SDL_GetBasePath()) / "mrr_scene_viewer.exe").string();
        const auto scene = last_.string();
        const auto project =
            (last_.parent_path() /
             ("project-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())))
                .string();
        const char *args[]{executable.c_str(), "--capture",     scene.c_str(),
                           "--project",        project.c_str(), nullptr};
        if (auto *process = SDL_CreateProcess(args, false)) {
            SDL_DestroyProcess(process);
            message_ = "Opened Captured Scene Viewer without running the game.";
        } else
            message_ = SDL_GetError();
    }
    ImGui::TextWrapped("%s", message_.c_str());
    if (preview_)
        ImGui::Image(ImTextureID(renderer_->atlasPreview(preview_)),
                     {280, 280.F * float(previewHeight_) / float(previewWidth_)});
    if (attachToProject && !last_.empty() && std::filesystem::is_regular_file(last_) &&
        ImGui::Button("Attach capture to current unified project")) {
        try {
            attachToProject(last_);
            message_ = "Private capture attached to current project.";
        } catch (const std::exception &e) {
            message_ = e.what();
        }
    }
}
void CaptureUi::process(IRenderer &renderer, const RenderScene &input, Origin origin) {
    const bool capture = std::exchange(captureRequested_, false),
               screenshot = std::exchange(screenshotRequested_, false);
    if (!capture && !screenshot)
        return;
    try {
        const std::filesystem::path root = std::filesystem::absolute(directory_);
        preparePrivateDirectory(root);
        project::safeRoot(root);
        const auto suffix = std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
        auto scene = renderer.presentationSnapshot(input);
        const auto extent = renderer.presentationSize();
        origin.observationEvidence["viewportWidth"] = extent[0];
        origin.observationEvidence["viewportHeight"] = extent[1];
        const auto output=renderer.displayOutputCapabilities();
        origin.observationEvidence["presentationOutput"]={{"format",output.selectedFormat},{"colorSpace",output.selectedColorSpace},
            {"activeHDR",output.activeHdr},{"captureColorPolicy",output.activeHdr?"Normalize scRGB at paper white, clip highlights, encode SDR sRGB":"Existing SDR RGBA8"},
            {"comparisonScope","Exact pixel claims require matching renderer/output configuration; native pixels remain separately available"}};
        origin.observationEvidence["viewportBoundary"] =
            "renderer swapchain extent at snapshot; no native execution or forced GPU frame";
        if (capture) {
            auto packet = take(scene, std::move(origin),
                               {[&](auto id) { return renderer.captureTexture(id); },
                                [&](auto id) { return renderer.captureMesh(id); }});
            last_ = root / ("scene-" + suffix + ".mrrscene");
            writer_.start(last_, packet);
            message_ = "Snapshot captured without advancing native execution; writing private closure.";
        }
        if (screenshot) {
            RgbaImage image;
            if (nativeScreenshot_) {
                if (!scene.originalFrame)
                    throw std::runtime_error("Native framebuffer is unavailable");
                auto texture = renderer.captureTexture(scene.originalFrame->texture);
                if (!texture)
                    throw std::runtime_error("Native framebuffer CPU copy is unavailable");
                image = texture->image; // Exact original size/orientation/alpha; no resampling.
            } else {
                scene.captureSceneOnly = true;
                if (!includeUI_)
                    scene.ui.reset();
                if (!renderer.render(scene, {}, &image))
                    throw std::runtime_error("Screenshot deferred: window is minimized; no image saved");
            }
            auto path = root / ("screenshot-" + suffix + ".png");
            writeScreenshot(path, image);
            renderer_ = &renderer;
            if (preview_)
                renderer.releaseSpriteTexture(preview_);
            preview_ = 0;
            preview_ = renderer.uploadSpriteTexture(image);
            previewWidth_ = image.width;
            previewHeight_ = image.height;
            message_ = "Screenshot saved: " + path.string();
        }
    } catch (const std::exception &e) {
        message_ = e.what();
    }
}
} // namespace mrr::scene_capture
