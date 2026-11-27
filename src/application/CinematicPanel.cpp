// SPDX-License-Identifier: MIT
#include "ConsoleCinematic.hpp"
#include <algorithm>
#include <cstdio>
#include <imgui.h>
#include <nlohmann/json.hpp>
#include <numbers>

namespace mrr {
namespace {
using Json = nlohmann::json;
bool editText(Json &object, const char *key, const char *label, std::size_t limit = 4096,
              bool multiline = false) {
    std::vector<char> buffer(limit + 1);
    const auto value = object.value(key, std::string{});
    std::copy_n(value.begin(), std::min(value.size(), limit), buffer.begin());
    const bool changed = multiline ? ImGui::InputTextMultiline(label, buffer.data(), buffer.size(), {-1, 90})
                                   : ImGui::InputText(label, buffer.data(), buffer.size());
    if (changed)
        object[key] = buffer.data();
    return changed;
}
bool editTime(Json &object, const char *key, const char *label, double defaultValue = 0) {
    double value = object.value(key, defaultValue);
    if (ImGui::InputDouble(label, &value, .05, .5, "%.3f")) {
        object[key] = value;
        return true;
    }
    return false;
}
bool enumChoice(Json &object, const char *key, const char *label,
                const std::vector<std::pair<const char *, const char *>> &choices, const char *initial) {
    const auto current = object.value(key, std::string(initial));
    const char *title = current.c_str();
    for (const auto &[id, name] : choices)
        if (current == id)
            title = name;
    bool changed = false;
    if (ImGui::BeginCombo(label, title)) {
        for (const auto &[id, name] : choices)
            if (ImGui::Selectable(name, current == id)) {
                object[key] = id;
                changed = true;
            }
        ImGui::EndCombo();
    }
    return changed;
}
} // namespace
void ConsoleCinematic::panel(bool expand) {
    ImGui::TextWrapped(
        "Video uses FFmpeg 8.0.3, LGPL 2.1 or later (when enabled). Corresponding source, build instructions "
        "and terms accompany decoder-enabled release packages in third_party/ffmpeg. https://ffmpeg.org");
    if(expand)ImGui::SetNextItemOpen(true,ImGuiCond_Always);
    if (!ImGui::CollapsingHeader("Cinematic authoring"))
        return;
    ImGui::PushItemWidth(std::max(160.F, ImGui::GetContentRegionAvail().x * .65F));
    const char *modes[]{"Original cinematics", "Verified replacement", "Source / replacement comparison"};
    int mode = int(controller_.mode());
    if (ImGui::Combo("Cinematic view", &mode, modes, 3))
        this->mode(cinematic::Mode(mode));
    if (ImGui::Button("Return to original cinematics")) {
        stopPreview();
        this->mode(cinematic::Mode::original);
    }
    ImGui::TextWrapped("%s", controller_.state().diagnostic.c_str());
    if (!message_.empty())
        ImGui::TextWrapped("%s", message_.c_str());
    ImGui::TextWrapped("Native selective audio is unavailable: final mixed sound. Full replacement mutes ALL "
                       "original cinematic sounds. See Save States for per-system restoration support.");
    const auto &state = controller_.state();
    ImGui::Text("Source frame %llu | generation %llu | event %llu",
                static_cast<unsigned long long>(state.original.frame),
                static_cast<unsigned long long>(state.epoch), static_cast<unsigned long long>(state.eventId));
    ImGui::Text("Observed cinematic %s | position %.3f seconds | %s",
                state.original.identity ? std::to_string(*state.original.identity).c_str() : "unavailable",
                state.seconds, state.approximate ? "approximate authored clock" : "emulator-owned timeline");
    if (state.sequence) {
        ImGui::TextWrapped("Source evidence: %s", state.sequence->evidence.c_str());
        ImGui::Text("Presentation: %s", visualHealthy_ ? "verified mapping active" : "original fallback");
    }
    if (preparing())
        ImGui::TextUnformatted("Preparing profile resources; current presentation retained");
    if (ImGui::TreeNode("Detection and evidence")) {
        ImGui::Checkbox("Record declared field timeline (256 frames maximum)", &recordEvidence_);
        if (ImGui::Button("Clear local timeline"))
            history_.clear();
        ImGui::SameLine();
        if (ImGui::Button("Save private detection evidence")) {
            try {
                saveEvidence();
                message_ = "Saved declared field metrics privately; no original movie/audio exported";
            } catch (const std::exception &e) {
                message_ = e.what();
            }
        }
        if (ImGui::Button("Inspect memory, graphics, camera and audio in Game analysis (F9)"))
            analysisRequested_ = true;
        if (ImGui::BeginTable("Cinematic source timeline", 5,
                              ImGuiTableFlags_Borders | ImGuiTableFlags_ScrollY, {0, 160})) {
            for (const char *column : {"Frame", "Cinematic", "Position", "Dialogue", "Skip counter"})
                ImGui::TableSetupColumn(column);
            ImGui::TableHeadersRow();
            for (const auto &item : history_) {
                ImGui::TableNextRow();
                unsigned column{};
                auto cell = [&](std::string value) {
                    ImGui::TableSetColumnIndex(int(column++));
                    ImGui::TextUnformatted(value.c_str());
                };
                cell(std::to_string(item.frame));
                for (const auto &value : {item.identity, item.position, item.dialogue, item.skip})
                    cell(value ? std::to_string(*value) : "unavailable");
            }
            ImGui::EndTable();
        }
        ImGui::TextWrapped("A framebuffer, music or camera change is a candidate observation. It does not "
                           "verify cinematic identity, dialogue or source separation. Verify boundaries "
                           "against original execution and record specific evidence.");
        ImGui::TreePop();
    }
    if (const auto *profile = controller_.profile()) {
        if (ImGui::BeginCombo("Known cinematic", sequenceIndex_ < profile->sequences.size()
                                                     ? profile->sequences[sequenceIndex_].name.c_str()
                                                     : "None")) {
            for (unsigned i = 0; i < profile->sequences.size(); ++i) {
                const auto &sequence = profile->sequences[i];
                if (ImGui::Selectable(sequence.name.c_str(), sequenceIndex_ == i))
                    sequenceIndex_ = i;
            }
            ImGui::EndCombo();
        }
        if (sequenceIndex_ < profile->sequences.size()) {
            const auto &sequence = profile->sequences[sequenceIndex_];
            ImGui::TextWrapped("%s | source ID %u | %s | media: %s", sequence.id.c_str(), sequence.sourceId,
                               sequence.verified ? "verified declaration + evidence" : "candidate only",
                               sequence.video.empty() ? "in-engine scene" : sequence.video.c_str());
        }
        if (ImGui::BeginCombo("Replacement media", selectedAsset_.empty() ? "Choose owned/licensed video"
                                                                          : selectedAsset_.c_str())) {
            for (const auto &[name, asset] : profile->assets)
                if (asset.path.extension() == ".webm" || asset.path.extension() == ".mkv")
                    if (ImGui::Selectable(name.c_str(), selectedAsset_ == name))
                        selectedAsset_ = name;
            ImGui::EndCombo();
        }
        ImGui::BeginDisabled(selectedAsset_.empty());
        if (ImGui::Button("Preview replacement A/V")) {
            try {
                preview(selectedAsset_);
            } catch (const std::exception &e) {
                message_ = e.what();
            }
        }
        ImGui::EndDisabled();
        if (preview_) {
            ImGui::SameLine();
            if (ImGui::Button(previewPaused_ ? "Play preview" : "Pause preview"))
                previewPause(!previewPaused_);
            ImGui::SameLine();
            if (ImGui::Button("Return to source"))
                stopPreview();
            const auto info = player_ ? player_->metadata() : std::optional<media::Metadata>{};
            float position = float(previewTime_);
            if (info && ImGui::SliderFloat("Preview seconds", &position, 0, float(info->duration), "%.3f"))
                previewSeek(position);
            ImGui::TextWrapped("Explicit authored preview. Seeking changes replacement media only; source "
                               "frame remains authoritative.");
        }
        if (ImGui::TreeNode("Source and replacement frames")) {
            if (sourcePreview_) {
                const auto texture = renderer_.texturePreview(sourcePreview_->texture, SpriteFilter::nearest);
                if (texture)
                    ImGui::Image(static_cast<ImTextureID>(texture), {240, 180});
            }
            if (videoTexture_) {
                ImGui::SameLine();
                const auto texture = renderer_.texturePreview(videoTexture_, SpriteFilter::linear);
                if (texture)
                    ImGui::Image(static_cast<ImTextureID>(texture), {240, 135});
            }
            ImGui::TreePop();
        }
    }
    if (player_) {
        const auto statistics = player_->statistics();
        ImGui::Text("Video/audio queues %u/%u | %.2f MiB | decode %.3f ms", statistics.videoQueue,
                    statistics.audioQueue,
                    double(statistics.queuedVideoBytes + statistics.queuedAudioBytes) / (1024 * 1024),
                    statistics.lastDecodeMilliseconds);
        ImGui::Text("Video PTS %.3f | source %.3f | media quantization %.2f ms", statistics.videoPts,
                    statistics.targetPts, statistics.driftSeconds * 1000);
        ImGui::Text("Reusable texture updates %llu | dropped %llu | seeks %llu",
                    static_cast<unsigned long long>(uploads_),
                    static_cast<unsigned long long>(statistics.skipped),
                    static_cast<unsigned long long>(statistics.seeks));
    }
    if (ImGui::TreeNode("Profile and timeline authoring")) {
        ImGui::InputText("Profile path", profilePath_.data(), profilePath_.size());
        if (ImGui::Button("Load and validate"))
            request(std::filesystem::path(
                std::u8string(profilePath_.data(),
                              profilePath_.data() + std::char_traits<char>::length(profilePath_.data()))));
        ImGui::SameLine();
        if (ImGui::Button("New content-bound draft"))
            draft();
        if (ImGui::Button("Discard draft edits") && profile())
            edit(profile()->sourceJson);
        ImGui::SameLine();
        ImGui::BeginDisabled(!previousProfile_);
        if (ImGui::Button("Revert validated profile"))
            revert();
        ImGui::EndDisabled();
        try {
            auto document = Json::parse(editor_.data());
            bool changed = false;
            auto &sequences = document["sequences"];
            if (ImGui::Button("Add candidate cinematic mapping")) {
                sequences.push_back({{"id", "draft-" + std::to_string(sequences.size() + 1)},
                                     {"sourceId", 1},
                                     {"verified", false},
                                     {"evidence", "Candidate only; verify original start, identity and end"},
                                     {"type", "unknown"},
                                     {"sync", "frames"}});
                sequenceIndex_ = unsigned(sequences.size() - 1);
                changed = true;
            }
            if (!sequences.empty()) {
                sequenceIndex_ = std::min(sequenceIndex_, unsigned(sequences.size() - 1));
                auto &sequence = sequences[sequenceIndex_];
                changed |= editText(sequence, "id", "Cinematic mapping ID", 96);
                std::uint32_t id = sequence.value("sourceId", 1U);
                if (ImGui::InputScalar("Verified source identity", ImGuiDataType_U32, &id)) {
                    sequence["sourceId"] = id;
                    changed = true;
                }
                bool verified = sequence.value("verified", false);
                if (ImGui::Checkbox("Source mapping verified against specific evidence", &verified)) {
                    sequence["verified"] = verified;
                    changed = true;
                }
                changed |= editText(sequence, "evidence", "Verification evidence", 2048, true);
                changed |= enumChoice(sequence, "type", "Source cinematic type",
                                      {{"fmv", "Pre-rendered movie"},
                                       {"in-engine", "In-engine scene"},
                                       {"dialogue", "Dialogue"},
                                       {"camera", "Scripted camera"},
                                       {"still", "Still image"},
                                       {"transition", "Transition"},
                                       {"unknown", "Unknown / candidate"}},
                                      "unknown");
                changed |= enumChoice(sequence, "sync", "Synchronization",
                                      {{"source", "Verified source position"},
                                       {"frames", "Emulated frames after observed start"},
                                       {"authored", "Authored clock (approximate)"}},
                                      "frames");
                changed |= editText(sequence, "video", "Video asset ID (empty for in-engine)", 96);
                changed |= editTime(sequence, "offset", "Media start offset (seconds)");
                changed |= editTime(sequence, "speed", "Presentation speed", 1);
                changed |= editTime(sequence, "expectedDuration", "Expected source duration (seconds)");
                changed |= enumChoice(sequence, "aspect", "Aspect policy",
                                      {{"preserve", "Preserve / letterbox"},
                                       {"fill", "Crop to fill"},
                                       {"reframe", "Authored crop"},
                                       {"stretch", "Explicit stretch"}},
                                      "preserve");
                changed |= enumChoice(sequence, "endPolicy", "Short video policy",
                                      {{"original", "Return to original"}, {"hold", "Hold last video frame"}},
                                      "original");
                changed |= enumChoice(sequence, "audio", "Cinematic audio policy",
                                      {{"original", "Original sound"},
                                       {"full-replacement", "Full replacement — ALL original muted"},
                                       {"overlay", "Explicit overlay — duplicate risk"}},
                                      "original");
                changed |= editText(sequence, "audioAsset", "External music / voice / SFX asset ID", 96);
                bool loop = sequence.value("audioLoop", false);
                if (ImGui::Checkbox("Loop external audio", &loop)) {
                    sequence["audioLoop"] = loop;
                    changed = true;
                }
                changed |= editTime(sequence, "fadeIn", "Fade in (seconds)");
                changed |= editTime(sequence, "fadeOut", "Fade out (seconds)");
                changed |= enumChoice(sequence, "transition", "Visual transition",
                                      {{"black", "Fade through black"},
                                       {"dissolve", "Video dissolve over source"},
                                       {"cut", "Hard cut"}},
                                      "black");
                ImGui::SeparatorText("Timeline tracks");
                if (ImGui::BeginTable("Authored cinematic tracks", 3, ImGuiTableFlags_Borders)) {
                    ImGui::TableSetupColumn("Track");
                    ImGui::TableSetupColumn("Binding");
                    ImGui::TableSetupColumn("Timing");
                    ImGui::TableHeadersRow();
                    const std::array<std::pair<const char *, std::string>, 7> tracks{
                        {{"Video", sequence.value("video", std::string{})},
                         {"Camera", std::to_string(sequence.value("camera", Json::array()).size()) + " keys"},
                         {"Dialogue", "verified source dialogue ID"},
                         {"Subtitles",
                          std::to_string(sequence.value("cues", Json::array()).size()) + " cues"},
                         {"Audio", sequence.value("audioAsset", std::string("embedded / original"))},
                         {"Effects", "existing scene lighting + camera exposure"},
                         {"Transition", sequence.value("transition", std::string("black"))}}};
                    for (const auto &[name, value] : tracks) {
                        ImGui::TableNextRow();
                        ImGui::TableSetColumnIndex(0);
                        ImGui::TextUnformatted(name);
                        ImGui::TableSetColumnIndex(1);
                        ImGui::TextWrapped("%s", value.c_str());
                        ImGui::TableSetColumnIndex(2);
                        ImGui::TextUnformatted("source/media seconds");
                    }
                    ImGui::EndTable();
                }
                if (ImGui::TreeNode("Subtitle / dialogue cue editor")) {
                    auto &cues = sequence["cues"];
                    if (cues.is_null())
                        cues = Json::array();
                    if (ImGui::Button("Add authored subtitle cue")) {
                        cues.push_back({{"begin", 0},
                                        {"end", 1},
                                        {"text", "Enter authorized source dialogue"},
                                        {"locale", "en"}});
                        cueIndex_ = unsigned(cues.size() - 1);
                        changed = true;
                    }
                    if (!cues.empty()) {
                        int selected = int(std::min(cueIndex_, unsigned(cues.size() - 1)));
                        if (ImGui::SliderInt("Cue", &selected, 0, int(cues.size() - 1)))
                            cueIndex_ = unsigned(selected);
                        auto &cue = cues[std::min(cueIndex_, unsigned(cues.size() - 1))];
                        changed |= editTime(cue, "begin", "Cue start");
                        changed |= editTime(cue, "end", "Cue end");
                        changed |= editText(cue, "text", "Authorized subtitle text", 4096, true);
                        changed |= editText(cue, "speaker", "Speaker", 128);
                        changed |= editText(cue, "portrait", "Portrait atlas asset ID", 96);
                        changed |= editText(cue, "locale", "Language", 16);
                        bool source = cue.contains("dialogue");
                        if (ImGui::Checkbox("Require verified original dialogue ID", &source)) {
                            if (source)
                                cue["dialogue"] = 1;
                            else
                                cue.erase("dialogue");
                            changed = true;
                        }
                        if (source) {
                            std::uint32_t dialogue = cue.value("dialogue", 1U);
                            if (ImGui::InputScalar("Original dialogue ID", ImGuiDataType_U32, &dialogue)) {
                                cue["dialogue"] = dialogue;
                                changed = true;
                            }
                        }
                    }
                    changed |= editTime(sequence, "subtitleOffset", "Subtitle offset (seconds)");
                    changed |= editText(sequence, "subtitleFile", "Strict SRT asset ID", 96);
                    ImGui::TreePop();
                }
                if (ImGui::TreeNode("Camera direction editor")) {
                    auto &keys = sequence["camera"];
                    if (keys.is_null())
                        keys = Json::array();
                    if (ImGui::Button("Add presentation camera key")) {
                        const double time = keys.empty() ? 0 : keys.back().value("seconds", 0.0) + 1;
                        keys.push_back({{"seconds", time},
                                        {"eye", {4, 3, 8}},
                                        {"target", {0, 1, 0}},
                                        {"fov", .75},
                                        {"ease", "smooth"}});
                        cameraIndex_ = unsigned(keys.size() - 1);
                        changed = true;
                    }
                    if (!keys.empty()) {
                        int selected = int(std::min(cameraIndex_, unsigned(keys.size() - 1)));
                        if (ImGui::SliderInt("Camera key", &selected, 0, int(keys.size() - 1)))
                            cameraIndex_ = unsigned(selected);
                        auto &key = keys[std::min(cameraIndex_, unsigned(keys.size() - 1))];
                        changed |= editTime(key, "seconds", "Camera key seconds");
                        for (const auto *field : {"eye", "target"}) {
                            const auto values = key.value(field, Json::array({0, 0, 0}));
                            float vector[3]{values[0].get<float>(), values[1].get<float>(),
                                            values[2].get<float>()};
                            if (ImGui::DragFloat3(field, vector, .05F)) {
                                key[field] = {vector[0], vector[1], vector[2]};
                                changed = true;
                            }
                        }
                        float degrees = key.value("fov", .75F) * 180 / std::numbers::pi_v<float>;
                        if (ImGui::SliderFloat("Vertical field of view", &degrees, 6, 160, "%.1f degrees")) {
                            key["fov"] = degrees * std::numbers::pi_v<float> / 180;
                            changed = true;
                        }
                        changed |= editTime(key, "exposure", "Exposure", 1);
                        changed |= enumChoice(key, "ease", "Camera transition",
                                              {{"cut", "Hard cut"},
                                               {"linear", "Linear pan / dolly / zoom"},
                                               {"smooth", "Ease in / out"}},
                                              "smooth");
                    }
                    changed |= editText(document, "frameDecoder", "Qualified world decoder", 96);
                    changed |= editText(document, "worldEvidence", "World-space reconstruction evidence",
                                        2048, true);
                    ImGui::TextWrapped("Camera keys may author pans, orbits, dollies and zooms. A "
                                       "screen-space-only scene always retains the original view.");
                    ImGui::TreePop();
                }
            }
            if (ImGui::TreeNode("Source field mapping")) {
                auto &field = document["detection"]["identity"];
                changed |= editText(field, "region", "Observed memory region", 64);
                std::uint32_t offset = field.value("offset", 0U);
                if (ImGui::InputScalar("Identity field offset", ImGuiDataType_U32, &offset)) {
                    field["offset"] = offset;
                    changed = true;
                }
                int width = field.value("width", 1);
                if (ImGui::InputInt("Identity byte width (1, 2, 4)", &width)) {
                    field["width"] = width;
                    changed = true;
                }
                bool verified = field.value("verified", false);
                if (ImGui::Checkbox("Identity field verified", &verified)) {
                    field["verified"] = verified;
                    changed = true;
                }
                changed |= editText(field, "evidence", "Identity field evidence", 2048, true);
                ImGui::TextWrapped("The complete JSON editor also maps active, position, scene, dialogue and "
                                   "skip fields with evidence and byte order.");
                ImGui::TreePop();
            }
            if (ImGui::TreeNode("Add owned/licensed media asset")) {
                ImGui::InputText("Asset ID", assetId_.data(), assetId_.size());
                ImGui::InputText("Asset path under profile root", mediaPath_.data(), mediaPath_.size());
                ImGui::InputText("Asset author", author_.data(), author_.size());
                ImGui::InputText("Asset license", license_.data(), license_.size());
                if (ImGui::Button("Assign asset to draft")) {
                    document["assets"][assetId_.data()] = {{"path", mediaPath_.data()},
                                                           {"author", author_.data()},
                                                           {"license", license_.data()}};
                    changed = true;
                }
                ImGui::TreePop();
            }
            if (changed) {
                for (auto &sequence : document["sequences"]) {
                    for (const auto *key : {"video", "audioAsset", "subtitleFile", "name"})
                        if (sequence.contains(key) && sequence[key].is_string() &&
                            sequence[key].get<std::string>().empty())
                            sequence.erase(key);
                    if (sequence.contains("cues"))
                        for (auto &cue : sequence["cues"])
                            for (const auto *key : {"speaker", "portrait", "locale"})
                                if (cue.contains(key) && cue[key].is_string() &&
                                    cue[key].get<std::string>().empty())
                                    cue.erase(key);
                }
                for (const auto *key : {"frameDecoder", "worldEvidence", "portrait"})
                    if (document.contains(key) && document[key].is_string() &&
                        document[key].get<std::string>().empty())
                        document.erase(key);
                edit(document.dump(2));
            }
        } catch (const std::exception &e) {
            ImGui::TextWrapped("Draft needs correction: %s", e.what());
        }
        ImGui::InputTextMultiline("Complete cinematic JSON", editor_.data(), editor_.size(), {-1, 240});
        ImGui::InputText("New private copy ID", copyId_.data(), copyId_.size());
        if (ImGui::Button("Validate, save private copy and activate")) {
            try {
                saveAndActivate(editor_.data(), copyId_.data());
                message_ = "Preparing validated private copy; previous profile retained until ready";
            } catch (const std::exception &e) {
                message_ = e.what();
            }
        }
        ImGui::TextWrapped("New copies stay private under generated/cinematics and default to Original. "
                           "Existing profiles are never overwritten. Asset/clock/camera validation failures "
                           "retain the previous valid profile.");
        ImGui::TreePop();
    }
    ImGui::PopItemWidth();
}
} // namespace mrr
