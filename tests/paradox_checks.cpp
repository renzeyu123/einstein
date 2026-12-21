#include "game/paradox.hpp"
#include <algorithm>
#include <chrono>
#include <fstream>
#include <iostream>

using namespace einstein::paradox;
#define REQUIRE(x) do { if(!(x)) { std::cerr<<__LINE__<<" failed: " #x "\n";return 1; } } while(false)

int main() {
    {
        for(int count=0;count<=2;++count) {
            Run pact;
            pact.board={}; pact.board[0]=1; pact.board[5]=2; pact.board[24]=-1;
            for(int i=1;i<=count;++i) pact.roles[i]=Skeleton;
            auto control=pact;
            pact.laws[0]=BonePact;
            for(Move m:{Move{0,1},Move{5,6}}) {
                auto base=control.preview(m),boost=pact.preview(m);
                REQUIRE(boost.factor==base.factor && boost.mult==base.mult+2*count);
            }
            for(auto* r:{&control,&pact}) {
                r->score=r->target()-1; r->die=1;
                REQUIRE(r->act(Action::Play,1) && r->phase==Phase::Clear);
            }
            REQUIRE(pact.pactCost==(count?2:0) && pact.coins==control.coins-pact.pactCost);
            REQUIRE(pact.act(Action::Next) && pact.coins==control.coins-pact.pactCost);
        }
    }
    for(int seed=1;seed<=100;++seed) {
        Run a(seed); a.phase=Phase::Shop; a.coins=10;
        a.materials.fill(Gold); a.roles[6]=Mage; a.numbers[6]=1;
        a.shelf[0]={Stock::Empress};
        REQUIRE(a.act(Action::TarotPack,0) && a.prize.kind==Kind::Material && a.prize.id!=Gold);
        a.materials[1]=a.prize.id;
        REQUIRE(!a.canClaim(1) && !a.act(Action::Claim,1) && a.phase==Phase::Reveal);
        int reward=a.prize.id;
        REQUIRE(a.act(Action::Claim,6) && a.materials[6]==reward && a.roles[6]==Mage && a.number(6)==1);
        REQUIRE(a.act(Action::Next) && a.materials[6]==reward);
        REQUIRE(a.act(Action::RewindBattle) && a.materials[6]==reward);
    }
    // 隔离双方行动，检查技能在第二次充能后仍可用。
    {
        auto move=[](Run& a,int from,int to) {
            a.phase=Phase::Play;
            a.die=a.number(a.board[from]);
            return a.act(Action::Play,from*49+to);
        };
        auto wait=[&](Run& a,int steps) {
            a.roles[6]=Deserter;
            for(int i=0;i<steps;++i) if(!move(a,a.board[20]?20:21,a.board[20]?21:20)) return false;
            return true;
        };
        Run a;
        a.board={}; a.board[0]=1; a.board[20]=6;
        a.board[5]=-1; a.board[2]=-2; a.board[3]=-3; a.board[4]=-4;
        a.roles[1]=Mage; a.roles[2]=Mage; a.numbers[2]=1;
        REQUIRE(wait(a,4) && !move(a,0,2) && a.cooldown(1)==1);
        REQUIRE(wait(a,1) && !move(a,0,5) && !move(a,0,4));
        REQUIRE(move(a,0,6) && a.cooldown(1)==0);
        a.patterns[Ritual]=true; a.laws[0]=SpellPower;
        auto preview=a.preview({6,3});
        REQUIRE(move(a,6,3) && !a.board[3] && a.board[6]==1 && a.ability.spell);
        REQUIRE(preview.total==a.last.total && a.last.factor==4.5 && a.cooldown(1)==5 && !a.cooldown(2));
        REQUIRE(wait(a,4) && !move(a,6,4) && wait(a,1) && move(a,6,4));
        REQUIRE(a.board[6]==1 && !a.board[4] && a.cooldown(1)==5);
        Run b;
        b.board={}; b.board[0]=1; b.board[5]=2; b.board[10]=3; b.board[20]=6; b.board[24]=-1;
        b.roles[1]=Necromancer; b.laws[0]=SoulLink;
        REQUIRE(move(b,5,10) && wait(b,4) && move(b,0,1) && !b.ability.revive);
        REQUIRE(move(b,1,2) && b.board[1]==3 && b.cooldown(1)==6 && b.last.fired[0]);
        REQUIRE(move(b,1,2) && b.cooldown(1)==5);
        b.roles[3]=Necromancer;
        REQUIRE(move(b,2,3) && b.board[2]==1 && b.cooldown(1)==4);
        REQUIRE(move(b,2,3) && wait(b,3) && move(b,3,4) && b.board[3]==3);
        Run c;
        c.board={}; c.board[23]=1; c.board[24]=-1; c.blueRoles[1]=Guardian;
        REQUIRE(move(c,23,24) && c.spent(-1) && !c.last.win && !c.last.total && c.board[23]==1);
        REQUIRE(move(c,23,24) && c.last.win && c.board[24]==1);
        Run d;
        d.board={}; d.board[0]=1; d.board[1]=2; d.board[5]=-1;
        d.roles[2]=Skeleton; d.blueRoles[1]=Skeleton;
        REQUIRE(!move(d,0,1) && !move(d,0,5));
        d.roles[1]=Switcher; d.laws[0]=Relay; d.patterns[Exchange]=true;
        REQUIRE(move(d,0,1) && d.board[0]==2 && d.board[1]==1 && d.last.base==90 && d.last.mult==3);
        REQUIRE(move(d,0,6) && d.last.factor==.6);
        d.phase=Phase::Shop; d.coins=5; d.shelf[0]={Stock::Emperor}; d.materials[3]=Gold; d.numbers[3]=1;
        REQUIRE(d.act(Action::TarotPack,0) && d.prize.kind==Kind::Recruit && d.prize.id>Regular);
        REQUIRE(d.act(Action::Claim,3) && d.roles[3]==d.prize.id && d.materials[3]==Gold && d.number(3)==1);
        Run blue;
        blue.board={}; blue.board[0]=1; blue.board[1]=-1; blue.roles[1]=Guardian;
        blue.phase=Phase::Reply; blue.active.route=Route::Elite;
        REQUIRE(blue.act(Action::Reply) && blue.spent(1) && blue.board[0]==1 && !blue.rival.score);
    }

    {
        Run r;
        r.stage=9; r.die=1; r.board={}; r.board[0]=1; r.board[16]=2; r.board[47]=3; r.board[48]=-1;
        r.roles[1]=Switcher; r.roles[2]=Skeleton; r.roles[3]=Guardian;
        r.laws={Relay,Fission,Predator,-1,-1}; r.patterns[Exchange]=true;
        Move remote{0,47,16};
        REQUIRE(!r.act(Action::Play,Move{0,48,16}.encode()));
        REQUIRE(!r.act(Action::Play,Move{0,16,16}.encode()));
        REQUIRE(!r.act(Action::Play,Move{0,47,32}.encode()));
        REQUIRE(!r.act(Action::Play,Move{16,47,0}.encode()));
        auto predicted=r.preview(remote);
        REQUIRE(predicted.fired[0] && !predicted.fired[1] && !predicted.fired[2] && predicted.mult==3);
        REQUIRE(r.act(Action::Play,remote.encode()) && r.last.total==predicted.total);
        REQUIRE(r.board[0]==1 && r.board[16]==3 && r.board[47]==2 && !r.board[32]);
        REQUIRE(r.steps==14 && r.turns==1 && !r.die && !r.spent(3) && r.ability.swap);
        Run reverse;
        reverse.board={}; reverse.board[0]=1; reverse.board[23]=2; reverse.board[24]=-1;
        reverse.roles[1]=Switcher; reverse.die=1;
        REQUIRE(reverse.act(Action::Play,Move{0,0,23}.encode()) && reverse.board[0]==2 && reverse.board[23]==1);
        Run blue;
        blue.board={}; blue.board[24]=-1; blue.board[1]=-2; blue.board[20]=-3; blue.board[0]=1;
        blue.blueRoles[1]=Switcher;
        auto options=blue.moves(1,false);
        REQUIRE(std::any_of(options.begin(),options.end(),[](Move m){return m.from==24 && m.partner==20 && m.to==1;}));
    }
    // 同一局面旋转 180 度并交换阵营，所有兵种的落点应逐一对应。
    for(int role=Regular;role<Roles;++role) {
        Run red,blue;
        red.board.fill(0); blue.board.fill(0);
        red.board[12]=1; red.board[13]=2; red.board[14]=-3; red.board[6]=-4;
        for(int i=0;i<25;++i) blue.board[24-i]=-red.board[i];
        red.roles[1]=role; blue.blueRoles[1]=role;
        auto rm=red.moves(1),bm=blue.moves(1,false);
        REQUIRE(!rm.empty() && rm.size()==bm.size());
        for(auto m:rm) REQUIRE(std::any_of(bm.begin(),bm.end(),[m](Move b){
            return b.from==24-m.from && b.to==24-m.to;
        }));
    }
    std::array<int,Roles> distribution{};
    for(int k:{1,3,6,9,12}) {
        int specialCount=0,total=0;
        for(int seed=1;seed<=3000;++seed) {
            Run blue(seed);
            REQUIRE(blue.blueChance()==0 && std::count(blue.blueRoles.begin(),blue.blueRoles.end(),Regular)==9);
            blue.stage=k-1; blue.phase=Phase::Shop;
            REQUIRE(blue.act(Action::Next));
            for(int i=1;i<=blue.pieces();++i) {
                ++distribution[blue.blueRoles[i]];
                specialCount+=blue.blueRoles[i]!=Regular;
                ++total;
            }
        }
        REQUIRE(std::abs(100.*specialCount/total-5*(1+k/3))<1.);
        std::cout<<"stage "<<k+1<<" special "<<specialCount<<" / "<<total<<"\n";
    }
    for(int count:distribution) REQUIRE(count>0);
    for(int node=1;node<Run::stages;++node) for(int route=0;route<4;++route) {
        Run trip(128);
        trip.phase=Phase::Shop; trip.stage=node-1;
        auto plan=trip.plan(Route(route));
        if(!plan.allowed) continue;
        int base=plan.destination<3?15:plan.destination<6?17:19;
        int extra=route==3?3:route==2?(plan.encounter==Encounter::Workshop?1:-2):0;
        REQUIRE(plan.steps==base+extra);
        REQUIRE(trip.act(Action::ChooseRoute,route) && trip.steps==plan.steps);
        REQUIRE(trip.act(Action::RewindBattle) && trip.steps==plan.steps);
        REQUIRE(trip.bonusSteps==std::max(0,extra));
    }
    Run shopRun(9);
    shopRun.phase=Phase::Shop;
    REQUIRE(!shopRun.act(Action::ChooseRoute,4) && !shopRun.act(Action::ChooseRoute,-1));
    for(int k:{1,4,7,10,13}) {
        auto gate=shopRun;
        gate.stage=k;
        for(int id=1;id<=3;++id) REQUIRE(!gate.act(Action::ChooseRoute,id));
        REQUIRE(gate.act(Action::Next) && gate.boss() && gate.stage==k+1);
    }
    auto elite=shopRun;
    REQUIRE(elite.act(Action::ChooseRoute,int(Route::Elite)));
    REQUIRE(elite.duel() && elite.rival.laws==shopRun.opponent(1).laws && elite.act(Action::Roll));
    elite.score=100000;
    elite.steps=1;
    auto eliteMove=elite.moves(elite.die).front();
    REQUIRE(elite.act(Action::Play,eliteMove.encode()));
    REQUIRE(elite.phase==Phase::Reply && elite.steps==0);
    REQUIRE(elite.act(Action::Reply) && elite.rival.score==elite.rival.last.total && elite.rival.score>0);
    REQUIRE(elite.phase==Phase::Clear && elite.income==6+7+elite.stepIncome+elite.interestIncome);
    REQUIRE(!elite.act(Action::Reply));
    REQUIRE(elite.act(Action::Next) && elite.act(Action::Next) && !elite.eliteBonus());
    Run match=shopRun;
    REQUIRE(match.act(Action::ChooseRoute,int(Route::Elite)));
    match.board.fill(0); match.board[1]=-1; match.board[6]=1;
    match.blueRoles.fill(Regular);
    match.phase=Phase::Reply; match.steps=7;
    match.rival.laws={Motion,-1,-1,-1,-1};
    REQUIRE(match.act(Action::Reply) && match.phase==Phase::Lost && match.steps==7);
    REQUIRE(match.rival.last.win && match.rival.last.fired[0] && match.rival.streak==1);
    int carry=match.rival.score;
    REQUIRE(match.act(Action::Next) && match.rival.score==carry && match.rival.streak==1);
    match.board.fill(0); match.board[23]=1; match.board[24]=-1;
    match.steps=1; match.die=1;
    match.rival.score=match.preview({23,24}).total;
    auto lead=match; ++lead.score;
    REQUIRE(match.act(Action::Play,23*49+24) && match.score==match.rival.score && match.phase==Phase::Failed);
    REQUIRE(lead.act(Action::Play,23*49+24) && lead.phase==Phase::Clear && lead.rival.streak==0);
    REQUIRE(match.canRewind() && match.act(Action::RewindBattle));
    REQUIRE(match.phase==Phase::Play && match.canRewind() && match.act(Action::RewindBattle));
    REQUIRE(match.steps==15 && match.round==1 && match.score==0 && match.rival.score==0);
    REQUIRE(match.duel() && match.rival.laws==lead.rival.laws && match.rival.streak==0);
    Run restart(322);
    restart.phase=Phase::Shop; restart.stage=10; restart.coins=16;
    restart.materials[1]=Glass; restart.roles[1]=Gunner;
    REQUIRE(restart.act(Action::Next));
    restart.coins=21; restart.materials[1]=Plain; restart.steps=2; restart.rerolls=0;
    restart.board.fill(0); restart.board[0]=1; restart.board[1]=2;
    restart.board[2]=-1; restart.board[48]=-8; restart.die=1;
    REQUIRE(restart.act(Action::Play,2) && restart.demons()==1);
    REQUIRE(!restart.canRewind() && restart.act(Action::Reply));
    REQUIRE(restart.act(Action::RewindBattle) && restart.demons()==2 && restart.coins==16);
    REQUIRE(restart.materials[1]==Glass && restart.roles[1]==Gunner && restart.steps==19 && restart.rerolls==2);
    restart.phase=Phase::Shop;
    REQUIRE(!restart.act(Action::RewindBattle) && restart.act(Action::Next) && restart.canRewind());
    auto rest=shopRun;
    rest.laws={Rewind,BorrowedTime,FixedFate,-1,-1};
    REQUIRE(rest.act(Action::ChooseRoute,int(Route::Rest)));
    REQUIRE(rest.steps==18 && rest.stage==2 && rest.rerolls==0 && rest.coins==0);
    REQUIRE(!rest.act(Action::ChooseRoute,0));
    int encounters=0;
    for(int seed=1;seed<=50;++seed) {
        Run r(seed);
        r.phase=Phase::Shop;
        auto option=r.plan(Route::Event);
        encounters|=1<<int(option.encounter);
        REQUIRE(r.act(Action::ChooseRoute,int(Route::Event)));
        REQUIRE(r.stage==2 && r.steps==option.steps && r.coins==option.gold && r.target()==option.target);
        REQUIRE(r.act(Action::Roll));
        auto m=r.moves(r.die).front();
        REQUIRE(r.preview(m).factor==(option.encounter==Encounter::Reactor?1.35:1.0));
        r.phase=Phase::Won;
        REQUIRE(r.act(Action::Next) && r.coins==option.gold && r.steps==option.steps);
        r.phase=Phase::Shop;
        REQUIRE(r.act(Action::Next) && r.steps==17 && r.active.factor==1);
    }
    REQUIRE(encounters==7);
    // 每个禁令都要在走法生成和最终提交时生效。
    for(int stage:{2,5,8}) {
        Run a;
        a.stage=stage;
        a.phase=Phase::Play;
        a.board.fill(0);
        int n=a.size(),from=n+1,to=from+n+1;
        if(stage==8) { to=n*n/2; from=to-1; }
        if(stage==5) { a.board[to]=2; a.board[1]=3; a.board[2]=4; }
        a.board[from]=1;
        a.board[n*n-1]=-1;
        a.score=321;
        a.die=1;
        auto board=a.board;
        for(auto m:a.moves(1)) REQUIRE(m.to!=to);
        REQUIRE(!a.act(Action::Play,from*49+to));
        REQUIRE(a.steps==15 && a.score==321 && board==a.board && a.die==1);
        a.turns=12;
        REQUIRE(!a.act(Action::Play,from*49+to));
        if(stage==2) {
            a.board[from]=0; a.board[11]=1;
            REQUIRE(a.field().weak[12] && a.act(Action::Play,11*49+12) && a.released());
            a.phase=Phase::Play; a.die=1;
            REQUIRE(a.act(Action::Play,12*49+18));
        } else if(stage==5) {
            a.board[1]=0;
            REQUIRE(a.released() && a.act(Action::Play,from*49+to));
        }
        if(stage!=8) {
            a.phase=Phase::Won;
            REQUIRE(a.act(Action::Next) && a.released());
            a.phase=Phase::Shop;
            REQUIRE(a.act(Action::Next) && !a.released());
        }
    }
    Run unit;
    unit.board.fill(0);
    unit.board[12]=1; unit.board[6]=2; unit.board[13]=-3; unit.board[23]=-2;
    unit.die=1;
    auto legalTo=[&](int to) {
        for(auto m:unit.moves(1)) if(m.from==12 && m.to==to) return true;
        return false;
    };
    unit.roles[1]=Deserter;
    REQUIRE(unit.moves(1).size()==6 && legalTo(7) && legalTo(11) && !legalTo(6) && !legalTo(13));
    REQUIRE(!unit.act(Action::Play,12*49+13));
    unit.roles[1]=Traitor;
    REQUIRE(legalTo(6) && legalTo(17) && !legalTo(13) && !legalTo(7));
    REQUIRE(unit.preview({12,6}).factor==2);
    unit.stage=2; REQUIRE(!legalTo(6) && !legalTo(18));
    unit.stage=0;
    unit.roles[1]=Vanguard;
    REQUIRE(legalTo(13) && !legalTo(14) && legalTo(22) && !legalTo(18));
    unit.roles[1]=Hunter;
    REQUIRE(unit.moves(1).size()==1 && legalTo(13));
    unit.roles[1]=Gunner;
    REQUIRE(!legalTo(13) && !legalTo(14));
    unit.board[14]=-5; REQUIRE(legalTo(14) && unit.preview({12,14}).factor==2);
    unit.roles[1]=Cavalry;
    REQUIRE(legalTo(23) && legalTo(9) && !legalTo(1) && !legalTo(13));
    unit.board[23]=4;
    REQUIRE(!legalTo(23));
    unit.stage=5;unit.roles[1]=Traitor;unit.board.fill(0);
    unit.board[12]=1;unit.board[11]=2;unit.board[1]=3;unit.board[3]=4;
    REQUIRE(!legalTo(11));
    Run cost;
    cost.phase=Phase::Shop;cost.coins=20;cost.materials[2]=Gold;cost.numbers[2]=4;
    cost.shelf={Item{Stock::Piece,Plain,Deserter},Item{Stock::Piece,Steel}};
    REQUIRE(cost.act(Action::BuyPiece,2) && cost.roles[2]==Deserter && cost.materials[2]==Gold);
    REQUIRE(cost.act(Action::BuyPiece,12) && cost.roles[2]==Deserter && cost.materials[2]==Steel && cost.number(2)==4);
    cost.laws={BorrowedTime,FixedFate,Reserve,Probability,Leverage};
    REQUIRE(cost.act(Action::Next) && cost.steps==12 && cost.rerolls==0);
    REQUIRE(cost.act(Action::Roll) && !cost.act(Action::Reroll));
    cost.board.fill(0);cost.board[0]=1;cost.board[10]=3;cost.board[24]=-3;cost.die=1;
    int balance=cost.coins;
    auto quote=cost.preview({0,1});
    REQUIRE(cost.coins==balance && quote.fee==1 && quote.total==61);
    REQUIRE(cost.act(Action::Play,1) && cost.coins==balance-1 && cost.score==61);
    cost.coins=0;
    REQUIRE(cost.preview({1,2}).fee==0 && cost.preview({1,2}).total==22);
    cost.laws={BloodPact,-1,-1,-1,-1};cost.upgraded[0]=true;
    REQUIRE(cost.preview({1,2}).factor==.75);
    cost.board[2]=-4;REQUIRE(cost.preview({1,2}).factor==4.125);
    cost.upgraded[0]=false;cost.laws[0]=Truce;
    REQUIRE(cost.preview({1,2}).factor==.6 && cost.preview({1,7}).factor==2);
    cost.laws[0]=Countdown;
    REQUIRE(cost.preview({1,2}).factor==.85);
    cost.steps=3;REQUIRE(cost.preview({1,2}).factor==4);
    Run orbit;
    orbit.stage=8;
    orbit.board.fill(0);
    orbit.board[9]=1; orbit.board[0]=2; orbit.board[48]=-1;
    orbit.die=1;
    auto first=orbit.field();
    REQUIRE(first.locked[24] && first.locked[17] && first.weak[10]);
    REQUIRE(!orbit.act(Action::Play,9*49+17) && orbit.steps==15);
    REQUIRE(orbit.act(Action::Reroll) && orbit.field().locked==first.locked);
    orbit.die=1;
    REQUIRE(orbit.preview({9,10}).factor==1.5 && orbit.act(Action::Play,9*49+10));
    REQUIRE(!orbit.field().locked[17] && orbit.field().locked[24]);
    orbit.phase=Phase::Won;
    REQUIRE(orbit.act(Action::Next) && !orbit.field().locked[17]);
    orbit.turns=50;
    REQUIRE(!orbit.field().weak[10] && !orbit.field().locked[31]);
    orbit.score=orbit.target()/3+1;
    REQUIRE(orbit.field().locked[12] && !orbit.field().locked[17] && orbit.field().phase==2);
    orbit.score=orbit.target()*2/3+1;
    REQUIRE(orbit.field().locked[8] && orbit.field().locked[12] && !orbit.field().locked[17]);
    orbit.board.fill(0); orbit.board[9]=1; orbit.board[48]=-1; orbit.die=1;
    REQUIRE(orbit.act(Action::Play,9*49+10));
    auto cleared=orbit.field();
    REQUIRE(cleared.locked[24] && std::count(cleared.locked.begin(),cleared.locked.end(),true)==1);
    orbit=Run(55); orbit.stage=8;
    for(int wave=1;wave<=3;++wave) {
        orbit.score=((wave-1)*orbit.target()+2)/3;
        auto f=orbit.field();
        REQUIRE(f.phase==wave && std::count(f.locked.begin(),f.locked.end(),true)==(wave==1?3:wave==2?5:9));
        for(int i=0;i<49;++i) REQUIRE(!(f.locked[i] && f.weak[i]));
    }
    // 逐个检查残局里仅余一枚红子时，每个非终点位置都存在合法着法。
    for(int i=0;i<48;++i) {
        orbit.board.fill(0); orbit.board[i]=1; orbit.board[48]=-1;
        REQUIRE(!orbit.moves(1).empty());
        for(auto m:orbit.moves(1)) REQUIRE(!orbit.field().locked[m.to] && m.to!=24);
    }
    for(int stage:{0,3,6}) {
        Run shop;
        shop.stage=stage;
        shop.coins=100;
        REQUIRE(!shop.act(Action::BuyPiece,11));
        shop.phase=Phase::Shop;
        shop.laws={Motion,Mass,Constant,Speed,Gravity};
        auto held=shop.laws;
        int number=shop.pieces();
        shop.shelf[0]={Stock::Piece,Gold};
        for(int bad:{-1,0,number+1,10,11+number,61,999})
            REQUIRE(!shop.act(Action::BuyPiece,bad));
        REQUIRE(shop.coins==100);
        for(int m=Gold;m<Materials;++m) {
            shop.shelf[0]={Stock::Piece,m};
            int order=Run::pieceOrder(0,number), cost=Run::piecePrices[m];
            shop.coins=cost-1;
            REQUIRE(!shop.act(Action::BuyPiece,order) && shop.coins==cost-1);
            shop.coins=2*cost;
            REQUIRE(shop.act(Action::BuyPiece,order));
            REQUIRE(!shop.act(Action::BuyPiece,order));
            REQUIRE(shop.materials[number]==m && shop.coins==cost && shop.laws==held && shop.shelf[0].type==Stock::Sold);
        }
        REQUIRE(shop.act(Action::Next) && shop.materials[number]==Crystal);
    }
    int roleHits[Roles]={};
    int mix[3]={},lawHits[Laws]={},pieceHits[Materials]={};
    for(int seed=1;seed<=20000;++seed) {
        Run shop(seed);
        shop.coins=50;
        shop.phase=Phase::Clear;
        REQUIRE(shop.act(Action::Next));
        REQUIRE(shop.shelf[0].role>=Guardian || shop.shelf[1].role>=Guardian);
        REQUIRE(shop.act(Action::Refresh));
        auto left=shop.shelf[0], right=shop.shelf[1];
        ++mix[left.tarot()+right.tarot()];
        REQUIRE(left.type!=right.type || left.material!=right.material || left.role!=right.role);
        for(auto law:shop.offers) ++lawHits[law];
        REQUIRE(shop.offers[0]!=shop.offers[1] && shop.offers[0]!=shop.offers[2] && shop.offers[1]!=shop.offers[2]);
        for(int slot=0;slot<2;++slot) {
            auto item=shop.shelf[slot];
            if(item.tarot()) {
                REQUIRE(!shop.act(Action::BuyPiece,Run::pieceOrder(slot,1)));
                REQUIRE(shop.act(Action::TarotPack,slot));
                REQUIRE(int(shop.prize.kind)==int(item.type)-int(Stock::Magician));
                REQUIRE(shop.act(Action::Claim,-1));
                REQUIRE(!shop.act(Action::TarotPack,slot));
            } else {
                if(item.role) ++roleHits[item.role]; else ++pieceHits[item.material];
                REQUIRE(!shop.act(Action::TarotPack,slot));
                REQUIRE(shop.act(Action::BuyPiece,Run::pieceOrder(slot,slot+1)));
            }
            REQUIRE(shop.shelf[slot].type==Stock::Sold);
        }
        shop.patterns.fill(true);
        REQUIRE(shop.act(Action::Refresh));
        for(auto item:shop.shelf) REQUIRE(item.type!=Stock::Sold && item.type!=Stock::Wheel);
    }
    for(int role=Deserter;role<Roles;++role) REQUIRE(roleHits[role]>0);
    REQUIRE(mix[0]>5500 && mix[2]>3500 && mix[1]>9000);
    for(int cash=5;cash<=8;++cash) for(int seed=1;seed<=500;++seed) {
        Run r(seed);
        r.phase=Phase::Clear; r.coins=cash;
        REQUIRE(r.act(Action::Next));
        REQUIRE(std::any_of(r.shelf.begin(),r.shelf.end(),[&](Item item){
            return item.role>=Guardian && Run::itemCost(item)<=cash;
        }));
        int dry=0;
        r.coins=1000;
        for(int j=0;j<30;++j) {
            REQUIRE(r.act(Action::Refresh));
            dry=r.shelf[0].role>=Guardian || r.shelf[1].role>=Guardian?0:dry+1;
            REQUIRE(dry<3);
            REQUIRE(!r.shelf[0].role || r.shelf[0].role!=r.shelf[1].role);
        }
    }
    REQUIRE(lawHits[Motion]>lawHits[Mass] && lawHits[Mass]>lawHits[Predator] && lawHits[Predator]>lawHits[Constant]);
    REQUIRE(pieceHits[Gold]>pieceHits[Glass] && pieceHits[Glass]>pieceHits[Crystal] && pieceHits[Crystal]>pieceHits[Steel]);
    std::cout<<"shelves PP/mixed/TT "<<mix[0]<<" "<<mix[1]<<" "<<mix[2]<<"\n";
    for(int law=Capacitor;law<Laws;++law) REQUIRE(lawHits[law]>0);
    // 相同种子下只变更一张无关或同流派的持牌，检查首个货位的抽取偏向。
    int relatedHits=0,otherHits=0;
    for(int seed=1;seed<=5000;++seed) {
        for(int held:{Motion,Adjacent}) {
            Run shop(seed);
            shop.phase=Phase::Clear;
            shop.laws[0]=held;
            REQUIRE(shop.act(Action::Next));
            if(shop.offers[0]==Harmonics) ++(held==Motion?otherHits:relatedHits);
        }
    }
    REQUIRE(otherHits>0 && relatedHits==otherHits);
    // 身份、盾牌编号、材质相互独立。同号和最近邻都要枚举全部候选。
    Run twins(89);
    twins.coins=100;
    twins.phase=Phase::Shop;
    twins.materials[2]=Flame;
    twins.shelf={Item{Stock::Lovers},Item{Stock::Moon}};
    REQUIRE(twins.act(Action::TarotPack,0) && !twins.act(Action::Claim,22));
    REQUIRE(!twins.canClaim(-2) && !twins.canClaim(70));
    REQUIRE(twins.act(Action::Claim,23) && twins.number(2)==3 && twins.number(3)==3);
    REQUIRE(twins.materials[2]==Flame && twins.materials[3]==Plain);
    REQUIRE(twins.act(Action::TarotPack,1) && !twins.canClaim(32));
    REQUIRE(twins.act(Action::Claim,24) && twins.materials[4]==Flame && twins.materials[2]==Flame);
    twins.board.fill(0);
    twins.board[0]=1; twins.board[5]=2; twins.board[10]=3;
    twins.board[6]=-3;twins.board[24]=-4;
    REQUIRE(twins.moves(3).size()==6 && twins.moves(2).size()==9);
    twins.laws={Odd,Antimatter,Reserve,-1,-1};
    twins.shelf={Item{Stock::Star},Item{Stock::Sun}};
    REQUIRE(twins.act(Action::TarotPack,0) && !twins.canClaim(2) && !twins.canClaim(3));
    REQUIRE(twins.act(Action::Claim,0) && !twins.canEnhance(0));
    REQUIRE(twins.act(Action::TarotPack,1) && twins.act(Action::Claim,3));
    twins.phase=Phase::Play; twins.die=3;
    auto capture=twins.preview({5,6});
    REQUIRE(capture.base==130 && capture.mult==7 && capture.factor==7.5 && capture.count==3);
    REQUIRE(twins.act(Action::Play,5*49+6) && twins.history(1)==3 && twins.board[6]==2);
    twins.phase=Phase::Shop;
    REQUIRE(twins.act(Action::Sell,0) && !twins.upgraded[0]);
    twins.shelf[0]={Stock::Justice};
    REQUIRE(twins.act(Action::TarotPack,0) && !twins.canClaim(23) && twins.act(Action::Claim,12));
    REQUIRE(twins.number(1)==3 && twins.number(2)==1 && twins.materials[2]==Flame);
    REQUIRE(twins.act(Action::Next) && twins.favored==3 && twins.number(1)==3);
    int biased=0;
    for(int seed=1;seed<=6000;++seed) {
        Run lucky(seed); lucky.favored=3;
        REQUIRE(lucky.act(Action::Roll)); biased+=lucky.die==3;
    }
    REQUIRE(biased>1500 && biased<1950);
    Run combo;
    combo.board.fill(0);
    combo.board[0]=1; combo.board[1]=2; combo.board[2]=3; combo.board[5]=4;
    combo.board[6]=5; combo.board[7]=6; combo.board[22]=-1;
    combo.laws={Afterglow,Implosion,Attrition,Adjacent,Harmonics};
    combo.die=1;
    auto sacrifice=combo.preview({0,1});
    REQUIRE(!sacrifice.fired[0] && sacrifice.fired[1] && sacrifice.fired[2]);
    REQUIRE(!sacrifice.fired[3] && !sacrifice.fired[4]);
    REQUIRE(sacrifice.base==44 && sacrifice.mult==5.5 && sacrifice.count==3);
    REQUIRE(combo.act(Action::Play,1) && combo.score==sacrifice.total);
    auto next=combo.preview({1,2});
    REQUIRE(next.base==30+30+28 && next.mult==9.5 && next.fired[4] && !next.fired[3]);
    combo.board[1]=2;
    auto adjacent=combo.preview({1,2});
    REQUIRE(adjacent.base==next.base+145 && adjacent.fired[3] && adjacent.fired[4] && adjacent.count==6);
    combo.phase=Phase::Won;
    REQUIRE(combo.act(Action::Next));
    auto fresh=combo.preview(combo.moves(1).front());
    REQUIRE(!fresh.fired[0] && !fresh.fired[3] && !fresh.fired[4]);
    Run low;
    low.board.fill(0);
    low.board[0]=1; low.board[1]=2; low.board[2]=3; low.board[5]=4; low.board[24]=-1;
    low.laws={Afterglow,Attrition,LastStand,ReserveFund,GoldStandard};
    low.coins=100;
    auto endgame=low.preview({0,1});
    REQUIRE(endgame.base==30+24+42+60 && endgame.mult==6.5 && endgame.factor==2.5);
    low.coins=0;
    auto empty=low.preview({0,6});
    REQUIRE(empty.base==15+24+28 && empty.factor==.75 && !empty.fired[3] && empty.fired[4]);
    Run spark;
    spark.laws={Capacitor,Discharge,Symmetry,-1,-1};
    REQUIRE(spark.act(Action::Roll));
    auto opening=spark.preview(spark.moves(spark.die).front());
    REQUIRE(opening.fired[0] && opening.fired[1] && opening.factor==.9);
    REQUIRE(spark.act(Action::Reroll) && spark.act(Action::Reroll));
    auto move=spark.moves(spark.die).front();
    auto surge=spark.preview(move);
    REQUIRE(!surge.fired[0] && surge.fired[1] && surge.factor==2.5);
    REQUIRE(spark.act(Action::Play,move.encode()) && spark.last.total==surge.total);
    REQUIRE(spark.act(Action::Reply) && spark.act(Action::Roll));
    spark.upgraded[1]=true;
    REQUIRE(spark.preview(spark.moves(spark.die).front()).factor==.9);
    low.upgraded[4]=true;
    REQUIRE(low.preview({0,6}).factor==.75);
    REQUIRE(pathOf(Leverage)==pathOf(GoldStandard) && pathOf(FixedFate)==pathOf(Reserve));
    Run dice;
    REQUIRE(dice.phase==Phase::Play && !dice.act(Action::Open) && !dice.act(Action::Reroll));
    dice.phase=Phase::Shop;
    dice.laws={Reserve,Probability,KineticReset,Resonance,Conservation};
    REQUIRE(dice.act(Action::Next) && dice.rerolls==5);
    REQUIRE(dice.act(Action::Roll));
    for(int n=0;n<=5;++n) {
        REQUIRE(dice.spentRerolls()==n && dice.rerolls==5-n);
        auto m=dice.moves(dice.die).front();
        auto plain=dice;
        plain.laws.fill(-1);
        auto p=dice.preview(m),q=plain.preview(m);
        REQUIRE(p.base==q.base+n*20 && p.mult==q.mult+n*.75+5-n);
        REQUIRE(dice.act(Action::Reroll)==(n<5));
    }
    dice.phase=Phase::Won;
    REQUIRE(dice.act(Action::Next) && !dice.rerolls && dice.spentRerolls()==5);
    dice.phase=Phase::Shop;
    REQUIRE(dice.act(Action::Next) && dice.rerolls==5 && !dice.spentRerolls());
    Run win;
    win.phase=Phase::Play;
    win.board.fill(0);
    win.board[19]=3;
    win.board[13]=-4;
    win.board[1]=1;
    win.die=3;
    win.stage=1;
    REQUIRE(win.act(Action::Play,19*49+24));
    REQUIRE(win.phase==Phase::Won && win.score==630 && win.steps==14 && win.coins==2);
    REQUIRE(win.act(Action::Next) && win.multiplier()==1.5 && win.round==2 && win.score==630 && win.steps==14);
    win.phase=Phase::Reply;
    win.board.fill(0);
    win.board[1]=-1;
    win.board[10]=2;
    REQUIRE(win.act(Action::Reply) && win.phase==Phase::Lost && win.steps==12 && win.score==630 && win.multiplier()==1);
    Run gate;
    gate.stage=11;
    gate.board.fill(0);
    gate.die=1; gate.board[9]=1; gate.board[16]=-1; gate.board[17]=-8;
    REQUIRE(gate.demons()==2 && gate.preview({9,10}).factor==.8);
    REQUIRE(gate.preview({9,16}).factor==.9 && gate.act(Action::Play,9*49+16));
    REQUIRE(gate.demons()==1 && !gate.demon(-1) && gate.demon(-8));
    gate.phase=Phase::Play; gate.die=1;
    REQUIRE(gate.act(Action::Play,16*49+17) && !gate.demons() && gate.last.factor==1);
    REQUIRE(gate.phase==Phase::Won && gate.act(Action::Next) && !gate.demons());
    Run warp;
    warp.stage=9; warp.board.fill(0); warp.board[9]=1; warp.board[48]=-2; warp.die=1;
    auto predicted=warp.preview({9,16});
    auto blocked=warp; blocked.board[32]=-3;
    REQUIRE(blocked.act(Action::Play,9*49+16) && blocked.board[16]==1 && blocked.board[32]==-3);
    REQUIRE(warp.act(Action::Play,9*49+16) && warp.board[32]==1 && !warp.board[16]);
    REQUIRE(warp.last.total==predicted.total && warp.aim==16 && warp.played.to==32);
    // 蓝 1 在右下青环吃子，应落在左上青环。两种颜色、两关和精英计分共用此规则。
    for(int stage:{9,13}) for(int entry:{16,18,30,32}) {
        Run red;
        red.stage=stage; red.board={}; red.die=1;
        int from=entry-8,exit=48-entry;
        red.board[from]=1; red.board[entry]=-1; red.board[48]=-2;
        red.materials[1]=Flame; red.laws[0]=Predator;
        auto predictedHit=red.preview({from,entry});
        REQUIRE(predictedHit.fired[0] && predictedHit.base>=130 && red.arrival({from,entry})==exit);
        Run occupied=red,shield=red,swap=red;
        REQUIRE(red.act(Action::Play,49*from+entry) && red.last.total==predictedHit.total);
        REQUIRE(!red.board[from] && !red.board[entry] && red.board[exit]==1 && red.played.to==exit);
        occupied.board[exit]=-4;
        REQUIRE(occupied.act(Action::Play,49*from+entry) && occupied.board[entry]==1 && occupied.board[exit]==-4);
        shield.blueRoles[1]=Guardian;
        REQUIRE(shield.act(Action::Play,49*from+entry) && shield.ability.shield && shield.ability.exit<0);
        REQUIRE(shield.board[entry]==-1 && shield.board[from]==1 && !shield.board[exit]);
        swap.roles[1]=Switcher; swap.board[entry]=2;
        REQUIRE(swap.act(Action::Play,49*from+entry) && swap.board[entry]==1 && swap.board[from]==2 && !swap.board[exit]);
        for(bool duel:{false,true}) {
            Run blue;
            blue.stage=stage; blue.phase=Phase::Reply; blue.board={};
            blue.board[entry+8]=-1; blue.board[entry]=1; blue.board[0]=2;
            if(duel) {blue.active.route=Route::Elite; blue.rival.laws[0]=Predator;}
            REQUIRE(blue.act(Action::Reply) && blue.reply.to==exit && blue.board[exit]==-1);
            REQUIRE(!blue.board[entry] && !blue.board[entry+8] && blue.steps==15);
            if(duel) REQUIRE(blue.rival.last.fired[0] && blue.rival.last.base==((entry==16 || entry==32)?55:50) && blue.rival.score==10*blue.rival.last.base);
        }
    }
    Run shift;
    shift.stage=10; shift.turns=2; shift.board.fill(0);
    shift.board[14]=1; shift.board[28]=-2;
    REQUIRE(shift.act(Action::Roll) && shift.board[14]==-2 && shift.board[28]==1);
    REQUIRE(shift.act(Action::Reroll) && shift.board[28]==1);
    shift.die=0; shift.turns=5; shift.board[2]=3;
    REQUIRE(shift.act(Action::Roll) && shift.board[4]==3 && !shift.board[2]);
    Run hole;
    hole.stage=13; hole.turns=1; hole.board.fill(0);
    hole.board[24]=1; hole.board[10]=2; hole.board[18]=-1;
    REQUIRE(hole.field(true).locked[17] && hole.act(Action::Roll));
    REQUIRE(hole.field().locked[17] && hole.board[24]==1 && hole.portal(16)==32);
    for(auto m:hole.moves(2)) REQUIRE(m.to!=17);
    for(auto m:hole.moves(1,false)) REQUIRE(m.to!=17);
    int misses=0;
    for(int seed=1;seed<=2000;++seed) {
        Run transform(seed);
        transform.stage=14; transform.board.fill(0); transform.die=1;
        transform.board[0]=1; transform.board[1]=-3; transform.board[48]=-5;
        auto other=transform;
        auto hit=transform.preview({0,1});
        REQUIRE(transform.act(Action::Play,1) && other.act(Action::Play,1));
        int cell=transform.played.to;
        REQUIRE(transform.board==other.board && (cell==1 || cell==7 || cell==8));
        REQUIRE(transform.board[cell]==1 && (cell==1?transform.last.total==hit.total:transform.board[1]==-3));
        misses+=cell!=1;
    }
    REQUIRE(misses>720 && misses<880);
    std::cout<<"Laplace misses "<<misses<<" / 2000\n";
    Run ninth;
    ninth.stage=8;
    ninth.board.fill(0);
    ninth.board[47]=1; ninth.board[48]=-1;
    ninth.score=ninth.target()-1; ninth.die=1;
    REQUIRE(ninth.act(Action::Play,47*49+48) && ninth.phase==Phase::Clear);
    REQUIRE(ninth.act(Action::Next) && ninth.act(Action::Next) && ninth.stage==9);
    REQUIRE(ninth.size()==7 && ninth.pieces()==8);
    Run final;
    final.phase=Phase::Play;
    final.stage=Run::stages-1;
    final.board.fill(0);
    final.board[47]=7;
    final.board[48]=-7;
    final.steps=1;
    final.score=final.target()-1;
    final.die=7;
    REQUIRE(final.act(Action::Play,47*49+48) && final.phase==Phase::Complete);
    REQUIRE(!final.act(Action::Next));
    Run special;
    special.phase=Phase::Shop;
    special.laws[0]=Rewind;
    REQUIRE(special.act(Action::Next) && special.steps==18 && special.bonusSteps==3);
    special.laws[1]=Symmetry;
    special.die=1;
    REQUIRE(special.act(Action::Flip) && special.die==6);
    REQUIRE(special.act(Action::Flip) && !special.act(Action::Flip) && special.die==1);
    special.laws[2]=Perpetual;
    special.board.fill(0);
    special.board[19]=1;
    special.board[13]=-2;
    special.bonusSteps=9;
    REQUIRE(special.act(Action::Play,19*49+24) && special.steps==18 && special.bonusSteps==10);
    Run chain;
    chain.board.fill(0);
    chain.board[0]=1;
    chain.board[1]=2;
    chain.board[24]=-4;
    chain.die=1;
    chain.laws={Motion,Even,Odd,Constant,Speed};
    auto points=chain.preview({0,6});
    REQUIRE(points.count==5 && points.beats[0].value.total==15);
    REQUIRE(points.beats[1].slot==0 && points.beats[1].value.total==40);
    REQUIRE(points.beats[2].slot==2 && points.beats[2].value.total==160);
    REQUIRE(points.beats[3].value.total==240 && points.beats[4].value.total==540);
    REQUIRE(chain.act(Action::Play,6) && chain.score==540 && chain.last.total==points.total);
    Run sample;
    sample.phase=Phase::Play;
    sample.board.fill(0);
    sample.board[0]=1;
    sample.board[1]=2;
    sample.board[2]=3;
    sample.board[24]=-6;
    sample.patterns[Fibonacci]=true;
    sample.laws[0]=Motion;
    sample.materials[3]=Crystal;
    for(int i=0;i<3;++i) {
        sample.die=i+1;
        sample.phase=Phase::Play;
        REQUIRE(sample.act(Action::Play,i*49+i+5));
    }
    REQUIRE(sample.last.factor==4 && sample.last.total==700);
    int completed=0;
    bool categories[int(Kind::Recruit)+1]{};
    auto file=std::filesystem::temp_directory_path()/("paradox-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    {
        Run repeated(128),loaded;
        for(int i=0;i<5000;++i) {
            REQUIRE(repeated.act(Action::Roll) && repeated.act(Action::RewindBattle));
        }
        REQUIRE(repeated.save(file) && std::filesystem::file_size(file)<256);
        REQUIRE(loaded.load(file) && repeated.board==loaded.board);
        REQUIRE(repeated.act(Action::RewindBattle) && loaded.act(Action::RewindBattle));
        REQUIRE(loaded.board==repeated.board && loaded.steps==15);
    }
    std::ofstream(file)<<"PARADOX14 0 0 0 0 0 0 0 0 0 0 0 0 18 1\n2 0\nEND\n";
    Run ongoing;
    REQUIRE(ongoing.load(file) && ongoing.target()==800);
    REQUIRE(ongoing.act(Action::RewindBattle) && ongoing.target()==650);
    REQUIRE(ongoing.save(file) && ongoing.load(file) && ongoing.target()==650);
    std::ofstream(file)<<"PARADOX1 23 0\nEND\n";
    Run unopened;
    REQUIRE(unopened.load(file) && unopened.phase==Phase::Play && unopened.steps==15);
    std::ofstream(file)<<"PARADOX1 23 2\n0 0\n1 -1\nEND\n";
    Run migrated;
    REQUIRE(migrated.load(file) && migrated.coins==2 && migrated.phase==Phase::Play);
    REQUIRE(migrated.steps==20);
    REQUIRE(migrated.act(Action::Roll) && migrated.act(Action::Reroll) && migrated.save(file));
    Run check;
    REQUIRE(check.load(file) && check.coins==2 && check.rerolls==1 && check.die==migrated.die);
    // 以真实操作序列跑完整冒险，校验开奖、存档、重开、难度变化和商店。
    std::ofstream(file)<<"PARADOX2 0 3 14\n2 0\n3 306\n4 0\n2 0\n3 606\n4 0\n2 0\n3 51\n4 0\n2 0\n3 906\n5 0\n12 11\n10 0\nEND\n";
    Run oldShop;
    REQUIRE(oldShop.load(file) && oldShop.phase==Phase::Reveal && oldShop.materials[1]==Gold);
    REQUIRE(oldShop.act(Action::Claim,-1) && oldShop.save(file) && check.load(file));
    REQUIRE(check.coins==oldShop.coins && check.phase==Phase::Shop);
    for(int i=0;i<2;++i) {
        REQUIRE(check.shelf[i].type==oldShop.shelf[i].type && check.shelf[i].type!=Stock::Sold);
        REQUIRE(check.shelf[i].material==oldShop.shelf[i].material);
    }
    std::ofstream(file)<<"PARADOX3 0 0 3 16\n2 0\n3 306\n4 0\n2 0\n3 606\n4 0\n2 0\n3 51\n4 0\n2 0\n3 906\n5 0\n6 0\n7 0\n5 0\n2 0\nEND\n";
    Run migratedShop;
    REQUIRE(migratedShop.load(file) && migratedShop.stage==1 && migratedShop.target()==1200);
    REQUIRE(migratedShop.act(Action::Reroll) && migratedShop.save(file) && check.load(file));
    REQUIRE(check.target()==1200 && check.die==migratedShop.die && check.coins==migratedShop.coins);
    check.phase=Phase::Shop;
    REQUIRE(check.act(Action::Next) && check.target()==Run::targets[2]);
    std::ofstream(file)<<"PARADOX8 0 0 0 0 0 0 3 16\n2 0\n3 306\n4 0\n2 0\n3 606\n4 0\n2 0\n3 51\n4 0\n2 0\n3 906\n5 0\n6 0\n7 0\n5 0\n2 0\nEND\n";
    Run migrated8;
    REQUIRE(migrated8.load(file) && migrated8.laws[0]==19 && migrated8.coins==2 && migrated8.die==5);
    REQUIRE(migrated8.save(file) && check.load(file) && check.board==migrated8.board);
    std::ofstream(file)<<"PARADOX9 0 0 0 0 0 0 0 3 16\n2 0\n3 306\n4 0\n2 0\n3 606\n4 0\n2 0\n3 51\n4 0\n2 0\n3 906\n5 0\n6 0\n7 0\n5 0\n2 0\nEND\n";
    Run migrated9;
    REQUIRE(migrated9.load(file) && migrated9.die==5 && migrated9.laws[0]==19);
    REQUIRE(migrated9.act(Action::Reroll) && migrated9.save(file) && check.load(file));
    REQUIRE(check.board==migrated9.board && check.die==migrated9.die && check.blueRoles==migrated9.blueRoles);
    Run budget;
    budget.phase=Phase::Shop;
    budget.offers={Reserve,Universe,Entropy};
    REQUIRE(budget.price(0)==3 && budget.price(1)==4 && budget.price(2)==8);
    budget.coins=8;
    REQUIRE(budget.act(Action::Buy,2) && budget.coins==0 && budget.resale(0)==4);
    REQUIRE(budget.act(Action::Sell,0) && budget.coins==4);
    std::ofstream(file)<<"PARADOX4 0 0 0 3 16\n2 0\n3 306\n4 0\n2 0\n3 606\n4 0\n2 0\n3 51\n4 0\n2 0\n3 906\n5 0\n6 0\n7 0\n5 0\n2 0\nEND\n";
    Run v4;
    REQUIRE(v4.load(file) && v4.laws[0]==Odd && v4.coins==4 && v4.die==6 && v4.target()==1350);
    REQUIRE(v4.act(Action::Reroll) && v4.save(file) && check.load(file));
    REQUIRE(check.die==v4.die && check.laws==v4.laws && check.coins==v4.coins);
    std::ofstream(file)<<"PARADOX5 0 0 0 0 3 16\n2 0\n3 306\n4 0\n2 0\n3 606\n4 0\n2 0\n3 51\n4 0\n2 0\n3 906\n5 0\n6 0\n7 0\n5 0\n2 0\nEND\n";
    Run v5;
    REQUIRE(v5.load(file) && v5.laws[0]==Hole && v5.coins==4 && v5.die==6);
    REQUIRE(v5.act(Action::Reroll) && v5.save(file) && check.load(file));
    REQUIRE(check.die==v5.die && check.laws==v5.laws);
    std::ofstream(file)<<"PARADOX6 0 0 0 0 0 3 16\n2 0\n3 306\n4 0\n2 0\n3 606\n4 0\n2 0\n3 51\n4 0\n2 0\n3 906\n5 0\n6 0\n7 0\n5 0\n2 0\nEND\n";
    Run v6;
    REQUIRE(v6.load(file) && v6.laws[0]==Hole && v6.coins==4 && v6.die==6);
    REQUIRE(v6.act(Action::Reroll) && v6.save(file) && check.load(file));
    REQUIRE(check.die==v6.die && check.laws==v6.laws);
    bool testedRoutes=false;
    bool testedRole=false;
    bool testedOrder=false;
    bool savedTwins=false;
    for(int seed=1;seed<=100;++seed) {
        Run a(seed);
        for(int j=0;j<1200 && a.phase!=Phase::Failed && a.phase!=Phase::Complete;++j) {
            if(seed==1 || j==2 || a.stage>=9) {
                REQUIRE(a.save(file));
                Run copy;
                REQUIRE(copy.load(file));
                REQUIRE(copy.stage==a.stage && copy.phase==a.phase && a.board==copy.board && copy.coins==a.coins);
                REQUIRE(a.score==copy.score && a.steps==copy.steps && a.laws==copy.laws && a.patterns==copy.patterns);
                REQUIRE(a.prize.kind==copy.prize.kind && a.prize.id==copy.prize.id && a.materials==copy.materials);
                REQUIRE(a.upgraded==copy.upgraded && a.numbers==copy.numbers && a.favored==copy.favored);
                REQUIRE(a.die==copy.die && a.offers==copy.offers);
                REQUIRE(a.blueRoles==copy.blueRoles);
                REQUIRE(a.played.to==copy.played.to && a.demons()==copy.demons() && a.field().locked==copy.field().locked);
                REQUIRE(a.field().weak==copy.field().weak && a.released()==copy.released());
            }
            switch(a.phase) {
            case Phase::Tarot: REQUIRE(false); break;
            case Phase::Play: {
                if(!a.turns && !a.die) {
                    for(int i=1;i<=a.pieces();++i) for(int sign:{1,-1})
                        REQUIRE(std::count(a.board.begin(),a.board.end(),i*sign)==1);
                }
                if(!a.die) { REQUIRE(a.act(Action::Roll)); break; }
                int best=-1,arg=-1;
                for(auto m:a.moves(a.die)) {
                    int value=a.preview(m).total+(m.to-m.from==a.size()+1?13:0);
                    if(value>best) {best=value;arg=m.encode();}
                }
                REQUIRE(arg>=0);
                if(best<35 && a.rerolls) REQUIRE(a.act(Action::Reroll));
                else REQUIRE(a.act(Action::Play,arg));
                break;
            }
            case Phase::Reveal: {
                auto before=a;
                auto kind=a.prize.kind;
                if(kind==Kind::Renumber && !savedTwins && a.number(2)!=3) {
                    Run mid,end;
                    REQUIRE(a.save(file) && mid.load(file) && mid.phase==Phase::Reveal);
                    REQUIRE(mid.act(Action::Claim,23) && mid.save(file) && end.load(file));
                    REQUIRE(end.number(2)==3 && end.coins==a.coins && end.phase==Phase::Shop);
                    savedTwins=true;
                }
                categories[int(kind)]=true;
                auto slot=std::find(a.laws.begin(),a.laws.end(),-1);
                int index=kind==Kind::Law?(slot==a.laws.end()?-1:int(slot-a.laws.begin())):1;
                if(kind==Kind::Material || kind>=Kind::Renumber) {
                    index=-1;
                    for(int x=0;x<=88;++x) if(a.canClaim(x)) { index=x;break; }
                }
                REQUIRE(a.act(Action::Claim,index));
                if(kind!=Kind::Law) REQUIRE(a.laws==before.laws);
                if(kind!=Kind::Material && kind!=Kind::Clone) REQUIRE(a.materials==before.materials);
                if(kind!=Kind::Pattern) REQUIRE(a.patterns==before.patterns);
                break;
            }
            case Phase::Reply: REQUIRE(a.act(Action::Reply)); break;
            case Phase::Shop:
                if(!testedRoutes && a.stage==0) {
                    for(int id=0;id<=3;++id) {
                        Run chosen=a,loaded;
                        chosen.plan(Route::Event);
                        REQUIRE(chosen.act(Action::ChooseRoute,id));
                        REQUIRE(chosen.save(file) && loaded.load(file));
                        REQUIRE(loaded.stage==chosen.stage && loaded.steps==chosen.steps && loaded.target()==chosen.target());
                        REQUIRE(loaded.coins==chosen.coins && loaded.trail==chosen.trail && loaded.active.factor==chosen.active.factor);
                        REQUIRE(loaded.act(Action::Roll) && chosen.act(Action::Roll) && chosen.die==loaded.die);
                        if(id==int(Route::Elite)) {
                            auto m=chosen.moves(chosen.die).front();
                            REQUIRE(chosen.act(Action::Play,m.encode()) && chosen.act(Action::Reply));
                            REQUIRE(chosen.save(file) && loaded.load(file));
                            REQUIRE(chosen.rival.score>0 && loaded.rival.score==chosen.rival.score);
                            REQUIRE(loaded.rival.laws==chosen.rival.laws && loaded.rival.last.total==chosen.rival.last.total);
                            REQUIRE(chosen.act(Action::RewindBattle) && chosen.save(file) && loaded.load(file));
                            REQUIRE(loaded.rival.score==0 && loaded.score==0 && loaded.board==chosen.board);
                            for(int retry=0;retry<5;++retry) {
                                auto layout=loaded.board;
                                REQUIRE(loaded.canRewind() && loaded.act(Action::RewindBattle));
                                REQUIRE(chosen.act(Action::RewindBattle) && chosen.board==loaded.board && loaded.board!=layout);
                                REQUIRE(loaded.steps==chosen.active.steps && loaded.score==0 && loaded.rival.score==0);
                                REQUIRE(loaded.save(file) && loaded.load(file) && loaded.board==chosen.board);
                            }
                            REQUIRE(loaded.act(Action::Roll) && chosen.act(Action::Roll) && chosen.die==loaded.die);
                        }
                        if(!id) {
                            Run legacy=a;
                            REQUIRE(legacy.act(Action::Next) && legacy.act(Action::Roll));
                            REQUIRE(legacy.board==chosen.board && legacy.die==chosen.die);
                        }
                    }
                    testedRoutes=true;
                }
                if(!testedRole && a.shelf[0].role && a.coins>=Run::itemCost(a.shelf[0])) {
                    Run order=a,restored;
                    REQUIRE(order.act(Action::BuyPiece,Run::pieceOrder(0,1)));
                    REQUIRE(order.save(file) && restored.load(file));
                    REQUIRE(restored.roles==order.roles && restored.roles[1]==a.shelf[0].role && restored.coins==order.coins);
                    testedRole=true;
                }
                if(!testedOrder && a.shelf[0].type==Stock::Piece && a.coins>=Run::piecePrices[a.shelf[0].material] && a.materials[1]!=a.shelf[0].material) {
                    Run order=a,restored;
                    REQUIRE(order.act(Action::BuyPiece,Run::pieceOrder(0,1)));
                    REQUIRE(order.save(file) && restored.load(file));
                    REQUIRE(restored.materials==order.materials && restored.coins==order.coins);
                    REQUIRE(restored.shelf[0].type==Stock::Sold);
                    REQUIRE(restored.act(Action::Refresh)==order.act(Action::Refresh));
                    REQUIRE(restored.offers==order.offers);
                    testedOrder=true;
                }
                if(a.act(Action::TarotPack,0) || a.act(Action::TarotPack,1)) break;
                for(int i=0;i<3;++i) a.act(Action::Buy,i);
                REQUIRE(a.act(Action::Next));
                break;
            default: REQUIRE(a.act(Action::Next));
            }
        }
        REQUIRE(a.phase==Phase::Complete || a.phase==Phase::Failed);
        completed+=a.phase==Phase::Complete;
    }
    REQUIRE(testedRoutes && testedOrder && testedRole && savedTwins);
    REQUIRE(categories[0] && categories[1] && categories[2] && completed>0);
    std::ofstream(file)<<"PARADOX1 1 1\n3 4000000\nEND\n";
    REQUIRE(!final.load(file) && final.phase==Phase::Complete);
    std::filesystem::remove(file);
    std::cout<<completed<<" / 100 scripted runs completed\n";
}
