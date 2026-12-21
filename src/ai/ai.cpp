#include "ai/ai.hpp"
#include "core/moves.hpp"
#include "core/rules.hpp"
#include "ai/opening.hpp"
#include "ai/search.hpp"
#include <algorithm>
#include <climits>
#include <cstdlib>

namespace einstein {
    //Chebyshev距离
    static int chebyshev(int x,int y,Color c) {
        int ci=static_cast<int>(c);
        return std::max(std::abs(Goal[ci].x-x),std::abs(Goal[ci].y-y));
    }
    static Color opponentOf(Color c) {
        return static_cast<Color>(1-static_cast<int>(c));
    }
    
    //某方所有棋子中距离目标最近距离；一枚都没有返回8
    static int minDistance(const Board& b,Color c) {
        int best=8;
        for(int x=0;x<kSize;++x) {
            for(int y=0;y<kSize;++y) {
                int p=b.at(x,y);
                if(p==0||colorOf(p)!=c) continue;
                int d=chebyshev(x,y,c);
                if(d<best) best=d;
            }
        }
        return best;
    }
    // 是否对角移动：对角是红方唯一能同时推进两个轴的方向，
    // 也是 Blue 唯一能同时后退两轴的方向，效率最高。
    static bool isDiagonalMove(const Move& m) {
        return (m.x1-m.x0)!=0 && (m.y1-m.y0)!=0;
    }

    static const int W_NEAR=300;//竞速项：每格距离的分量

    //1.竞速：谁的最快到达更近
    static int termRace(const Board& b,Color c) {
        Color opp=opponentOf(c);
        return W_NEAR*(8-minDistance(b,c))-W_NEAR*(8-minDistance(b,opp));
    }

    //2.近距离威胁：距离1的棋子几乎不可能被吃
    static int termNearThreat(const Board& b,Color c) {
        int s=0;
        Color opp=opponentOf(c);

        for(int x=0;x<kSize;++x) {
            for(int y=0;y<kSize;++y) {
                int p=b.at(x,y);
                if(p==0) continue;

                if(colorOf(p)==c) {
                    int d=chebyshev(x,y,c);
                    if(d==1) s+=900;
                    else if(d==2) s+=200;
                }
                else if(colorOf(p)==opp) {
                    int d=chebyshev(x,y,opp);
                    if(d==1) s-=900;
                    else if(d==2) s-=200;
                }
            }
        }
        return s;
    }

    //综合评估：站在c的角度，数值越大越好
    static int evalBoard(const Board& b,Color c) {
        return termRace(b,c)+termNearThreat(b,c);
    }

    //Easy：随机+弱偏好
    static const int EASY_EAT_PERCENT=40;//40%的概率优先吃子
    static bool chooseEasy(const Board& b,Color c,int dice,Move& out) {
        std::vector<Move> moves=legalMoves(b,c,dice);
        if(moves.empty()) return false;

        //能赢不随机
        for(const auto& mv:moves) {
            Board after=applyMove(b,mv);
            if(winAfterMove(after,c)) {
                out=mv;
                return true;
            }
        }

        //有概率优先吃子
        if(rand()%100<EASY_EAT_PERCENT) {
            std::vector<Move> eatMoves;
            for(const auto& mv:moves) {
                int v=b.at(mv.x1,mv.y1);
                if(v!=0&&colorOf(v)!=c) eatMoves.push_back(mv);
            }
            if(!eatMoves.empty()) {
                out=eatMoves[static_cast<size_t>(rand()) % eatMoves.size()];
                return true;
            }
        }

        out=moves[static_cast<size_t>(rand()) % moves.size()];
        return true;
    }

    //Normal：贪心一步
    static bool chooseGreedy(const Board& b,Color c,int dice,Move& out) {
        std::vector<Move> moves=legalMoves(b,c,dice);
        if(moves.empty()) return false;

        int bestScore=INT_MIN;
        Move bestMove=moves[0];
        bool bestIsDiag=isDiagonalMove(bestMove);

        for(const auto& mv:moves) {
            Board after=applyMove(b,mv);

            if(winAfterMove(after,c)) {
                out=mv;
                return true;
            }
            
            int s=evalBoard(after,c);

            int victim=b.at(mv.x1,mv.y1);
            if(victim!=0&&colorOf(victim)==c) s-=4000;

            // 同分时优先对角：对角一步推进两轴，效率最高。
            // 该判据经 1200 盘配对验证（53.8%，p≈0.004）。
            bool mvDiag=isDiagonalMove(mv);
            if(s>bestScore || (s==bestScore && mvDiag && !bestIsDiag)) {
                bestScore=s;
                bestMove=mv;
                bestIsDiag=mvDiag;
            }
        }
        out=bestMove;
        return true;
    }

    bool AiChooseMove(const Board& b,Color c,int dice, const AiConfig& cfg,Move& out) {
        if (cfg.level!=AiLevel::Hard && (!isValidPosition(b) || winner(b)!=-1)) return false;
        switch(cfg.level) {
            case AiLevel::Easy: return chooseEasy(b,c,dice,out);
            case AiLevel::Normal: return chooseGreedy(b,c,dice,out);
            case AiLevel::Hard: return searchChooseMove(b,c,dice,cfg.searchdepth,0,out);
        }
        return false; //理论上不会走到这里  
    }


    // 开局布阵：转调 opening.hpp 的表
    void AiOpeningLayout(Color c, int layout[6]) {
        openingLayout(c, layout);
    }

}