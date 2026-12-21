#include "game/game_controller.hpp"
#include "ai/search.hpp"
#include "ai/endgame.hpp"
#include <chrono>
#include <iostream>
#include <thread>

using namespace einstein;
#define REQUIRE(x) do { if (!(x)) { std::cerr << __LINE__ << " failed " #x "\n"; return 1; } } while(false)

int main() {
    GameController game;
    for (auto side:{FirstMoveChoice::HumanRed,FirstMoveChoice::HumanBlue}) {
        game.begin(side,AiLevel::Hard,true);
        const auto human=static_cast<int>(game.state().humanColor);
        const int ai=1-human;
        int layout[6];
        AiOpeningLayout(static_cast<Color>(ai),layout);
        for (int i=0;i<6;++i) {
            const auto p=preRegion[ai][i];
            REQUIRE(numberOf(game.state().board.at(p.x,p.y))==layout[i]);
        }
        REQUIRE(!game.swapPieces(preRegion[human][0],preRegion[ai][0]));
        REQUIRE(game.swapPieces(preRegion[human][0],preRegion[human][1]));
        REQUIRE(game.confirmLayout() && !game.confirmLayout());
        REQUIRE(game.roll(5) && !game.roll(1));
        REQUIRE(game.numbers()==std::vector<int>{5});
        REQUIRE(!game.playHuman({0,0,4,4}));
    }

    GameState state;
    state.phase=Phase::Playing;
    state.board.set(4,1,1);
    state.board.set(1,0,-2);
    state.dice=1;
    SearchStats stats;
    Move move{};
    REQUIRE(searchChooseMove(state.board,Color::Red,1,96,600,move,&stats));
    REQUIRE(stats.hasScore && stats.solved && stats.score==-1 && stats.score==duelOutcome(9,1,0));
    REQUIRE(move.x1==4 && move.y1==2);
    game.restore(state);
    REQUIRE(game.playHuman(move));
    REQUIRE(game.computerTurn() && !game.state().dice && game.moves().empty());
    REQUIRE(game.roll(4) && !game.playHuman(game.moves().front()));

    // 切局时即使新旧局面相同，旧任务也不能触发走棋。
    game.begin(FirstMoveChoice::HumanBlue,AiLevel::Hard,false);
    REQUIRE(game.roll(2) && game.startComputer() && !game.startComputer());
    auto old=game.state();
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    game.restore(old);
    REQUIRE(!game.pollComputer());
    state.board.clear();
    state.board.set(2,2,1);
    state.board.set(3,3,5);
    state.board.set(4,0,-2);
    state.dice=4;
    game.restore(state);
    REQUIRE(game.numbers()==(std::vector<int>{1,5}));
    auto capture=game.playHuman({2,2,3,3});
    REQUIRE(capture && capture->captured==5 && capture->dice==4);
    REQUIRE(game.numbers().empty());
    state.board.clear();
    state.board.set(3,3,1);
    state.board.set(1,2,-1);
    state.humanColor=Color::Blue;
    state.level=AiLevel::Hard;
    for (int i=0;i<8;++i) {
        game.restore(state);
        REQUIRE(game.startComputer());
        std::optional<PlayedMove> played;
        auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(3);
        while (!(played=game.pollComputer()) && std::chrono::steady_clock::now()<deadline)
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        REQUIRE(played && played->move.x1==4 && played->move.y1==4);
        REQUIRE(game.state().history.size()==1 && game.state().history[0].analysis.hasScore);
        REQUIRE(game.state().history[0].analysis.score==1);
        REQUIRE(game.state().winner==kRed && !game.active());
        REQUIRE(!game.pollComputer() && !game.roll(6) && game.moves().empty());
    }
    auto won=searchBeforeRoll(game.state().board,Color::Blue);
    REQUIRE(won.hasScore && won.solved && won.score==-1);
    const auto evaluation=searchBeforeRoll(old.board,old.turn);
    REQUIRE(evaluation.hasScore && evaluation.nodes>6 && evaluation.score>=-1 && evaluation.score<=1);
    std::atomic<bool> cancel{true};
    REQUIRE(searchBeforeRoll(old.board,old.turn,&cancel).stopped);
    REQUIRE(searchChooseMove(old.board,old.turn,old.dice,96,600,move,&stats,defaultEvaluation,&cancel));
    REQUIRE(stats.stopped && !stats.hasScore);
    std::cout << "Opening, forced score, move cache, stale job and worker reuse passed\n";
}
