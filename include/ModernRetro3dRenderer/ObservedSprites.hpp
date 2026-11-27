// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/Renderer.hpp>
#include <ModernRetro3dRenderer/GraphicsExtraction.hpp>

namespace mrr {
struct CompositeSpriteGroup {
    ObjectId object{};
    std::vector<unsigned> members;
    bool verified{};
    std::string provenance;
};
struct ObservedSpriteFrame {
    std::shared_ptr<const GraphicsFrameState> graphics;
    std::vector<CompositeSpriteGroup> groups;
    Vec3 origin;
    float unitsPerPixel=1;
    // Explicit presentation styling when the existing extractor has no RGB palette.
    // This is never called native color recovery.
    std::array<PaletteColor,4> indexStyle{{{0,0,0,0},{210,230,255,255},{60,200,150,255},{255,215,85,255}}};
};
struct ObservedSpriteStatistics {std::uint64_t uploads{},hits{},hashedBytes{};unsigned components{},groups{};bool authoredIndexColors{};};
// Same CPU pixels used by the existing presenter, for explicit private authoring.
// An absent RGB palette retains indexStyle provenance; it is not recovered native RGB.
std::optional<RgbaImage> observedSpriteImage(const ObservedSpriteFrame &);
class ObservedSpritePresentation {
public:
    explicit ObservedSpritePresentation(IRenderer& renderer):renderer_(renderer){}
    ~ObservedSpritePresentation(){clear();}
    ObservedSpritePresentation(const ObservedSpritePresentation&)=delete;
    ObservedSpritePresentation& operator=(const ObservedSpritePresentation&)=delete;
    bool append(RenderScene&,const FrameState&);
    void clear()noexcept;
    const ObservedSpriteStatistics& statistics()const noexcept{return stats_;}
private:
    IRenderer& renderer_;
    TextureId atlas_{};
    std::uint64_t key_{};
    unsigned width_{},height_{};
    ObservedSpriteStatistics stats_;
};
} // namespace mrr
