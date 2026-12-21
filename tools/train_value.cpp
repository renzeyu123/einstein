// stdin: tools/selfplay.cpp game rows. stdout: C++ weights. No dependencies.
#include "ai/weights.hpp"
#include "core/rules.hpp"
#include "core/moves.hpp"
#include <sstream>
#include <iostream>
#include <iomanip>
#include <random>
#include <stdexcept>
using namespace einstein;
using namespace einstein::engine;

struct Example { Features x; float y; };

static void update(ValueNet& model,const Example& sample,float rate) {
    float hidden[ValueNet::width];
    // Cross entropy for probability (1+tanh(logit))/2.
    float delta=rate*(model.predict(sample.x,hidden)-sample.y);
    for (int i=0;i<ValueNet::width;++i) {
        if (hidden[i]<=0) continue;
        float dh=delta*model.output[i];
        for (int j=0;j<featureCount;++j) model.weights[i][j]-=dh*sample.x[j];
        model.weights[i][featureCount]-=dh;
        model.output[i]-=delta*hidden[i];
    }
    model.output[ValueNet::width]-=delta;
}

int main(int argc,char** argv) {
    int stride=argc>1?std::stoi(argv[1]):1, epochs=argc>2?std::stoi(argv[2]):20;
    if(stride<1 || epochs<1) return 1;
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);
    std::vector<Example> train,test;
    std::string line;
    const auto& race=raceTable();
    while (std::getline(std::cin,line)) {
        std::istringstream input(line);
        int seed,red,blue,a[6],b[6];
        if (!(input>>seed>>red>>blue) || red<0 || red>=720 || blue<0 || blue>=720)
            throw std::runtime_error("invalid layout");
        decode_layout(red,a); decode_layout(blue,b);
        Board board{};
        makeBoardFromLayout(a,b,board);
        std::vector<Features> game;
        std::string token;
        while (input>>token) {
            if (winner(board)!=-1 || token.size()!=5) throw std::runtime_error("invalid game");
            int side=game.size()%2;
            Move move{token[1]-'0',token[2]-'0',token[3]-'0',token[4]-'0'};
            if (!isLegalMove(board,Color(side),token[0]-'0',move)) throw std::runtime_error("illegal move");
            Position p(board);
            game.push_back(features(p,side,race,race.score(p.code[side],p.code[1-side])));
            board=applyMove(board,move);
        }
        int won=winner(board);
        if (won<0) throw std::runtime_error("unfinished game");
        auto& split=seed%5 ? train : test;
        for (size_t i=unsigned(seed)%stride;i<game.size();i+=stride) split.push_back({game[i],int(i%2)==won ? 1.f : -1.f});
    }
    if (train.empty() || test.empty()) return 2;
    std::mt19937 rng(808);
    std::uniform_real_distribution<float> init(-0.5f,0.5f);
    ValueNet model;
    for (auto& row:model.weights) for (float& v:row) v=init(rng);
    for (float& v:model.output) v=init(rng);
    const bool tune=argc==4 && std::string(argv[3])=="--fine-tune";
    if(argc>3 && !tune) return 1;
    if(tune) model=trainedValue;
    for (int epoch=0;epoch<epochs;++epoch) {
        std::shuffle(train.begin(),train.end(),rng);
        for (const auto& sample:train) update(model,sample,(tune?0.00025f:0.0018f)/(1+epoch*0.85f));
    }
    double base=0, fitted=0;
    for (const auto& sample:test) {
        base+=std::pow((sample.x[0]-sample.y)/2,2);
        fitted+=std::pow((model.predict(sample.x)-sample.y)/2,2);
    }
    std::cerr<<"train "<<train.size()<<" test "<<test.size()<<" Brier: "<<base/test.size()
             <<" -> "<<fitted/test.size()<<'\n';
    std::cout<<"#pragma once\n#include \"ai/value.hpp\"\nnamespace einstein::engine {\n"
             <<"inline constexpr ValueNet trainedValue{ {\n"<<std::scientific<<std::setprecision(9);
    for (auto& row:model.weights) {
        std::cout<<"    {";
        for (auto v:row) std::cout<<v<<"f, ";
        std::cout<<"},\n";
    }
    std::cout<<"}, {";
    for (float v:model.output) std::cout<<v<<"f, ";
    std::cout<<"} };\n}\n";
}
