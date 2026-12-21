#include "core/board.hpp"
#include <cstdlib>
#include <utility>
namespace einstein {
    void Board::clear() {
        for(int x=0;x<kSize;x++) {
            for(int y=0;y<kSize;y++) {
                cell[x][y]=0;
            }
        }
    }

    int Board::at(int x,int y) const {
        if(!inBoard(x,y)) return 0;
        return cell[x][y];
    }

    void Board::set(int x,int y,int piece) {
        if(!inBoard(x,y)) return;
        cell[x][y]=piece;
    }

    //人工布阵：布局非法返回false
    bool makeBoardFromLayout(const int redLayout[6],const int blueLayout[6],Board& out) {
        if(!isValidLayout(redLayout)) return false;
        if(!isValidLayout(blueLayout)) return false;

        out.clear();
        for(int i=0;i<6;i++) {
                out.set(preRegion[kRed][i].x,preRegion[kRed][i].y,redLayout[i]);
                out.set(preRegion[kBlue][i].x,preRegion[kBlue][i].y,-blueLayout[i]);
        }
        return true;
    }

    Board makeRandomBoard() {
        int redLay[6]={1,2,3,4,5,6};
        int blueLay[6]={1,2,3,4,5,6};
        for(int i=5;i>0;--i) {
            int j=std::rand()%(i+1);
            std::swap(redLay[i],redLay[j]);
        }
        for(int i=5;i>0;--i) {
            int j=std::rand()%(i+1);
            std::swap(blueLay[i],blueLay[j]);
        }

        Board b;
        makeBoardFromLayout(redLay,blueLay,b);
        return b;
    }

    bool findPiece(const Board& b,Color c,int number,Pos& out) {
        for(int x=0;x<5;x++) {
            for(int y=0;y<5;y++) {
                int p=b.at(x,y);
                if(p!=0&&colorOf(p)==c&&numberOf(p)==number) {
                    out={x,y};
                    return true;
                }
            }
        }
        return false;
        }

        bool hasPiece(const Board& b,Color c,int number) {
            Pos tmp;
            return findPiece(b,c,number,tmp);
    }

    int countPieces(const Board& b,Color c) {
        int cnt=0;
        for(int x=0;x<5;x++) {
            for(int y=0;y<5;y++) {
                int p=b.at(x,y);
                if(p!=0&&colorOf(p)==c) cnt++;
            }
        }
        return cnt;
    }  

    bool isValidPosition(const Board& b) {
        bool seen[2][7]={};
        for(int x=0;x<5;x++) {
            for(int y=0;y<5;y++) {
                int p=b.at(x,y);
                if(p==0) continue;
                if(p < -6 || p > 6) return false;
                int n=numberOf(p);
                int ci=(p>0) ? kRed : kBlue;
                if(seen[ci][n]) return false;
                seen[ci][n]=true;
            }
        }
        return true;
    }
}