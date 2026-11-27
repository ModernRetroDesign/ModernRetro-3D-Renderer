// SPDX-License-Identifier: MIT
#pragma once
namespace mrr::ui {
// Application navigation only. Never changes a core's execution or state.
struct InputOwnership {
    bool menu{}, awaitNeutral{};
    void open() noexcept {menu=true;awaitNeutral=false;}
    void resume() noexcept {menu=false;awaitNeutral=true;}
    void neutral(bool released) noexcept {if(!menu&&released)awaitNeutral=false;}
    bool blocksGame()const noexcept{return menu||awaitNeutral;}
};
}
