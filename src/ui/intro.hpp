#pragma once
#include "ui/board_art.hpp"
#include "ui/menu.hpp"
#include "ui/mouse.hpp"

namespace einstein::ui {
inline constexpr float introHold=.70f;
inline constexpr float introDuration=6.5f+introHold;
void drawIntro(const Layout&,const Resources&,const MainMenu&,const BoardArt&,float seconds);
bool playIntro(Layout&,const Resources&,const MainMenu&,MouseInput&);
}
