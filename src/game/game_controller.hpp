#pragma once
#include "game/ai_worker.hpp"
#include "game/setup.hpp"
#include <vector>

namespace einstein {
// 只有控制器可以改变棋局。界面和拾取逻辑共享同一份合法走法。
class GameController {
public:
    std::uint64_t revision() const { return revision_; }
    const GameState& state() const { return game_; }
    const std::vector<Move>& moves() const { return moves_; }
    const std::vector<int>& numbers() const { return numbers_; }
    bool active() const { return game_.phase==Phase::Playing; }
    bool computerTurn() const { return active() && game_.turn!=game_.humanColor; }
    void begin(FirstMoveChoice side,AiLevel level,bool manual);
    void restore(const GameState& state);
    bool swapPieces(Pos a,Pos b);
    bool confirmLayout();
    bool roll(int dice);
    std::optional<PlayedMove> playHuman(Move move);
    bool startComputer();
    std::optional<PlayedMove> pollComputer();

private:
    GameState game_;
    std::uint64_t revision_=0;
    std::vector<Move> moves_;
    std::vector<int> numbers_;
    AiWorker worker_;
    bool searching_=false;
    void refresh();
    bool legal(Move move) const;
    PlayedMove apply(Move move, SearchStats stats={});
};
}
