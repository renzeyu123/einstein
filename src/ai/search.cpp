#include "ai/search.hpp"
#include "ai/book.hpp"
#ifdef EINSTEIN_POLICY_ORDER
#include "ai/policy.hpp"
#include "ai/policy_scores.hpp"
#endif
#include "ai/endgame.hpp"
#include "ai/evaluate.hpp"
#include "ai/transposition.hpp"
#include "core/rules.hpp"
#include <chrono>
#include <vector>

namespace einstein {
namespace engine {

using Clock=std::chrono::steady_clock;
constexpr int exactDepth=100; // 每手至少消耗一格，12 枚棋子的总剩余距离不超过 96

// 三子精确表。旋转 180 度并互换阵营后总是红二蓝一。
// 单子不受编号影响，双子有 15 种编号组合。2 在效用区间之外，表示未求解。
static double& trioCell(const Position& p,int side) {
    static thread_local std::vector<double> values(15*25*25*25*2,2.0);
    const int pair=__builtin_popcount(p.alive[1])==2;
    const unsigned mask=p.alive[pair];
    const int lo=__builtin_ctz(mask), hi=__builtin_ctz(mask&(mask-1));
    const int pairIndex=hi*(hi-1)/2+lo;
    auto relative=[pair](int cell){ return pair?24-cell:cell; };
    int a=relative(p.square[6*pair+lo]),b=relative(p.square[6*pair+hi]);
    int c=relative(__builtin_ctz(p.occupied[1-pair]));
    return values[(((pairIndex*25+a)*25+b)*25+c)*2+(side^pair)];
}

struct Candidate {
    Step step;
    double order;
};

struct Search {
    TranspositionTable& table;
    const RaceTable& race;
    SearchStats& stats;
    Clock::time_point deadline;
    Evaluation evaluation;
    const std::atomic<bool>* cancel;
    unsigned long long estimates=0;

    bool expired() const {
        return (cancel && cancel->load(std::memory_order_relaxed)) || Clock::now()>=deadline;
    }

    double estimate(const Position& p,int side) const {
        return race.score(p.code[side],p.code[1-side]);
    }

    // 根结点和内部走法使用同一排序，上一轮最佳落点优先。
    int generate(const Position& p,int side,unsigned mask,int preferred,
                 Candidate* moves,bool sort,[[maybe_unused]] bool root=false) const {
        int count=0;
        for (; mask; mask &= mask-1) {
            int from=p.square[6*side+__builtin_ctz(mask)];
            const auto& targets=geometry.targets[side][from];
            for (int j=0; j<targets.count; ++j) {
                Step step{from,targets.squares[j]};
                double priority=0;
                if (sort) {
                    Position next=p.play(step);
                    if (next.won(side)) priority=3;
                    else if (step.to+1==preferred) priority=2;
                    else {
                        priority=-estimate(next,1-side);
#ifdef EINSTEIN_POLICY_ORDER
                        // 策略分只打破内部候选的排序，不改变根节点、叶节点评分或缓存首选。
                        if (!root) priority+=policyScores[policyIndex(p,side,step)];
#endif
                    }
                }
                int i=count++;
                while (i>0 && moves[i-1].order<priority) {
                    moves[i]=moves[i-1];
                    --i;
                }
                moves[i]={step,priority};
            }
        }
        return count;
    }

