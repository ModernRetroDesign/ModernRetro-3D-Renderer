// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/NativeCompatibility.hpp>
#include <csignal>
#include <iostream>
namespace {
volatile std::sig_atomic_t stopped{};
void interrupt(int) {
    stopped = true;
}
} // namespace
int main(int argc, char **argv) {
    try {
        std::signal(SIGINT, interrupt);
        std::vector<std::string_view> args;
        for (int i = 1; i < argc; ++i)
            args.push_back(argv[i]);
        if (std::ranges::find(args, "--library") != args.end() || std::ranges::find(args, "--catalog") != args.end())
            return mrr::compatibility::runLibraryCommand(args, [] { return stopped != 0; });
        return mrr::compatibility::runCommand(mrr::compatibility::parseCommand(args), nullptr, nullptr, 0,
                                              [] { return stopped != 0; });
    } catch (const std::exception &error) {
        std::cerr << "Compatibility runner: " << error.what()
                  << "\nUsage: mrr_compatibility_runner --manifest FILE | --suite FILE --profiles ROOT --content-root "
                     "ROMS [--rom FILE] [--output ROOT] [--repeat N] [--baseline REPORT] [--preview-export] "
                     "[--observations] [--captures] [--confirm-local-data]\n";
        std::cerr << "Library: --library PATH --scan-only | --catalog FILE --run [--hashes SHA256,...] "
                     "[--systems IDS] [--max-games-per-system 5] [--timeout 90] [--resume]\n"
                     "Local BIOS: --firmware-root PATH. One-manifest authority analysis: --analyze-input "
                     "--confirm-local-data [--benchmark-analysis for frozen NES analysis timings].\n";
        return 2;
    }
}
