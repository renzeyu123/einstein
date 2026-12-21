#pragma once
#include "game/state.hpp"
#include "game/ai_worker.hpp"
#include "ui/button.hpp"
#include "ui/transition.hpp"
#include <array>
#include <filesystem>

namespace einstein::ui {
std::string describeMove(const PlayedMove& step);

class Review {
public:
    explicit Review(bool cn);
    void open(const GameState& game);
    // 始终使用玩家视角，避免逐手翻转。
    std::optional<double> playerWinRate() const;
    int ply() const { return ply_; }
    bool update(const Layout&,float);
    void draw(const Layout&,const Resources&,const PageTransition& = {}) const;
private:
    bool cn_;
    GameState game_;
    AiWorker analyst_;
    std::vector<std::optional<SearchStats>> scores_;
    Color nextSide() const;
    void syncNavigation();
    int ply_=0;
    std::array<Button,5> nav_;
};

class Editor {
public:
    enum Action { Stay, Start, Back };
    Editor(bool cn,std::filesystem::path file);
    Action update(const Layout&,float);
    void draw(const Layout&,const Resources&,const PageTransition& = {}) const;
    const GameState& position() const { return draft_; }
private:
    bool cn_;
    std::filesystem::path file_;
    GameState draft_;
    int brush_=1;
    const char* message_="";
    std::array<Button,9> buttons_;
};
}
