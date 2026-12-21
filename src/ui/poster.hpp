#pragma once
#include "ui/layout.hpp"
#include "ui/resources.hpp"

namespace einstein::ui {
enum class InkLayer { Portrait=1, Arm, Label, Paper, FlashLabel };
void beginInk(const Resources&,InkLayer);
class MainMenu;
class NewGameMenu;
void drawPosterField(const Layout&);
void drawPoster(const Layout&, const Resources&, float progress,float arrival=1);
void drawIntroDie(Vector2 center,float side,float spin);
void drawTurnDie(const Layout&,int value,float progress);
void drawRoll(const Layout&,float progress);
void drawDrop(const Layout&, const Resources&, const MainMenu&, const NewGameMenu&, float progress);
}
