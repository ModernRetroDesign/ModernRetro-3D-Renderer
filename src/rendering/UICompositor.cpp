// SPDX-License-Identifier: MIT
#include "UICompositor.hpp"
#include <ModernRetro3dRenderer/Cinematic.hpp>
#include <algorithm>

namespace mrr {
void UICompositor::prepare(const std::shared_ptr<const UIPresentation>& view,const UIContext& context){
    context_=context;data_.Clear();
    batch_={};
    const bool dissolving=context.cinematic&&context.cinematic->texture&&context.cinematic->opacity<1;
    // During an authored whole-frame dissolve, retain the source's blended UI;
    // introduce replacement captions only when the native panel is fully covered.
    if(view&&!dissolving){
        if((frame_&&view->sourceFrame<*frame_)||(view->state&&scene_!=view->state->scene))text_.clear();
        frame_=view->sourceFrame;if(view->state)scene_=view->state->scene;
        compileUI(*view,context,text_,batch_);
    }
    if(context.cinematic&&!batch_.fullFrameFallback&&!context.gradedVideoPass){
        const auto& video=*context.cinematic;
        Viewport destination{0,0,float(context.width),float(context.height)};
        if(video.compare){destination.x=float(context.width/2);destination.width=float(context.width-context.width/2);}
        std::vector<UIQuad> underlay;
        const Rect2D panel{destination.x,destination.y,destination.width,destination.height};
        if(video.texture){
            const auto layout=cinematic::videoLayout(video.width,video.height,video.sampleAspect,destination,video.fit,video.reframe);
            underlay.push_back({panel,panel,0,{}, {0,0,0,video.opacity},SpriteFilter::linear,-1000002});
            underlay.push_back({layout.bounds,layout.clip,video.texture,layout.uv,{1,1,1,video.opacity},SpriteFilter::linear,-1000001});
        }
        if(video.fadeBlack>0)underlay.push_back({panel,panel,0,{}, {0,0,0,std::clamp(video.fadeBlack,0.F,1.F)},SpriteFilter::linear,-1000000});
        batch_.quads.insert(batch_.quads.begin(),underlay.begin(),underlay.end());
    }
}
void UICompositor::build(const IRenderer& renderer){
    data_.Clear();if(batch_.fullFrameFallback||batch_.quads.empty())return;
    if(!list_)list_=std::make_unique<ImDrawList>(ImGui::GetDrawListSharedData());
    list_->_ResetForNewFrame();
    list_->Flags=ImDrawListFlags_AntiAliasedLines|ImDrawListFlags_AntiAliasedFill;
    list_->PushClipRect({0,0},{float(context_.width),float(context_.height)},false);
    list_->PushTextureID(ImGui::GetIO().Fonts->TexID);
    for(const auto& q:batch_.quads){
        list_->PushClipRect({q.clip.x,q.clip.y},{q.clip.x+q.clip.width,q.clip.y+q.clip.height},true);
        const auto color=ImGui::ColorConvertFloat4ToU32({q.color[0],q.color[1],q.color[2],q.color[3]});
        const ImVec2 min{q.bounds.x,q.bounds.y},max{q.bounds.x+q.bounds.width,q.bounds.y+q.bounds.height};
        if(q.texture){const auto texture=renderer.texturePreview(q.texture,q.filter);if(texture)list_->AddImage(static_cast<ImTextureID>(texture),min,max,{q.uv.u0,q.uv.v0},{q.uv.u1,q.uv.v1},color);}
        else list_->AddRectFilled(min,max,color);
        list_->PopClipRect();
    }
    list_->PopTextureID();list_->PopClipRect();
    data_.Valid=true;data_.DisplayPos={0,0};data_.DisplaySize={float(context_.width),float(context_.height)};data_.FramebufferScale={1,1};data_.AddDrawList(list_.get());
}
void UICompositor::timings(RenderTimings& t,double prepare)const{
    t.uiPreparation=prepare;t.textLayout=batch_.layoutMilliseconds;t.uiQuads=unsigned(batch_.quads.size());t.uiGlyphs=batch_.glyphs;t.uiCulled=batch_.culled;
    t.uiFallback=batch_.fullFrameFallback;
    t.uiDiagnostic=batch_.diagnostics.empty()?std::string{}:batch_.diagnostics.front();
    t.uiDraws=0;if(list_&&!batch_.quads.empty()&&!batch_.fullFrameFallback)for(const auto& cmd:list_->CmdBuffer)if(cmd.ElemCount)++t.uiDraws;
    const auto cache=text_.statistics();t.textCacheHits=cache.hits;t.textCacheMisses=cache.misses;
    t.textCacheEntries=cache.entries;t.textCacheGlyphs=cache.glyphs;
}
} // namespace mrr
