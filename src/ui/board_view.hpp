#pragma once
#include "ui/transition.hpp"
#include "ui/new_game.hpp"
#include "ui/board_scene.hpp"
#include "game/game_controller.hpp"
#include <string>

namespace einstein::ui {
class BoardView {
public:
    explicit BoardView(const Resources& resources);
    void begin(const NewGameConfig& config);
    const GameState& state() const { return controller_.state(); }
    void restore(const GameState& saved);
    void practiceFrom(const GameState& saved);
    bool showingResult() const { return resultOpen_ && !scene_.moving(); }
    std::uint64_t revision() const { return controller_.revision(); }
    bool active() const { return controller_.active(); }
    Screen update(const Layout& layout, float dt);
    void draw(const Layout& layout, const Resources& resources, const PageTransition& transition={}) const;

private:
    GameController controller_;
    std::optional<GameState> practice_;
    void resetView();
    BoardScene scene_;
    Pos hover_{-1,-1};
    Pos selected_{-1,-1};
    bool cn_;
    Button action_, back_, replay_, inspect_;
    bool resultOpen_ = false;
    FormationMode formation_ = FormationMode::Random;
    const char* winReason() const;
    void drawResult(const Layout& layout,const Resources& resources,const PageTransition& transition) const;
    std::string lastMove_;
    const char* hint_ = "";
    float rollProgress_ = 1;
    void rollDie();
    double showMoveAt_ = 0;
    void clickSquare(Pos square);
    void showMove(const PlayedMove& played);
    void updateComputer();
};
} // namespace einstein::ui
