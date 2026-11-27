// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/Sprite.hpp>
#include <ModernRetro3dRenderer/ColorGrade.hpp>

namespace mrr {
enum class UICategory { world, hud, menu, dialogue, text, portrait, transition, cinematic, unknown };
enum class UIConfidence { unknown, candidate, reviewed, verified };
struct UIElementState {
    std::string id;
    UICategory category=UICategory::unknown;
    UIConfidence confidence=UIConfidence::unknown;
    std::string provenance;
    bool visible=true, selected{};
    std::uint64_t sourceFrame{};
    std::optional<double> value,maximum;
    std::optional<std::string> text,textId;
    std::optional<Rect2D> originalRegion;
    float phase=1;
};
struct UIFrameState {
    std::uint64_t sourceFrame{};
    unsigned width{},height{};
    std::string scene,provenance;
    // Only a decoder/reviewed mapping with evidence may declare clean regions.
    bool separableRegions{};
    std::vector<UIElementState> elements;
};
struct UIRegionEvidence {
    Rect2D region;
    unsigned stableFrames{};
    bool cameraIndependent{};
    std::optional<UICategory> reviewedCategory;
    std::string provenance;
};
struct UIClassification { UICategory category=UICategory::unknown;UIConfidence confidence=UIConfidence::unknown;std::string reason; };
UIClassification classifyUIRegion(const UIRegionEvidence&);

enum class UICoordinates { source, virtualUI, physical, normalized };
enum class UIKind { panel, image, bar, text, selection, originalRegion, transition };
struct UIBinding {
    std::string id,source,asset,font;
    UIKind kind=UIKind::panel;
    UICoordinates coordinates=UICoordinates::virtualUI;
    Vec2 anchor{},pivot{};
    Rect2D bounds{0,0,100,20};
    std::optional<Rect2D> clip;
    int layer{};
    unsigned frame{};
    std::array<float,4> color{1,1,1,1},background{0,0,0,1},outline{0,0,0,1},shadow{0,0,0,.7F};
    std::optional<std::array<float,4>> sourceCover;
    Vec2 shadowOffset{1,1};
    float fontSize=16,lineSpacing=1,outlineWidth{},nineSlice{};
    TextAlign alignment=TextAlign::left;
    SpriteFilter filter=SpriteFilter::nearest;
    std::string textMode="source"; // source, value, or a verified source ID in messages.
    bool required=true,selectedOnly{};
};
struct UIProfile {
    unsigned version=1;
    Vec2 logicalSize{320,240};
    std::array<float,4> safeMargins{8,8,8,8}; // left, top, right, bottom in virtual units.
    float scale=1,textScale=1;
    bool windowAspect=true,highContrast{},colorVisionFriendly{},reducedFlashing=true,reducedShake=true,reducedBloom{};
    std::vector<std::string> fontFallback;
    std::map<std::string,std::string,std::less<>> messages;
    std::vector<UIBinding> bindings;
};
UIProfile parseUIProfile(std::string_view);
std::string serializeUIProfile(const UIProfile&);
struct UIFontSource { std::string id;std::shared_ptr<const SpriteAtlas> atlas;TextureId texture{}; };
struct UITextureSource { TextureId texture{};unsigned width{},height{};std::shared_ptr<const SpriteAtlas> atlas; };
struct UIResources {
    std::map<std::string,UITextureSource,std::less<>> textures;
    std::vector<UIFontSource> fonts;
};
struct UIPresentation {
    std::shared_ptr<const UIProfile> profile;
    std::shared_ptr<const UIFrameState> state;
    std::uint64_t sourceFrame{};
    std::shared_ptr<const UIResources> resources;
};
enum class VideoFit { preserve, fill, reframe, stretch };
struct VideoPresentation {
    TextureId texture{};
    unsigned width{}, height{};
    float sampleAspect = 1, opacity = 1, fadeBlack{};
    VideoFit fit = VideoFit::preserve;
    Rect2D reframe{0, 0, 1, 1};
    bool compare{};
    std::optional<ColorGrade> artGrade; // Explicit GPU color treatment; decoder/source pixels stay immutable.
};
struct UIContext {
    unsigned width{},height{};
    Viewport worldViewport{};
    Viewport sourceViewport{};
    TextureId originalTexture{};
    unsigned originalWidth{},originalHeight{};
    bool originalBehind{};
    std::optional<Viewport> presentationViewport; // Split view confines replacement UI to its own panel.
    std::optional<VideoPresentation> cinematic;
    bool gradedVideoPass{};
};
struct UIQuad {
    Rect2D bounds,clip;
    TextureId texture{};
    SpriteUV uv;
    std::array<float,4> color{1,1,1,1};
    SpriteFilter filter=SpriteFilter::nearest;
    int layer{};
};
struct UIBatch {
    std::vector<UIQuad> quads;
    std::vector<std::string> diagnostics;
    bool fullFrameFallback{};
    unsigned elements{},glyphs{},fallbackGlyphs{},sourceRegions{},culled{};
    double layoutMilliseconds{};
};
// Pure read-only compilation; no input, emulator, game-menu or dialogue logic.
void compileUI(const UIPresentation&,const UIContext&,TextLayoutCache&,UIBatch&);
} // namespace mrr
