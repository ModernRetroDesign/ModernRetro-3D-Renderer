#pragma once

#include <filesystem>

namespace mrr {
class IRenderer;
void testProfileGpu(IRenderer& renderer, const std::filesystem::path& profileRoot);
void testCharacterGpu(IRenderer& renderer, const std::filesystem::path& profileRoot);
}
