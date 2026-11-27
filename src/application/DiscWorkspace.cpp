// SPDX-License-Identifier: MIT
#include "DiscWorkspace.hpp"
#include <imgui.h>
#include <utility>
namespace mrr {
void DiscWorkspace::bind(ICartridgeBackend *core) {
    core_ = core;
    pending_.reset();
    confirmed_ = false;
    status_ = {};
    if (auto *discMedia = dynamic_cast<media::IGameDiscMedia *>(core_))
        status_ = discMedia->discStatus();
    selected_ = status_.gameSet ? status_.gameSet->current : 0;
}
void DiscWorkspace::request(Request r) {
    if (r.operation == Operation::cancel) {
        pending_ = r;
        return;
    }
    if (pending_)
        throw std::runtime_error("Wait for the pending tray operation");
    pending_ = r;
}
void DiscWorkspace::update() {
    if (!pending_)
        return;
    const auto request = std::exchange(pending_, {}).value();
    try {
        auto *discMedia = dynamic_cast<media::IGameDiscMedia *>(core_);
        if (request.operation == Operation::cancel) {
            confirmed_ = false;
            selected_ = status_.gameSet ? status_.gameSet->current : 0;
            message_ = status_.trayOpen
                           ? "Selection cancelled. Tray remains open; explicitly reinsert a disc when ready."
                           : "Disc selection cancelled; native media unchanged.";
            return;
        }
        if (!core_ || !core_->cartridge() || !discMedia)
            throw std::runtime_error("No supported disc session is loaded");
        if (!core_->paused() || !request.confirmed)
            throw std::runtime_error("Pause at a game-supported change point and confirm the tray operation");
        const auto result = request.operation == Operation::eject ? discMedia->ejectDisc()
                                                                  : discMedia->insertDisc(request.disc);
        status_ = discMedia->discStatus();
        if (!std::holds_alternative<std::monostate>(result))
            throw std::runtime_error(discMedia->discDiagnostic());
        confirmed_ = false;
        message_ =
            request.operation == Operation::eject
                ? "Normal native tray opened; private cards remain attached."
                : "Exact member inserted through the native tray. Resume original execution to continue.";
        if (request.operation == Operation::insert && mediaChanged)
            mediaChanged();
    } catch (const std::exception &e) {
        message_ = e.what();
        if (auto *discMedia = dynamic_cast<media::IGameDiscMedia *>(core_))
            status_ = discMedia->discStatus();
    }
}
void DiscWorkspace::draw() {
    if (!visible)
        return;
    ImGui::SetNextWindowSize({690, 470}, ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Disc games and native tray", &visible)) {
        ImGui::End();
        return;
    }
    ImGui::TextWrapped(
        "Use the original game's supported disc-change point or an intentional native tray operation. "
        "Game-set configuration and API success do not certify gameplay or visual continuation.");
    if (openLibrary && ImGui::Button("Configure an ordered game set in Game library"))
        openLibrary();
    ImGui::TextWrapped("%s", status_.restriction.c_str());
    if (status_.gameSet) {
        const auto &set = *status_.gameSet;
        ImGui::Text("%s | %s", set.label.c_str(), status_.trayOpen ? "Tray open" : "Tray closed");
        ImGui::TextWrapped("Ordered group SHA-256 %s", status_.gameSetSha256.c_str());
        ImGui::TextWrapped("Current/last disc SHA-256 %s", status_.currentDiscSha256.c_str());
        ImGui::TextWrapped("Cards stay in the group namespace. Existing per-disc cards are retained "
                           "separately; migration is explicit through Game Saves.");
        if (selected_ >= set.discs.size())
            selected_ = set.current;
        if (ImGui::BeginCombo("Select exact member", set.discs[selected_].label.c_str())) {
            for (unsigned i = 0; i < set.discs.size(); ++i)
                if (ImGui::Selectable(set.discs[i].label.c_str(), selected_ == i))
                    selected_ = i;
            ImGui::EndCombo();
        }
        ImGui::TextWrapped("Selected disc SHA-256 %s", set.discs[selected_].sha256.c_str());
        ImGui::Checkbox("I am at a supported change point and the game has finished saving", &confirmed_);
        const bool paused = core_ && core_->paused();
        ImGui::BeginDisabled(!status_.supported || !paused || !confirmed_ || pending_.has_value());
        ImGui::BeginDisabled(status_.trayOpen);
        if (ImGui::Button("Open native tray"))
            request({Operation::eject, 0, true});
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(!status_.trayOpen);
        if (ImGui::Button("Validate and insert selected disc"))
            request({Operation::insert, selected_, true});
        ImGui::EndDisabled();
        ImGui::EndDisabled();
        if (ImGui::Button("Cancel disc selection"))
            request({Operation::cancel});
        if (!paused)
            ImGui::TextWrapped("Pause before changing native media. No restart or save-state load is used.");
    } else
        ImGui::TextWrapped("No ordered game set is bound. Single-disc execution remains available. Configure "
                           "the set before normal game loading.");
    ImGui::Separator();
    ImGui::TextWrapped(
        "Current qualification is partial: original disc data reads and card persistence are measured, while "
        "the controlled BIOS-booted fixture has inconsistent native presentation. Retail multi-disc "
        "continuation is unverified. Production PS1 save states remain disabled.");
    if (!message_.empty())
        ImGui::TextWrapped("%s", message_.c_str());
    ImGui::End();
}
} // namespace mrr
