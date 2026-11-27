// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/Display.hpp>
#include <nlohmann/json_fwd.hpp>
namespace mrr {
void to_json(nlohmann::json &,const DisplaySettings &);
void from_json(const nlohmann::json &,DisplaySettings &);
}
