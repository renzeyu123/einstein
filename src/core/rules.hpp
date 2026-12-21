#pragma once
#include "core/board.hpp"
namespace einstein {
    bool onGoal(const Board& b,Color c);
    bool winAfterMove(const Board& b,Color mover);
    int winner(const Board& b);    //返回kRed/kBlue/-1（未结束）
}
