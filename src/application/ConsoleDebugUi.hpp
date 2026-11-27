#pragma once

#include <ModernRetro3dRenderer/GameStateDecoder.hpp>
#include <ModernRetro3dRenderer/Scene.hpp>
#include <utility>

namespace mrr {
class IGraphics3DExtractor;
class ConsoleDebugUi {
public:
    bool memory{}, graphics{}, alignment{};
    void draw(const IEmulatorBackend& backend, const RenderScene& scene, const FrameState* frame);
    void reset() noexcept;
private:
    struct Watch { std::string region; unsigned offset; };
    void drawMemory(const IEmulatorBackend& backend);
    void drawGraphics(const IEmulatorBackend& backend);
    void drawGeometry(const IEmulatorBackend&, const RenderScene&, const FrameState*);
    void drawAlignment(const RenderScene& scene, const FrameState& frame, unsigned width, unsigned height, unsigned scroll,
                       const std::array<std::pair<int, int>, 3>& anchors);
    std::string region_, priorRegion_;
    int offset_{};
    unsigned priorOffset_{};
    std::optional<std::uint64_t> inspected_;
    std::array<std::byte, 64> bytes_{}, prior_{};
    std::size_t visibleBytes_{};
    std::vector<Watch> watches_;
    bool live_ = true, compare_{};
    std::shared_ptr<IGraphics3DExtractor> geometryInspector_;
    std::string geometrySystem_;
};
} // namespace mrr
