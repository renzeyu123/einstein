#pragma once
#include "core/types.hpp"

namespace einstein {
// 红蓝独立筛选，保留独立配对验证中胜局较多的布局。
// 详见 tools/training.md。编码 643 展开为 6,2,5,1,4,3。
inline constexpr int kOpeningCodeRed = 643;  // 红方候选 83 在复测中 1218:1254
inline constexpr int kOpeningCodeBlue = 643; // 蓝方候选 612 在复测中 1037:1047

inline void openingLayout(Color c, int layout[6]) {
    decode_layout(c == Color::Red ? kOpeningCodeRed : kOpeningCodeBlue, layout);
}
}