    // 返回掷骰前的期望。提前返回的下界只能淘汰调用方当前候选，
    // 绝不能存入精确缓存或拿来替换同分最佳走法。
    double expected(const Position& p,int side,int depth,bool extend,double beta) {
        if ((++stats.nodes & 127)==0 && expired()) {
            stats.stopped=true;
            return 0;
        }
        if (p.won(1-side)) return -1;
        if (!(p.alive[0] & (p.alive[0]-1)) && !(p.alive[1] & (p.alive[1]-1)))
            return duelOutcome(__builtin_ctz(p.occupied[0]),__builtin_ctz(p.occupied[1]),side);
        double* trio=nullptr;
        if (__builtin_popcount(p.occupied[0]|p.occupied[1])==3) {
            trio=&trioCell(p,side);
            if (*trio!=2) { ++stats.hits; return *trio; }
            depth=exactDepth;
            extend=false;
        }
        // 高两位隔离评估器，精确结果跨局面、跨轮次复用。
        const auto base=p.key | (std::uint64_t(side)<<60) |
            (std::uint64_t(depth==exactDepth?0:int(evaluation))<<62);
        if (depth==0) {
            if (!extend || (!p.threat(side) && !p.threat(1-side))) {
                ++estimates;
                if (const auto* cached=table.find(base,0)) {
                    ++stats.hits;
                    return cached->value;
                }
                const double value=leafScore(p,side,race,evaluation);
                table.store(base,0,value);
                return value;
            }
            ++stats.extensions;
            depth=1;
            extend=false;
        }

        auto key=base | (std::uint64_t(extend)<<61);
        const auto before=estimates;
        unsigned preferred=0, chosen=0;
        if (const auto* hit=table.find(key,depth)) {
            if (!hit->lower || hit->value>=beta) {
                ++stats.hits;
                if (!hit->solved) ++estimates;
                return hit->value;
            }
            preferred=hit->preferred;
        }
        if (!preferred && depth>1 && depth!=exactDepth) {
            if (const auto* old=table.find(key,depth-1)) preferred=old->preferred;
        }

        // 同一枚棋子可能同时出现在单选和多个双选组，最佳走法只计算一次。
        double values[6]{};
        unsigned ready=0;
        double sum=0;
        int remaining=6;
        const auto& dice=geometry.dice[p.alive[side]];
        // 提前合并一手可胜的骰面，未搜索的骰面最差为 -1。
        unsigned sources=geometry.sources[side][side?0:24];
        unsigned enemy=p.occupied[1-side];
        if (!(enemy&(enemy-1))) sources|=geometry.sources[side][__builtin_ctz(enemy)];
        unsigned winners=0;
        for(unsigned bits=sources&p.occupied[side];bits;bits&=bits-1)
            winners|=1u<<(p.cell[__builtin_ctz(bits)]%6);
        if(winners) {
            for(int g=0;g<dice.count;++g) if(dice.groups[g].choices&winners)
                remaining-=dice.groups[g].weight;
            sum=6-remaining;
            if(remaining && (sum-remaining)/6>=beta) {
                ++stats.cuts;
                return (sum-remaining)/6;
            }
        }
        for (int g=0; g<dice.count; ++g) {
            Group group=dice.groups[g];
            if(group.choices&winners) continue;
            // 当前骰组只要找到一手足够好的走法，即可证明调用方不必选这条分支。
            // 尚未计算的骰面全部按最坏的 -1 计。仅返回下界，不写入精确缓存。
            const int rest=remaining-group.weight;
            const bool canCut=(sum+group.weight-rest)/6>=beta;
            double best=-1;
            for (unsigned bits=group.choices; bits; bits &= bits-1) {
                int n=__builtin_ctz(bits);
                if (!(ready & (1u<<n))) {
                    Candidate moves[3];
                    int count=generate(p,side,1u<<n,(preferred>>(5*n))&31,moves,depth>1);
                    double pieceBest=-1;
                    int target=0;
                    for (int i=0; i<count; ++i) {
                        Step step=moves[i].step;
                        int nextDepth=depth==exactDepth ? exactDepth : depth-1;
                        double v=-expected(p.play(step),1-side,nextDepth,extend,-pieceBest);
                        if (stats.stopped) return 0;
                        if (!i || v>pieceBest) { pieceBest=v; target=step.to+1; }
                        if (canCut && (sum+group.weight*pieceBest-rest)/6>=beta) {
                            ++stats.cuts;
                            return (sum+group.weight*pieceBest-rest)/6;
                        }
                        if (pieceBest>=1) break;
                    }
                    chosen |= unsigned(target)<<(5*n);
                    values[n]=pieceBest;
                    ready |= 1u<<n;
                }
                best=std::max(best,values[n]);
                if (best>=1) break;
            }
            sum+=group.weight*best;
            remaining-=group.weight;
            double lower=(sum-remaining)/6;
            if (remaining && lower>=beta) {
                ++stats.cuts;
                // 下界不足以代替期望值，单独标记。未完成的超时分支在上方直接退出。
                if (!trio && depth>1) table.store(key,depth,lower,chosen,true,before==estimates);
                return lower;
            }
        }
        double result=sum/6;
        if(trio) *trio=result;
        else table.store(key,depth,result,chosen,false,before==estimates);
        return result;
    }
};
} // namespace engine

SearchStats searchBeforeRoll(const Board& b,Color next,const std::atomic<bool>* cancel) {
    using namespace engine;
    SearchStats report;
    if ((next!=Color::Red && next!=Color::Blue) || !isValidPosition(b)) return report;
    const int side=static_cast<int>(next);
    const int result=winner(b);
    if (result!=-1) {
        report.score=result==side ? 1 : -1;
        report.hasScore=report.solved=true;
        return report;
    }
    if (cancel && cancel->load()) { report.stopped=true; return report; }
    const auto start=Clock::now();
    Search search{globalTT(),raceTable(),report,Clock::time_point::max(),defaultEvaluation,cancel};
    search.table.resetStats();
    // 双方用相同深度复核实走结果。根节点不能用候选走法的剪枝下界代替期望。
    constexpr int depth=3;
    const double score=search.expected(Position(b),side,depth,true,2.0);
    if (!report.stopped) {
        report.hasScore=true;
        report.score=std::clamp(score,-1.0,1.0);
        report.reachedDepth=depth;
        report.solved=!search.estimates;
    }
    report.elapsedMs=std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now()-start).count();
    return report;
}

