#include "core/rules.hpp"
namespace einstein {
    bool onGoal(const Board& b,Color c) {
        int ci=static_cast<int>(c);
        return colorOf(b.at(Goal[ci].x,Goal[ci].y))==c;
    }

    bool winAfterMove(const Board& b,Color mover) {
        if(onGoal(b,mover)) return true;
        int mi=static_cast<int>(mover);
        if(countPieces(b,static_cast<Color>(1-mi))==0) return true;//Red=0,Blue=1
        return false;
    }

    int winner(const Board& b) {
        if(winAfterMove(b,Color::Red)) return kRed;
        if(winAfterMove(b,Color::Blue)) return kBlue;
        return -1;
    }
}