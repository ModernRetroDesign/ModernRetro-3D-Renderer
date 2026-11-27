// SPDX-License-Identifier: MIT
// Ordinary private retail inputs/cards only. No state API or emulator memory writes.
#include "AresAdapter.hpp"
#include <ModernRetro3dRenderer/RemasterProject.hpp>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>

int main(int argc, char **argv) {
    try {
        using namespace mrr;
        auto need = [](bool ok, std::string_view why) {
            if (!ok)
                throw std::runtime_error(std::string(why));
        };
        auto ok = [&](EmulatorResult<> r, std::string_view why) { need(r == EmulatorResult<>{}, why); };
        need(argc == 2, "Expected a private recipe path");
        const auto recipe = nlohmann::json::parse(project::readFile(std::filesystem::u8path(argv[1]), 65536));
        auto path = [&](const char *k) { return std::filesystem::u8path(recipe.at(k).get<std::string>()); };
        const auto output = path("output");
        need(!std::filesystem::exists(output), "New private output directory required");
        std::filesystem::create_directories(output);
        AresAdapter core;
        ok(core.initialize(), "Initialize");
        need(core.selectSystem("ps1"), "Pinned PS1 required");
        need(core.configureFirmware(path("firmware")), "Private firmware");
        core.configureSaveRoot(path("saves"));
        ok(core.loadRom(path("media")), core.loadDiagnostic());
        need(core.cartridge()->sha256 == recipe.at("sha256").get<std::string>(),
             "Exact content identity mismatch");
        need(core.graphicsCapture(recipe.value("capture", false)), "Capture selection");
        nlohmann::json cards = nlohmann::json::array();
        for (const auto &d : core.progressDevices())
            cards.push_back(
                {{"device", d.device},
                 {"existed", std::filesystem::exists(d.path)},
                 {"initialFileSha256", std::filesystem::exists(d.path)
                                           ? nlohmann::json(project::fileSha256(d.path, 132 * 1024))
                                           : nlohmann::json(nullptr)}});
        unsigned steps{}, stage{};
        nlohmann::json checkpoints = nlohmann::json::array();
        for (const auto &phase : recipe.at("inputs")) {
            const unsigned frames = phase.at("frames");
            need(frames && frames <= 20000, "Bounded normal input sequence");
            InputState in;
            const auto buttons = phase.value("input", nlohmann::json::object());
            in.start = buttons.value("start", false);
            in.select = buttons.value("select", false);
            in.primary = buttons.value("primary", false);
            in.secondary = buttons.value("secondary", false);
            in.up = buttons.value("up", false);
            in.down = buttons.value("down", false);
            in.left = buttons.value("left", false);
            in.right = buttons.value("right", false);
            in.faceX = buttons.value("faceX", false);
            in.faceY = buttons.value("faceY", false);
            ok(core.setInput(in), "Input");
            for (unsigned n = 0; n < frames; ++n) {
                ok(core.stepFrame(), "Native step");
                ++steps;
            }
            const auto v = std::get<VideoFrame>(core.videoFrame());
            const auto image = output / (std::to_string(++stage) + ".native.ppm");
            std::ofstream f(image, std::ios::binary);
            f << "P6\n" << v.width << ' ' << v.height << "\n255\n";
            for (size_t n = 0; n + 3 < v.rgba8.size(); n += 4)
                for (unsigned c = 0; c < 3; ++c)
                    f.put(char(std::to_integer<unsigned>(v.rgba8[n + c])));
            need(bool(f), "Image write");
            checkpoints.push_back({{"stage", stage},
                                   {"steps", steps},
                                   {"label", phase.value("label", "")},
                                   {"width", v.width},
                                   {"height", v.height},
                                   {"frame", v.frame},
                                   {"boundary", unsigned(v.boundary)}});
        }
        ok(core.pause(), "Pause");
        const auto flush = core.flushSaveData();
        nlohmann::json result = {
            {"format", "mrr-m265-retail-card-attempt"},
            {"sha256", core.cartridge()->sha256},
            {"capture", recipe.value("capture", false)},
            {"nativeStateCalls", 0},
            {"steps", steps},
            {"flushSucceeded", flush == EmulatorResult<>{}},
            {"checkpoints", checkpoints},
            {"cards", cards},
            {"gameProgressRestoration", "UNVERIFIED_REQUIRES_ACTUAL_GAME_SAVE_AND_FRESH_GAME_LOAD"}};
        unsigned i{};
        for (const auto &d : core.progressDevices()) {
            const auto digest = std::filesystem::exists(d.path)
                                    ? nlohmann::json(project::fileSha256(d.path, 132 * 1024))
                                    : nlohmann::json(nullptr);
            result["cards"][i]["finalFileSha256"] = digest;
            if (!digest.is_null())
                std::filesystem::copy_file(d.path, output / d.device, std::filesystem::copy_options::none);
            ++i;
        }
        project::atomicJson(output, "result.private.json", result);
        ok(flush, core.saveDiagnostic());
        ok(core.unloadGame(), "Normal shutdown");
        std::cout << "Private retail card attempt retained; gameplay acceptance requires image review\n";
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
