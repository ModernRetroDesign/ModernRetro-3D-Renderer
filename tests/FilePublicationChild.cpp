// SPDX-License-Identifier: MIT
// Owned process-interruption/concurrent-process probe. No production test hooks.
#include <ModernRetro3dRenderer/FilePublication.hpp>
#include <chrono>
#include <fstream>
#include <iostream>
#include <thread>
namespace fs = std::filesystem;
void signal(const fs::path &p) {
    std::ofstream out(p);
    out << "ready";
    out.close();
    if (!out) throw std::runtime_error("signal failed");
}
int main(int argc, char **argv) {
    try {
        if (argc == 4 && std::string_view(argv[1]) == "publish") {
            mrr::files::publishNewFile(argv[2], argv[3]);
            return 0;
        }
        if (argc != 5) return 2;
        const fs::path root = argv[1], ready = argv[3], release = argv[4];
        const std::string mode = argv[2];
        const auto stage = root / "stage";
        const auto destination = root.parent_path() / "final";
        std::ofstream out(stage, std::ios::binary);
        out << std::string(1024 * 1024, 'p');
        out.close();
        if (!out) throw std::runtime_error("stage write failed");
        if (mode == "before" || mode == "race") signal(ready);
        if (mode == "race") {
            while (!fs::exists(release)) std::this_thread::sleep_for(std::chrono::milliseconds(1));
        } else if (mode == "before") {
            for (;;) std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
        mrr::files::publishNewFile(stage, destination);
        if (mode == "after") {
            signal(ready);
            for (;;) std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
        return 0;
    } catch (const mrr::files::PublicationError &e) {
        std::cerr << "publication-error " << e.code().category().name() << ':' << e.code().value()
                  << " committed=" << e.published() << '\n';
        return 1;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 2;
    }
}
