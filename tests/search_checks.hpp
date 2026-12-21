#pragma once
#include "ai/search.hpp"
#include "ai/transposition.hpp"
#include "ai/book.hpp"
#include "ai/policy.hpp"
#include "ai/policy_scores.hpp"
#include "ai/evaluate.hpp"
#include "ai/endgame.hpp"
#include <cmath>
#include <random>
#include <unordered_map>

// 用公开规则逐骰、逐步枚举，不分组、不查置换表、不剪枝。
static double exhaustive(const Board& b,Color c,int depth,bool extend) {
    Color other=c==Color::Red ? Color::Blue : Color::Red;
    if (winAfterMove(b,other)) return -1;
    if (depth==0) {
        bool threat=false;
        if (extend) {
            for (Color side : {c,other})
                for (int d=1; d<=6; ++d)
                    for (Move m : legalMoves(b,side,d))
                        if (winAfterMove(applyMove(b,m),side)) threat=true;
        }
        if (!threat) {
            engine::Position p(b);
            return engine::leafScore(p,int(c),engine::raceTable(),defaultEvaluation);
        }
        depth=1;
        extend=false;
    }
    double sum=0;
    for (int d=1; d<=6; ++d) {
        double best=-1;
        for (Move m : legalMoves(b,c,d))
            best=std::max(best,-exhaustive(applyMove(b,m),other,depth-1,extend));
        sum+=best;
    }
    return sum/6;
}

// 独立终局验证。直接使用公开走子规则，逐骰穷举并记忆完整期望。
static double terminalOracle(const Board& board,Color side,
                             std::unordered_map<std::uint64_t,double>& memo) {
    const int won=winner(board);
    if (won>=0) return won==int(side)?1.0:-1.0;
    const auto key=boardKey(board,side,0);
    if (auto it=memo.find(key);it!=memo.end()) return it->second;
    double total=0;
    for(int die=1;die<=6;++die) {
        double best=-1;
        for(auto move:legalMoves(board,side,die))
            best=std::max(best,-terminalOracle(applyMove(board,move),Color(1-int(side)),memo));
        total+=best;
    }
    return memo[key]=total/6;
}

