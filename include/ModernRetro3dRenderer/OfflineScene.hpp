// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/Compatibility.hpp>
#include <ModernRetro3dRenderer/SceneCapture.hpp>
namespace mrr::scene_capture {
enum class PhotoMove {orbitLeft,orbitRight,orbitUp,orbitDown,panLeft,panRight,panUp,panDown,zoomIn,zoomOut,rollLeft,rollRight};
CameraState photoCamera(CameraState,PhotoMove);
// One project history/lease/autosave implementation: project::Session (Milestone 25).
class Workspace {
  public:
    static std::unique_ptr<Workspace> create(const std::filesystem::path &project,
                                             const std::filesystem::path &scene);
    static std::unique_ptr<Workspace> open(const std::filesystem::path &project);
    project::Session &session() { return *session_; }
    Snapshot base() const { return base_; }
    Snapshot draft() const;
    Snapshot resources() const;
    void replace(Snapshot candidate, std::string assetIdentity,
                 const std::function<void(Snapshot)>& validateUpload);
    Json state() const;
    void edit(std::string label, const std::function<void(Json &)> &);
    void review(std::string object, std::string status, std::string note);
    void verifyOffline(std::string object, unsigned comparisonSequence, std::string visualReview);
    void addInventory(const std::filesystem::path &capture);
    Json coverage() const;
    void comparison(const RgbaImage &original, const RgbaImage &edited, const Json &camera,
                    std::string view = "capture-versus-draft");
    Json usage() const;
    void recordUsage();
    void screenshot(const std::filesystem::path &newFile, const RgbaImage &, std::string view);
    void saveBookmark(std::string name);
    void restoreBookmark(std::size_t);
    void deleteBookmark(std::size_t);
    void exportBookmark(std::size_t,const std::filesystem::path &newFile) const;

  private:
    std::unique_ptr<project::Session> session_;
    Snapshot base_;
    mutable Snapshot resourceCache_, draftCache_;
    mutable std::string resourceHash_;
    mutable Json draftDocument_;
    void load();
};
// Atomic no-overwrite PNG publication. Does not render or advance anything.
void writeScreenshot(const std::filesystem::path &newFile, const RgbaImage &);
void preparePrivateDirectory(const std::filesystem::path&);
} // namespace mrr::scene_capture
