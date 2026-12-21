#pragma once
#include "ai/race.hpp"
#include <cmath>

namespace einstein::engine {

// For each die, choose the most valuable reachable enemy. Removing a
// blocker can make the opponent faster, so measure the actual race delta.
struct Contact {
    float probability=0, gain=0, risk=0;
};

inline Contact contact(const Position& p,int side,const RaceTable& race) {
    unsigned attackers=0;
    int enemy=1-side;
    float gains[6]{}, risks[6]{};
    int before=p.code[enemy];
    for (unsigned victims=p.occupied[enemy]; victims; victims&=victims-1) {
        int square=__builtin_ctz(victims);
        unsigned from=geometry.sources[side][square] & p.occupied[side];
        if (!from) continue;
        int after=before-distance(enemy,square)*power[p.cell[square]%6];
        float delta=after ? float((race.entries[after].mean-race.entries[before].mean)/4) : 1;
        for (; from; from&=from-1) {
            int n=p.cell[__builtin_ctz(from)]%6;
            attackers |= 1u<<n;
            gains[n]=std::max(gains[n],delta);
            risks[n]=std::max(risks[n],-delta);
        }
    }
    Contact result;
    if (!attackers) return result;
    const Dice& dice=geometry.dice[p.alive[side]];
    for (int g=0; g<dice.count; ++g) {
        auto group=dice.groups[g];
        unsigned choices=group.choices & attackers;
        if (!choices) continue;
        float gain=0,risk=0;
        for (; choices; choices&=choices-1) {
            int n=__builtin_ctz(choices);
            gain=std::max(gain,gains[n]);
            risk=std::max(risk,risks[n]);
        }
        float probability=group.weight/6.f;
        result.probability+=probability;
        result.gain+=probability*gain;
        result.risk+=probability*risk;
    }
    return result;
}

// 按可用骰面统计立即获胜概率，以及主动吃己子后竞速期望的最大改善。
struct Tactics { float win=0,sacrifice=0; };
inline Tactics tactics(const Position& p,int side,const RaceTable& race) {
    unsigned own=p.occupied[side], enemy=p.occupied[1-side];
    unsigned wins=geometry.sources[side][side?0:24];
    if (enemy && !(enemy&(enemy-1))) wins|=geometry.sources[side][__builtin_ctz(enemy)];
    unsigned winners=0;
    for (unsigned bits=wins&own;bits;bits&=bits-1)
        winners|=1u<<(p.cell[__builtin_ctz(bits)]%6);
    Tactics out;
    const auto& dice=geometry.dice[p.alive[side]];
    if (winners) for(int g=0;g<dice.count;++g)
        if(dice.groups[g].choices&winners) out.win+=dice.groups[g].weight/6.f;
    for(unsigned bits=own;bits;bits&=bits-1) {
        int at=__builtin_ctz(bits);
        if(!(geometry.sources[side][at]&own)) continue;
        int code=p.code[side],after=code-distance(side,at)*power[p.cell[at]%6];
        out.sacrifice=std::max(out.sacrifice,float((race.entries[code].mean-race.entries[after].mean)*.25));
    }
    return out;
}

inline constexpr int featureCount=20;
using Features=std::array<float,featureCount>;
inline Features features(const Position& p,int side,const RaceTable& race,double score) {
    const auto& own=race.entries[p.code[side]];
    const auto& other=race.entries[p.code[1-side]];
    auto a=contact(p,side,race), b=contact(p,1-side,race);
    auto ta=tactics(p,side,race),tb=tactics(p,1-side,race);
    return {float(score),float(score*score*score),float(own.mean/8),float(other.mean/8),
            __builtin_popcount(p.alive[side])/6.f,__builtin_popcount(p.alive[1-side])/6.f,
            a.probability,a.gain,a.risk,b.probability,b.gain,b.risk,
            ta.win,tb.win,ta.sacrifice,tb.sacrifice,
            float(own.mass[2]),float(other.mass[2]),float(own.mass[3]),float(other.mass[3])};
}

struct ValueNet {
    static constexpr int width=16;
    float weights[width][featureCount+1]{};
    float output[width+1]{};

    float predict(const Features& x,float* hidden=nullptr) const {
        float logit=output[width];
        for (int i=0; i<width; ++i) {
            float h=weights[i][featureCount];
            for (int j=0; j<featureCount; ++j) h+=weights[i][j]*x[j];
            h=std::max(0.f,h);
            if (hidden) hidden[i]=h;
            logit+=h*output[i];
        }
        return std::tanh(logit);
    }
};
}
