// Compare an evaluation against pure race on identical openings and dice.
#include "ai/search.hpp"
#include "core/rules.hpp"
#include <random>
#include <iostream>
#include <string>
#include <stdexcept>
using namespace einstein;
int main(int argc,char** argv) {
    if (argc!=6) {
        std::cerr<<"arena contact|neural firstSeed pairs depth milliseconds\n";
        return 1;
    }
    std::string name=argv[1];
    if (name!="contact" && name!="neural") return 1;
    auto mode=name=="contact" ? Evaluation::Contact : Evaluation::Neural;
    int start=std::stoi(argv[2]),pairs=std::stoi(argv[3]),depth=std::stoi(argv[4]),ms=std::stoi(argv[5]);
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
                auto eval=i%2==candidate ? mode : Evaluation::Race;
                Move m{};
                if (!searchChooseMove(board,side,dice[i],depth,ms,m,nullptr,eval) ||
                    !isLegalMove(board,side,dice[i],m)) throw std::runtime_error("invalid move");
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
    std::cout<<name<<" seed "<<start<<" pairs "<<pairs<<" red "<<wins[0]<<" blue "<<wins[1]
             <<" pair scores "<<buckets[0]<<' '<<buckets[1]<<' '<<buckets[2]<<std::endl;
}
