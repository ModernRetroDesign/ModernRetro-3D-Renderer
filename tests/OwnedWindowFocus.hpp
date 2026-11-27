// SPDX-License-Identifier: MIT
#pragma once
#include <SDL3/SDL.h>
#include <chrono>
#include <utility>

namespace mrr::renderer_tests {
// Foreground input is an explicit precondition for actual UI routing tests.
// Ask through the ordinary SDL window API; never fabricate a focus event or
// change background-input/security policy. Failure remains a failed test.
template<class Present>
bool awaitOwnedWindowFocus(SDL_Window& window,Present&& present) {
    if(!SDL_RaiseWindow(&window))return false;
    const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(2);
    unsigned stable{};
    do {
        present();
        stable=(SDL_GetWindowFlags(&window)&SDL_WINDOW_INPUT_FOCUS)?stable+1:0;
        if(stable>=3)return true;
        SDL_Delay(8);
    }while(std::chrono::steady_clock::now()<deadline);
    return false;
}
}
