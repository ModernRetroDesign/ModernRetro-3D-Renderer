// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/ArtBatch.hpp>
#include <fstream>
#include <iostream>
int main(int argc, char **argv) {
    try {
        if (argc != 4) {
            std::cerr << "Usage: mrr_art_batch SOURCE_ROOT JOB.json NEW_GENERATED_ROOT\n";
            return 2;
        }
        std::ifstream file(argv[2], std::ios::binary | std::ios::ate);
        if (!file || file.tellg() < 0 || file.tellg() > 256 * 1024)
            throw std::runtime_error("Job file missing or exceeds 256 KiB");
        std::string job(std::size_t(file.tellg()), '\0');
        file.seekg(0);
        if (!file.read(job.data(), std::streamsize(job.size())))
            throw std::runtime_error("Job read failed");
        auto assets = mrr::art::loadBatch(argv[1], job);
        auto result = mrr::art::processBatch(argv[3], assets);
        std::cout << result.manifest << '\n';
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
