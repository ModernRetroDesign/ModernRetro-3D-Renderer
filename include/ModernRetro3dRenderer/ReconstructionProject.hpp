// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/ProceduralReconstruction.hpp>
#include <ModernRetro3dRenderer/SpriteBaker.hpp>

namespace mrr::reconstruction {
struct Project {
    analysis::Context context;
    AssetLibrary library;
    SignatureDatabase signatures;
    ReviewLedger review;
    RulePack rules;
};
std::string serializeProject(const Project &);
Project parseProject(std::string_view, const analysis::Context &expected, const std::filesystem::path &assetRoot);
} // namespace mrr::reconstruction