static void checkSearch() {
    using namespace engine;
    bool diceOK=true, distributionOK=true, movesOK=true;
    for (int mask=1; mask<64; ++mask) {
        Board b{};
        for (int i=0; i<6; ++i)
            if (mask&(1<<i)) b.set(i%5,i/5,i+1);
        for (int d=1; d<=6; ++d) {
            unsigned allowed=0;
            for (int n : allowedNumbers(b,Color::Red,d)) allowed|=1u<<(n-1);
            diceOK &= allowed==geometry.dice[mask].allowed[d];
        }
    }
    CHECK(diceOK,"全部 378 种有效骰面选择");
    const auto& table=raceTable();
    for (int code=1; code<15625; ++code) {
        const auto& dist=table.entries[code];
        double total=0;
        for (double mass : dist.mass) total+=mass;
        distributionOK &= std::abs(total-1)<1e-10;
    }
    CHECK(distributionOK && table.score(2,2)==1 && table.score(3,2)==-1,
          "竞速分布归一且同步抵达时先行方胜");
    Board contactBoard{};
    contactBoard.set(1,1,1);
    contactBoard.set(0,0,2);
    contactBoard.set(2,2,-1);
    contactBoard.set(4,4,-6);
    Position attacking(contactBoard);
    Contact capture=contact(attacking,0,table);
    CHECK(std::abs(capture.probability-1.f/6)<1e-6 && capture.gain>0,
          "仅一个骰面选中可吃对方领先子的棋子");
    contactBoard.set(0,0,0);
    CHECK(std::abs(contact(Position(contactBoard),0,table).probability-1)<1e-6,
          "单子可用全部骰面吃子");
    contactBoard.set(2,2,0);
    CHECK(contact(Position(contactBoard),0,table).probability==0,
          "无接触时吃子概率为零");
    for (Evaluation mode : {Evaluation::Race,Evaluation::Contact,Evaluation::Neural}) {
        double score=leafScore(attacking,0,table,mode);
        CHECK(std::isfinite(score) && std::abs(score)<=1,"叶节点评估保持有界");
    }
    std::mt19937 random(1213);
    for (int i=0; i<40; ++i) {
        Board b=makeRandomBoard();
        for (int ply=0; ply<30; ++ply) {
            Color side=Color(ply%2);
            auto moves=legalMoves(b,side,1+random()%6);
            auto m=moves[random()%moves.size()];
            auto fast=Position(b).play({m.x0+5*m.y0,m.x1+5*m.y1});
            b=applyMove(b,m);
            Position rebuilt(b);
            movesOK &= fast.key==rebuilt.key;
            for (int s=0; s<2; ++s)
                movesOK &= fast.alive[s]==rebuilt.alive[s] && fast.code[s]==rebuilt.code[s]
                        && fast.occupied[s]==rebuilt.occupied[s];
            if (winAfterMove(b,side)) break;
        }
    }
    CHECK(movesOK,"增量走子、吃己方子和局面编码与重建一致");
    bool policyOK=true;
    for (float value:policyScores) policyOK &= std::isfinite(value) && std::abs(value)<10;
    for(int from=0;from<24;++from) {
        const auto& targets=geometry.targets[0][from];
        for(int i=0;i<targets.count;++i) {
            int to=targets.squares[i];
            for(int victim : {-3,0,2}) {
                Board red{},blue{};
                red.set(from%5,from/5,1); red.set(to%5,to/5,victim);
                blue.set(4-from%5,4-from/5,-1); blue.set(4-to%5,4-to/5,-victim);
                unsigned index=policyIndex(Position(red),0,{from,to});
                policyOK &= index==policyIndex(Position(blue),1,{24-from,24-to})
                    && (index&3)==unsigned(victim<0?1:victim>0?2:0)
                    && ((index>>3)&1)==unsigned(distance(0,from)-distance(0,to));
            }
        }
    }
    CHECK(policyOK,"策略表有限、红蓝旋转对称，竞速增量正确");
    bool scoresOK=true;
    long long extended=0,cuts=0;
    for (int trial=0; trial<12; ++trial) {
        Board b=makeRandomBoard();
        b.set(0,0,0);
        b.set(4,4,0);
        b.set(1,0,0);
        b.set(3,4,0);
        b.set(1,1,0); // 空出交战格
        Color side=Color(trial%2),other=Color(1-trial%2);
        int die=1+trial/2;
        Move m{};
        SearchStats st;
        if (!searchChooseMove(b,side,die,3,0,m,&st)) { scoresOK=false; continue; }
        if (st.reachedDepth!=3) continue;
        double best=-1;
        for (auto candidate : legalMoves(b,side,die))
            best=std::max(best,-exhaustive(applyMove(b,candidate),other,2,true));
        scoresOK &= std::abs(st.score-best)<1e-10 &&
                    std::abs(best+exhaustive(applyMove(b,m),other,2,true))<1e-10;
        cuts+=st.cuts;
        extended+=st.extensions;
    }
    CHECK(scoresOK && cuts>0,"剪枝与独立六骰穷举一致");
    CHECK(extended>0,"战术延伸可达");
    Board b{};
    b.set(1,1,1); b.set(2,1,-3);
    CHECK(duelOutcome(6,7,0)==1 && duelOutcome(6,7,1)==1,"单子残局双方先动均可吃子");
    b.set(0,3,4); b.set(4,2,-6);
    Move m{};
    SearchStats st;
    CHECK(searchChooseMove(b,Color::Red,4,3,0,m,&st) && st.solved && isLegalMove(b,Color::Red,4,m),
          "两子对两子完成精确求解");
    // 红 1 号推进后，蓝只有 1 号能直接冲角；蓝 2 号走后红可立即冲角。
    b.clear();
    b.set(2,2,1);
    b.set(1,0,-1);
    b.set(4,2,-2);
    CHECK(searchChooseMove(b,Color::Red,1,3,0,m,&st) && st.solved &&
          m.x1==3 && m.y1==3 && std::abs(st.score-2.0/3)<1e-10,
          "单骰面绝杀按 1/6 计入，对另一方的期望效用为 2/3");
    b.clear();
    b.set(2,2,1); b.set(3,2,2); b.set(2,3,3); b.set(1,0,-5);
    CHECK(searchChooseMove(b,Color::Red,1,3,0,m,&st) && st.solved && st.score==-1,
          "三对一无法阻止对手下一手冲角");
    // 三对二，独立于神经网络验证终局分数和跨轮缓存标记。
    b.clear();
    b.set(1,2,1); b.set(2,1,3); b.set(2,2,5);
    b.set(3,3,-4); b.set(3,2,-2);
    globalTT().clear();
    CHECK(searchChooseMove(b,Color::Red,1,96,2000,m,&st) && st.solved &&
          isLegalMove(b,Color::Red,1,m),"五子残局完整求解");
    const double exact=st.score;
    std::unordered_map<std::uint64_t,double> memo;
    double oracle=-1;
    for(auto move:legalMoves(b,Color::Red,1))
        oracle=std::max(oracle,-terminalOracle(applyMove(b,move),Color::Blue,memo));
    CHECK(std::abs(oracle-exact)<1e-10 &&
          std::abs(oracle+terminalOracle(applyMove(b,m),Color::Blue,memo))<1e-10,
          "五子残局所选走法及胜率与独立穷举一致");
    CHECK(searchChooseMove(b,Color::Red,1,96,2000,m,&st,Evaluation::Race) &&
          st.solved && st.hits>0 && std::abs(exact-st.score)<1e-10,
          "不同估值器复用精确结果，不改变残局分数");
    globalTT().clear();
    int cached=0;
    globalTT().store(123,4,0.5,0,true,true);
    CHECK(!globalTT().probe(123,4,cached),"剪枝下界不能作为完整评分读取");
    globalTT().clear();
    bool bookOK=true;
    for (auto row:firstMoves) {
        b.clear();
        for (int id=0;id<12;++id) {
            int s=int((row.key>>(5*id))&31)-1;
            if(s>=0) b.set(s%5,s/5,id<6?id+1:5-id);
        }
        bookOK &= Position(b).key==row.key && isLegalMove(b,Color(row.side),row.die,row.move)
            && searchChooseMove(b,Color(row.side),row.die,96,850,m,&st)
            && st.hasScore && !st.nodes && st.reachedDepth==7 && st.score==row.score
            && m.x0==row.move.x0 && m.y0==row.move.y0 && m.x1==row.move.x1 && m.y1==row.move.y1;
    }
    CHECK(bookOK,"开局库逐条还原、验证合法性与命中");
    auto x=features(attacking,0,table,table.score(attacking.code[0],attacking.code[1]));
    CHECK(std::abs(infer(x)-trainedValue.predict(x))<1e-5,"转置推理与训练网络一致");
    CHECK(!searchChooseMove(b,Color::None,4,3,0,m,&st) && !st.nodes && !st.solved,
          "非法输入清除旧搜索统计");
}
