// Read the same held-out games as train_value with stride 4.
#include "ai/evaluate.hpp"
#include "core/rules.hpp"
#include <iostream>
#include <sstream>
using namespace einstein;
using namespace einstein::engine;
int main() {
    std::ios::sync_with_stdio(false);
    std::string line,token;
    double error=0;
    long long count=0;
    while(std::getline(std::cin,line)) {
        std::istringstream input(line);
        int seed,r,b,red[6],blue[6];
        if(!(input>>seed>>r>>b)) return 1;
        if(seed%5) continue;
        decode_layout(r,red); decode_layout(b,blue);
        Board board{};
        if(!makeBoardFromLayout(red,blue,board)) return 2;
        int ply=0;
        std::vector<double> scores;
        while(input>>token) {
            if(token.size()!=5) return 3;
            Move m{token[1]-48,token[2]-48,token[3]-48,token[4]-48};
            if(!isLegalMove(board,Color(ply%2),token[0]-48,m)) return 4;
            if(ply%4==seed%4) scores.push_back(leafScore(Position(board),ply%2,raceTable(),Evaluation::Neural));
            board=applyMove(board,m);
            ++ply;
        }
        int won=winner(board);
        if(won<0) return 5;
        for(double v:scores) {
            double diff=(1+v)*0.5-(won==seed%2);
            error+=diff*diff;
            ++count;
        }
    }
    if(!count) return 6;
    std::cout<<count<<" Brier "<<error/count<<'\n';
}
