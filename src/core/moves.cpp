#include "core/moves.hpp"
namespace einstein {
    std::vector<int> allowedNumbers(const Board& b,Color c,int dice) {
        std::vector<int> res;
        if (dice<1 || dice>6 || (c!=Color::Red && c!=Color::Blue)) return res;
        if(hasPiece(b,c,dice)) {
            res.push_back(dice);
        }
        else {
            for(int i=dice-1;i>=1;i--) {
                if(hasPiece(b,c,i)) {
                    res.push_back(i);
                    break;
                }
            }
            for(int i=dice+1;i<=6;i++) {
                if(hasPiece(b,c,i)) {
                    res.push_back(i);
                    break;
                }
            }
        }
        return res;
    }

    std::vector<Move> legalMoves(const Board& b,Color c,int dice) {
        std::vector<Move> res;
        std::vector<int> nums=allowedNumbers(b,c,dice);
        // Color::Red == 0 == kRed，Color::Blue == 1 == kBlue
        int ci=static_cast<int>(c);

        for(int n:nums) {
            Pos out;
            if(!findPiece(b,c,n,out)) continue;   // 防御：理论上一定找得到

            int x=out.x, y=out.y;
            for(int i=0;i<3;i++) {
                int nx=x+Dir[ci][i].x;
                int ny=y+Dir[ci][i].y;
                if(inBoard(nx,ny)) {
                    res.push_back({x,y,nx,ny});
                }
            }
        }
        return res;
    }

    bool isLegalMove(const Board& b,Color c,int dice,const Move& m) {
        auto moves = legalMoves(b, c, dice);
        for (const auto& mv : moves) {
            if (mv.x0==m.x0 && mv.y0==m.y0 && mv.x1==m.x1 && mv.y1==m.y1) {
                return true;
            }
        }
        return false;
    }
    
    Board applyMove(const Board& b,const Move& m) {
        Board nb=b;
        nb.set(m.x1,m.y1,nb.at(m.x0,m.y0));
        nb.set(m.x0,m.y0,0);
        return nb;
    }
}
