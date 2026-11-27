// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/CartridgeSession.hpp>
#include <ModernRetro3dRenderer/RemasterPackage.hpp>
namespace mrr::launch {
struct Controller {
    unsigned port{};
    bool assigned{}, connected{}, mapped{};
    std::string description;
};
struct Request {
    std::filesystem::path content, firmwareRoot, saveRoot;
    std::string backend, system, expectedSha256, revision;
    PeripheralConfiguration peripherals;
    std::vector<Controller> controllers;
    bool checkControllers{};
    // Existing M25 composed/installed view. No separate package loader.
    std::optional<project::Document> remaster;
    std::filesystem::path remasterRoot;
    std::vector<project::Conflict> conflicts;
    std::vector<project::Finding> installedFindings;
};
struct Report {
    std::string status = "NOT_YET_VERIFIED", backend, system, sha256, version, commit, revision;
    std::vector<project::Finding> findings;
    double milliseconds{};
    bool ok() const;
    std::string serialize() const; // Sanitized: no local paths or private save bytes.
};
// Read-only media/configuration inspection. Never owns or steps an emulator.
Report preflight(const Request &, std::span<const CartridgeBackend>);
struct CardSelection {
    std::optional<unsigned> mask;
    std::array<std::string, 2> profiles{"default", "default"};
    std::string revision; // Host-file compare-and-swap identity, never a game revision.
};
CardSelection loadCardSelection(const std::filesystem::path &privateRoot,
                                std::string_view exactGameOrGroupSha);
void saveCardSelection(const std::filesystem::path &privateRoot, std::string_view exactGameOrGroupSha,
                       CardSelection &);
} // namespace mrr::launch
