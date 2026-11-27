// SPDX-License-Identifier: MIT
#pragma once
#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include "ApplicationUi.hpp"
namespace mrr {
// Main-thread UI only. Content scale reflects the user's display setting;
// resolution alone cannot identify the expected size of authoring controls.
inline float authoringUiScale() {
    if(ui::applicationUiEnabled())return ui::applicationUiScale();
    auto* window=SDL_GetKeyboardFocus();
    const float scale=window?SDL_GetWindowDisplayScale(window):
        SDL_GetDisplayContentScale(SDL_GetPrimaryDisplay());
    return std::isfinite(scale)&&scale>0?std::clamp(scale,1.F,4.F):1.F;
}
inline float authoringUiFontScale(){return ui::applicationUiEnabled()?1.F:authoringUiScale();}
}
