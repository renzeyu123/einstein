// Compile against the frozen engine with -Deinstein=reference, then link into comparison.
#include "ai/search.hpp"
extern "C" int referenceMove(const int* cells,int side,int die,int depth,int ms,long long* nodes,int* reached) {
    einstein::Board board;
    for(int x=0;x<5;++x) for(int y=0;y<5;++y) board.set(x,y,cells[x*5+y]);
    einstein::Move m{};
    einstein::SearchStats stats;
    if(!einstein::searchChooseMove(board,einstein::Color(side),die,depth,ms,m,&stats)) return -1;
    *nodes=stats.nodes;
    *reached=stats.reachedDepth;
    return ((m.x0*5+m.y0)*5+m.x1)*5+m.y1;
}
