// Replay one nonterminal position per game for a fixed-depth engine comparison.
#include "ai/search.hpp"
#include "core/rules.hpp"
#include <chrono>
#include <iostream>
#include <sstream>
#include <iomanip>
using namespace einstein;
int main(int argc,char** argv) {
    if(argc!=3) return 1;
    const int limit=std::stoi(argv[1]),depth=std::stoi(argv[2]);
    if(limit<=0||depth<1||depth>10) return 1;
    std::string line;
    int n=0;
    long long nodes=0,us=0;
    while(n<limit && std::getline(std::cin,line)) {
        int seed,r,b,red[6],blue[6];
        std::istringstream in(line);
        if(!(in>>seed>>r>>b)||seed<0||r<0||r>=720||b<0||b>=720) return 2;
        if(seed%5) continue;
        decode_layout(r,red); decode_layout(b,blue);
        Board board{};
        if(!makeBoardFromLayout(red,blue,board)) return 3;
        std::string token;
        for(int ply=0;in>>token;++ply) {
            auto side=Color(ply%2);
            if(token.size()!=5||winner(board)!=-1) return 4;
            int die=token[0]-'0';
            Move m{token[1]-'0',token[2]-'0',token[3]-'0',token[4]-'0'};
            if(!isLegalMove(board,side,die,m)) return 5;
            if(ply==4+(seed/5)%8) {
                SearchStats stats;
                auto start=std::chrono::steady_clock::now();
                if(!searchChooseMove(board,side,die,depth,0,m,&stats)) return 6;
                us+=std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-start).count();
                if(!isLegalMove(board,side,die,m)||!stats.hasScore) return 7;
                nodes+=stats.nodes;
                std::cout<<seed<<" "<<m.x0<<m.y0<<m.x1<<m.y1<<" "<<std::setprecision(12)<<stats.score<<"\n";
                ++n;
                break;
            }
            board=applyMove(board,m);
        }
    }
    std::cerr<<"positions "<<n<<" nodes "<<nodes<<" us "<<us<<"\n";
    return n==limit?0:8;
}
