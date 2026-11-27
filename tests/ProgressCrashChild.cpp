// SPDX-License-Identifier: MIT
// Host storage fixture only: no emulator, cartridge or gameplay acceptance.
#include <ModernRetro3dRenderer/PersistentMedia.hpp>
#include <chrono>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <thread>

int main(int argc, char **argv) {
    try {
        if (argc != 3 && argc != 4)
            throw std::runtime_error("Expected owned root, mode/boundary, optional ready file");
        const auto root = std::filesystem::canonical(argv[1]);
        if (root.parent_path() != std::filesystem::canonical(std::filesystem::temp_directory_path()) ||
            !root.filename().string().starts_with("mrr-owned-progress-crash-"))
            throw std::runtime_error("Only isolated owned temporary roots are accepted");
        mrr::PrivateSaveStore store(root, "sameboy", "gameboy", std::string(64, 'a'), "battery.sav", 8192);
        const std::string mode(argv[2]);
        if (mode == "seed") {
            store.commit(std::vector<std::uint8_t>(8192, 0x31));
            return 0;
        }
        if (mode == "verify-old" || mode == "verify-new") {
            const auto data = store.read();
            if (!data || *data != std::vector<std::uint8_t>(8192, mode == "verify-old" ? 0x31 : 0x32))
                throw std::runtime_error("Wrong private data after process death");
            return 0;
        }
        if (argc != 4)
            throw std::runtime_error("Missing owned ready path");
        const auto ready = root / "boundary.ready";
        if (std::filesystem::absolute(argv[3]).lexically_normal() != ready || std::filesystem::exists(ready))
            throw std::runtime_error("Invalid ready path");
        store.observeTransactions([&](std::string_view phase) {
            if (phase == mode) {
                {
                    std::ofstream signal(ready);
                    signal << phase;
                    signal.flush();
                    if (!signal)
                        throw std::runtime_error("Signal failed");
                }
                for (;;)
                    std::this_thread::sleep_for(std::chrono::milliseconds(25));
            }
        });
        store.commit(std::vector<std::uint8_t>(8192, 0x32));
        throw std::runtime_error("Requested boundary was not reached");
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
