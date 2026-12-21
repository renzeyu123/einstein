// Compare layouts with common random numbers within each round.
// Build against the baseline search. 0=red, 1=blue. Optional second
// argument runs a held-out paired comparison against layout 643.
#include "ai/search.hpp"
#include "core/rules.hpp"
#include <algorithm>
#include <array>
#include <stdexcept>
#include <iostream>
#include <numeric>
#include <random>
#include <string>

using namespace einstein;

static bool play(int side,int code,int seed,int depth,Evaluation mode,int opponent=-1) {
    std::mt19937 rng(seed);
    std::uniform_int_distribution<int> roll(1,6), layout(0,719);
    int a[6],b[6];
    decode_layout(code,side ? b : a);
    decode_layout(opponent<0 ? layout(rng) : opponent,side ? a : b);
    Board board{};
    makeBoardFromLayout(a,b,board);
    for (int ply=0; ply<96; ++ply) {
        Color turn=Color(ply%2);
        Move move{};
        if (!searchChooseMove(board,turn,roll(rng),depth,0,move,nullptr,mode))
            throw std::runtime_error("no move");
        board=applyMove(board,move);
        if (winAfterMove(board,turn)) return int(turn)==side;
    }
    throw std::runtime_error("unreachable move count");
}

int main(int argc,char** argv) {
    if (argc<2) return 1;
    int side=std::stoi(argv[1]);
    if (side!=0 && side!=1) return 1;
    // After screening all layouts, retest the finalists and central runner
    // arrangements with the new evaluator against varied opposition.
    if (argc==3 && std::string(argv[2])=="shortlist") {
        for (int code : {643,83,618,187,612,134,210,280,394,644,321,164,440}) {
            int wins=0;
            for (int i=0; i<350; ++i)
                wins+=play(side,code,550000+side*10000+i,2,Evaluation::Neural);
            std::cout<<side<<" "<<code<<" "<<wins<<std::endl;
        }
        return 0;
    }
    if (argc==3 && std::string(argv[2])=="matchups") {
        for (int opponent : {0,643,side ? 83 : 612}) {
            for (int code : {643,side ? 612 : 83}) {
                int wins=0;
                for (int i=0;i<300;++i)
                    wins+=play(side,code,710000+side*10000+i,3,Evaluation::Neural,opponent);
                std::cout<<side<<" opponent "<<opponent<<" code "<<code<<" wins "<<wins<<std::endl;
            }
        }
        return 0;
    }
    if (argc>=3) {
        bool neural=argc>3 && std::string(argv[3])=="neural";
        Evaluation mode=neural ? Evaluation::Neural : Evaluation::Race;
        int code=std::stoi(argv[2]), wins=0, old=0, gain=0, loss=0;
        for (int i=0; i<2000; ++i) {
            int seed=(neural ? 610000 : 400000)+side*10000+i;
            bool a=play(side,code,seed,3,mode), b=play(side,643,seed,3,mode);
            wins+=a; old+=b; gain+=a&&!b; loss+=b&&!a;
        }
        std::cout<<side<<" candidate "<<code<<": "<<wins<<" vs "<<old<<" gained "<<gain<<" lost "<<loss<<'\n';
        return 0;
    }
    std::vector<int> pool(720);
    std::iota(pool.begin(),pool.end(),0);
    int seed=80000+side*10000;
    for (auto round : {std::array<int,3>{16,72,1},{72,12,2},{320,3,2},{900,1,3}}) {
        int wins[720]{};
        for (int code : pool)
            for (int i=0; i<round[0]; ++i) wins[code]+=play(side,code,seed+i,round[2],Evaluation::Race);
        seed+=round[0];
        std::stable_sort(pool.begin(),pool.end(),[&](int a,int b){return wins[a]>wins[b];});
        pool.resize(round[1]);
        for (int code : pool) std::cout<<code<<'='<<wins[code]<<' ';
        std::cout<<std::endl;
    }
}
