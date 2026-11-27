// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/Compatibility.hpp>
#include <ModernRetro3dRenderer/CartridgeSession.hpp>

namespace mrr::compatibility {
std::span<const CartridgeBackend> nativeBackends();
std::unique_ptr<IGameStateDecoder> nativeDecoder(const ICartridgeBackend &, const RomGameProfile &,
                                                 const analysis::Context &);
std::optional<GraphicsFrameState> hardwareGraphics(const ICartridgeBackend &);
struct NativeHostOptions {
    std::filesystem::path profiles, contentRoot;
    IRenderer *renderer{};
    const SpriteAtlas *atlas{};
    TextureId atlasTexture{};
    std::filesystem::path references;
    IRenderer::Overlay overlay;
    std::filesystem::path firmwareRoot;
    std::filesystem::path saveRoot;
};
// A complete isolated native session on its constructing/owner thread. No UI,
// worker or renderer may step it concurrently.
class NativeScenarioHost final : public IScenarioHost {
  public:
    explicit NativeScenarioHost(NativeHostOptions);
    ~NativeScenarioHost();
    HostInfo open(const Manifest &, const std::filesystem::path &) override;
    Frame advance(InputState, bool images) override;
    std::optional<std::uint64_t> observedFrame() const noexcept override;
    const ICartridgeBackend *backend() const;
    const ProfilePresentation *presentation() const;
    std::optional<FrameState> decoded() const;
#ifdef MRR_COMPATIBILITY_TESTING
    Evaluation probeSpriteDepth(ObjectId);
#endif

  private:
    struct State;
    std::unique_ptr<State> state_;
};
struct CommandOptions {
    std::filesystem::path manifest, suite, profiles, contentRoot, content, output = "out/compatibility", baseline,
                                                                           database;
    std::optional<unsigned> repeat;
    bool captures{}, confirmLocalData{}, previewExport{}, observations{}, allowProfileChange{};
    std::filesystem::path firmwareRoot;
    std::filesystem::path saveRoot;
    bool inputDiagnostics{}, benchmarkAnalysis{};
    bool profileAnalysis{};
    std::filesystem::path draftOutput="profiles/generated";
    unsigned analysisFrames=32,analysisMemoryBytes=512;
};
CommandOptions parseCommand(std::span<const std::string_view>);
int runInputDiagnostics(const CommandOptions &, const std::function<bool()> &cancelled = {});
int runLibraryCommand(std::span<const std::string_view>, const std::function<bool()> &cancelled = {});
int runCommand(const CommandOptions &, IRenderer * = nullptr, const SpriteAtlas * = nullptr, TextureId = 0,
               const std::function<bool()> &cancelled = {});
} // namespace mrr::compatibility
