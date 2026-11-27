// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/Startup.hpp>
#include "../project/ProjectIo.hpp"
#include <mutex>
#include <exception>
namespace mrr::startup {
namespace {
using Json = nlohmann::json;
double milliseconds(Clock::duration value) { return std::chrono::duration<double,std::milli>(value).count(); }
bool label(std::string_view value) {
    return !value.empty() && value.size() <= 96 &&
           value.find_first_of("\r\n\0",0,3) == std::string_view::npos;
}
}
struct Timeline::Impl {
    mutable std::mutex mutex;
    Clock::time_point origin = Clock::now();
    std::string application = "renderer";
    Json intervals = Json::array(), markers = Json::object(), notes = Json::object();
    unsigned dropped{};
};
Timeline::Timeline() : impl_(std::make_unique<Impl>()) {}
Timeline::~Timeline() = default;
void Timeline::reset(std::string application) {
    if (!label(application)) throw std::runtime_error("Invalid startup application label");
    std::scoped_lock lock(impl_->mutex);
    impl_->application = std::move(application);impl_->origin = Clock::now();
    impl_->intervals.clear();impl_->markers.clear();impl_->notes.clear();impl_->dropped=0;
}
void Timeline::interval(std::string name, Clock::time_point begin, Clock::time_point end, bool failed) {
    std::scoped_lock lock(impl_->mutex);
    if (!label(name) || impl_->intervals.size() >= 128 || begin < impl_->origin || end < begin) {
        ++impl_->dropped;return;
    }
    impl_->intervals.push_back({{"name",std::move(name)},{"beginMs",milliseconds(begin-impl_->origin)},
                                {"durationMs",milliseconds(end-begin)},{"failed",failed},
                                {"afterFirstPresent",impl_->markers.contains("first present API return")}});
}
void Timeline::mark(std::string name) {
    std::scoped_lock lock(impl_->mutex);
    if (!label(name) || impl_->markers.size() >= 32) {++impl_->dropped;return;}
    // First successful observation only; later frames do not redefine startup.
    if (!impl_->markers.contains(name)) impl_->markers[std::move(name)] = milliseconds(Clock::now()-impl_->origin);
}
void Timeline::note(std::string name, const Json &value) {
    std::scoped_lock lock(impl_->mutex);
    if (!label(name) || impl_->notes.size() >= 32 || value.dump().size() > 65536) {++impl_->dropped;return;}
    impl_->notes[std::move(name)] = value;
}
Json Timeline::report() const {
    std::scoped_lock lock(impl_->mutex);
    return {{"format","mrr-private-startup-report"},{"version",1},{"application",impl_->application},
            {"clock","steady clock from application entry or first renderer use; OS loader and physical scanout excluded"},
            {"intervals",impl_->intervals},{"markers",impl_->markers},{"notes",impl_->notes},
            {"firstPresentationObserved",impl_->markers.contains("first present API return")},
            {"reportElapsedMs",milliseconds(Clock::now()-impl_->origin)},{"droppedDiagnostics",impl_->dropped},
            {"coldMeaning","OS and driver caches are uncontrolled; project cache policy is recorded separately"}};
}
void Timeline::exportNew(const std::filesystem::path &path) const {
    auto root=path.parent_path();if(root.empty())root=std::filesystem::current_path();
    project::safeRoot(root);
    const auto destination=project::confined(root,path.filename().generic_string());
    if(std::filesystem::exists(destination))throw std::runtime_error("Startup report already exists; choose a new file");
    const auto stage=project::confined(root,".startup-"+project::token()+".tmp");
    project::writeNew(stage,report().dump(2)+"\n");project::publishNewFile(stage,destination);
}
Timeline &timeline() {static Timeline value;return value;}
Scope::Scope(std::string name, Timeline &target) : target_(target),name_(std::move(name)),
    begin_(Clock::now()),exceptions_(std::uncaught_exceptions()) {}
Scope::~Scope() {
    try {target_.interval(std::move(name_),begin_,Clock::now(),std::uncaught_exceptions()>exceptions_);}
    catch (...) {} // Optional diagnostics cannot replace the original startup error.
}
} // namespace mrr::startup
