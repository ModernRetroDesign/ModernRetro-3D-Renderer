// SPDX-License-Identifier: MIT
#include "AresAdapter.hpp"
#include "ControllerRouter.hpp"
#include "GameProgressWorkspace.hpp"
#include <ModernRetro3dRenderer/LaunchPreflight.hpp>
#include <ModernRetro3dRenderer/Performance.hpp>
#include <fstream>
#include <imgui.h>
#include <iostream>

// Local measurements of the production host APIs, never an emulator benchmark
// or a substitute for the separate original-game continuation acceptance.
int main(int argc, char **argv) {
    using namespace mrr;
    try {
        if (argc != 3)
            return 2;
        const auto root =
            std::filesystem::absolute(argv[1]) /
            ("progress-costs-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        std::filesystem::create_directories(root);
        PerformanceHistory history;
        auto measure = [&](std::string_view stage, auto &&f) {
            const auto start = std::chrono::steady_clock::now();
            f();
            history.add(
                stage,
                std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
        };
        auto need = [](bool b) {
            if (!b)
                throw std::runtime_error("Progress measurement check failed");
        };
        auto ok = [&](EmulatorResult<> r) { need(std::holds_alternative<std::monostate>(r)); };
        for (const auto size : {8192U, 131072U}) {
            const auto suffix = std::to_string(size);
            std::unique_ptr<PrivateSaveStore> store;
            measure("store-init-" + suffix, [&] {
                store = std::make_unique<PrivateSaveStore>(root / "synthetic", "ares", "snes",
                                                           std::string(64, size == 8192 ? 'a' : 'b'),
                                                           "save.ram", size);
            });
            std::vector<std::uint8_t> bytes(size, 0x26);
            for (unsigned i = 0; i < 8; ++i) {
                bytes[0] = std::uint8_t(i);
                measure("durable-write-" + suffix, [&] { store->commit(bytes); });
            }
            const auto before = std::filesystem::last_write_time(store->metadata().path);
            for (unsigned i = 0; i < 32; ++i)
                measure("unchanged-checkpoint-" + suffix, [&] { store->commit(bytes); });
            need(before == std::filesystem::last_write_time(store->metadata().path));
            measure("backup-" + suffix, [&] { need(!store->backup().empty()); });
        }
        AresAdapter core;
        need(core.selectSystem("ps1"));
        core.configureSaveRoot(root / "native");
        ok(core.initialize());
        measure("native-two-card-initialization", [&] { ok(core.loadRom(argv[2])); });
        for (unsigned i = 0; i < 120; ++i)
            ok(core.stepFrame());
        ok(core.pause());
        for (unsigned i = 0; i < 12; ++i)
            measure("native-two-card-checkpoint", [&] { ok(core.flushSaveData()); });
        measure("native-card-backup",
                [&] { need(std::holds_alternative<std::string>(core.backupProgressDevice("card-1.mcd"))); });
        GameProgressWorkspace ui;
        ui.visible = true;
        ui.bind(&core, root / "native");
        ui.update();
        ImGui::CreateContext();
        auto &io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.DisplaySize = {1100, 900};
        io.DeltaTime = 1.F / 60;
        unsigned char *pixels{};
        int w{}, h{};
        io.Fonts->GetTexDataAsRGBA32(&pixels, &w, &h);
        for (unsigned i = 0; i < 100; ++i)
            measure("cached-save-window-cpu", [&] {
                ImGui::NewFrame();
                ui.draw();
                ImGui::Render();
            });
        ImGui::DestroyContext();
        ui.bind(nullptr);
        ok(core.unloadGame());
        measure("native-existing-two-card-load", [&] { ok(core.loadRom(argv[2])); });
        ok(core.unloadGame());
        need(SDL_Init(SDL_INIT_GAMEPAD | SDL_INIT_EVENTS));
        {
            input::Router router(root / "controllers");
            router.context("n64", std::string(64, 'c'));
            auto events = [&] {
                SDL_Event e;
                while (SDL_PollEvent(&e))
                    router.event(e, true);
            };
            for (unsigned i = 0; i < 4; ++i) {
                SDL_VirtualJoystickDesc d{};
                SDL_INIT_INTERFACE(&d);
                d.type = SDL_JOYSTICK_TYPE_GAMEPAD;
                d.naxes = SDL_GAMEPAD_AXIS_COUNT;
                d.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
                d.vendor_id = 0x1209;
                d.product_id = Uint16(260 + i);
                d.name = "MRR performance virtual device";
                SDL_JoystickID id{};
                measure("sdl-hotplug-add-and-events", [&] {
                    id = SDL_AttachVirtualJoystick(&d);
                    need(id != 0);
                    events();
                });
                need(router.devices().size() == 1);
                auto p = router.preferences();
                p.players[0].keyboard = false;
                p.players[0].device = router.devices()[0].id;
                router.apply(p);
                router.confirmDevice(id);
                for (unsigned j = 0; j < 100; ++j)
                    measure("sdl-poll-and-cached-map", [&] { (void)router.sample(true); });
                measure("sdl-hotplug-remove-and-events", [&] {
                    need(SDL_DetachVirtualJoystick(id));
                    events();
                });
                need(router.devices().empty());
            }
            const auto profile = input::defaults("n64");
            input::Gamepad pad;
            pad.connected = true;
            pad.axes[0] = .5F;
            InputState last;
            for (unsigned i = 0; i < 100; ++i)
                measure("mapping-100-evaluations", [&] {
                    for (unsigned j = 0; j < 100; ++j)
                        last = input::evaluate(profile, {}, pad, false, true);
                });
            need(last.analogX > 0);
        }
        SDL_Quit();
        CartridgeBackend backend{
            "ares",
            "ares",
            AresAdapter::version(),
            AresAdapter::availableSystems(),
            CartridgeFormat::psxExecutable,
            +[]() -> std::unique_ptr<ICartridgeBackend> { return std::make_unique<AresAdapter>(); }};
        launch::Request request;
        request.content = argv[2];
        request.backend = "ares";
        request.system = "ps1";
        request.saveRoot = root / "native";
        for (unsigned i = 0; i < 8; ++i)
            measure("launch-preflight-owned-exe",
                    [&] { need(launch::preflight(request, {&backend, 1}).ok()); });
        project::Json report{
            {"format", "mrr-m26-progress-costs"},
            {"version", 1},
            {"unchangedWritesSkipped", true},
            {"nativeStateCalls", 0},
            {"milliseconds", project::Json::object()},
            {"limits", "Local warm-cache samples; host synthetic writes and owned PS1 card resources. Cached "
                       "UI CPU construction excludes GPU, OS scheduling and human interaction latency. "
                       "Virtual devices only; no whole-game performance certificate."}};
        for (const auto &name : history.names()) {
            const auto s = history.statistics(name);
            report["milliseconds"][name] = {
                {"count", s.count}, {"mean", s.mean}, {"p95", s.p95}, {"maximum", s.maximum}};
        }
        const auto memory = processMemoryStatistics();
        report["processMemory"] = {{"available", memory.available},
                                   {"workingSet", memory.workingSet},
                                   {"privateCommit", memory.privateCommit},
                                   {"peakWorkingSet", memory.peakWorkingSet}};
        history.exportJson(root / "history.private.json", "local-host-progress");
        std::ofstream out(root / "costs.private.json");
        out << report.dump(2) << '\n';
        need(out.good());
        std::cout << report.dump() << '\n';
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
