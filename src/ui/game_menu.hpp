#pragma once
#include "ui/transition.hpp"
#include "game/slots.hpp"
#include "ui/board_view.hpp"
#include <array>

namespace einstein::ui {
// 暂停、帮助和存档共用导航，返回时回到进入该页面的位置。
class GameMenu {
public:
    GameMenu(bool chinese, std::filesystem::path folder);
    void open(Screen page, Screen origin);
    Screen update(const Layout& layout, float dt, BoardView& board);
    void draw(const Layout& layout, const Resources& resources, const PageTransition& transition={}) const;

private:
    bool cn_;
    std::filesystem::path folder_;
    Screen page_ = Screen::Paused;
    Screen origin_ = Screen::MainMenu;
    std::array<Button,5> pause_;
    std::array<Button,3> actions_;
    std::array<Slot,3> slots_;
    Button back_, confirm_, example_;
    bool diagram_=false;
    int pending_ = -1;
    const char* message_ = "";
    std::filesystem::path path(int i) const;
    Screen select(int i, BoardView& board, bool confirmed);
};
}
