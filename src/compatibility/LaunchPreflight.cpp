// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/CartridgeLayout.hpp>
#include <ModernRetro3dRenderer/GameLibrary.hpp>
#include <ModernRetro3dRenderer/GameProgressFiles.hpp>
#include <ModernRetro3dRenderer/LaunchPreflight.hpp>
#include <ModernRetro3dRenderer/Ps1MemoryCard.hpp>
#include <algorithm>
#include <cctype>
#include <chrono>
#include <fstream>
#include <set>
namespace mrr::launch {
bool Report::ok() const {
    return std::ranges::none_of(findings, [](const auto &f) { return f.blocking; });
}
std::string Report::serialize() const {
    project::Json j = {{"format", "mrr-launch-preflight"},
                       {"version", 1},
                       {"status", status},
                       {"backend", backend},
                       {"system", system},
                       {"sha256", sha256},
                       {"backendVersion", version},
                       {"backendCommit", commit},
                       {"revision", revision},
                       {"milliseconds", milliseconds},
                       {"gameplayCertified", false},
                       {"findings", project::Json::array()}};
    for (const auto &f : findings)
        j["findings"].push_back({{"status", f.status},
                                 {"component", f.component},
                                 {"code", f.code},
                                 {"message", f.message},
                                 {"blocking", f.blocking}});
    return j.dump(2);
}
Report preflight(const Request &r, std::span<const CartridgeBackend> backends) {
    const auto started = std::chrono::steady_clock::now();
    Report out;
    out.backend = r.backend;
    out.system = r.system;
    out.revision = r.revision;
    auto add = [&](std::string status, std::string component, std::string code, std::string message,
                   bool blocking = false) {
        out.findings.push_back(
            {std::move(status), std::move(component), std::move(code), std::move(message), blocking});
    };
    auto finish = [&] {
        for (auto &finding : out.findings) {
            if (finding.status == "SUPPORTED_WITH_RESTRICTIONS")
                finding.status = "READY_WITH_RESTRICTIONS";
            if (finding.status == "MISSING_DEPENDENCY")
                finding.status = finding.blocking ? "INCOMPATIBLE" : "READY_WITH_RESTRICTIONS";
        }
        const auto failure = std::ranges::find_if(out.findings, [](const auto &f) { return f.blocking; });
        out.status = failure != out.findings.end() ? failure->status
                     : std::ranges::any_of(out.findings,
                                           [](const auto &f) {
                                               return f.status == "READY_WITH_RESTRICTIONS" ||
                                                      f.status == "UNSUPPORTED_INTEGRATION";
                                           })
                         ? "READY_WITH_RESTRICTIONS"
                         : "CONFIGURED_UNVERIFIED";
        out.milliseconds =
            std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count();
        return out;
    };
    try {
        if (!std::filesystem::is_regular_file(r.content)) {
            add("MISSING_REQUIRED_MEDIA", "game", "content", "Selected game file is unavailable", true);
            return finish();
        }
        const auto bytes = std::filesystem::file_size(r.content);
        auto extension = r.content.extension().string();
        std::ranges::transform(extension, extension.begin(),
                               [](unsigned char c) { return char(std::tolower(c)); });
        const bool cue = extension == ".cue";
        if (bytes > (cue ? 1024ULL * 1024 : 64ULL * 1024 * 1024)) {
            add("UNSUPPORTED_INTEGRATION", "media", "size",
                "Media exceeds the existing adapter loading bound", true);
            return finish();
        }
        std::ifstream in(r.content, std::ios::binary);
        std::vector<std::uint8_t> data(static_cast<std::size_t>(bytes));
        if (!in.read(reinterpret_cast<char *>(data.data()), static_cast<std::streamsize>(data.size())))
            throw std::runtime_error("media read");
        CartridgeFormat format{};
        if (cue) {
            try {
                out.sha256 = compatibility::inspectCue(r.content).sha256;
            } catch (const std::exception &) {
                add("MISSING_REQUIRED_MEDIA", "disc", "cue-members",
                    "Disc descriptor or required track is unavailable or invalid", true);
                return finish();
            }
            format = CartridgeFormat::psxExecutable;
            out.backend = out.backend.empty() ? "ares" : out.backend;
            out.system = out.system.empty() ? "ps1" : out.system;
        } else {
            const auto classified = classifyCartridge(data, bytes);
            if (!std::holds_alternative<CartridgeFormat>(classified)) {
                add("UNSUPPORTED_INTEGRATION", "media", "format",
                    "Media format is outside the current cartridge integration", true);
                return finish();
            }
            format = std::get<CartridgeFormat>(classified);
            out.sha256 = cartridgeSha256(data).value_or("");
            if (out.backend.empty())
                out.backend = format == CartridgeFormat::gameBoy ? "sameboy" : "ares";
            if (out.system.empty())
                switch (format) {
                case CartridgeFormat::gameBoy:
                    out.system = data.size() > 0x143 && (data[0x143] & 0x80) ? "gameboy-color" : "gameboy";
                    break;
                case CartridgeFormat::ines:
                    out.system = data.size() > 9 && data[9] == 1 ? "nes-pal" : "nes-ntsc";
                    break;
                case CartridgeFormat::masterSystem:
                    out.system = "master-system";
                    break;
                case CartridgeFormat::megaDrive:
                    out.system = "genesis";
                    break;
                case CartridgeFormat::snes:
                    out.system = "snes";
                    break;
                case CartridgeFormat::gba:
                    out.system = "gba";
                    break;
                case CartridgeFormat::n64:
                    out.system = "n64";
                    break;
                case CartridgeFormat::psxExecutable:
                    out.system = "ps1";
                    break;
                }
        }
        if (!r.expectedSha256.empty() && r.expectedSha256 != out.sha256)
            add("INCOMPATIBLE", "game", "identity",
                "Selected content differs from its exact expected identity", true);
        const auto backend = std::ranges::find(backends, out.backend, &CartridgeBackend::id);
        if (backend == backends.end() || !accepts(backend->format, format) ||
            std::ranges::find(backend->systems, out.system) == backend->systems.end()) {
            add("UNSUPPORTED_INTEGRATION", "emulator", "backend-media",
                "Selected backend/system/media combination is unavailable in this build", true);
            return finish();
        }
        out.version = backend->version;
        out.commit = out.backend == "ares" ? "0aafd85789215e84e1e43415c07d4c88461b7899"
                                           : "ea667ad79aa28409f034b1fd6da7304e1844750d";
        add("CONFIGURED_UNVERIFIED", "game", "identity",
            "Exact media identity inspected; regional title/revision labels require independent "
            "verification");
        auto firmware = [&](std::string_view name, std::uint64_t size) {
            std::error_code ec;
            const auto path = r.firmwareRoot / name;
            if (r.firmwareRoot.empty() || !std::filesystem::is_regular_file(path, ec) ||
                std::filesystem::file_size(path, ec) != size || ec)
                add("MISSING_FIRMWARE", "firmware", std::string(name),
                    "Required local firmware is missing or has an unsupported size", true);
            else
                add("CONFIGURED_UNVERIFIED", "firmware", std::string(name),
                    "Local firmware size matches the existing loader; authenticity is not certified");
        };
        if (cue)
            firmware("PSX_3.0(A).bin", 512 * 1024);
        if (format == CartridgeFormat::snes && !snesLabBoot(out.sha256))
            firmware("ipl.rom", 64);
        if (format == CartridgeFormat::gba &&
            !(data.size() >= 0xa8 &&
              std::ranges::equal(std::span(data).subspan(0xa0, 8), std::string_view("MRRPORT "))))
            firmware("GBA_bios.rom", 16384);
        if (format == CartridgeFormat::n64 &&
            !(data.size() == 0x20000 && data[0] == 0x80 &&
              std::ranges::equal(std::span(data).subspan(0x40, 6), std::string_view("MRRN64")))) {
            const unsigned endian = data[0] == 0x37 ? 1 : data[0] == 0x40 ? 3 : 0;
            const bool pal =
                data.size() > 0x3f &&
                std::string_view("DFHILPSUWXYZ").find(char(data[0x3e ^ endian])) != std::string_view::npos;
            firmware(pal ? "pif.pal.rom" : "pif.ntsc.rom", 1984);
        }
        const unsigned limit = out.system == "n64"                               ? 4
                               : out.system == "gba" || out.backend == "sameboy" ? 1
                                                                                 : 2;
        if (r.peripherals.controllerMask & ~((1U << limit) - 1))
            add("UNSUPPORTED_INTEGRATION", "controllers", "ports",
                "Requested native port is not connected by this integration", true);
        if (r.checkControllers) {
            std::set<unsigned> ports;
            for (const auto &c : r.controllers) {
                if (c.port >= limit || !ports.insert(c.port).second)
                    add("INCOMPATIBLE", "controllers", "assignment",
                        "Duplicate or unavailable native controller port", true);
                else if (c.assigned && (!c.connected || !c.mapped))
                    add("MISSING_CONTROLLER", "controllers", "device",
                        "Assigned host device or validated mapping is unavailable", true);
            }
            for (unsigned p = 0; p < limit; ++p)
                if ((r.peripherals.controllerMask & (1U << p)) &&
                    std::ranges::none_of(r.controllers, [&](const auto &c) {
                        return c.port == p && c.assigned && c.connected && c.mapped;
                    }))
                    add("MISSING_CONTROLLER", "controllers", "required-port",
                        "A requested native port has no connected, mapped host input", true);
        }
        if (out.system != "ps1" &&
            (r.peripherals.ps1GameSet || r.peripherals.ps1CardMask ||
             r.peripherals.ps1CardProfiles[0] != "default" || r.peripherals.ps1CardProfiles[1] != "default"))
            add("UNSUPPORTED_INTEGRATION", "peripherals", "ps1-only",
                "PlayStation media options cannot be used with another console", true);
        std::string saveIdentity = out.sha256;
        if (r.peripherals.ps1GameSet) {
            const auto &set = *r.peripherals.ps1GameSet;
            try {
                media::validate(set);
                saveIdentity = media::identity(set);
                if (!cue || set.discs[set.current].sha256 != out.sha256)
                    add("INCOMPATIBLE", "disc", "current-identity",
                        "Current disc differs from the ordered game set", true);
                if (set.region != "unknown" && set.region != "NTSC-U")
                    add("UNSUPPORTED_INTEGRATION", "disc", "region",
                        "Existing CUE frontend only connects NTSC-U media", true);
                for (unsigned i = 0; i < set.discs.size(); ++i)
                    try {
                        media::verifyDisc(set, i);
                    } catch (const std::exception &) {
                        add("MISSING_REQUIRED_MEDIA", "disc", "set-member",
                            "An exact ordered disc member is missing or changed", true);
                    }
                add("READY_WITH_RESTRICTIONS", "disc", "visual-qualification",
                    "Native tray data reads/card continuity are measured; controlled native presentation is "
                    "inconsistent and retail multi-disc gameplay is unverified");
            } catch (const std::exception &) {
                add("INCOMPATIBLE", "disc", "set", "Ordered game-set configuration is invalid", true);
            }
        }
        if (out.system == "n64" || out.system == "ps1")
            add("READY_WITH_RESTRICTIONS", "states", "production-gate",
                out.system == "n64" ? "N64 production save/load remains disabled"
                                    : "Retail/disc PS1 and unqualified peripheral configurations retain "
                                      "disabled production save/load");
        // Family capability is available before execution; exact device
        // metadata/leases still belong to the ordinary native media loader.
        std::string_view progressScope;
        if (out.backend == "sameboy")
            progressScope = "Native battery files are connected; original MBC1/8-KiB progress is qualified. "
                            "Other mappers and RTC are not independently qualified";
        else if (format == CartridgeFormat::ines)
            progressScope =
                "Bounded battery PRG-RAM is connected; original NROM/8-KiB progress is qualified. "
                "Mixed/character NES 2.0 nonvolatile layouts are UNSUPPORTED_INTEGRATION";
        else if (out.system == "master-system" || out.system == "mark-iii")
            progressScope =
                "Ordinary Sega-board 32-KiB SRAM progress is qualified; other boards are unqualified";
        else if (out.system == "genesis" || out.system == "mega-drive")
            progressScope = "Pinned RAM/EEPROM metadata is connected; original lower-lane SRAM progress is "
                            "qualified. Upper/word-lane SRAM and EEPROM gameplay persistence are unverified";
        else if (out.system == "snes" || out.system == "super-famicom")
            progressScope = "Native board SRAM is connected; original LoROM/8-KiB progress is qualified. "
                            "Coprocessors, RTC and untested boards require separate qualification";
        else if (out.system == "gba")
            progressScope =
                "Fixed SRAM and 64/128-KiB Flash are connected and qualified with original games. "
                "Dynamic EEPROM persistence and RTC are UNSUPPORTED_INTEGRATION; native "
                "execution and size detection remain unchanged";
        else if (out.system == "n64")
            progressScope =
                "Pinned native EEPROM/SRAM/Flash files are connected. Ocarina file creation is "
                "qualified; Mario star progress and game-generated Flash progress are unverified. "
                "Controller paks and RTC are not integrated";
        else if (out.system == "ps1")
            progressScope =
                "Two native raw 128-KiB cards are connected; original owned-game restart progress "
                "is qualified. Retail card workflows and other card formats are unverified";
        if (!progressScope.empty())
            add("READY_WITH_RESTRICTIONS", "progress", "capability-scope", std::string(progressScope));
        if (r.saveRoot.empty())
            add("READY_WITH_RESTRICTIONS", "progress", "disabled",
                "No private progress directory selected; native progress will not persist");
        else {
            add("CONFIGURED_UNVERIFIED", "progress", "storage",
                "Private storage selected; device creation, locking and writable checkpoint are validated by "
                "the actual normal loader");
            std::string family = out.system;
            if (family == "super-famicom")
                family = "snes";
            if (family == "genesis")
                family = "mega-drive";
            if (family == "famicom" || family == "nes-ntsc" || family == "nes-pal")
                family = "nes";
            if (family == "mark-iii")
                family = "master-system";
            for (const auto &d : discoverProgressFiles(r.saveRoot, out.backend, family, saveIdentity))
                try {
                    if (!std::filesystem::exists(d.path)) {
                        add("READY_WITH_RESTRICTIONS", "progress", "new-device",
                            "An existing device declaration has no payload; normal loader creates or refuses "
                            "it without replacing existing data");
                        continue;
                    }
                    const auto raw = project::readFile(d.path, d.bytes);
                    if (raw.size() != d.bytes ||
                        (out.system == "ps1" &&
                         !media::validPs1RawCard(
                             {reinterpret_cast<const std::uint8_t *>(raw.data()), raw.size()})))
                        throw std::runtime_error("invalid progress structure");
                    const auto permissions = std::filesystem::status(d.path).permissions();
                    if ((permissions &
                         (std::filesystem::perms::owner_write | std::filesystem::perms::group_write |
                          std::filesystem::perms::others_write)) == std::filesystem::perms::none)
                        add("READY_WITH_RESTRICTIONS", "progress", "read-only",
                            "Existing device is marked read only; checkpoint may fail. ACL/free-space checks "
                            "remain in Game Saves");
                } catch (const std::exception &) {
                    add("INCOMPATIBLE", "progress", "existing-device",
                        "Existing private progress failed validation; file retained for explicit recovery",
                        true);
                }
        }
        if (out.system == "ps1") {
            for (unsigned port = 0; port < 2; ++port)
                if (r.peripherals.ps1CardMask.value_or(r.saveRoot.empty() ? 0 : 3) & (1U << port)) {
                    const auto &profile = r.peripherals.ps1CardProfiles[port];
                    if (!validProgressProfile(profile))
                        add("INCOMPATIBLE", "cards", "profile", "Invalid native card profile identifier",
                            true);
                    else if (profile != "default" && !r.saveRoot.empty()) {
                        const auto path = r.saveRoot / "profiles" / profile / "ares" / "ps1" / saveIdentity /
                                          ("card-" + std::to_string(port + 1) + ".mcd");
                        if (!std::filesystem::is_regular_file(path))
                            add("MISSING_SAVE_DEVICE", "cards", "profile-payload",
                                "Selected existing named card is missing; create it explicitly in Game Saves",
                                true);
                    }
                }
            if (r.peripherals.ps1CardMask.value_or(r.saveRoot.empty() ? 0 : 3) == 0)
                add("READY_WITH_RESTRICTIONS", "cards", "none", "No native memory card selected");
            else if (r.saveRoot.empty())
                add("MISSING_SAVE_DEVICE", "cards", "private-storage",
                    "Persistent cards require a private save directory", true);
            else
                add("CONFIGURED_UNVERIFIED", "cards", "attachment",
                    "Selected cards are validated and attached by the normal loader before CPU execution");
        }
        if (r.remaster) {
            const auto &target = r.remaster->target;
            if (target.system != out.system || target.backend != out.backend ||
                target.backendVersion != out.version || target.backendCommit != out.commit ||
                std::ranges::find(target.sha256, out.sha256) == target.sha256.end())
                add("INCOMPATIBLE", "remaster", "target",
                    "Remaster target differs from this exact game/backend revision", true);
            auto validated = project::preflight(*r.remaster, r.remasterRoot, false);
            out.findings.insert(out.findings.end(), validated.findings.begin(), validated.findings.end());
            for (const auto &c : r.conflicts)
                if (c.blocked)
                    add("INCOMPATIBLE", "remaster", "conflict",
                        "An unresolved installed-package conflict blocks presentation", true);
        } else
            add("CONFIGURED_UNVERIFIED", "remaster", "original",
                "Original presentation selected; remaster activation uses the existing project/package "
                "validator");
        add("NOT_YET_VERIFIED", "gameplay", "not-certificate",
            "Configuration and content checks do not establish successful boot, native saving, full-game "
            "compatibility or remaster quality");
    } catch (const std::exception &) {
        add("INCOMPATIBLE", "preflight", "inspection",
            "Read-only inspection failed; original files were retained", true);
    }
    for (auto finding : r.installedFindings) {
        if (finding.status == "SUPPORTED_WITH_RESTRICTIONS")
            finding.status = "READY_WITH_RESTRICTIONS";
        out.findings.push_back(std::move(finding));
    }
    return finish();
}
} // namespace mrr::launch
