// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/OfflineScene.hpp>
union SDL_Event;
namespace mrr::scene_capture {
class CaptureUi {
  public:
    ~CaptureUi();
    void draw();
    bool pending() const { return captureRequested_ || screenshotRequested_; }
    void screenshot() { screenshotRequested_ = true; }
    void requestCapture() { captureRequested_ = true; }
    void screenshotMode(bool native, bool includeUI) {
        nativeScreenshot_ = native;
        includeUI_ = includeUI;
    }
    void outputDirectory(const std::filesystem::path &);
    bool writing() const { return writer_.busy(); }
    const std::filesystem::path &lastCapture() const { return last_; }
    void process(IRenderer &, const RenderScene &, Origin);
    std::function<void(const std::filesystem::path &)> attachToProject;
    void reject(std::string message) {
        captureRequested_ = screenshotRequested_ = false;
        message_ = std::move(message);
    }

  private:
    Writer writer_;
    char directory_[1024] = "out/private-scene-captures";
    std::filesystem::path last_;
    std::string message_;
    bool captureRequested_{}, screenshotRequested_{}, nativeScreenshot_{}, includeUI_ = true;
    IRenderer *renderer_{};
    TextureId preview_{};
    unsigned previewWidth_{}, previewHeight_{};
};
bool routeCaptureKey(const SDL_Event &, CaptureUi &);
} // namespace mrr::scene_capture
