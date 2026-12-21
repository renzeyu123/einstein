#pragma once
#include "ai/search.hpp"
#include "ai/weights.hpp"

namespace einstein::engine {
// 按输入维度转置为连续的隐藏单元，编译器可以并行计算 16 路乘加。
inline float infer(const Features& x) {
    using Row=std::array<float,ValueNet::width>;
    static constexpr auto columns=[] {
        std::array<Row,featureCount+1> out{};
        for(int j=0;j<=featureCount;++j)
            for(int i=0;i<ValueNet::width;++i) out[j][i]=trainedValue.weights[i][j];
        return out;
    }();
    Row h=columns[featureCount];
    for(int j=0;j<featureCount;++j)
        for(int i=0;i<ValueNet::width;++i) h[i]+=columns[j][i]*x[j];
    float value=trainedValue.output[ValueNet::width];
    for(int i=0;i<ValueNet::width;++i) value+=std::max(0.f,h[i])*trainedValue.output[i];
    return std::tanh(value);
}

// Search ordering uses the cheap race score. Apply contact features only
// at unsolved leaves, never to terminal positions or exact endgames.
inline double leafScore(const Position& p,int side,const RaceTable& race,Evaluation mode) {
    double score=race.score(p.code[side],p.code[1-side]);
    if (mode==Evaluation::Race) return score;
    if (mode==Evaluation::Contact) {
        auto own=contact(p,side,race), other=contact(p,1-side,race);
        return std::clamp(score+0.65*own.gain-0.3*other.gain,-1.0,1.0);
    }
    double neural=infer(features(p,side,race,score));
    return 0.35*score+0.65*neural;
}
}
