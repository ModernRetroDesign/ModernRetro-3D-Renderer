#pragma once

#include <filesystem>
#include <string>

struct SDL_Window;
namespace mrr {
class IRenderer;
struct ConsoleRunOptions {
    std::filesystem::path rom;
    std::filesystem::path firmwareRoot;
    std::string gameProfile, backend, system, relayDemo, reconstructionSmoke;
    bool smoke{}, nesDemo{}, analysisSmoke{};
};
int runConsole(SDL_Window& window, IRenderer& renderer, const std::filesystem::path& profiles, const ConsoleRunOptions& options);
} // namespace mrr
