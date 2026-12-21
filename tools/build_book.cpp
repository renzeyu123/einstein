// Offline first-move analysis. Pass the opponent layout and an optional red die for a blue reply.
#include "ai/position.hpp"
#include "ai/search.hpp"
#include "ai/opening.hpp"
#include "core/rules.hpp"
#include <cstdio>
#include <cstdlib>
using namespace einstein;
int main(int argc,char** argv) {
    if(argc<2 || argc>3) return 1;
    int code=std::atoi(argv[1]),die=argc==3?std::atoi(argv[2]):0;
    if(code<0 || code>=720 || die<0 || die>6) return 1;
    int r[6],b[6]; decode_layout(kOpeningCodeRed,r);decode_layout(code,b);
    Board board;
    if(!makeBoardFromLayout(r,b,board)) return 2;
    constexpr int depth=7;
    auto choose=[&](Color side,int d,Move& m,SearchStats& s) {
        return searchChooseMove(board,side,d,depth,0,m,&s) && s.reachedDepth==depth && isLegalMove(board,side,d,m);
    };
    if(die) {
        Move m; SearchStats s;
        if(!choose(Color::Red,die,m,s)) return 3;
        board=applyMove(board,m);
    }
    for(int d=1;d<=6;++d) {
        Move m; SearchStats s;
        if(!choose(die?Color::Blue:Color::Red,d,m,s)) return 4;
        std::printf("    {%lluULL,%d,%d,{%d,%d,%d,%d},%.17g},\n",
            (unsigned long long)engine::Position(board).key,die?1:0,d,m.x0,m.y0,m.x1,m.y1,s.score);
        std::fflush(stdout);
    }
}
