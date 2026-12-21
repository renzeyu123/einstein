// Compare the current engine against a frozen version on identical openings and dice.
#include "ai/search.hpp"
#include "core/rules.hpp"
#include <random>
#include <iostream>
#include <string>
#include <stdexcept>
using namespace einstein;
extern "C" int referenceMove(const int*,int,int,int,int,long long*,int*);
int main(int argc,char** argv) {
    if(argc!=5) return 1;
    int start=std::stoi(argv[1]),pairs=std::stoi(argv[2]),depth=std::stoi(argv[3]),ms=std::stoi(argv[4]);
    long long nodes[2]{},depths[2]{},calls[2]{};
    int wins[2]{}, buckets[3]{};
    std::uniform_int_distribution<int> roll(1,6),layout(0,719);
    for (int pair=0;pair<pairs;++pair) {
        std::mt19937 rng(start+pair);
        int red[6], blue[6], dice[96];
        decode_layout(layout(rng),red);
        decode_layout(layout(rng),blue);
        for (int& d:dice) d=roll(rng);
        int score=0;
        for (int candidate=0;candidate<2;++candidate) {
            Board board{};
            makeBoardFromLayout(red,blue,board);
            for (int i=0;i<96;++i) {
                auto side=Color(i%2);
                Move m{};
                SearchStats stats;
                int which=i%2==candidate;
                if(which) {
                    if(!searchChooseMove(board,side,dice[i],depth,ms,m,&stats)) return 2;
                } else {
                    int data[25];
                    for(int x=0;x<5;++x)for(int y=0;y<5;++y)data[5*x+y]=board.at(x,y);
                    int v=referenceMove(data,i%2,dice[i],depth,ms,&stats.nodes,&stats.reachedDepth);
                    if(v<0)return 3;
                    m={v/125,v/25%5,v/5%5,v%5};
                }
                nodes[which]+=stats.nodes; depths[which]+=stats.reachedDepth; ++calls[which];
                if (!isLegalMove(board,side,dice[i],m)) throw std::runtime_error("invalid move");
                board=applyMove(board,m);
                if (winAfterMove(board,side)) {
                    if (i%2==candidate) { ++wins[candidate]; ++score; }
                    break;
                }
            }
            if (winner(board)<0) throw std::runtime_error("incomplete game");
        }
        ++buckets[score];
    }
    for(int i=0;i<2;++i) std::cout<<"nodes "<<nodes[i]/calls[i]<<" depth "<<double(depths[i])/calls[i]<<" ";
    std::cout<<" seed "<<start<<" pairs "<<pairs<<" red "<<wins[0]<<" blue "<<wins[1]
             <<" pair scores "<<buckets[0]<<' '<<buckets[1]<<' '<<buckets[2]<<std::endl;
}
