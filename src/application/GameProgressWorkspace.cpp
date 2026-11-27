// SPDX-License-Identifier: MIT
#include "GameProgressWorkspace.hpp"
#include "../project/ProjectIo.hpp"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <imgui.h>
#include <utility>
namespace mrr {
namespace {
bool ok(EmulatorResult<> r) { return std::holds_alternative<std::monostate>(r); }
void need(bool b, std::string_view why) {
    if (!b)
        throw std::runtime_error("Game Saves: " + std::string(why));
}
std::string utf8(const std::filesystem::path &p) {
    auto s = p.u8string();
    return {s.begin(), s.end()};
}
std::filesystem::path path(std::string_view p) {
    return std::filesystem::path(std::u8string(p.begin(), p.end()));
}
std::string_view kind(ProgressKind k) {
    switch (k) {
    case ProgressKind::sram:
        return "SRAM";
    case ProgressKind::eeprom:
        return "EEPROM";
    case ProgressKind::flash:
        return "Flash";
    case ProgressKind::battery:
        return "Battery/RTC native file";
    case ProgressKind::memoryCard:
        return "Memory card";
    case ProgressKind::rtc:
        return "RTC";
    default:
        return "Accessory";
    }
}
} // namespace
void GameProgressWorkspace::bind(ICartridgeBackend *core, std::filesystem::path root,
                                 std::string_view backend) {
    pending_.reset();
    finishedSaving_ = replaceConfirmed_ = rawConfirmed_ = false;
    active_.clear();
    core_ = core;
    const bool rootChanged = !root.empty() && root != privateRoot_;
    if (!root.empty() || core_)
        privateRoot_ = std::move(root);
    if (core_ && core_->cartridge()) {
        const std::string system(core_->systemInformation().systemId);
        std::string sha = core_->cartridge()->sha256;
        if(auto* discMedia=dynamic_cast<media::IGameDiscMedia*>(core_)){
            const auto status=discMedia->discStatus();
            if(status.gameSet)sha=status.gameSetSha256;
        }
        if (system != system_ || sha != sha_ || rootChanged || (!backend.empty() && backend != backend_)) {
            devices_.clear();
            storage_.clear();
            selected_ = 0;
        }
        system_ = system;
        backend_ = backend;
        sha_ = sha;
        pending_ = Request{};
    } else
        capabilities_ = {};
}
bool GameProgressWorkspace::mounted(const ProgressDevice &d) const {
    return core_ && core_->cartridge() && active_.contains(d.path);
}
void GameProgressWorkspace::inspectGame(std::filesystem::path root, std::string backend, std::string system,
                                        std::string sha) {
    bind(nullptr, std::move(root));
    backend_ = std::move(backend);
    system_ = std::move(system);
    sha_ = std::move(sha);
    devices_.clear();
    storage_.clear();
    selected_ = 0;
    pending_ = Request{};
}
void GameProgressWorkspace::request(Request r) {
    need(!pending_, "wait for the pending save operation");
    pending_ = std::move(r);
}
void GameProgressWorkspace::refresh() {
    active_.clear();
    capabilities_ = {};
    if (core_ && core_->cartridge()) {
        if (auto *media = dynamic_cast<IGameProgressMedia *>(core_))
            capabilities_ = media->progressMediaCapabilities();
        for (auto d : core_->progressDevices()) {
            backend_ = d.backend;
            active_.insert(d.path);
            auto it = std::ranges::find(devices_, d.path, &ProgressDevice::path);
            if (it == devices_.end())
                devices_.push_back(std::move(d));
            else
                *it = std::move(d);
        }
    }
    if (!privateRoot_.empty() && !backend_.empty() && !system_.empty() && !sha_.empty()) {
        // Native stores use canonical family names for regional aliases.
        std::string family = system_;
        if (family == "super-famicom")
            family = "snes";
        if (family == "genesis")
            family = "mega-drive";
        if (family == "famicom" || family == "nes-ntsc" || family == "nes-pal")
            family = "nes";
        if (family == "mark-iii")
            family = "master-system";
        auto candidates = discoverProgressFiles(privateRoot_, backend_, family, sha_);
        for (auto &d : candidates)
            if (!active_.contains(d.path)) {
                try {
                    d = inspectOfflineProgress(d);
                } catch (const std::exception &e) {
                    d.warnings.push_back(e.what());
                }
                auto it = std::ranges::find(devices_, d.path, &ProgressDevice::path);
                if (it == devices_.end())
                    devices_.push_back(std::move(d));
                else
                    *it = std::move(d);
            }
    }
    selected_ = devices_.empty() ? 0 : std::min(selected_, unsigned(devices_.size() - 1));
}
void GameProgressWorkspace::update() {
    if (!pending_)
        return;
    auto r = std::exchange(pending_, {}).value();
    const auto start = std::chrono::steady_clock::now();
    try {
        const bool loaded = core_ && core_->cartridge();
        auto *media = loaded ? dynamic_cast<IGameProgressMedia *>(core_) : nullptr;
        auto device = [&]() -> ProgressDevice {
            need(r.device.has_value(), "select a known private device");
            const auto &d = *r.device;
            need(std::ranges::any_of(devices_,
                                     [&](const ProgressDevice &known) {
                                         return known.path == d.path && known.root == d.root &&
                                                known.backend == d.backend && known.system == d.system &&
                                                known.gameSha256 == d.gameSha256 &&
                                                known.device == d.device && known.bytes == d.bytes;
                                     }),
                 "device context changed; refresh first");
            return d;
        };
        auto flush = [&] {
            need(loaded, "load the game before requesting a native progress checkpoint");
            const auto result = core_->flushSaveData();
            need(ok(result), core_->saveDiagnostic());
        };
        switch (r.operation) {
        case Operation::refresh:
            status_ = loaded ? core_->saveDiagnostic()
                             : "Unmounted private files; import/restore applies on the next normal boot";
            break;
        case Operation::save:
            flush();
            status_ = "Completed native game-save memory copied to private files. The game decides its save "
                      "points.";
            break;
        case Operation::backup: {
            auto d = device();
            if (mounted(d)) {
                need(media, "backend backup integration unavailable");
                auto result = media->backupProgressDevice(d.device);
                auto *name = std::get_if<std::string>(&result);
                need(name != nullptr, core_->saveDiagnostic());
                status_ = "Created private backup " + *name;
            } else {
                PrivateSaveStore store(d.root, d.backend, d.system, d.gameSha256, d.device, d.bytes);
                status_ = "Created private backup from unmounted files " + store.backup();
            }
            break;
        }
        case Operation::attach:
            need(loaded && system_ == "ps1" && media, "PS1 card integration is unavailable");
            need(core_->paused() && r.confirmed,
                 "pause and confirm the game has finished saving before card changes");
            {
                const auto result = media->attachProgressDevice({r.card, r.profile, r.create});
                need(ok(result), core_->saveDiagnostic());
            }
            status_ = "Native card connected; previous private profiles retained. No reset or state load.";
            finishedSaving_ = false;
            break;
        case Operation::detach:
            need(loaded && system_ == "ps1" && media, "PS1 card integration is unavailable");
            need(core_->paused() && r.confirmed,
                 "pause and confirm the game has finished saving before card changes");
            {
                const auto result = media->detachProgressDevice(r.card);
                need(ok(result), core_->saveDiagnostic());
            }
            status_ = "Native card detached; its private file and backups retained.";
            finishedSaving_ = false;
            break;
        case Operation::exportFiles: {
            auto d = device();
            if (mounted(d))
                flush();
            exportProgressFiles(d, r.path);
            status_ = "Exported unchanged native progress and identity/checksum record to the chosen private "
                      "folder.";
            break;
        }
        case Operation::importFiles:
        case Operation::importRaw:
        case Operation::restore: {
            auto d = device();
            need(!mounted(d), "unload the game or safely detach this card before import/restore");
            need(r.confirmed, "confirm replacement after reviewing the selected exact-game identity");
            ProgressDevice result;
            if (r.operation == Operation::restore)
                result = restoreProgressBackup(d, r.backup);
            else if (r.operation == Operation::importFiles)
                result = importProgressFiles(d, r.path);
            else
                result = importUnidentifiedProgress(d, r.path, r.confirmed);
            result.persistenceActive = false;
            *std::ranges::find(devices_, d.path, &ProgressDevice::path) = std::move(result);
            status_ =
                "Private progress replaced while unmounted; prior bytes backed up. Load/attach normally to use it.";
            replaceConfirmed_ = rawConfirmed_ = false;
            break;
        }
        case Operation::check: {
            auto d = device();
            storage_[d.path] = checkProgressStorage(d);
            status_ = storage_[d.path].diagnostic;
            break;
        }
        }
        refresh();
        if((r.operation==Operation::attach||r.operation==Operation::detach)&&mediaChanged)mediaChanged();
        // Offline metadata refresh uses the same store lease; never touches a mounted device.
        if (r.device && !mounted(*r.device)) {
            auto it = std::ranges::find(devices_, r.device->path, &ProgressDevice::path);
            if (it != devices_.end()) {
                try {
                    PrivateSaveStore store(it->root, it->backend, it->system, it->gameSha256, it->device,
                                           it->bytes);
                    auto d = store.metadata();
                    d.profile = it->profile;
                    d.persistenceActive = false;
                    *it = std::move(d);
                } catch (const std::exception &e) {
                    it->warnings.push_back(e.what());
                }
            }
        }
    } catch (const std::exception &e) {
        status_ = e.what();
        try {
            refresh();
        } catch (const std::exception &refreshError) {
            status_ += "; device refresh: " + std::string(refreshError.what());
        }
    }
    milliseconds_ =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
}
void GameProgressWorkspace::draw() {
    if (!visible)
        return;
    ImGui::SetNextWindowSize({690, 650}, ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Game Saves and Memory Cards", &visible)) {
        ImGui::End();
        return;
    }
    const bool loaded = core_ && core_->cartridge();
    ImGui::TextWrapped("Game progress is separate from remaster projects and qualified Quick States. Use the "
                       "game's own save command first. Save Game Progress Now copies completed native "
                       "save-memory to disk; it does not create a game save point.");
    ImGui::Text("%s | %s", system_.empty() ? "No game selected" : system_.c_str(),
                loaded ? "Game loaded" : "Unmounted files");
    if (!sha_.empty())
        ImGui::TextWrapped("Current source SHA-256 %s", sha_.c_str());
    ImGui::BeginDisabled(pending_.has_value());
    if (ImGui::Button("Refresh Game Saves"))
        request({Operation::refresh});
    ImGui::SameLine();
    ImGui::BeginDisabled(!loaded || !core_->saveFilesActive());
    if (ImGui::Button("Save Game Progress Now"))
        request({Operation::save});
    ImGui::EndDisabled();
    ImGui::SeparatorText("Game Saves");
    if (devices_.empty())
        ImGui::TextWrapped("No persistent device has been exposed for this game/configuration. This can be "
                           "an integration restriction; it is not a gameplay compatibility verdict.");
    if (!devices_.empty()) {
        if (ImGui::BeginCombo("Private device", devices_[selected_].device.c_str())) {
            for (unsigned i = 0; i < devices_.size(); ++i) {
                ImGui::PushID(int(i));
                const auto label = devices_[i].device + " / " + devices_[i].profile +
                                   (mounted(devices_[i]) ? " (mounted)" : " (not mounted)");
                if (ImGui::Selectable(label.c_str(), selected_ == i))
                    selected_ = i;
                ImGui::PopID();
            }
            ImGui::EndCombo();
        }
        const auto &d = devices_[selected_];
        ImGui::Text("%s | %s | %zu bytes | %s", d.backend.c_str(), kind(d.kind).data(), d.bytes,
                    d.format.c_str());
        ImGui::TextWrapped("Stored game/group SHA-256 %s", d.gameSha256.c_str());
        ImGui::TextWrapped("Private path: %s", utf8(d.path).c_str());
        ImGui::TextWrapped("%s", d.ownership.c_str());
        ImGui::Text("Checkpoint: %s | %s",
                    d.lastCheckpoint ? "Known validated/committed file timestamp" : "No committed payload",
                    mounted(d) ? "Mounted" : "Not mounted");
        if (d.lastCheckpoint) {
            const auto point = std::chrono::clock_cast<std::chrono::system_clock>(*d.lastCheckpoint);
            const auto time = std::chrono::system_clock::to_time_t(point);
            char stamp[64]{};
            std::tm value{};
            if (localtime_s(&value, &time) == 0) {
                std::strftime(stamp, sizeof(stamp), "%Y-%m-%d %H:%M:%S", &value);
                ImGui::Text("Last known valid file timestamp (local): %s", stamp);
            }
        }
        ImGui::Text("File/device validation: %s", d.initialized
                                                      ? "Initialized (not a gameplay certificate)"
                                                      : "Missing, changed or invalid; review warnings");
        for (auto &w : d.warnings)
            ImGui::TextWrapped("%s", w.c_str());
        if (ImGui::Button("Back up selected progress"))
            request({Operation::backup, d});
        ImGui::SameLine();
        if (ImGui::Button("Check private storage"))
            request({Operation::check, d});
        if (auto it = storage_.find(d.path); it != storage_.end()) {
            ImGui::TextWrapped("%s", it->second.diagnostic.c_str());
            if (it->second.availableBytes)
                ImGui::Text("Available bytes: %llu",
                            static_cast<unsigned long long>(*it->second.availableBytes));
        }
        ImGui::InputText("Import/export private folder or raw file", path_.data(), path_.size());
        if (ImGui::Button("Export progress to new folder")) {
            Request r{Operation::exportFiles, d};
            r.path = path(path_.data());
            request(std::move(r));
        }
        ImGui::Checkbox("I reviewed this device's exact-game identity and confirm replacement while unmounted",
                        &replaceConfirmed_);
        ImGui::BeginDisabled(mounted(d) || !replaceConfirmed_);
        if (ImGui::Button("Import verified progress folder")) {
            Request r{Operation::importFiles, d};
            r.path = path(path_.data());
            r.confirmed = true;
            request(std::move(r));
        }
        ImGui::EndDisabled();
        ImGui::Checkbox(
            "Raw file: I independently verified its game and device; embedded identity is unavailable",
            &rawConfirmed_);
        ImGui::BeginDisabled(mounted(d) || !replaceConfirmed_ || !rawConfirmed_);
        if (ImGui::Button("Import unlabelled native raw file")) {
            Request r{Operation::importRaw, d};
            r.path = path(path_.data());
            r.confirmed = true;
            request(std::move(r));
        }
        ImGui::EndDisabled();
        if (ImGui::BeginCombo("Available backup", backup_.data())) {
            for (auto &b : d.backups)
                if (ImGui::Selectable(b.c_str(), b == backup_.data()))
                    std::snprintf(backup_.data(), backup_.size(), "%s", b.c_str());
            ImGui::EndCombo();
        }
        ImGui::BeginDisabled(mounted(d) || !replaceConfirmed_ || !backup_[0]);
        if (ImGui::Button("Restore selected backup")) {
            Request r{Operation::restore, d};
            r.backup = backup_.data();
            r.confirmed = true;
            request(std::move(r));
        }
        ImGui::EndDisabled();
        if (mounted(d))
            ImGui::TextWrapped("Unload this game, or safely detach this card, before import/restore. Native "
                               "emulation is never overwritten in place.");
    }
    if (loaded && system_ == "ps1") {
        ImGui::SeparatorText("Memory Cards");
        int port = int(cardPort_);
        if (ImGui::SliderInt("Card port", &port, 1, 2))
            cardPort_ = unsigned(port);
        ImGui::InputText("Private card profile", profile_.data(), profile_.size());
        if (ImGui::BeginCombo("Known card profiles", profile_.data())) {
            std::set<std::string> names{"default"};
            for (const auto &d : devices_)
                if (d.kind == ProgressKind::memoryCard)
                    names.insert(d.profile);
            for (const auto &name : names)
                if (ImGui::Selectable(name.c_str(), name == profile_.data()))
                    std::snprintf(profile_.data(), profile_.size(), "%s", name.c_str());
            ImGui::EndCombo();
        }
        ImGui::TextWrapped(
            "default keeps the original per-game location. Other profile names use letters, digits, dash or "
            "underscore. Existing data is retained; Create refuses an existing profile.");
        ImGui::Checkbox("The game has finished saving; I confirm the paused card change", &finishedSaving_);
        ImGui::BeginDisabled(!core_->paused() || !finishedSaving_ || !capabilities_.attach);
        auto card = [&](bool create) {
            Request r{Operation::attach};
            r.card = "card-" + std::to_string(cardPort_) + ".mcd";
            r.profile = profile_.data();
            r.create = create;
            r.confirmed = true;
            request(std::move(r));
        };
        if (ImGui::Button("Attach existing card profile"))
            card(false);
        ImGui::SameLine();
        if (ImGui::Button("Create and attach new card"))
            card(true);
        ImGui::EndDisabled();
        ImGui::BeginDisabled(!core_->paused() || !finishedSaving_ || !capabilities_.detach);
        if (ImGui::Button("Detach card; keep private file")) {
            Request r{Operation::detach};
            r.card = "card-" + std::to_string(cardPort_) + ".mcd";
            r.confirmed = true;
            request(std::move(r));
        }
        ImGui::EndDisabled();
        if (!core_->paused())
            ImGui::TextWrapped("Pause before card changes. Active card transfers are refused by the backend; "
                               "the game still owns its higher-level saving process.");
        if (!capabilities_.restriction.empty())
            ImGui::TextWrapped("%s", capabilities_.restriction.c_str());
    }
    ImGui::EndDisabled();
    if (!status_.empty())
        ImGui::TextWrapped("%s", status_.c_str());
    ImGui::Text("Last operation %.3f ms", milliseconds_);
    ImGui::End();
}
} // namespace mrr
