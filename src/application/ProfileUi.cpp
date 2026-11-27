#include "ProfileUi.hpp"

#include <imgui.h>

#include <algorithm>
#include <utility>
#include <ModernRetro3dRenderer/ObservedSprites.hpp>

namespace mrr {
void ProfileUi::refresh(ProfileManager& manager) {
    try {
        entries_ = manager.discover();
        catalogError_.clear();
    } catch (const std::exception& error) { catalogError_ = error.what(); }
}

void ProfileUi::poll(ProfileRuntime& runtime, double seconds) {
    if (seconds < nextPoll_) { return; }
    nextPoll_ = seconds + 1;
    const auto* active = runtime.active();
    changed_ = active && runtime.manager().changed(active->profile());
}

void ProfileUi::selector(const ProfileRuntime& runtime, std::string_view backend, std::string_view content, std::string_view sha256) {
    const auto* active = runtime.active();
    ImGui::SetNextItemWidth(246);
    if (ImGui::BeginCombo("Theme", active ? active->profile().name.c_str() : "Manual presentation")) {
        if (ImGui::Selectable("Manual presentation", !active)) { deactivate = true; }
        for (const auto& item : entries_) {
            if (item.type != "visual" || !item.error.empty() || item.backend != backend ||
                std::ranges::find(item.content, content) == item.content.end() ||
                (sha256.empty() ? !item.romHashes.empty() : std::ranges::find(item.romHashes, sha256) == item.romHashes.end())) { continue; }
            ImGui::PushID(item.id.c_str());
            if (ImGui::Selectable(item.name.c_str(), active && item.id == active->profile().id)) { selected = item.id; }
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }
    if (ImGui::Button("Reload profiles (F6)")) { reload = true; }
    ImGui::SameLine();
    if (ImGui::Button("Inspect profiles")) { open_ = !open_; }
    if(ImGui::Button("Enhanced 2D / UI"))showEnhancedEditor();
    if(ImGui::Button("Project and Packages"))projectsRequested=true;
    if (changed_) { ImGui::TextUnformatted("Profile files changed. Reload to apply."); }
    if (const auto& status = runtime.message(); !status.empty()) {
        ImGui::PushTextWrapPos(335);
        ImGui::TextUnformatted(status.c_str());
        ImGui::PopTextWrapPos();
    }
    if(runtime.preparing()){ImGui::TextUnformatted("Loading on CPU worker; gameplay continues");if(ImGui::Button("Cancel visual loading"))cancelPreparation=true;}
    if(runtime.preparationMilliseconds()>0)ImGui::Text("Prepare %.2f ms off-thread | GPU commit %.2f ms",runtime.preparationMilliseconds(),runtime.commitMilliseconds());
}

void ProfileUi::save(ProfileRuntime& runtime) {
    if (!std::exchange(save_, false) || !runtime.active()) { return; }
    try {
        const auto background = useBackground_ ? std::optional{Vec3{background_[0], background_[1], background_[2]}} : std::nullopt;
        const auto file = runtime.manager().saveCopy(runtime.active()->profile(), newId_.data(), background,
            editInstance_ ? std::optional{edit_} : std::nullopt,editUI_?uiEdit_:std::nullopt);
        saveMessage_ = "Saved " + file.filename().string();
        if (applyCopy_) { selected = newId_.data(); }
        refresh(runtime.manager());
    } catch (const std::exception& error) { saveMessage_ = error.what(); }
}

void ProfileUi::inspector(ProfileRuntime& runtime, const FrameState& frame) {
    if (!open_) { return; }
    ImGui::SetNextWindowPos({415, 16}, ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize({480, 640}, ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Profile inspector", &open_)) {
        if (!catalogError_.empty()) { ImGui::TextWrapped("%s", catalogError_.c_str()); }
        if (ImGui::CollapsingHeader("Discovered profiles")) {
            ImGui::TextWrapped("%s", runtime.manager().root().string().c_str());
            for (const auto& item : entries_) {
                ImGui::TextWrapped("%s  %s  %s", item.type.c_str(), item.path.filename().string().c_str(),
                    item.error.empty() ? "Metadata valid" : "Invalid");
                if (!item.error.empty()) { ImGui::BulletText("%s", item.error.c_str()); }
            }
        }
        if (const auto* active = runtime.active()) {
            const auto& profile = active->profile();
            if (lastActive_ != profile.id) {
                lastActive_ = profile.id;
                const auto color = profile.background.value_or(Vec3{.027F, .056F, .099F});
                background_ = {color.x, color.y, color.z};
                useBackground_ = false;
                editInstance_ = false;
                edit_ = {};
                uiEdit_=profile.ui?std::optional{*profile.ui}:std::nullopt;editUI_=false;uiBinding_=0;previewText_.clear();
                if(enhancedOpen_&&!frame.objects.empty()){auto decision=active->inspect(profile.identify(frame,frame.objects[0]));if(decision.appearance&&decision.appearance->kind==AppearanceKind::sprite){editInstance_=true;edit_.kind=AppearanceKind::sprite;edit_.asset=decision.appearance->asset;edit_.actor=decision.appearance->actor;edit_.sizing=profile.assets.at(edit_.asset)->atlas->actors.at(edit_.actor).sizing;}}
                saveMessage_.clear();
            }
            ImGui::TextUnformatted(profile.name.c_str());
            ImGui::TextWrapped("%s / %s / %s  |  %s", profile.system.c_str(), profile.game.c_str(), profile.scene.c_str(), profile.mode.c_str());
            ImGui::TextWrapped("%s", profile.path.string().c_str());
            ImGui::Text("%zu rules  |  %zu ready assets  |  Fallback %s", profile.rules.size(), active->handles().size(),
                fallbackName(profile.fallback).data());
            for (const auto& warning : profile.warnings) { ImGui::TextWrapped("%s", warning.c_str()); }
            enhancedEditor(runtime,frame);
            if (ImGui::CollapsingHeader("Inspect source mapping", ImGuiTreeNodeFlags_DefaultOpen)) {
                const auto terrainCount = frame.world && frame.world->terrain ? frame.world->terrain->size() : 0;
                const auto count = static_cast<int>(frame.objects.size() + terrainCount);
                if (count) {
                    ImGui::SliderInt("Source index", &source_, 0, count - 1);
                    source_ = std::clamp(source_, 0, count - 1);
                    const auto source = static_cast<std::size_t>(source_);
                    SourceKeys keys;
                    if (source < frame.objects.size()) { keys = profile.identify(frame, frame.objects[source]); }
                    else { keys = profile.identify(frame.world->terrain->at(source - frame.objects.size()).kind); }
                    for (const auto& [key, value] : keys) {
                        ImGui::TextWrapped("%s  %s  %s", key.c_str(), value.value.c_str(), sourceStatusName(value.status).data());
                        if (ImGui::IsItemHovered()) {
                            const auto detail = profile.capabilityEvidence.find(key);
                            if (detail != profile.capabilityEvidence.end()) { ImGui::SetTooltip("%s", detail->second.c_str()); }
                        }
                    }
                    ImGui::Separator();
                    for (const auto& line : active->inspect(keys).trace) { ImGui::TextWrapped("%s", line.c_str()); }
                }
            }
            if(enhancedOpen_)ImGui::SetNextItemOpen(true,ImGuiCond_Once);
            if (ImGui::CollapsingHeader("Save a theme copy")) {
                ImGui::InputText("New ID", newId_.data(), newId_.size());
                ImGui::Checkbox("Set background color", &useBackground_);
                if (useBackground_) { ImGui::ColorEdit3("Background", background_.data()); }
                ImGui::Checkbox("Override the inspected object", &editInstance_);
                bool canSave = true;
                if (editInstance_) {
                    if (!edit_.asset.empty()) {
                        const auto asset = profile.assets.find(edit_.asset);
                        if (asset == profile.assets.end() || !active->handles().contains(edit_.asset)) {
                            edit_.asset.clear();
                            edit_.actor.clear();
                        } else if (asset->second->atlas && !asset->second->atlas->actors.contains(edit_.actor)) {
                            edit_.actor = asset->second->atlas->actors.begin()->first;
                        }
                    }
                    edit_.object = 0;
                    if (source_ >= 0 && static_cast<std::size_t>(source_) < frame.objects.size()) {
                        const auto& object = frame.objects[static_cast<std::size_t>(source_)];
                        const auto keys = profile.identify(frame, object);
                        const auto instance = keys.find("instance");
                        if (object.id && instance != keys.end() && instance->second.status == SourceStatus::verified) {
                            edit_.object = *object.id;
                        }
                    }
                    canSave = edit_.object != 0;
                    if (!canSave) { ImGui::TextWrapped("Select a source with a verified instance ID."); }
                    const char* kinds[] = {"Mesh", "Sprite", "Material", "Original / classification only"};
                    int kind = edit_.kind == AppearanceKind::sprite ? 1 : edit_.kind==AppearanceKind::material?2:edit_.kind==AppearanceKind::original?3:0;
                    if (ImGui::Combo("Replacement", &kind, kinds, IM_ARRAYSIZE(kinds))) {
                        edit_.kind = kind == 1 ? AppearanceKind::sprite : kind==2?AppearanceKind::material:kind==3?AppearanceKind::original:AppearanceKind::mesh;
                        edit_.asset.clear();
                        edit_.actor.clear();
                        edit_.material.clear();
                    }
                    if (kind<2 && ImGui::BeginCombo("Asset", edit_.asset.empty() ? (kind == 1 ? "Choose atlas" : "Built-in box") : edit_.asset.c_str())) {
                        if (kind == 0 && ImGui::Selectable("Built-in box", edit_.asset.empty())) { edit_.asset.clear(); }
                        for (const auto& [id, asset] : profile.assets) {
                            if (asset->kind != (kind == 1 ? "atlas" : "mesh") || !active->handles().contains(id)) { continue; }
                            if (ImGui::Selectable(id.c_str(), id == edit_.asset)) {
                                edit_.asset = id;
                                if (asset->atlas) { edit_.actor = asset->atlas->actors.begin()->first; }
                            }
                        }
                        ImGui::EndCombo();
                    }
                    if(kind==2) {
                        if(ImGui::BeginCombo("Material",edit_.material.empty()?"Choose material":edit_.material.c_str())) {
                            for(const auto& [id,material]:profile.materials) {
                                (void)material;
                                if(ImGui::Selectable(id.c_str(),edit_.material==id))edit_.material=id;
                            }
                            ImGui::EndCombo();
                        }
                        canSave=canSave&&!edit_.material.empty()&&profile.materials.contains(edit_.material);
                    }
                    const char* categories[]{"Unclassified","Environment","Player character","Enemy","Interactive object","Effect","Unknown"};
                    const char* values[]{"","authored-environment","authored-player","authored-enemy","authored-interactive","authored-effect","authored-unknown"};
                    int category=0;
                    for(int i=1;i<7;++i)if(edit_.classification==values[i])category=i;
                    if(ImGui::Combo("Authored classification",&category,categories,7))edit_.classification=values[category];
                    ImGui::TextWrapped("Classification is an authored label saved in the visual rule; it does not change decoded gameplay identity.");
                    if (kind == 1) {
                        canSave = canSave && !edit_.asset.empty();
                        if (!edit_.asset.empty() && ImGui::BeginCombo("Atlas actor", edit_.actor.c_str())) {
                            for (const auto& [name, definition] : profile.assets.at(edit_.asset)->atlas->actors) {
                                if (ImGui::Selectable(name.c_str(), name == edit_.actor)) { edit_.actor = name; }
                            }
                            ImGui::EndCombo();
                        }
                        bool sized=edit_.sizing.has_value();if(ImGui::Checkbox("Independent sprite dimensions",&sized)){
                            if(sized){edit_.sizing=SpriteSizing{};if(!edit_.asset.empty()&&!edit_.actor.empty()){const auto& actor=profile.assets.at(edit_.asset)->atlas->actors.at(edit_.actor);edit_.sizing=actor.sizing.value_or(SpriteSizing{});}}
                            else edit_.sizing.reset();}
                        if(edit_.sizing){auto& s=*edit_.sizing;
                            ImGui::DragFloat2("Source pixels",&s.sourceSize.x,1,1,16384,"%.0f",ImGuiSliderFlags_AlwaysClamp);
                            ImGui::DragFloat2("Logical dimensions",&s.logicalSize.x,1,.01F,16384,"%.2f",ImGuiSliderFlags_AlwaysClamp);
                            ImGui::DragFloat2("Visual dimensions",&s.visualSize.x,1,.01F,16384,"%.2f",ImGuiSliderFlags_AlwaysClamp);
                            ImGui::DragFloat("World units / logical unit",&s.unitsPerLogical,.001F,.00001F,100,"%.5f",ImGuiSliderFlags_AlwaysClamp);
                            bool pixels=s.pixelPivot.has_value();if(ImGui::Checkbox("Texture pixel pivot",&pixels)){if(pixels)s.pixelPivot=Vec2{};else s.pixelPivot.reset();}
                            if(pixels)ImGui::DragFloat2("Pixel pivot",&s.pixelPivot->x,1,-16384,16384);
                            else ImGui::DragFloat2("Normalized pivot (feet .5,1)",&s.pivot.x,.01F,-16,16);
                            ImGui::DragFloat2("Visual attachment offset",&s.offset.x,.1F,-16384,16384);
                            ImGui::Checkbox("Allow visual overflow",&s.overflow);ImGui::SliderInt("Draw layer",&s.layer,-32768,32767);
                            bool clipping=s.clip.has_value();if(ImGui::Checkbox("Explicit source-screen clipping",&clipping)){if(clipping)s.clip=Rect2D{0,0,256,240};else s.clip.reset();}
                            if(clipping)ImGui::DragFloat4("Clip x/y/width/height",&s.clip->x,1);
                            if(!edit_.asset.empty()){const auto& atlas=*profile.assets.at(edit_.asset)->atlas;ImGui::Text("Texture %u x %u; %zu variable frames",atlas.width,atlas.height,atlas.frames.size());
                                const auto& actor=atlas.actors.at(edit_.actor);ImGui::Text("%zu per-frame size/pivot overrides in atlas",actor.frameSizing.size());
                                previewFrame_=std::clamp(previewFrame_,0,int(atlas.frames.size()-1));ImGui::SliderInt("Artwork preview frame",&previewFrame_,0,int(atlas.frames.size()-1));const auto& rect=atlas.frames[std::size_t(previewFrame_)];ImGui::Text("Frame texture %u x %u; visual %.1f x %.1f; logical %.1f x %.1f",rect.width,rect.height,s.visualSize.x,s.visualSize.y,s.logicalSize.x,s.logicalSize.y);
                                SpriteInstance preview;preview.space=SpriteSpace::screen;sizeSprite(preview,s,rect.width,rect.height);const float unit=std::min(180.F/std::max(s.visualSize.x,s.logicalSize.x),160.F/std::max(s.visualSize.y,s.logicalSize.y));const auto at=ImGui::GetCursorScreenPos();ImGui::InvisibleButton("Sprite visual/logical preview",{240,190});auto* draw=ImGui::GetWindowDrawList();const ImVec2 anchor{at.x+120,at.y+174};const ImVec2 a{anchor.x-preview.pivot.x*preview.size.x/s.unitsPerLogical*unit,anchor.y-preview.pivot.y*preview.size.y/s.unitsPerLogical*unit};const auto uv=atlas.uv(unsigned(previewFrame_));draw->AddImage(static_cast<ImTextureID>(runtime.texturePreview(active->handles().at(edit_.asset).texture)),a,{a.x+preview.size.x/s.unitsPerLogical*unit,a.y+preview.size.y/s.unitsPerLogical*unit},{uv.u0,uv.v0},{uv.u1,uv.v1});draw->AddRect({anchor.x-s.pivot.x*s.logicalSize.x*unit,anchor.y-s.pivot.y*s.logicalSize.y*unit},{anchor.x+(1-s.pivot.x)*s.logicalSize.x*unit,anchor.y+(1-s.pivot.y)*s.logicalSize.y*unit},IM_COL32(70,255,100,255));draw->AddCircleFilled(anchor,3,IM_COL32(255,80,80,255));
                                ImGui::TextWrapped("Green: authored logical bounds. Red: attachment pivot. Preview is visual only; move and jump with original game input to test camera and collision.");}
                            ImGui::TextWrapped("Dimensions change presentation only. The game retains its original hitboxes and collision.");
                        }
                    }
                    float offset[]{edit_.offset.x, edit_.offset.y, edit_.offset.z};
                    if (ImGui::DragFloat3("Offset", offset, .02F, -64.F, 64.F, "%.2f", ImGuiSliderFlags_AlwaysClamp)) {
                        edit_.offset = {offset[0], offset[1], offset[2]};
                    }
                    ImGui::DragFloat("Scale", &edit_.scale, .02F, .01F, 64.F, "%.2f", ImGuiSliderFlags_AlwaysClamp);
                }
                ImGui::BeginDisabled(!canSave || !newId_.front());
                if (ImGui::Button("Save copy")) { save_ = true; applyCopy_ = false; }
                ImGui::SameLine();
                if (ImGui::Button("Save and activate copy")) { save_ = true; applyCopy_ = true; }
                ImGui::EndDisabled();
                if (!saveMessage_.empty()) { ImGui::TextWrapped("%s", saveMessage_.c_str()); }
            }
        }
    }
    ImGui::End();
}
void ProfileUi::enhancedEditor(ProfileRuntime& runtime,const FrameState& frame){
    const auto& active=*runtime.active();const auto& profile=active.profile();
    if(frame.observedSprites&&ImGui::CollapsingHeader("Composite source membership")){
        ImGui::TextWrapped("Only explicit verified membership can associate hardware components with a replacement. Adjacency and shared tiles do not establish ownership.");
        for(const auto& group:frame.observedSprites->groups){ImGui::PushID(int(group.object));ImGui::Text("Object %llu: %zu components (%s)",static_cast<unsigned long long>(group.object),group.members.size(),group.verified?"verified":"unavailable");
            if(group.verified&&ImGui::SmallButton("Select source group")){auto object=std::ranges::find(frame.objects,std::optional<ObjectId>{group.object},&ObjectState::id);if(object!=frame.objects.end()){source_=int(object-frame.objects.begin());editInstance_=true;edit_.kind=AppearanceKind::sprite;}}
            ImGui::TextWrapped("%s",group.provenance.c_str());for(auto slot:group.members){ImGui::SameLine();ImGui::Text("%u",slot);}ImGui::NewLine();ImGui::PopID();}
        ImGui::TextWrapped("Select that verified object above and save a sprite rule below. Other components retain their source identity and remain visible. Membership is evidence from the decoder; visual profiles cannot invent it.");
    }
    if(enhancedOpen_)ImGui::SetNextItemOpen(true,ImGuiCond_Once);
    if(!ImGui::CollapsingHeader("HD HUD, menus, dialogue and text"))return;
    if(!frame.ui)ImGui::TextWrapped("Semantic UI is unavailable for this source. A UI profile falls back to the complete native image; no health, text or menu values are guessed.");
    else{ImGui::Text("Source frame %llu, %zu elements",static_cast<unsigned long long>(frame.ui->sourceFrame),frame.ui->elements.size());
        for(const auto& e:frame.ui->elements){ImGui::Text("%s / category %u / confidence %u / %s",e.id.c_str(),unsigned(e.category),unsigned(e.confidence),e.visible?"visible":"hidden");if(e.value)ImGui::Text("Value %.3f",*e.value);if(e.text)ImGui::TextWrapped("%s",e.text->c_str());if(ImGui::IsItemHovered())ImGui::SetTooltip("%s",e.provenance.c_str());}}
    if(!uiEdit_){if(ImGui::Button("Create presentation-only UI layout")){uiEdit_=UIProfile{};editUI_=true;}return;}
    ImGui::Checkbox("Save edited UI in theme copy",&editUI_);auto& ui=*uiEdit_;
    ImGui::SliderFloat("UI scale",&ui.scale,.25F,4);ImGui::SliderFloat("Text scale",&ui.textScale,.5F,3);
    ImGui::DragFloat2("Virtual resolution",&ui.logicalSize.x,1,16,8192,"%.0f",ImGuiSliderFlags_AlwaysClamp);
    ImGui::DragFloat4("Safe margins left/top/right/bottom",ui.safeMargins.data(),1,0,1024);
    ImGui::Checkbox("Anchor UI to window aspect",&ui.windowAspect);ImGui::Checkbox("High contrast",&ui.highContrast);ImGui::Checkbox("Color vision friendly bars",&ui.colorVisionFriendly);
    ImGui::Checkbox("Reduce renderer-owned flashes",&ui.reducedFlashing);ImGui::Checkbox("Reduce renderer bloom",&ui.reducedBloom);
    ImGui::TextWrapped("No renderer-owned camera shake is applied. These settings never alter source transitions or gameplay animations.");
    if(ImGui::Button("Add binding")&&ui.bindings.size()<512){UIBinding b;b.id="binding-"+std::to_string(ui.bindings.size());if(frame.ui&&!frame.ui->elements.empty())b.source=frame.ui->elements.front().id;ui.bindings.push_back(b);uiBinding_=int(ui.bindings.size()-1);editUI_=true;}
    if(!ui.bindings.empty()){
        uiBinding_=std::clamp(uiBinding_,0,int(ui.bindings.size()-1));ImGui::SliderInt("Binding",&uiBinding_,0,int(ui.bindings.size()-1));auto& b=ui.bindings[std::size_t(uiBinding_)];ImGui::TextUnformatted(b.id.c_str());
        if(ImGui::BeginCombo("Source UI element",b.source.c_str())){if(frame.ui)for(const auto& e:frame.ui->elements)if(ImGui::Selectable(e.id.c_str(),b.source==e.id))b.source=e.id;ImGui::EndCombo();}
        const char* kinds[]{"Panel","Image / portrait","Value bar","Text","Selection highlight","Retained original region","Source transition"};int kind=int(b.kind);if(ImGui::Combo("UI kind",&kind,kinds,7))b.kind=UIKind(kind);
        const char* coordinates[]{"Source pixels","Virtual UI units","Physical pixels","Normalized safe area"};int space=int(b.coordinates);if(ImGui::Combo("Coordinates",&space,coordinates,4))b.coordinates=UICoordinates(space);
        ImGui::DragFloat4("Bounds x/y/width/height",&b.bounds.x,1);ImGui::DragFloat2("Screen anchor",&b.anchor.x,.01F,0,1);ImGui::DragFloat2("UI pivot",&b.pivot.x,.01F,0,1);ImGui::SliderInt("UI layer",&b.layer,-32768,32767);
        bool clip=b.clip.has_value();if(ImGui::Checkbox("Clip this binding",&clip)){if(clip)b.clip=b.bounds;else b.clip.reset();}if(clip)ImGui::DragFloat4("UI clip",&b.clip->x,1);
        ImGui::ColorEdit4("UI color",b.color.data());ImGui::Checkbox("Only when source selected",&b.selectedOnly);ImGui::Checkbox("Required source",&b.required);
        if(ImGui::BeginCombo("UI texture atlas",b.asset.empty()?"Solid color":b.asset.c_str())){if(ImGui::Selectable("Solid color",b.asset.empty()))b.asset.clear();for(const auto& [id,asset]:profile.assets)if(asset->atlas&&active.handles().contains(id)&&ImGui::Selectable(id.c_str(),id==b.asset))b.asset=id;ImGui::EndCombo();}
        if(!b.asset.empty()&&profile.assets.contains(b.asset)&&profile.assets.at(b.asset)->atlas){int f=int(b.frame);if(ImGui::SliderInt("Texture frame",&f,0,int(profile.assets.at(b.asset)->atlas->frames.size()-1)))b.frame=unsigned(f);ImGui::DragFloat("Nine-slice border",&b.nineSlice,.2F,0,256);}
        if(b.kind==UIKind::text){if(ImGui::BeginCombo("Font",b.font.c_str())){for(const auto& [id,asset]:profile.assets)if(asset->atlas&&asset->atlas->font&&ImGui::Selectable(id.c_str(),id==b.font))b.font=id;ImGui::EndCombo();}
            ImGui::SliderFloat("Font size",&b.fontSize,1,128);ImGui::SliderFloat("Line spacing",&b.lineSpacing,.5F,4);ImGui::SliderFloat("Outline",&b.outlineWidth,0,4);
            const char* modes[]{"source","value","message"};int mode=b.textMode=="value"?1:b.textMode=="message"?2:0;if(ImGui::Combo("Source text mode",&mode,modes,3))b.textMode=modes[mode];
            int align=int(b.alignment);const char* aligns[]{"Left","Center","Right"};if(ImGui::Combo("Text alignment",&align,aligns,3))b.alignment=TextAlign(align);
            ImGui::TextWrapped("Message mode uses verified source IDs and the profile message table. Unknown glyphs or unsupported shaping retain the native frame.");}
        bool cover=b.sourceCover.has_value();if(ImGui::Checkbox("Cover a verified separable native region",&cover)){if(cover)b.sourceCover=std::array<float,4>{0,0,0,1};else b.sourceCover.reset();}if(cover){ImGui::ColorEdit3("Cover RGB",b.sourceCover->data());(*b.sourceCover)[3]=1;}
    }
    // Use the production UI compiler, source values and owned resource handles for the layout preview.
    auto resources=std::make_shared<UIResources>();for(const auto& [id,asset]:profile.assets){auto handle=active.handles().find(id);if(handle==active.handles().end()||!handle->second.texture)continue;std::shared_ptr<const SpriteAtlas> atlas;if(asset->atlas)atlas=std::shared_ptr<const SpriteAtlas>(asset,&*asset->atlas);resources->textures.emplace(id,UITextureSource{handle->second.texture,asset->image.width,asset->image.height,atlas});if(atlas&&atlas->font)resources->fonts.push_back({id,atlas,handle->second.texture});}
    const char* aspects[]{"4:3","16:9","16:10","21:9"};ImGui::Combo("Preview aspect",&previewAspect_,aspects,4);const unsigned previewHeight=std::array{360U,270U,300U,206U}[std::size_t(previewAspect_)];
    try{auto checked=std::make_shared<const UIProfile>(parseUIProfile(serializeUIProfile(ui)));UIPresentation view{checked,frame.ui,frame.number,resources};UIContext context;context.width=480;context.height=previewHeight;context.worldViewport=context.sourceViewport=pixelViewport(PixelSettings{},480,previewHeight);UIBatch batch;compileUI(view,context,previewText_,batch);
        const auto at=ImGui::GetCursorScreenPos();ImGui::InvisibleButton("Live source UI layout",{480,float(previewHeight)});auto* draw=ImGui::GetWindowDrawList();draw->AddRectFilled(at,{at.x+480,at.y+previewHeight},IM_COL32(6,12,22,255));
        for(const auto& q:batch.quads){const ImVec2 a{at.x+q.bounds.x,at.y+q.bounds.y},z{a.x+q.bounds.width,a.y+q.bounds.height};const auto c=ImGui::ColorConvertFloat4ToU32({q.color[0],q.color[1],q.color[2],q.color[3]});draw->PushClipRect({at.x+q.clip.x,at.y+q.clip.y},{at.x+q.clip.x+q.clip.width,at.y+q.clip.y+q.clip.height},true);if(q.texture)draw->AddImage(static_cast<ImTextureID>(runtime.texturePreview(q.texture,q.filter)),a,z,{q.uv.u0,q.uv.v0},{q.uv.u1,q.uv.v1},c);else draw->AddRectFilled(a,z,c);draw->PopClipRect();}
        ImGui::Text("Production layout preview: %zu quads, %u glyphs",batch.quads.size(),batch.glyphs);for(const auto& diagnostic:batch.diagnostics)ImGui::TextWrapped("%s",diagnostic.c_str());
    }catch(const std::exception& error){ImGui::TextWrapped("Invalid layout; current active theme retained: %s",error.what());}
    ImGui::TextWrapped("Use Save a theme copy below, then Save and activate copy to preview in the game. Native inputs continue to own menus, dialogue and inventory.");
}
} // namespace mrr
