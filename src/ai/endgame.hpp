#pragma once
#include "core/board.hpp"

namespace einstein {
inline constexpr int kEndgameThreshold=6;
inline constexpr int kEndgameDepth=5;
int effectiveDepth(const Board& b,int baseDepth);
int duelOutcome(int red,int blue,int side);
}
