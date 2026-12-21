#pragma once
#include "core/board.hpp"
#include <vector>

namespace einstein {

    //本回合能动的棋子编号
    std::vector<int> allowedNumbers(const Board& b,Color c,int dice);

    //返回所有合法走法
    std::vector<Move> legalMoves(const Board& b,Color c,int dice);
    bool isLegalMove(const Board& b,Color c,int dice,const Move& m);
    
    //执行走子
    Board applyMove(const Board& b,const Move& m);
}