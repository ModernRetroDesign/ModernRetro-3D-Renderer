// SPDX-License-Identifier: MIT
#include "ConsoleAudio.hpp"
#include "ConsoleCinematic.hpp"
#include "ConsoleEnvironment.hpp"
#include <ModernRetro3dRenderer/Recording.hpp>
#include <ModernRetro3dRenderer/AnalysisStorage.hpp>
#include <algorithm>
#include <cstdio>
#include <imgui.h>
#include <nlohmann/json.hpp>

namespace mrr {
namespace {
using Json = nlohmann::json;
constexpr std::array busNames{"Original", "Music", "Sound effects", "Ambience", "Interface", "Master"};
std::filesystem::path u8path(std::string_view value) {
    return std::filesystem::path(std::u8string(value.begin(), value.end()));
}
} // namespace
ConsoleAudio::ConsoleAudio(bool enabled, std::filesystem::path root)
    : remaster_(engine_), output_(enabled), root_(std::move(root)) {
    output_.observer(recording::mixedAudio);
    std::snprintf(copyId_.data(), copyId_.size(), "my-audio");
    std::snprintf(license_.data(), license_.size(), "MIT");
    std::snprintf(author_.data(), author_.size(), "Project contributors");
    std::snprintf(sourceRegion_.data(), sourceRegion_.size(), "ram");
    std::snprintf(effectId_.data(), effectId_.size(), "attack");
}
void ConsoleAudio::bind(audio::Binding binding, bool discover) {
    unbind();
    binding_ = std::move(binding);
    draft();
    if(discover){requestedFile_ = std::filesystem::path{};poll();}
}
void ConsoleAudio::unbind() {
    environmentWas_=false;
    ++requestEpoch_;
    previewPlaying_ = false;
    candidateAnalysis_ = {};
    candidates_ = {};
    sampleRemainder_ = 0;
    binding_.reset();
    requestedFile_.reset();
    remaster_.deactivate();
    output_.clear();
    pause(true);
}
void ConsoleAudio::clear(audio::Discontinuity reason) {
    authoredPreviewSamples_=0;
    pendingStateAudio_.clear();lastNativeFrames_=0;
    if(environmentWas_)engine_.environment(environmentLowpass_,environmentReverb_);
    environmentWas_=false;
    previewPlaying_ = false;
    sampleRemainder_ = 0;
    remaster_.discontinuity(reason);
    output_.clear();
}
void ConsoleAudio::pause(bool value) {
    if (paused_ == value)
        return;
    paused_ = value;
    engine_.pause(value);
    output_.pause(value || muted_);
    if(!value&&!pendingStateAudio_.empty()){auto pcm=std::move(pendingStateAudio_);pendingStateAudio_.clear();stateBoundaryAudio(pcm);}
}
void ConsoleAudio::stateBoundaryAudio(std::span<const float> pcm){
    authoredPreviewSamples_=0;
    if(pcm.empty()||pcm.size()%2)return;
    if(paused_){
        if(pendingStateAudio_.size()+pcm.size()<=16384)pendingStateAudio_.insert(pendingStateAudio_.end(),pcm.begin(),pcm.end());
        return;
    }
    engine_.pause(false);
    for(std::size_t offset=0;offset<pcm.size();offset+=mixed_.size()){
        const auto count=std::min(mixed_.size(),pcm.size()-offset);auto out=std::span(mixed_).first(count);
        audio::SourceBuses buses{pcm.subspan(offset,count)};
        if(cinematic_)buses.cinematic=cinematic_->audioForBlock(lastNativeFrames_+offset/2,std::span(cinematicMixed_).first(count));
        engine_.render(buses,out);if(!muted_)output_.push(out);
    }
    lastNativeFrames_+=pcm.size()/2;
}
void ConsoleAudio::edit(std::string_view json) {
    if (json.size() >= editor_.size())
        throw std::runtime_error("Audio draft exceeds editor capacity");
    std::copy(json.begin(), json.end(), editor_.begin());
    editor_[json.size()] = 0;
}
void ConsoleAudio::draft() {
    if (!binding_)
        return;
    const auto &b = *binding_;
    Json j = {
        {"type", "audio"},
        {"version", 1},
        {"id", "my-audio"},
        {"name", "My audio presentation"},
        {"binding",
         {{"system", b.system}, {"backend", b.backend}, {"revision", b.revision}, {"sha256", b.sha256}}},
        {"mode", "original"},
        {"assets", Json::object()},
        {"music", Json::object()},
        {"effects", Json::array()}};
    edit(j.dump(2));
}
void ConsoleAudio::request(std::filesystem::path file) {
    if (binding_) {
        ++requestEpoch_;
        requestedFile_ = std::move(file);
    }
}
std::filesystem::path ConsoleAudio::saveAndActivate(std::string_view json, std::string_view id) {
    auto path = audio::saveProfileCopy(root_, json, id);
    request(path);
    return path;
}
std::filesystem::path ConsoleAudio::saveCandidateEvidence() {
    if (!binding_)
        throw std::runtime_error("Load content before saving candidate evidence");
    const auto &b = *binding_;
    const auto relative =
        std::filesystem::path("generated/audio-evidence") /
        ("candidate-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) +
         ".json");
    Json document = {
        {"version", 1},
        {"confidence", "candidate-only"},
        {"binding",
         {{"system", b.system}, {"backend", b.backend}, {"revision", b.revision}, {"sha256", b.sha256}}},
        {"frame", engine_.diagnostics().frame},
        {"generation", engine_.diagnostics().generation},
        {"rms", candidates_.rms},
        {"peak", candidates_.peak},
        {"zeroCrossingRate", candidates_.zeroCrossingRate},
        {"spectralCentroidHz", candidates_.spectralCentroidHz},
        {"previousCorrelation", candidates_.correlation},
        {"authorizedReference", candidates_.authorizedReference},
        {"referenceCorrelation", candidates_.referenceCorrelation},
        {"warning", "Signal features do not identify a music/SFX source or establish source separation"}};
    analysis::writeLocalJson(root_, relative, document.dump(2));
    return root_ / relative;
}
void ConsoleAudio::previewAsset(std::string_view id) {
    const auto *profile = remaster_.profile();
    if (!profile)
        return;
    const auto found = profile->assets.find(id);
    if (found == profile->assets.end())
        return;
    const auto &asset = found->second;
    remaster_.preview(id, asset.streaming);
    mode_ = 3;
    previewPlaying_ = true;
    previewUntil_ =
        std::chrono::steady_clock::now() +
        std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::duration<double>(
            std::min(30.0, double(asset.metadata.frames) / asset.metadata.rate) + .25));
}
void ConsoleAudio::mode(audio::Mode value) {
    mode_ = int(value);
    if (value == audio::Mode::original) {
        previewPlaying_ = false;
        output_.pause(paused_ || muted_);
    }
    remaster_.mode(value);
    output_.clear();
}
void ConsoleAudio::poll() {
    authoredPreviewSamples_=0;
    remaster_.poll();
    const bool cinematicPreview=cinematic_&&cinematic_->previewPlaying();
    if(cinematic_&&cinematic_->takeAudioBoundary())output_.clear();
    if(cinematicPreviewWas_&&!cinematicPreview&&paused_&&!previewPlaying_)output_.pause(true);
    cinematicPreviewWas_=cinematicPreview;
    const auto now = std::chrono::steady_clock::now();
    const auto elapsed = std::clamp(std::chrono::duration<double>(now - lastPump_).count(), 0.0, .05);
    lastPump_ = now;
    if (previewPlaying_ && now >= previewUntil_) {
        previewPlaying_ = false;
        if (paused_)
            output_.pause(true);
    }
    if (paused_ && (previewPlaying_||cinematicPreview) && !muted_) {
        output_.pause(false);
        const auto frames = std::min<std::size_t>(mixed_.size() / 2, std::size_t(elapsed * 48000));
        if (frames) {
            engine_.pause(true);
            auto out = std::span(mixed_).first(frames * 2);
            audio::SourceBuses buses;
            if(cinematicPreview)buses.cinematic=cinematic_->audioForBlock(0,std::span(cinematicMixed_).first(out.size()));
            engine_.render(buses, out);
            if(previewPlaying_&&!cinematicPreview)authoredPreviewSamples_=out.size();
            output_.push(out);
        }
    }
    if (pending_.valid() && pending_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        try {
            auto profile = pending_.get();
            if (binding_ && preparing_ == binding_ && preparingEpoch_ == requestEpoch_) {
                if (profile) {
                    remaster_.activate(profile, *binding_);
                    environmentWas_=false;
                    edit(profile->sourceJson);
                    mode_ = int(profile->mode);
                    listenerMode_ = profile->playerListener ? 2 : profile->cameraListener ? 1 : 0;
                    auto copyVector = [](float *out, Vec3 v) {
                        out[0] = v.x;
                        out[1] = v.y;
                        out[2] = v.z;
                    };
                    copyVector(fixedPosition_, profile->authoredListener.position);
                    copyVector(fixedForward_, profile->authoredListener.forward);
                    copyVector(fixedUp_, profile->authoredListener.up);
                    std::snprintf(listenerDecoder_.data(), listenerDecoder_.size(), "%s",
                                  profile->frameDecoder.c_str());
                    std::snprintf(listenerEvidence_.data(), listenerEvidence_.size(), "%s",
                                  profile->listenerEvidence.c_str());
                    message_ = "Audio profile ready";
                } else
                    message_ = "No matching audio profile; original audio retained";
            }
        } catch (const std::exception &error) {
            message_ = error.what();
        }
        preparing_.reset();
    }
    if (!pending_.valid() && requestedFile_ && binding_) {
        const auto file = *requestedFile_;
        requestedFile_.reset();
        const auto root = root_;
        const auto binding = *binding_;
        preparing_ = binding;
        preparingEpoch_ = requestEpoch_;
        pending_ =
            std::async(std::launch::async, [root, file, binding]() -> std::shared_ptr<const audio::Profile> {
                if (!file.empty())
                    return audio::loadProfile(root, file, binding);
                const auto directory = root / "audio";
                if (!std::filesystem::exists(directory))
                    return {};
                unsigned count{};
                std::vector<std::filesystem::path> paths;
                for (const auto &entry : std::filesystem::directory_iterator(directory)) {
                    if (++count > 128)
                        throw std::runtime_error("Audio catalog exceeds 128 files");
                    if (entry.path().extension() == ".json")
                        paths.push_back(entry.path());
                }
                std::ranges::sort(paths);
                std::shared_ptr<const audio::Profile> match;
                for (const auto &path : paths) {
                    try {
                        auto candidate = audio::loadProfile(root, path, binding);
                        if (match)
                            throw std::runtime_error(
                                "Multiple matching audio profiles; choose one explicitly");
                        match = std::move(candidate);
                    } catch (const std::exception &error) {
                        if (std::string_view(error.what()).find("binding differs") == std::string_view::npos)
                            throw;
                    }
                }
                return match;
            });
    }
}
void ConsoleAudio::push(const IEmulatorBackend &backend, const std::optional<CameraState> &camera,
                        bool singleStep, const FrameState *decoded, std::string_view decoder) {
    poll();
    authoredPreviewSamples_=0; // Subsequent mixed blocks may contain native PCM.
    const auto number = backend.frameNumber();
    if (const auto *frame = std::get_if<std::uint64_t>(&number))
        remaster_.observe(backend, *frame, camera);
    if (decoded)
        remaster_.observeFrame(*decoded, decoder);
    if(environment_) {
        const bool cinematic=cinematic_ && cinematic_->presentationActive();
        const bool active=environment_->audioActive() && !cinematic && engine_.mode()!=audio::Mode::original;
        if(active && !environmentWas_){environmentLowpass_=engine_.lowpass();environmentReverb_=engine_.reverb();}
        if(environmentWas_)engine_.environment(environmentLowpass_,environmentReverb_);
        environment_->applyAudio(engine_,cinematic);
        environmentWas_=active;
    }
    const auto samples = backend.audioSamples();
    const auto *audio = std::get_if<AudioSamples>(&samples);
    if (!audio || audio->sampleRate != 48000 || audio->channels != 2)
        return;
    lastNativeFrames_=audio->interleaved.size()/2;
    if (analyse_)
        candidates_ = candidateAnalysis_.observe(audio->interleaved, audio->channels, audio->sampleRate);
    engine_.pause(false);
    const auto info = backend.systemInformation();
    sampleRemainder_ += 48000ULL * info.frameRateDenominator;
    const auto expectedFrames = info.frameRateNumerator ? sampleRemainder_ / info.frameRateNumerator : 0;
    if (info.frameRateNumerator)
        sampleRemainder_ %= info.frameRateNumerator;
    if (audio->interleaved.empty()) {
        auto remaining = expectedFrames;
        std::size_t offsetFrames{};
        while (remaining) {
            const auto count = std::min<std::uint64_t>(remaining, mixed_.size() / 2);
            auto out = std::span(mixed_).first(std::size_t(count) * 2);
            audio::SourceBuses buses;
            if(cinematic_)buses.cinematic=cinematic_->audioForBlock(offsetFrames,std::span(cinematicMixed_).first(out.size()));
            if(cinematic_&&cinematic_->takeAudioBoundary())output_.clear();
            engine_.render(buses, out);offsetFrames+=std::size_t(count);
            if (!singleStep && !muted_)
                output_.push(out);
            remaining -= count;
        }
    }
    for (std::size_t offset = 0; offset < audio->interleaved.size(); offset += mixed_.size()) {
        const auto count = std::min(mixed_.size(), audio->interleaved.size() - offset);
        auto out = std::span(mixed_).first(count);
        audio::SourceBuses buses{audio->interleaved.subspan(offset,count)};
        if(cinematic_)buses.cinematic=cinematic_->audioForBlock(offset/2,std::span(cinematicMixed_).first(count));
        if(cinematic_&&cinematic_->takeAudioBoundary())output_.clear();
        engine_.render(buses, out);
        if (!singleStep && !muted_)
            output_.push(out);
    }
    engine_.pause(paused_);
}
void ConsoleAudio::panel(bool expand) {
    poll();
    if (expand)
        ImGui::SetNextItemOpen(true, ImGuiCond_Always);
    if (!ImGui::CollapsingHeader("Audio remastering"))
        return;
    ImGui::PushItemWidth(std::max(110.F, ImGui::GetContentRegionAvail().x * .45F));
    if (!output_.available())
        ImGui::TextWrapped("Output unavailable: %s", output_.error().c_str());
    else if (!output_.error().empty())
        ImGui::TextWrapped("Output change failed; previous device retained: %s", output_.error().c_str());
    if (ImGui::Checkbox("Mute", &muted_)) {
        output_.pause(muted_ || paused_);
        output_.clear();
    }
    if (ImGui::BeginCombo("Output", "Choose playback device")) {
        if (ImGui::Selectable("System default"))
            output_.open();
        for (const auto &device : output_.devices())
            if (ImGui::Selectable(device.name.c_str()))
                output_.open(device.id);
        ImGui::EndCombo();
    }
    constexpr const char *modes[]{"Original", "Full replacement (mutes ALL original sounds)",
                                  "Selective music (unavailable for mixed native audio)",
                                  "Overlay (may duplicate sounds)"};
    if (ImGui::Combo("Playback", &mode_, modes, 4)) {
        mode(static_cast<audio::Mode>(mode_));
    }
    if (ImGui::Button("Return to original audio")) {
        previewPlaying_ = false;
        output_.pause(paused_ || muted_);
        mode_ = 0;
        remaster_.mode(audio::Mode::original);
        output_.clear();
    }
    ImGui::TextWrapped("%s", engine_.diagnostics().status.c_str());
    ImGui::TextWrapped("%s", remaster_.diagnostic().c_str());
    ImGui::TextWrapped("%s", remaster_.listenerDiagnostic().c_str());
    ImGui::Checkbox("Read-only audio candidates", &analyse_);
    if (analyse_) {
        ImGui::Text("Energy %.4f | peak %.4f | correlation %.3f", candidates_.rms, candidates_.peak,
                    candidates_.correlation);
        ImGui::Text("Coarse mono centroid %.1f Hz | reference similarity %.3f",
                    candidates_.spectralCentroidHz, candidates_.referenceCorrelation);
        ImGui::TextWrapped(
            "%s Signal features are candidates only; they do not identify music or authorize selective "
            "suppression. Use Game analysis (F9) to investigate source state and record evidence.",
            candidates_.energyChange ? "Candidate energy change." : "No candidate energy change.");
    }
    if (analyse_ && ImGui::Button("Save private candidate evidence")) {
        try {
            saveCandidateEvidence();
            message_ = "Saved private candidate metrics; no PCM exported";
        } catch (const std::exception &error) {
            message_ = error.what();
        }
    }
    for (unsigned i = 0; i < busNames.size(); ++i) {
        float gain = engine_.gain(static_cast<audio::Bus>(i));
        if (ImGui::SliderFloat(busNames[i], &gain, 0, 2, "%.2f"))
            engine_.gain(static_cast<audio::Bus>(i), gain);
    }
    if (ImGui::Checkbox("Spatial audio", &spatialEnabled_))
        engine_.spatial(spatialEnabled_);
    const bool filterChanged = ImGui::SliderFloat("Replacement low-pass", &lowpass_, .01F, 1);
    const bool reverbChanged = ImGui::SliderFloat("Replacement reverb", &reverb_, 0, .6F);
    if (filterChanged || reverbChanged)
        engine_.environment(lowpass_, reverb_);
    for (const auto &observation : remaster_.observations()) {
        if (observation.value)
            ImGui::Text("%s: %u | %s | frame %llu", observation.id.c_str(), *observation.value,
                        observation.verified ? "verified" : "candidate only",
                        static_cast<unsigned long long>(observation.frame));
        else
            ImGui::Text("%s: unavailable", observation.id.c_str());
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("%s", observation.evidence.c_str());
    }
    if (const auto *profile = remaster_.profile()) {
        if (ImGui::BeginCombo("Preview asset", selectedAsset_.c_str())) {
            for (const auto &[id, asset] : profile->assets) {
                static_cast<void>(asset);
                if (ImGui::Selectable(id.c_str(), selectedAsset_ == id))
                    selectedAsset_ = id;
            }
            ImGui::EndCombo();
        }
        if (!selectedAsset_.empty() && ImGui::Button("Preview as overlay")) {
            previewAsset(selectedAsset_);
        }
        if (!selectedAsset_.empty() && ImGui::Button("Use licensed asset as candidate reference")) {
            const auto found = profile->assets.find(selectedAsset_);
            if (found != profile->assets.end() && found->second.clip) {
                candidateAnalysis_.reference(found->second.clip->stereo, 2);
                analyse_ = true;
            } else
                message_ = "Choose a resident licensed asset for reference analysis";
        }
    }
    if (expand)
        ImGui::SetNextItemOpen(true, ImGuiCond_Always);
    if (ImGui::TreeNode("Profile authoring")) {
        ImGui::InputText("Profile path", path_.data(), path_.size());
        if (ImGui::Button("Load and validate"))
            request(root_ / u8path(path_.data()));
        ImGui::SameLine();
        if (ImGui::Button("New bound draft"))
            draft();
        ImGui::InputText("Asset ID", assetId_.data(), assetId_.size());
        ImGui::InputText("Asset path (under profiles)", assetPath_.data(), assetPath_.size());
        ImGui::InputText("License", license_.data(), license_.size());
        ImGui::InputText("Author", author_.data(), author_.size());
        ImGui::Checkbox("Stream as music", &streaming_);
        auto change = [&](const auto &operation) {
            try {
                auto json = Json::parse(editor_.data());
                operation(json);
                edit(json.dump(2));
                message_ = "Draft edited; validate before activation";
            } catch (const std::exception &error) {
                message_ = error.what();
            }
        };
        if (ImGui::Button("Assign asset to draft"))
            change([&](Json &j) {
                j["assets"][assetId_.data()] = {{"path", assetPath_.data()},
                                                {"license", license_.data()},
                                                {"author", author_.data()},
                                                {"stream", streaming_}};
            });
        ImGui::InputText("Source region", sourceRegion_.data(), sourceRegion_.size());
        ImGui::InputInt("Source offset", &offset_);
        ImGui::InputInt("Source width (1, 2, 4)", &width_);
        ImGui::Checkbox("Source evidence verified", &verified_);
        ImGui::InputText("Verification evidence", evidence_.data(), evidence_.size());
        auto source = [&] {
            return Json{{"region", sourceRegion_.data()},
                        {"offset", offset_},
                        {"width", width_},
                        {"verified", verified_},
                        {"evidence", evidence_.data()}};
        };
        ImGui::InputInt("Music ID", &musicId_);
        ImGui::InputInt("Loop begin (source samples)", &loopBegin_);
        ImGui::InputInt("Loop end (exclusive)", &loopEnd_);
        ImGui::InputInt("Loop repeats (-1 unlimited)", &repeats_);
        ImGui::SliderFloat("Fade / crossfade seconds", &fade_, 0, 5);
        if (ImGui::Button("Assign music mapping"))
            change([&](Json &j) {
                j["musicSource"] = source();
                auto track = Json{{"asset", assetId_.data()}, {"fade", fade_}, {"curve", "equal-power"}};
                if (loopEnd_ > 0)
                    track["loop"] = {
                        {"begin", loopBegin_}, {"end", loopEnd_}, {"repeats", repeats_}, {"unit", "samples"}};
                j["music"][std::to_string(musicId_)] = track;
            });
        ImGui::InputText("Effect ID", effectId_.data(), effectId_.size());
        ImGui::Checkbox("Use authored position", &spatial_);
        constexpr const char *spaces[]{"World", "Screen", "Camera"};
        ImGui::Combo("Sound coordinates", &coordinateMode_, spaces, 3);
        if (coordinateMode_ == 1)
            ImGui::TextWrapped("Screen X: -1 left, +1 right. Z is optional depth.");
        if (coordinateMode_ == 2)
            ImGui::TextWrapped("Camera offsets: X/Y; negative Z is in front.");
        ImGui::InputFloat3("Authored source position", spatialPosition_);
        if (ImGui::Button("Assign effect counter"))
            change([&](Json &j) {
                Json effect = {{"id", effectId_.data()},
                               {"asset", assetId_.data()},
                               {"source", source()},
                               {"maxInstances", 8}};
                effect["spatial"] = {
                    {"enabled", spatial_},
                    {"position", {spatialPosition_[0], spatialPosition_[1], spatialPosition_[2]}}};
                constexpr std::array names{"world", "screen", "camera"};
                effect["spatial"]["space"] = names[unsigned(coordinateMode_)];
                bool replaced = false;
                for (auto &old : j["effects"])
                    if (old.at("id") == effectId_.data()) {
                        old = effect;
                        replaced = true;
                        break;
                    }
                if (!replaced)
                    j["effects"].push_back(effect);
            });
        if (ImGui::Button("Store bus and environment settings"))
            change([&](Json &j) {
                constexpr std::array names{"original", "music", "effects", "ambience", "ui", "master"};
                for (unsigned i = 0; i < names.size(); ++i)
                    j["gains"][names[i]] = engine_.gain(static_cast<audio::Bus>(i));
                j["environment"] = {{"lowpass", lowpass_}, {"reverb", reverb_}};
                constexpr std::array modes{"original", "full-replacement", "selective-music", "overlay"};
                j["mode"] = modes[unsigned(mode_)];
            });
        if (ImGui::Button("Assign asset as global ambience"))
            change([&](Json &j) { j["ambience"] = assetId_.data(); });
        if (ImGui::Button("Assign ambience to music ID"))
            change([&](Json &j) {
                const auto id = std::to_string(musicId_);
                if (!j["music"].contains(id))
                    throw std::runtime_error("Create the music mapping first");
                j["music"][id]["ambience"] = assetId_.data();
            });
        constexpr const char *listeners[]{"Fixed", "Camera", "Player"};
        ImGui::Combo("Listener", &listenerMode_, listeners, 3);
        ImGui::InputFloat3("Fixed listener position", fixedPosition_);
        ImGui::InputFloat3("Facing direction", fixedForward_);
        ImGui::InputFloat3("Up direction", fixedUp_);
        if (listenerMode_ == 2) {
            ImGui::InputText("Verified player decoder", listenerDecoder_.data(), listenerDecoder_.size());
            ImGui::InputText("Player-source evidence", listenerEvidence_.data(), listenerEvidence_.size());
        }
        if (ImGui::Button("Store listener settings"))
            change([&](Json &j) {
                constexpr std::array names{"authored", "camera", "player"};
                j["listener"] = names[unsigned(listenerMode_)];
                j["authoredListener"] = {
                    {"position", {fixedPosition_[0], fixedPosition_[1], fixedPosition_[2]}},
                    {"forward", {fixedForward_[0], fixedForward_[1], fixedForward_[2]}},
                    {"up", {fixedUp_[0], fixedUp_[1], fixedUp_[2]}}};
                if (listenerMode_ == 2) {
                    j["frameDecoder"] = listenerDecoder_.data();
                    j["listenerEvidence"] = listenerEvidence_.data();
                }
            });
        ImGui::Checkbox("Show complete audio profile", &showEditor_);
        if (showEditor_)
            ImGui::InputTextMultiline("##Audio profile", editor_.data(), editor_.size(), {-1, 280});
        ImGui::InputText("Private copy ID", copyId_.data(), copyId_.size());
        if (ImGui::Button("Validate, save private copy and activate")) {
            try {
                saveAndActivate(editor_.data(), copyId_.data());
                message_ = "Private draft saved; preparing assets";
            } catch (const std::exception &error) {
                message_ = error.what();
            }
        }
        ImGui::TextWrapped("%s", message_.c_str());
        ImGui::TreePop();
    }
    if (expand)
        ImGui::SetNextItemOpen(true, ImGuiCond_Always);
    if (ImGui::TreeNode("Audio diagnostics")) {
        const auto &a = engine_.diagnostics();
        const auto d = output_.statistics();
        ImGui::Text("Output %u Hz / %u channels / format %u", d.deviceRate, d.deviceChannels,
                    unsigned(d.deviceFormat));
        ImGui::Text("Queue %.1f ms; queue + device-period estimate %.1f ms", d.queueMilliseconds,
                    d.latencyEstimateMilliseconds);
        ImGui::Text("Mixer %.3f ms; decoder total %.3f ms", a.mixMilliseconds, a.decodeMilliseconds);
        ImGui::Text("Track %s | %s | %.3f seconds | fade %.3f", a.track.c_str(),
                    a.musicPlaying ? "playing" : "stopped", a.musicSeconds, a.fadeGain);
        if (const auto *profile = remaster_.profile())
            for (const auto &[id, mapping] : profile->music)
                if (std::to_string(id) == a.track && mapping.loop.repeats)
                    ImGui::Text("Loop source frames [%llu, %llu), repeats %d",
                                static_cast<unsigned long long>(mapping.loop.begin),
                                static_cast<unsigned long long>(mapping.loop.end), mapping.loop.repeats);
        ImGui::Text("Voices %u / 32; streams %u; buffered %zu frames", a.voices, a.streams, a.bufferedFrames);
        ImGui::Text("Last effect %s | effect starts %llu", a.lastEffect.c_str(),
                    static_cast<unsigned long long>(a.effectStarts));
        ImGui::Text("Resident %zu bytes; stream starvation %llu; queue drops %llu", a.residentBytes,
                    static_cast<unsigned long long>(a.underruns),
                    static_cast<unsigned long long>(d.overflows));
        ImGui::Text("Empty output demand %llu; callback mean / max %.2f / %.2f us",
                    static_cast<unsigned long long>(d.emptyRequests), d.callbackMeanMicroseconds,
                    d.callbackMaximumMicroseconds);
        ImGui::Text("Frame %llu; generation %llu; output sample %llu",
                    static_cast<unsigned long long>(a.frame), static_cast<unsigned long long>(a.generation),
                    static_cast<unsigned long long>(a.samples));
        ImGui::TextWrapped("Replacement timeline; native track sample position unavailable. State restore "
                           "reconciles queues/IDs; native selective suppression is unavailable. Callback "
                           "measurement covers demand notification, not SDL conversion or hardware latency.");
        ImGui::TreePop();
    }
    ImGui::PopItemWidth();
}
} // namespace mrr
