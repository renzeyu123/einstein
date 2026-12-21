#pragma once
#include "ai/position.hpp"

namespace einstein::engine {
// 八个二值特征。网络的所有可能输入可在离线阶段一次性求值。
struct PolicyGeometry {
    unsigned char flags[2][25][25]{};
    PolicyGeometry() {
        for(int side=0;side<2;++side)
            for(int from=0;from<25;++from)
                for(int to=0;to<25;++to)
                    flags[side][from][to]=
                        (unsigned(to-from==(side?-6:6))<<2)
                        | (unsigned(distance(side,to)<distance(side,from))<<3)
                        | (unsigned(distance(side,to)==1)<<6)
                        | (unsigned(distance(1-side,to)==1)<<7);
    }
};
inline const PolicyGeometry policyGeometry;
inline unsigned policyIndex(const Position& p,int side,Step step) {
    const unsigned foes=p.occupied[1-side], own=p.occupied[side];
    const unsigned dst=1u<<step.to;
    const auto& attacks=geometry.sources[1-side];
    return unsigned(bool(foes&dst))
        | (unsigned(bool(own&dst))<<1)
        | policyGeometry.flags[side][step.from][step.to]
        | (unsigned(bool(foes&attacks[step.to]))<<4)
        | (unsigned(bool(foes&attacks[step.from]))<<5);
}
}
