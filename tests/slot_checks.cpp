#include "game/slots.hpp"
#include "core/board.hpp"
#include <fstream>
#include <iostream>
#include <random>

using namespace einstein;
namespace fs = std::filesystem;
#define CHECK_SLOT(x) do { if (!(x)) { std::cerr << "Failed: " #x << '\n'; return 1; } } while(false)

int main() {
    const auto folder = fs::temp_directory_path() / ("ewn-slots-" + std::to_string(std::random_device{}()));
    CHECK_SLOT(fs::create_directory(folder));
    const auto file = folder / "slot-1.ewn";
    CHECK_SLOT(readSlot(file).status == SlotStatus::Empty);
    GameState state;
    state.phase = Phase::Playing;
    state.board = makeRandomBoard();
    state.level = AiLevel::Hard;
    state.turn = state.humanColor = Color::Blue;
    for (int d=0;d<=6;++d) {
        state.dice = d;
        CHECK_SLOT(writeSlot(file,state));
        const auto restored = readSlot(file);
        CHECK_SLOT(restored.status == SlotStatus::Valid);
        CHECK_SLOT(restored.game.dice == d && restored.game.level == state.level);
        CHECK_SLOT(restored.game.turn == state.turn && restored.game.humanColor == state.humanColor);
        for (int x=0;x<5;++x) for (int y=0;y<5;++y)
            CHECK_SLOT(restored.game.board.at(x,y) == state.board.at(x,y));
    }
    for(int version:{1,2}) {
        std::ofstream old(file);
        old<<"EINSTEIN "<<version<<"\nphase PLAYING\nturn RED\nhuman RED\ndice 4\n";
        if(version==2) old<<"level HARD\n";
        old<<"board\n1 0 0 0 0\n0 0 0 0 0\n0 0 0 0 0\n0 0 0 0 0\n0 0 0 0 -1\nEND\n";
        old.close();
        auto legacy=readSlot(file);
        CHECK_SLOT(legacy.status==SlotStatus::Valid && legacy.game.dice==4 && legacy.game.history.empty());
    }
    CHECK_SLOT(writeSlot(file,state));
    state.dice = 7;
    CHECK_SLOT(!writeSlot(file,state));
    CHECK_SLOT(readSlot(file).game.dice == 6);
    std::ofstream(file) << "EINSTEIN 2\nphase PLAYING\n";
    CHECK_SLOT(readSlot(file).status == SlotStatus::Invalid);
    GameState layout;
    layout.board=makeRandomBoard();
    CHECK_SLOT(writeCheckpoint(file,layout));
    GameState formation;
    CHECK_SLOT(loadCheckpoint(file,formation) && formation.phase==Phase::Layout);
    layout.board.set(0,0,0);
    CHECK_SLOT(!writeCheckpoint(file,layout) && loadCheckpoint(file,formation));
    GameState replay;
    replay.phase=Phase::Playing;
    replay.turn=Color::Blue;
    replay.dice=6;
    replay.board.set(2,2,3);
    replay.board.set(4,4,-1);
    replay.history.push_back({{1,1,2,2},3,5,4});
    CHECK_SLOT(writeSlot(file,replay));
    GameState recovered;
    CHECK_SLOT(loadCheckpoint(file,recovered) && recovered.history.size()==1 && recovered.dice==6);
    CHECK_SLOT(boardAt(recovered,0).at(2,2)==5 && boardAt(recovered,0).at(1,1)==3);
    replay.history[0].dice=5;
    CHECK_SLOT(!writeCheckpoint(file,replay) && readSlot(file).game.history.front().dice==4);
    replay.history[0].dice=4;
    replay.history.push_back({{4,4,3,3},-1,0,6});
    replay.history.back().analysis.hasScore=true;
    replay.history.back().analysis.score=.375;
    replay.board.set(4,4,0); replay.board.set(3,3,-1);
    replay.history.push_back({{2,2,3,3},3,-1,3});
    replay.board.set(2,2,0); replay.board.set(3,3,3);
    replay.phase=Phase::Over; replay.turn=Color::Red; replay.dice=3;
    CHECK_SLOT(writeCheckpoint(file,replay) && loadCheckpoint(file,recovered));
    CHECK_SLOT(recovered.winner==kRed && recovered.history[1].analysis.score==.375);
    CHECK_SLOT(boardAt(recovered,1).at(4,4)==-1 && boardAt(recovered,2).at(3,3)==-1);
    CHECK_SLOT(readSlot(file).status==SlotStatus::Invalid);
    fs::remove(file);
    fs::remove(folder);
}
