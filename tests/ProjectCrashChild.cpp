// SPDX-License-Identifier: MIT
// Disposable process-termination probe. No failure injection in production APIs.
#include <ModernRetro3dRenderer/RemasterPackage.hpp>
#include <fstream>
#include <iostream>
#include <thread>
using namespace mrr::project;
int main(int argc, char **argv) {
    try {
        if (argc != 5)
            return 2;
        Path root = argv[1];
        std::string mode = argv[2], phase = argv[3];
        Path ready = argv[4];
        Operation op;
        op.boundary = [&](std::string_view p) {
            if (p == phase) {
                std::ofstream signal(ready);
                signal << p;
                signal.close();
                for (;;)
                    std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }
        };
        if (mode == "save" || mode == "autosave" || mode == "asset") {
            auto s = Session::open(root);
            s->edit("Crash probe", [](Document &d) { d.name = "Terminated working revision"; });
            if (mode == "asset") {
                auto f = s->vault().put("Original interrupted asset", {}, op);
                s->edit("Asset", [&](Document &d) { d.files["art/probe.json"] = f; });
                s->save(op);
            } else if (mode == "autosave")
                s->autosave(op);
            else
                s->save(op);
        } else if (mode == "transaction") {
            Registry r(root);
            auto t = r.stage({PackageAction::enabled, {}, "crash-project", {}, false}, op);
            r.commit(*t, op);
            r.acknowledge(*t, t->proposed().installed.at("crash-project").package.project.target, op);
            r.cleanup(*t, op);
        } else if (mode == "install" || mode == "upgrade" || mode == "uninstall" || mode == "activation") {
            Registry r(root);
            if (mode == "install")
                r.install(root.parent_path() / "package", true, op);
            else if (mode == "upgrade")
                r.upgrade(root.parent_path() / "update", op);
            else if (mode == "uninstall")
                r.uninstall("crash-project", op);
            else
                r.activeRoot(r.snapshot().installed.at("crash-project").package.project.target, op);
        } else
            return 2;
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
