#pragma once
#include "ai/position.hpp"

namespace einstein::engine {

// 简化竞速模型只考虑推进，真实吃子由外层搜索处理。
// 每个编号记录距离 0..4。最多 6*3 次非终局推进，第 19 次必到达。
struct RaceTable {
    struct Distribution {
        double mass[20]{};
        double mean = 0;
        int last = 0;
    };
    Distribution entries[15625]{};

    RaceTable() {
        for (int code=1; code<15625; ++code) {
            unsigned mask=0;
            for (int i=0; i<6; ++i)
                if (code/power[i]%5) mask |= 1u<<i;
            auto& out=entries[code];
            const auto& dice=geometry.dice[mask];
            for (int g=0; g<dice.count; ++g) {
                Group group=dice.groups[g];
                int best=-1;
                for (unsigned bits=group.choices; bits; bits &= bits-1) {
                    int i=__builtin_ctz(bits);
                    if (code/power[i]%5==1) { best=0; break; }
                    int next=code-power[i];
                    if (best<0 || entries[next].mean<entries[best].mean) best=next;
                }
                double probability=group.weight/6.0;
                const auto& after=entries[best];
                out.mean += probability*(1+after.mean);
                out.last=std::max(out.last,after.last+1);
                if (!best) out.mass[1]+=probability;
                for (int t=1; t<=after.last; ++t)
                    out.mass[t+1]+=probability*after.mass[t];
            }
        }
    }

    // 当前行棋方在相同到达步数下先到。返回 [-1,1] 的期望效用。
    double score(int first, int second) const {
        const auto& a=entries[first];
        const auto& b=entries[second];
        double cumulative=0, win=0;
        for (int t=1; t<=b.last; ++t) {
            cumulative+=a.mass[t];
            win+=cumulative*b.mass[t];
        }
        return std::clamp(2*win-1,-1.0,1.0);
    }
};
inline const RaceTable& raceTable() {
    static const RaceTable table;
    return table;
}
}
