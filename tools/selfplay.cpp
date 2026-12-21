// Generate independent games for value training. Each row holds a seed,
// two layout codes and one five-digit token (die,x0,y0,x1,y1) per ply.
#include "ai/search.hpp"
#include "core/rules.hpp"
#include <iostream>
#include <random>
#include <string>

using namespace einstein;

int main(int argc, char** argv) {
    if (argc != 4) {
        std::cerr << "usage: selfplay firstSeed games depth\n";
        return 1;
    }
    int start=std::stoi(argv[1]), count=std::stoi(argv[2]), depth=std::stoi(argv[3]);
    std::uniform_int_distribution<int> layout(0,719), roll(1,6);
    for (int game=0; game<count; ++game) {
        std::mt19937 rng(start+game);
        int red=layout(rng), blue=layout(rng), a[6], b[6];
        decode_layout(red,a);
        decode_layout(blue,b);
        Board board{};
        makeBoardFromLayout(a,b,board);
        std::cout << start+game << ' ' << red << ' ' << blue;
        for (int ply=0; ply<96; ++ply) {
            auto side=Color(ply%2);
            int d=roll(rng);
            Move m{};
            if (!searchChooseMove(board,side,d,depth,0,m,nullptr,Evaluation::Race) || !isLegalMove(board,side,d,m))
                return 2;
            std::cout << ' ' << d << m.x0 << m.y0 << m.x1 << m.y1;
            board=applyMove(board,m);
            if (winAfterMove(board,side)) break;
        }
        std::cout << '\n';
    }
}