bool searchChooseMove(const Board& b,Color c,int dice,int maxDepth,long long timeBudgetMs,
                      Move& out,SearchStats* stats,Evaluation evaluation,const std::atomic<bool>* cancel) {
    using namespace engine;
    SearchStats local{};
    SearchStats& report=stats ? *stats : local;
    report={};
    const auto start=Clock::now();
    if ((c!=Color::Red && c!=Color::Blue) || dice<1 || dice>6 ||
        !isValidPosition(b) || winner(b)!=-1) return false;

    Position p(b);
    int side=static_cast<int>(c);
    bool timed=timeBudgetMs>0;
    auto deadline=timed ? start+std::chrono::milliseconds(timeBudgetMs) : Clock::time_point::max();
    Search search{globalTT(),raceTable(),report,deadline,evaluation,cancel};
    search.table.resetStats();
    Candidate moves[6];
    int count=search.generate(p,side,geometry.dice[p.alive[side]].allowed[dice],0,moves,true,true);
    if (!count) return false;
    out=moves[0].step.move();
    // 只在短时比赛搜索使用离线七层结果。固定深度实验和长时分析独立搜索。
    if (timed && timeBudgetMs<=900 && maxDepth>=7 && evaluation==Evaluation::Neural && !search.expired()) {
        for (const auto& row:firstMoves) {
            if (row.key!=p.key || row.side!=side || row.die!=dice || !isLegalMove(b,c,dice,row.move)) continue;
            out=row.move;
            report.hasScore=true;
            report.score=row.score;
            report.reachedDepth=7;
            report.elapsedMs=std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now()-start).count();
            return true;
        }
    }
    if (moves[0].order==3) {
        report.solved=true;
        report.hasScore=true;
        report.score=1;
        report.reachedDepth=1;
    } else if (count>1 || stats) {
        // 唯一合法走法也能请求局面评分。只需走法时仍直接返回。
        int cap=std::clamp(maxDepth,1,96);
        if (!timed) cap=effectiveDepth(b,cap);
        const int pieces=__builtin_popcount(p.occupied[0]|p.occupied[1]);
        // 少子时直接按完整规则求到终局。限时模式先保留一层完整结果。
        for (int d=timed ? 1 : cap; d<=cap; ++d) {
            if (search.expired()) { report.stopped=true; break; }
            // 五子局面保留五层完整结果后再尝试精确求解。
            bool solve=(pieces<=4 && (!timed || d>1)) || (pieces==5 && timed && d>=6);
            search.estimates=0;
            double best=-1;
            int selected=0;
            for (int i=0; i<count; ++i) {
                auto after=p.play(moves[i].step);
                double score=-search.expected(after,1-side,solve ? exactDepth : d-1,!solve,-best);
                if (report.stopped) break;
                moves[i].order=score;
                if (!i || score>best) { selected=i; best=score; }
            }
            if (report.stopped) break;
            out=moves[selected].step.move();
            report.hasScore=true;
            report.score=best;
            report.reachedDepth=d;
            report.solved=!search.estimates;
            if (report.solved || !timed) break;
            for (int i=1; i<count; ++i)
                for (int j=i; j>0 && moves[j].order>moves[j-1].order; --j)
                    std::swap(moves[j],moves[j-1]);
        }
    }
    report.elapsedMs=std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now()-start).count();
    return true;
}
}
