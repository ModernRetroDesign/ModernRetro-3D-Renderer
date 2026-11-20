#include "ProfileUi.hpp"

#include <imgui.h>

#include <algorithm>
#include <utility>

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
    if (changed_) { ImGui::TextUnformatted("Profile files changed. Reload to apply."); }
    if (const auto& status = runtime.message(); !status.empty()) {
        ImGui::PushTextWrapPos(335);
        ImGui::TextUnformatted(status.c_str());
        ImGui::PopTextWrapPos();
    }
}

void ProfileUi::save(ProfileRuntime& runtime) {
    if (!std::exchange(save_, false) || !runtime.active()) { return; }
    try {
        const auto background = useBackground_ ? std::optional{Vec3{background_[0], background_[1], background_[2]}} : std::nullopt;
        const auto file = runtime.manager().saveCopy(runtime.active()->profile(), newId_.data(), background,
            editInstance_ ? std::optional{edit_} : std::nullopt);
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
                saveMessage_.clear();
            }
            ImGui::TextUnformatted(profile.name.c_str());
            ImGui::TextWrapped("%s / %s / %s  |  %s", profile.system.c_str(), profile.game.c_str(), profile.scene.c_str(), profile.mode.c_str());
            ImGui::TextWrapped("%s", profile.path.string().c_str());
            ImGui::Text("%zu rules  |  %zu ready assets  |  Fallback %s", profile.rules.size(), active->handles().size(),
                fallbackName(profile.fallback).data());
            for (const auto& warning : profile.warnings) { ImGui::TextWrapped("%s", warning.c_str()); }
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
} // namespace mrr
