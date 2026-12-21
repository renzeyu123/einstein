#include "ai/endgame.hpp"
#include "ai/position.hpp"

namespace einstein {
int effectiveDepth(const Board& b,int baseDepth) {
    int total=countPieces(b,Color::Red)+countPieces(b,Color::Blue);
    if (total>kEndgameThreshold) return baseDepth;
    return std::max(baseDepth,kEndgameDepth+(kEndgameThreshold-total)/2);
}

// 单子对单子没有骰子分支，每手都严格减少到终点的曼哈顿距离。
int duelOutcome(int red,int blue,int side) {
    static thread_local signed char memo[25][25][2]{};
    auto& result=memo[red][blue][side];
    if (result) return result;
    int from=side ? blue : red;
    const auto& targets=engine::geometry.targets[side][from];
    for (int i=0; i<targets.count; ++i) {
        int to=targets.squares[i];
        if (to==(side ? red : blue) || to==(side ? 0 : 24) ||
            duelOutcome(side ? red : to,side ? to : blue,1-side)<0) {
            result=1;
            return result;
        }
    }
    result=-1;
    return result;
}
}
