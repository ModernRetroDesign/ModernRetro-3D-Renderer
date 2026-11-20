#pragma once
#include <ModernRetro3dRenderer/Renderer.hpp>
struct SDL_Window;
namespace mrr {
int runGraphicsDemo(IRenderer &, SDL_Window &, bool smoke);
}
