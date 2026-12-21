#include "game/game_controller.hpp"
#include "core/rules.hpp"
#include <algorithm>

namespace einstein {
void GameController::begin(FirstMoveChoice side,AiLevel level,bool manual) {
    GameState fresh=newGame(side);
    fresh.board=makeRandomBoard();
    fresh.level=level;
    fresh.phase=manual ? Phase::Layout : Phase::Playing;
    if (level==AiLevel::Hard) {
        const Color ai=fresh.humanColor==Color::Red ? Color::Blue : Color::Red;
        int layout[6];
        AiOpeningLayout(ai,layout);
        for (int i=0;i<6;++i) {
            const Pos p=preRegion[static_cast<int>(ai)][i];
            fresh.board.set(p.x,p.y,ai==Color::Red ? layout[i] : -layout[i]);
        }
    }
    restore(fresh);
}

void GameController::restore(const GameState& state) {
    worker_.cancel();
    searching_=false;
    game_=state;
    refresh();
}

void GameController::refresh() {
    ++revision_;
    moves_.clear();
    numbers_.clear();
    if (!active() || !game_.dice) return;
    moves_=legalMoves(game_.board,game_.turn,game_.dice);
    for (auto m:moves_) {
        const int n=numberOf(game_.board.at(m.x0,m.y0));
        if (std::find(numbers_.begin(),numbers_.end(),n)==numbers_.end()) numbers_.push_back(n);
    }
}

bool GameController::swapPieces(Pos a,Pos b) {
    if (game_.phase!=Phase::Layout) return false;
    const int first=game_.board.at(a.x,a.y), second=game_.board.at(b.x,b.y);
    if (colorOf(first)!=game_.humanColor || colorOf(second)!=game_.humanColor) return false;
    ++revision_;
    game_.board.set(a.x,a.y,second);
    game_.board.set(b.x,b.y,first);
    return true;
}

bool GameController::confirmLayout() {
    if (game_.phase!=Phase::Layout || !isValidPosition(game_.board)) return false;
    for (int side:{kRed,kBlue}) for (auto p:preRegion[side])
        if (colorOf(game_.board.at(p.x,p.y))!=static_cast<Color>(side)) return false;
    game_.phase=Phase::Playing;
    refresh();
    return true;
}

bool GameController::roll(int dice) {
    if (!active() || game_.dice || dice<1 || dice>6) return false;
    game_.dice=dice;
    refresh();
    return true;
}

bool GameController::legal(Move move) const {
    return std::any_of(moves_.begin(),moves_.end(),[move](Move m){
        return m.x0==move.x0 && m.y0==move.y0 && m.x1==move.x1 && m.y1==move.y1;
    });
}

PlayedMove GameController::apply(Move m,SearchStats stats) {
    PlayedMove played{m,game_.board.at(m.x0,m.y0),game_.board.at(m.x1,m.y1),game_.dice,stats};
    game_.history.push_back(played);
    game_.board=applyMove(game_.board,m);
    game_.winner=winner(game_.board);
    if (game_.winner!=-1) game_.phase=Phase::Over;
    else {
        game_.turn=game_.turn==Color::Red ? Color::Blue : Color::Red;
        game_.dice=0;
    }
    refresh();
    return played;
}

std::optional<PlayedMove> GameController::playHuman(Move move) {
    if (!active() || computerTurn() || !legal(move)) return std::nullopt;
    return apply(move);
}

bool GameController::startComputer() {
    if (!computerTurn() || searching_ || moves_.empty()) return false;
    worker_.submit(game_);
    searching_=true;
    return true;
}

std::optional<PlayedMove> GameController::pollComputer() {
    if (!computerTurn() || !searching_) return std::nullopt;
    auto result=worker_.poll();
    if (!result) return std::nullopt;
    searching_=false;
    return legal(result->move) ? apply(result->move,result->stats) : apply(moves_.front());
}
}
