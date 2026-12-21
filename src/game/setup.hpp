#pragma once
#include "game/state.hpp"

namespace einstein {

    enum class FirstMoveChoice {
        HumanRed,   // 玩家先手
        HumanBlue,  // 玩家后手
        Random,     // 随机选择先手
    };
    
    //开新局，返回开局状态
    GameState newGame(FirstMoveChoice choice);
}