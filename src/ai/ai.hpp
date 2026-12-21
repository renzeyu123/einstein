#pragma once
#include "core/board.hpp"
#include "core/moves.hpp"

namespace einstein {
    //三档难度
    enum class AiLevel {
        Easy, //随机+弱偏好
        Normal,//贪心一步
        Hard,//期望极大极小
    };

    struct AiConfig {
        AiLevel level=AiLevel::Normal;
        int searchdepth=3;//只有Hard模式才用
    };

    //给定局面，选走法，没有合法走法返回false
    bool AiChooseMove(const Board& b,Color c,int dice, const AiConfig& cfg,Move& out);

    // 给出本方推荐的开局布阵（按 ai/opening.hpp 的表）。
    void AiOpeningLayout(Color c, int layout[6]);
}