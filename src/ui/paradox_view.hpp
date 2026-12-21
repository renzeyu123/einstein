#pragma once
#include "game/paradox.hpp"
#include "ui/board_art.hpp"
#include "ui/button.hpp"
#include <string>

namespace einstein::ui {
class ParadoxView {
public:
    explicit ParadoxView(std::filesystem::path file);
    void open();
    int musicBoss() const;
    bool update(const Layout&,float);
    void draw(const Layout&,const Resources&) const;
private:
    enum class Page { Intro, Confirm, Run, Inventory, Rules, Pieces, Routes, Rival, Rewind };
    int route_=0;
    Page page_=Page::Intro;
    std::filesystem::path file_;
    paradox::Run run_;
    BoardArt art_;
    bool resume_=false,saveFailed_=false;
    float age_=0,roll_=0;
    int selected_=-1,pressed_=-1,hover_=-1,sale_=-1;
    int swapFirst_=-1;
    int lifted() const { return swapFirst_>=0?swapFirst_:selected_; }
    paradox::Move exchange_{};
    int shelfSlot_=0,source_=-1;
    std::array<std::string,9> pieceLabels_;
    float bossLeft_=0,clearLeft_=0;
    void revealButtons();
    Vector2 start_{};
    bool dragging_=false;
    int retreatFrom_=0;
    bool retreatDragged_=false;
    struct Capture {
        paradox::Move move{};
        int victim=0;
        ::Color tint{};
        bool dragged=false;
    } capture_;
    struct Tally {
        bool active=false,overkill=false;
        float start=0,bank=0,end=0;
        int destination=0;
        static constexpr float interval=.285f;
    } tally_;
    struct ShopEffect {
        paradox::Action action=paradox::Action::Open;
        float end=0;
        int origin=-1, target=-1, coins=0;
        const char* label="";
    } shop_;
    void resultCue();
    std::string message_;
    std::array<Button,16> buttons_{};
    void configure();
    bool activate(int);
    void commit(paradox::Action,int arg=0);
    Camera3D camera(const Layout&) const;
    int pick(const Layout&,Vector2) const;
    void board(const Layout&,const Resources&) const;
};
}
