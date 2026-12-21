// c++ -O3 -std=c++17 -Isrc tools/paradox_balance.cpp src/game/paradox.cpp -o build/balance_sim
#include "game/paradox.hpp"
#include <algorithm>
#include <cstdlib>
#include <cstdio>
#include <stdexcept>
using namespace einstein::paradox;
namespace {
struct Stats {
    int firstCaptureSum=0,withCapture=0;
    int entered=0, cleared=0, remaining=0, income=0, bank=0, laws=0, pieces=0, packs=0, refresh=0, early=0;
};
void play(Run& r,Action a,int n=0) {
    if(!r.act(a,n)) throw std::runtime_error("unexpected rejected action");
}
// 固定的主观购买优先级，不读取未来商店或随机数。
int rating(int id) {
    constexpr int ranks[]={5,6,5,6,6,4,7,6,6,7,3,7,9,5,5,5,2,3,4,2,8,10,4,8,3,7,3,2,3,5,5,7,
                           5,5,5,5,5,6,5,6,7,6,6,5,5,4,5,4,3,3,3,3,3};
    static_assert(std::size(ranks)==Laws);
    return id<0?0:ranks[id];
}
int weakSlot(const Run& r) {
    return int(std::min_element(r.laws.begin(),r.laws.end(),[](int a,int b){return rating(a)<rating(b);})-r.laws.begin());
}
int plainPiece(const Run& r) {
    for(int i=r.pieces();i>0;--i) if(r.materials[i]==Plain) return i;
    return -1;
}
void shop(Run& r,Stats& s,bool focused,Route route) {
    for(;;) {
        int best=-1,weak=weakSlot(r);
        for(int i=0;i<3;++i) {
            int id=r.offers[i];
            if(id<0 || r.price(i)>r.coins) continue;
            if(!focused) { if(r.laws[weak]<0) {best=i;break;} }
            else if(rating(id)>=5 && rating(id)>rating(r.laws[weak]) &&
                    (best<0 || rating(id)>rating(r.offers[best]))) best=i;
        }
        if(best>=0) {
            if(r.laws[weak]>=0) play(r,Action::Sell,weak);
            play(r,Action::Buy,best);
            ++s.laws;
            continue;
        }
        bool bought=false;
        for(int i=0;i<2;++i) {
            auto item=r.shelf[i];
            int number=plainPiece(r);
            if(item.role) {
                number=-1;
                for(int j=1;j<=r.pieces();++j) if(!r.roles[j]) {number=j;break;}
            }
            if(item.tarot() && (!focused || item.type==Stock::Wheel || r.coins>=10) && r.act(Action::TarotPack,i)) {
                int dest=0;
                if(r.prize.kind==Kind::Law) dest=rating(r.prize.id)>rating(r.laws[weak])?weak:-1;
                if(r.prize.kind==Kind::Material) {
                    dest=r.canClaim(number)?number:-1;
                    for(int j=1;dest<0 && j<=r.pieces();++j) if(r.canClaim(j)) dest=j;
                }
                if(r.prize.kind>=Kind::Renumber) {
                    dest=-1;
                    for(int k=0;k<=88;++k) if(r.canClaim(k)) { dest=k; break; }
                }
                play(r,Action::Claim,dest);
                ++s.packs;
                bought=true;
            } else if(item.type==Stock::Piece && number>0 && (!focused || item.material!=Gold || r.stage<4) &&
                      r.act(Action::BuyPiece,Run::pieceOrder(i,number))) {
                ++s.pieces;
                bought=true;
            }
        }
        if(bought) continue;
        if(!focused || r.refreshes>=2 || r.coins<7 || !r.act(Action::Refresh)) break;
        ++s.refresh;
    }
    s.bank+=r.coins;
    if(r.plan(route).allowed) play(r,Action::ChooseRoute,int(route));
    else play(r,Action::Next);
}
void run(int seed,bool focused,Stats* stats,Route route) {
    Run r(seed);
    ++stats[0].entered;
    int actions=0;
    bool captured=false;
    for(int tick=0;tick<2000;++tick) {
        Stats& s=stats[r.stage];
        switch(r.phase) {
        case Phase::Failed:return;
        case Phase::Clear:case Phase::Complete:
            ++s.cleared;
            s.remaining+=r.steps;
            s.early+=r.steps>=10;
            s.income+=r.income;
            if(r.phase==Phase::Complete) return;
            play(r,Action::Next);
            break;
        case Phase::Shop:
            shop(r,s,focused,route);
            actions=0; captured=false;
            ++stats[r.stage].entered;
            break;
        case Phase::Play:{
            if(!r.die) {play(r,Action::Roll);break;}
            int best=-1,arg=-1;
            for(auto m:r.moves(r.die)) {
                int v=r.preview(m).total+(m.to-m.from==r.size()+1?13:0);
                if(v>best) {best=v;arg=m.encode();}
            }
            if(r.rerolls && best<(focused?std::max(35,(r.target()-r.score)/std::max(1,r.steps)/2):35))
                play(r,Action::Reroll);
            else {
                auto before=r.board;
                play(r,Action::Play,arg);
                ++actions;
                if(!captured && before[r.ability.exit>=0?r.aim:r.played.to]<0 && !r.ability.shield) {
                    captured=true;
                    ++s.withCapture;
                    s.firstCaptureSum+=actions;
                }
            }
            break;
        }
        case Phase::Reply:play(r,Action::Reply);break;
        case Phase::Won:case Phase::Lost:play(r,Action::Next);break;
        default:throw std::runtime_error("unexpected phase");
        }
    }
    throw std::runtime_error("run did not terminate");
}
}
int main(int argc,char** argv) {
    int count=argc>1?std::atoi(argv[1]):5000, first=argc>2?std::atoi(argv[2]):1;
    int route=argc>3?std::atoi(argv[3]):0; // 0 普通、1 精英、2 事件、3 休息，首领照常挑战
    if(count<1 || first<1 || route<0 || route>3) return 1;
    puts("policy,stage,entered,cleared,pass_pct,cumulative_pct,steps_left,ten_left_pct,income,bank,laws,pieces,tarot,refresh,red_first_enemy_capture,with_capture");
    for(bool focused:{false,true}) {
        Stats stats[Run::stages]{};
        for(int k=0;k<count;++k) run(first+k,focused,stats,Route(route));
        for(int i=0;i<Run::stages;++i) {
            auto s=stats[i];
            double d=std::max(1,s.cleared);
            std::printf("%s,%d,%d,%d,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%d\n",
                focused?"focused":"simple",i+1,s.entered,s.cleared,100.*s.cleared/std::max(1,s.entered),100.*s.cleared/count,
                s.remaining/d,s.early*100/d,s.income/d,s.bank/d,s.laws/d,s.pieces/d,s.packs/d,s.refresh/d,double(s.firstCaptureSum)/std::max(1,s.withCapture),s.withCapture);
        }
    }
}
