#include "ui/new_game.hpp"
#include "ui/poster.hpp"

namespace einstein::ui {
namespace {
constexpr FirstMoveChoice sides[] = {FirstMoveChoice::HumanRed, FirstMoveChoice::HumanBlue,
                                     FirstMoveChoice::Random};
constexpr AiLevel levels[] = {AiLevel::Easy, AiLevel::Normal, AiLevel::Hard};
constexpr FormationMode modes[] = {FormationMode::Random, FormationMode::Manual};

// 横排按钮仅轻微放大，避免悬停时遮住相邻选项。
Button option(float x, float y, float width, const char* text) {
    Button button{{x, y, width, 60}, text};
    button.angle = -2;
    button.hoverOffset = 0;
    button.hoverScale = 1.04f;
    return button;
}
} // namespace

NewGameMenu::NewGameMenu(const Resources& resources) : hasChinese_(resources.hasChinese()) {
    const bool cn = hasChinese_;
    sideButtons_ = {
        option(90, 302, 156, cn ? "红方" : "RED"),
        option(266, 302, 156, cn ? "蓝方" : "BLUE"),
        option(442, 302, 156, cn ? "随机" : "RANDOM")
    };
    difficultyButtons_ = {
        option(90, 448, 156, cn ? "简单" : "EASY"),
        option(266, 448, 156, cn ? "普通" : "NORMAL"),
        option(442, 448, 156, cn ? "困难" : "HARD")
    };
    formationButtons_ = {
        option(90, 594, 244, cn ? "随机布阵" : "RANDOM"),
        option(354, 594, 244, cn ? "手动布阵" : "MANUAL")
    };
    backButton_ = option(90, 765, 156, cn ? "返回" : "BACK");
    startButton_ = option(266, 765, 332, cn ? "开始对局" : "START GAME");
    startButton_.selected = true;
    syncSelection();
}

void NewGameMenu::syncSelection() {
    for (std::size_t i = 0; i < sideButtons_.size(); ++i)
        sideButtons_[i].selected = config_.side == sides[i];
    for (std::size_t i = 0; i < difficultyButtons_.size(); ++i)
        difficultyButtons_[i].selected = config_.difficulty == levels[i];
    for (std::size_t i = 0; i < formationButtons_.size(); ++i)
        formationButtons_[i].selected = config_.formation == modes[i];
    startButton_.text = config_.formation == FormationMode::Manual
        ? (hasChinese_ ? "进入布阵" : "SET UP BOARD")
        : (hasChinese_ ? "开始对局" : "START GAME");
}

Screen NewGameMenu::update(const Layout& layout, float dt) {
    bool hover = false;
    auto click = [&](Button& button) {
        const bool pressed = button.update(layout, dt);
        hover |= button.hovered;
        return pressed;
    };
    for (std::size_t i = 0; i < sideButtons_.size(); ++i)
        if (click(sideButtons_[i])) config_.side = sides[i];
    for (std::size_t i = 0; i < difficultyButtons_.size(); ++i)
        if (click(difficultyButtons_[i])) config_.difficulty = levels[i];
    for (std::size_t i = 0; i < formationButtons_.size(); ++i)
        if (click(formationButtons_[i])) config_.formation = modes[i];
    syncSelection();

    const bool back = click(backButton_);
    const bool start = click(startButton_);
    SetMouseCursor(hover ? MOUSE_CURSOR_POINTING_HAND : MOUSE_CURSOR_DEFAULT);
    if (back) return Screen::MainMenu;
    if (start) return config_.formation == FormationMode::Manual ? Screen::Formation : Screen::Playing;
    return Screen::NewGame;
}

void NewGameMenu::draw(const Layout& l, const Resources& resources) const {
    drawPoster(l,resources,1);
    drawLabels(l,resources);
}

void NewGameMenu::drawLabels(const Layout& l,const Resources& resources) const {
    auto text = [&](const char* s, float x, float y, float size, ::Color color) {
        if (resources.lettering(s,l.position(x,y),l.size(size),l.size(480),-2)) return;
        DrawTextEx(resources.font(), s, l.position(x,y), l.size(size), l.size(2), color);
    };
    const bool cn = hasChinese_;
    DrawTextEx(resources.latin(),"NEW GAME",l.position(92,34),l.size(32),l.size(2),theme::AccentHover);
    text(cn ? "对局设置" : "MATCH SETUP", 86, 79, 86, theme::TextPrimary);
    DrawRectangleRec(l.rect(90, 191, 508, 4), theme::Accent);
    auto section = [&](const char* number,const char* label,float y) {
        DrawTextEx(resources.digits(),number,l.position(90,y-6),l.size(47),l.size(1),theme::AccentHover);
        text(label,148,y,36,theme::TextPrimary);
    };
    section("01", cn ? "选择阵营" : "SIDE", 246);
    text(cn ? "红方先手" : "RED MOVES FIRST",390,257,21,theme::TextSecondary);
    section("02",cn ? "电脑难度" : "AI LEVEL",392);
    section("03",cn ? "布阵方式" : "FORMATION",538);
    for (const auto& b : sideButtons_) b.draw(l,resources);
    for (const auto& b : difficultyButtons_) b.draw(l,resources);
    for (const auto& b : formationButtons_) b.draw(l,resources);
    DrawRectangleRec(l.rect(90,709,508,2),theme::BackgroundLight);
    backButton_.draw(l,resources);
    startButton_.draw(l,resources);
}
} // namespace einstein::ui
