// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/Environment.hpp>
#include <future>

namespace mrr {
class ConsoleEnvironment {
  public:
    ConsoleEnvironment(IRenderer &, std::filesystem::path);
    ~ConsoleEnvironment();
    void bind(audio::Binding);
    std::string projectDraft() const;
    void restoreProjectDraft(std::string_view);
    void unbind();
    void presentationRoot(std::filesystem::path root) { root_=std::move(root); }
    void clear();
    void poll();
    void pause(bool v) { paused_ = v; }
    void fastForward(bool v) { fast_ = v; }
    void observe(const IEmulatorBackend &, const FrameState *, std::string_view, bool singleStep = false);
    void apply(RenderScene &, bool split = false);
    void applyAudio(audio::Engine &, bool cinematic);
    void panel(bool expand = false);
    bool presentationActive() const { return enabled_ && controller_.state().enabled; }
    bool audioActive() const {
        return presentationActive() &&
               controller_.state().presentation.audio.policy == audio::Mode::overlay &&
               (controller_.state().presentation.space == environment::Space::enhanced2d ||
                controller_.state().context.worldAvailable);
    }
    const environment::State &state() const { return controller_.state(); }
    const environment::Statistics &statistics() const { return statistics_; }
    std::filesystem::path saveAndActivate(std::string_view, std::string_view);
    void revert();
    void load(const std::filesystem::path &file) { request(file); }
    bool preparing() const { return pending_.valid() || requested_.has_value(); }
    const environment::Profile *profile() const { return controller_.profile(); }
    const std::string& diagnostic()const{return message_;}
    void enabled(bool v) {
        enabled_ = v;
        audioReset_ = true;
    }
    void overrideState(std::optional<std::string> value) {
        controller_.userOverride(std::move(value));
        controller_.advance(controller_.state().context);
    }

  private:
    struct Prepared {
        std::shared_ptr<const environment::Profile> profile;
        std::map<std::string, RgbaImage, std::less<>> skies;
        std::map<std::string, std::shared_ptr<const audio::Clip>, std::less<>> audio;
        std::size_t bytes{};
    };
    static Prepared prepare(std::filesystem::path, std::filesystem::path, audio::Binding);
    void request(std::filesystem::path);
    void install(Prepared);
    void edit(std::string_view);
    void draft();
    void release();
    IRenderer &renderer_;
    std::filesystem::path root_;
    std::optional<audio::Binding> binding_;
    environment::Controller controller_;
    environment::Decals decals_;
    environment::Resources resources_;
    environment::Statistics statistics_;
    std::map<std::string, TextureId, std::less<>> skies_;
    std::map<std::string, std::shared_ptr<const audio::Clip>, std::less<>> clips_;
    std::future<Prepared> pending_;
    std::optional<std::filesystem::path> requested_, previous_;
    std::uint64_t epoch_{}, pendingEpoch_{}, generation_{}, audioEpoch_{};
    std::optional<std::uint64_t> audioFrame_;
    std::optional<std::pair<std::uint64_t, double>> thunder_;
    std::string ambience_, message_;
    std::size_t preparedBytes_{};
    std::vector<char> editor_ = std::vector<char>(256 * 1024);
    std::array<char, 512> path_{};
    std::array<char, 64> copyId_{};
    bool paused_{}, fast_{}, enabled_ = true, debug_{}, showEditor_{}, audioReset_ = true;
};
static_assert(sizeof(ConsoleEnvironment) < 12 * 1024, "Environment authoring buffers must stay on the heap");
} // namespace mrr
