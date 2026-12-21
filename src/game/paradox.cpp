#include "game/paradox.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <utility>

namespace einstein::paradox {
Run::Run(std::uint32_t seed):seed_(seed?seed:1),random_(seed_) { deal(); rememberOpening(); }

void Run::rememberOpening() {
    rewinds_=0;
    retryIndex_=-1;
    opening_={coins,steps,bonusSteps,rerolls,captures_,wins_,deaths_,materials,random_};
}

// 固定算法与种子，使跨平台读档时重放相同的开奖、骰子和电脑决策。
int Run::random(int n) {
    random_^=random_<<13;
    random_^=random_>>17;
    random_^=random_<<5;
    return int((std::uint64_t(random_)*n)>>32);
}
void Run::beginStage() {
    locks_=0;
    slain_=0;
    released_=false;
    openedWave_=0;
    bonusSteps=has(Rewind)?3:0;
    steps=initialSteps(stage);
    rerolls=rerollLimit();
    phase=Phase::Play;
}
void Run::deal() {
    actions_={}; lastCast_={}; used_={}; grave_={}; serial_=0; ability={};
    board.fill(0);
    int n=size();
    for(int sign:{1,-1}) {
        int ids[]={1,2,3,4,5,6,7,8};
        int i=0;
        for(int row=0;i<pieces();++row) for(int x=0;x<=row && i<pieces();++x) {
            int p=(row==3 && x==1)?3:(row-x)*n+x;
            std::swap(ids[i],ids[i+random(pieces()-i)]);
            board[sign>0?p:n*n-1-p]=sign*ids[i++];
        }
    }
    // 独立随机流。切换页面、读档和重掷均不重抽兵种，也不改变商店随机数。
    blueRoles.fill(Regular);
    if(!oldBoard_ && blueChance()) {
        std::uint32_t key=seed_^(0x9e3779b9u*std::uint32_t(stage+1))^(0x85ebca6bu*std::uint32_t(round));
        auto draw=[&](int limit) {
            key+=0x9e3779b9u;
            std::uint32_t x=key;
            x=(x^(x>>16))*0x7feb352du;
            x=(x^(x>>15))*0x846ca68bu;
            return int((std::uint64_t(x^(x>>16))*limit)>>32);
        };
        int pool=0;
        for(int r=1;r<roleCount();++r) pool+=roleWeights[r];
        for(int i=1;i<=pieces();++i) if(draw(100)<blueChance()) {
            int ticket=draw(pool);
            for(int r=1;r<roleCount();++r) if((ticket-=roleWeights[r])<0) {blueRoles[i]=r;break;}
        }
    }
    flips=2;
    sacrifices_=earlier_=previous_=turns=die=aiDie=0;
    rerolledTurn_=false;
    rival.previous=rival.sacrifices=0;
    rival.last={};
    reply=played={};
    aim=fall=-1;
    swapped=0;
    fallen_.fill(false);
    last={};
}
double Run::multiplier() const { return chainFor(streak); }
double Run::chainFor(int wins) {
    constexpr double values[]={1,1.5,2,3,4,5};
    return values[std::min(wins,5)];
}
bool Run::has(int law) const { return std::find(laws.begin(),laws.end(),law)!=laws.end(); }

int pathOf(int id) {
    switch(id) {
        case FixedFate: case Reserve: case Probability: case KineticReset: case Resonance:
        case Conservation: case Capacitor: case Discharge: return 1;
        case Fission: case Hole: case Afterglow: case Implosion: return 2;
        case Adjacent: case Harmonics: return 3;
        case Leverage: case ReserveFund: case GoldStandard: return 4;
        case Survivor: case Singularity: case Evolution: case Attrition: case LastStand: return 5;
        default: return 0;
    }
}
bool Run::hasPath(int path) const {
    return path!=0 && std::any_of(laws.begin(),laws.end(),[path](int law){return pathOf(law)==path;});
}

bool Run::canFlip() const {
    int other=pieces()+1-die;
    return phase==Phase::Play && die && flips && has(Symmetry) && other!=die && !moves(other).empty();
}

int Run::survivors() const {
    return int(std::count_if(board.begin(),board.end(),[](int p){return p>0;}));
}
bool Run::released() const {
    return released_ || (boss()==2 && survivors()<=3);
}
int Run::portal(int cell) const {
    if(!portals()) return -1;
    switch(cell) {
        case 16: case 32: case 18: case 30: return 48-cell;
        default: return -1;
    }
}
bool Run::demon(int piece) const {
    if(oldBoard_ || boss()!=4) return false;
    return (piece==-1 && !(slain_&1)) || (piece==-8 && !(slain_&2));
}
int Run::swapAxis() const {
    return shifting()?1+((turns+int(die!=0))/3)%2:0;
}
int Run::swapIn() const { return 3-turns%3-int(!die); }
int Run::collapseIn() const { return 2-turns%2-int(!die); }
int Run::fracture() const {
    // 只从中部挑空格。保留边路、两个终点和传送阵。
    constexpr int order[]={24,17,31,23,25,10,38,22,26,11,37,15,33,19,29};
    for(int cell:order) if(!fallen_[cell] && !board[cell]) return cell;
    return -1;
}
void Run::terrainTick() {
    swapped=0;
    fall=-1;
    if(shifting() && !swapIn()) {
        swapped=swapAxis();
        for(int k=0;k<7;++k) {
            int a=swapped==1?14+k:k*7+2;
            int b=swapped==1?28+k:k*7+4;
            std::swap(board[a],board[b]);
            if(reply.to==a) reply.to=b;
            else if(reply.to==b) reply.to=a;
        }
    }
    if(crumbling() && !collapseIn()) {
        fall=fracture();
        if(fall>=0) fallen_[fall]=true;
    }
}
// 骰子和走法预览不消耗随机数。只在真正提交时抽取一次变换。
Move Run::resolve(Move m,const std::vector<Move>& legal) {
    if(laplace()) {
        std::vector<int> others;
        const auto fx=effect(m);
        for(auto alt:legal) if(alt.from==m.from && alt.partner==m.partner && alt.to!=m.to) {
            auto other=effect(alt);
            if(other.spell==fx.spell && (localSwap_ || other.swap==fx.swap)) others.push_back(alt.to);
        }
        if(!others.empty() && random(100)<driftChance) m.to=others[random(int(others.size()))];
    }
    return m;
}
Run::Field Run::field(bool next) const {
    Field out;
    if(boss()==1 && !replayOldRoles_ && !released_) out.weak[12]=true;
    if(crumbling()) {
        out.locked=fallen_;
        int hole=fracture();
        if(next && hole>=0) out.locked[hole]=true;
    }
    if(oldBoard_ && boss()==4 && !released_) out.weak[10]=out.weak[22]=true;
    if(oldBoard_ && boss()==5) {
        out.locked[24]=true;
        out.weak[10]=!(locks_&1);
        out.weak[22]=!(locks_&2);
    }
    if(boss()!=3) return out;
    out.locked[24]=true;
    if(!singularity()) return out;
    if(!replayOldRoles_) {
        const int wave=1+std::min(2,3*score/target());
        out.phase=std::min(3,wave+int(next));
        // 各阶段使用互不重叠的固定格，已解除的封锁不会再出现。
        if(openedWave_<1) for(int i:{17,31}) out.locked[i]=true;
        if(openedWave_<2 && out.phase>=2) for(int i:{12,36}) out.locked[i]=true;
        if(openedWave_<3 && out.phase>=3) for(int i:{8,40,19,29}) out.locked[i]=true;
        if(openedWave_<wave) for(int i:{10,22,26,38}) out.weak[i]=true;
        return out;
    }
    // 严格保留 PARADOX6 旧事件的落点及得分，仅在加载时使用。
    out.phase=next?1+std::min(2,3*score/target()):wave_;
    out.freeSteps=std::max(0,freeSteps_-int(next));
    if(out.freeSteps) return out;
    constexpr int inner[]={17,18,25,32,31,30,23,16};
    constexpr int outer[]={10,11,12,19,26,33,40,39,38,37,36,29,22,15,8,9};
    const int tick=orbit_+int(next);
    for(int k=0;k<8;k+=out.phase==3?2:4)
        out.locked[inner[(tick+k)%8]]=true;
    if(out.phase>=2) for(int k=0;k<16;k+=out.phase==3?4:8)
        out.locked[outer[(18+k-tick%16)%16]]=true;
    for(int k=0;k<16;k+=4)
        out.weak[outer[(16+k-tick%16)%16]]=true;
    // 若全体红子都被挡住，仅放开一格外围落点，绝不放开中心。
    int exit=-1;
    Field centerOnly;
    centerOnly.locked[24]=true;
    std::vector<Move> candidates;
    for(int from=0;from<49;++from) if(board[from]>0) {
        candidates.clear();
        appendMoves(candidates,from,true,centerOnly);
        for(auto m:candidates) {
            if(!out.locked[m.to]) return out;
            exit=m.to;
        }
    }
    if(exit>=0) out.locked[exit]=false;
    return out;
}

// 统一检查落点。跳跃可跨过禁区，所有兵种都不能落入禁区。
void Run::appendMoves(std::vector<Move>& out,int from,bool player,const Field& hazard) const {
    int n=size(),x=from%n,y=from/n;
    int role=roleOf(board[from]);
    const int sign=player?1:-1;
    auto square=[&](int dx,int dy) {
        int u=x+dx*sign,v=y+dy*sign;
        return u<0 || u>=n || v<0 || v>=n?-1:v*n+u;
    };
    auto add=[&](int dx,int dy) {
        int to=square(dx,dy);
        if(to<0 || hazard.locked[to]) return;
        if(board[to] && roleOf(board[to])==Skeleton && !(role==Switcher && sign*board[to]>0)) return;
        if(player && boss()==1 && (replayOldRoles_?turns<2:!released_) && std::abs(dx)==std::abs(dy)) return;
        if(player && boss()==2 && sign*board[to]>0 && (replayOldRoles_ || !released())) return;
        if(player && oldBoard_ && boss()==4 && !released_ && sign*board[to]<0) return;
        if(!player && demon(board[to])) return;
        if(player && oldBoard_ && boss()==5) {
            if(!(locks_&1) && std::abs(dx)==std::abs(dy)) return;
            if(!(locks_&2) && sign*board[to]>0) return;
        }
        out.push_back({from,to});
    };
    if(role==Mage) {
        for(int d:{1,2,3}) {
            int dx=d&1,dy=d>>1,to=square(dx,dy);
            if(to>=0 && !board[to]) add(dx,dy);
        }
        if(!cooldown(board[from]))
            for(int i=0;i<n*n;++i) if(sign*board[i]<0) {
                int dx=(i%n-x)*sign,dy=(i/n-y)*sign;
                int distance=std::max(std::abs(dx),std::abs(dy));
                if(distance>=2 && distance<=3) add(dx,dy);
            }
        return;
    }
    if(role==Switcher && !localSwap_) {
        // 普通走法只进空格或吃敌。换位不会吃掉己子，因而不受禁止献祭影响。
        for(int d:{1,2,3}) {
            int dx=d&1,dy=d>>1,to=square(dx,dy);
            if(to>=0 && sign*board[to]<=0) add(dx,dy);
        }
        for(int first=0;first<n*n;++first) {
            if(sign*board[first]<=0 || hazard.locked[first]) continue;
            for(int second=0;second<n*n;++second) {
                if(first==second || sign*board[second]<=0 || hazard.locked[second]) continue;
                if(player && boss()==1 && !released_ &&
                   std::abs(first%n-second%n)==std::abs(first/n-second/n)) continue;
                out.push_back({from,second,first==from?-1:first});
            }
        }
        return;
    }
    if(role==Switcher) {
        for(int dx:{-1,0,1}) for(int dy:{-1,0,1}) {
            int to=square(dx,dy);
            if(to>=0 && to!=from && (sign*board[to]>0 || (dx>=0 && dy>=0))) add(dx,dy);
        }
        return;
    }
    if(role==Regular || role==Guardian || role==Necromancer || role==Skeleton) {
        add(1,0); add(0,1); add(1,1);
        return;
    }
    if(role==Cavalry) {
        for(int dx:{-2,-1,1,2}) for(int side:{-1,1}) {
            int dy=side*(3-std::abs(dx)),to=square(dx,dy);
            if(dx+dy>0 && to>=0 && sign*board[to]<=0) add(dx,dy);
        }
        return;
    }
    if(role==Vanguard) {
        for(int dx:{0,1}) {
            int dy=1-dx,mid=square(dx,dy);
            add(dx,dy);
            if(mid>=0 && !board[mid]) add(2*dx,2*dy);
        }
        return;
    }
    if(role==Gunner) {
        for(int dx:{-1,0,1}) for(int dy:{-1,0,1}) if(std::abs(dx)+std::abs(dy)==1) {
            bool screen=false;
            for(int k=1;k<n;++k) {
                int to=square(dx*k,dy*k);
                if(to<0) break;
                if(!board[to]) {
                    if(k==1 && dx+dy>0) add(dx,dy);
                } else if(!screen) screen=true;
                else {
                    if(sign*board[to]<0) add(dx*k,dy*k);
                    break;
                }
            }
        }
        return;
    }
    auto start=out.size();
    for(int dx:{-1,0,1}) for(int dy:{-1,0,1}) {
        int to=square(dx,dy);
        if(to<0 || to==from) continue;
        if(role==Deserter && !board[to]) add(dx,dy);
        if(role==Traitor && sign*board[to]>0) add(dx,dy);
        if(role==Hunter && sign*board[to]<0) add(dx,dy);
    }
    // 猎手只在有合法猎物时强制吃子；叛徒可放弃献祭正常前进。
    if(role==Traitor || (role==Hunter && out.size()==start))
        for(int d:{1,2,3}) {
            int dx=d&1,dy=d>>1,to=square(dx,dy);
            if(to>=0 && !board[to]) add(dx,dy);
        }
}

std::vector<Move> Run::moves(int roll,bool player) const {
    std::vector<Move> out;
    const int n=size(),sign=player?1:-1;
    const auto hazard=(player || crumbling())?field():Field{};
    if(roll<1 || roll>pieces()) return out;
    int low=0,high=pieces()+1;
    for(int p:board) {
        int id=number(p)*sign;
        if(id>0 && id<=roll) low=std::max(low,id);
        if(id>=roll) high=std::min(high,id);
    }
    for(int i=0;i<n*n;++i) {
        int id=number(board[i])*sign;
        if(id<=0 || (id!=low && id!=high)) continue;
        appendMoves(out,i,player,hazard);
    }
    return out;
}

void ScoreValue::calculate() {
    total=int(std::floor(base*mult*factor*chain+1e-8));
}

Points Run::preview(Move m) const {
    return evaluate(m);
}
int Run::cooldown(int piece) const {
    int role=roleOf(piece);
    int interval=role==Mage?charge:role==Necromancer?rebirth:0;
    return std::max(0,interval+lastCast_[8+piece]-actions_[piece<0]);
}

Run::Effect Run::effect(Move m) const {
    Effect fx;
    const int actor=board[m.from],target=board[m.to],role=roleOf(actor);
    fx.swap=role==Switcher && actor*target>0;
    fx.spell=role==Mage && actor*target<0;
    fx.shield=actor*target<0 && roleOf(target)==Guardian && !spent(target);
    // 入口决定受击者，只有实际走入该格的棋子才检查同色出口。
    int exit=portal(m.to);
    if(exit>=0 && !board[exit] && (!target || !oldPortal_) && !fx.stayed() && !fx.swap)
        fx.exit=exit;
    if(role==Necromancer && !target && !cooldown(actor) && !field().locked[m.from]) {
        for(int i=1;i<=pieces();++i) {
            int id=actor>0?i:-i;
            if(boss()==4 && (id==-1 || id==-8)) continue;
            if(grave_[8+id]>grave_[8+fx.revive]) fx.revive=id;
        }
    }
    return fx;
}

void Run::place(Move& m,Effect fx) {
    int &actor=board[m.from], &target=board[m.to];
    int step=++actions_[actor<0];
    if(fx.spell || fx.revive) lastCast_[8+actor]=step;
    if(fx.shield) { used_[8+target]=true; return; }
    if(fx.swap) { std::swap(board[m.origin()],target); return; }
    if(target) grave_[8+target]=++serial_;
    if(fx.spell) { target=0; return; }
    target=actor;
    actor=fx.revive;
    if(actor) grave_[8+actor]=0;
    if(fx.exit>=0) {
        std::swap(target,board[fx.exit]);
        m.to=fx.exit;
    }
}

Points Run::evaluate(Move m,int enemyNumber) const {
    Points p;
    const auto fx=effect(m);
    if(fx.shield) { p.beats[p.count++]={-1,p}; return p; }
    const int n=size(),piece=board[m.from],id=number(piece),hit=fx.swap?0:board[m.to];
    m.to=fx.landing(m.to);
    const int victim=enemyNumber?enemyNumber:std::abs(number(hit));
    const int dx=m.to%n-m.origin()%n,dy=m.to/n-m.origin()/n;
    const bool diagonal=std::abs(dx)==std::abs(dy),enemy=hit<0,self=hit>0;
    int alive=0,opponents=0;
    for(int v:board) { alive+=v>0; opponents+=v<0; }
    alive+=int(fx.revive!=0)-self;
    const bool wipe=enemy && opponents==1,goal=!fx.stayed() && !fx.swap && m.to==n*n-1;
    p.win=wipe || goal;
    auto invaded=[&](int i){return i%n+i/n>=2*(n-1)-2;};
    p.base=(diagonal?15:10)+(enemy?40:self?20:0)+25*(!fx.stayed() && (localSwap_ || !fx.swap) && !invaded(m.from)&&invaded(m.to))
           +100*goal+150*wipe+100*p.win;
    p.mult=1+enemy+.5*self+2*(enemy && id==victim)+(enemy && id<victim)+2*(alive==1)+2*p.win;
    p.chain=multiplier();
    p.factor*=active.factor;
    if(boss()==4 && !oldBoard_) {
        const int scale=originalDifficulty_?5:10;
        p.factor*=(scale-demons()+int(demon(hit)))/double(scale);
    }
    if(!fx.stayed() && singularity() && (replayOldRoles_?freeSteps_>0:field().weak[m.to])) p.factor*=1.5;
    for(int v:board) if(v>0 && materials[v]==Steel && v!=hit) ++p.mult;
    if(materials[piece]==Glass) p.factor*=2;
    if(materials[piece]==Flame && hit) p.base+=80;
    if(materials[piece]==Crystal) p.mult+=4;
    if(roles[piece]==Traitor && self) p.factor*=2;
    if(roles[piece]==Gunner && enemy) p.factor*=2;
    if(roles[piece]==Skeleton) p.factor*=.6;
    if(patterns[Ritual] && (fx.spell || fx.revive)) p.factor*=1.5;
    if(patterns[Exchange] && fx.swap) p.mult+=2;
    if(patterns[Straight] && (!dx || !dy)) p.factor*=1.5;
    if(patterns[Diagonal] && diagonal) p.factor*=1.5;
    if(patterns[Repeat] && id==previous_) p.mult+=3;
    if(patterns[Series] && earlier_ && id!=previous_ && earlier_+id==2*previous_) p.factor*=2;
    if(patterns[Fibonacci] && earlier_ && earlier_+previous_==id) p.factor*=4;
    if(patterns[Alternating] && previous_ && (previous_+id)%2) p.mult+=2;
    p.calculate();
    p.beats[p.count++]={-1,p};
    for(int i=0;i<5;++i) {
        ScoreValue before=p;
        switch(laws[i]) {
            case Motion: p.base+=25; break;
            case Potential: p.base+=20*std::max(0,dx+dy); break;
            case Mass: p.base+=victim*victim*5; break;
            case Speed: if(diagonal) p.base+=50; break;
            case Gravity: p.base+=alive*8; break;
            case Fission: if(self) p.base+=100; break;
            case Universe: p.base+=die*15; break;
            case Odd: if(id%2) p.mult+=3; break;
            case Even: if(!(id%2)) p.mult+=3; break;
            case Prime: if(id==2||id==3||id==5||id==7) p.mult+=4; break;
            case Mirror: if(id+die==pieces()+1) p.mult+=7; break;
            case Predator: if(enemy) p.mult+=4; break;
            case Survivor: p.mult+=pieces()-alive; break;
            case Perfect: if(alive==pieces()) p.mult+=6; break;
            case Relativity: if(diagonal) p.factor*=1.5; break;
            case Hole: if(self) p.factor*=classic_?3:2.5; break;
            case Singularity: if(alive==1) p.factor*=4; break;
            case Antimatter: if(enemy && id==victim) p.factor*=5; break;
            case Zero: if(steps<=3) p.factor*=3; break;
            case Time: if(p.win && turns<5) p.factor*=4; break;
            case Constant: p.factor*=1.5; break;
            case Entropy: p.mult+=.5*captures_; break;
            case Expansion: p.factor*=1+.2*wins_; break;
            case Evolution: p.base+=5*deaths_; break;
            case KineticReset: p.base+=(classic_?15:20)*spentRerolls(); break;
            case Resonance: p.mult+=(classic_?.5:.75)*spentRerolls(); break;
            case Conservation: p.mult+=rerolls; break;
            case Capacitor: p.base+=16*rerolls; break;
            case Discharge:
                p.factor*=oldBoard_?(rerolledTurn_?2:1):(rerolledTurn_?2.5:.9);
                break;
            case Afterglow: p.base+=12*(pieces()-alive-int(self))+18*sacrifices_; break;
            case Implosion: if(self) p.mult+=4; break;
            case Adjacent:
                if(previous_ && std::abs(id-previous_)==1) p.base+=oldBoard_?(classic_?90:115):145;
                if(!oldBoard_ && previous_ && std::abs(id-previous_)>=3) p.factor*=.8;
                break;
            case Harmonics: if(previous_ && std::abs(id-previous_)<=1) p.mult+=4; break;
            case ReserveFund: p.base+=6*std::min(10,coins); break;
            case GoldStandard:
                if(!oldBoard_ && coins<4) p.factor*=.75;
                else p.mult+=std::min(oldBoard_ && !classic_?4:5,coins/2);
                break;
            case Attrition: p.base+=14*(pieces()-alive); break;
            case LastStand: if(alive<=3) p.factor*=classic_?2:2.5; break;
            case BorrowedTime: p.factor*=1.75; break;
            case FixedFate: p.factor*=1.75; break;
            case BloodPact: p.factor*=enemy?2.75:.75; break;
            case Truce: p.factor*=hit?.6:2; break;
            case Leverage: p.fee=coins>0; p.factor*=p.fee?2:.75; break;
            case Bulwark:
                for(int v:board) if(v>0 && v!=hit && roles[v]==Guardian && !spent(v)) p.base+=45;
                break;
            case SpellPower: if(fx.spell) p.factor*=3; break;
            case SoulLink: if(fx.revive) { p.base+=150; p.mult+=3; } break;
            case BonePact:
                for(int v:board) if(v>0 && roles[v]==Skeleton) p.mult+=2;
                if(oldPact_ && roles[piece]==Skeleton) p.factor*=.75;
                break;
            case Relay: if(fx.swap) p.base+=80; break;
            case Countdown: p.factor*=steps<=3?4:.85; break;
        }
        p.fired[i]=before.base!=p.base || before.mult!=p.mult || before.factor!=p.factor;
        if(p.fired[i]) {
            if(upgraded[i] && p.factor>=before.factor) p.factor*=1.5;
            p.calculate();
            p.beats[p.count++]={i,p};
        }
    }
    return p;
}

static_assert(std::size(Run::lawWeights)==Laws && std::size(Run::pieceWeights)==Materials);
int Run::drawLaw(int exclude) {
    constexpr int oldWeights[]={8,8,4,8,4,8,8,4,4,4,4,2,4,2,4,4,
                                2,2,2,2,1,2,2,4,4,1,2,8,2,4,4,2};
    std::vector<int> pool;
    const int count=replayLegacy_?Reserve:replayOldPool_?Capacitor:replayOldRoles_?BorrowedTime:plain_?Bulwark:Laws;
    for(int i=0;i<count;++i) {
        if(has(i) || std::find(offers.begin(),offers.begin()+exclude,i)!=offers.begin()+exclude) continue;
        int weight=replayOldShop_?1:replayOldBalance_?oldWeights[i]:lawWeights[i];
        if(classic_ && !replayOldPool_ && i<BorrowedTime && pathOf(i) &&
           std::any_of(laws.begin(),laws.end(),[i](int law){return law<BorrowedTime && pathOf(law)==pathOf(i);}))
            weight*=2;
        pool.insert(pool.end(),weight,i);
    }
    return pool[random(int(pool.size()))];
}
int Run::drawPiece(int skip) {
    std::vector<int> pool;
    for(int m=Gold;m<Materials;++m) if(m!=skip)
        pool.insert(pool.end(),pieceWeights[m],m);
    return pool[random(int(pool.size()))];
}
void Run::restock() {
    // 保底前两个货位独立抽取大类，同类不重复。规律收集完毕后移除命运之轮。
    const bool full=std::all_of(patterns.begin(),patterns.begin()+patternCount(),[](bool p){return p;});
    shelf={};
    for(auto& item:shelf) {
        int category=oldStock_?random(2)*100:random(100);
        if(category<55) {
            if(oldStock_?(!replayOldRoles_ && random(2)):category<25) {
                std::vector<int> pool;
                for(int r=Deserter;r<roleCount();++r) if(r!=shelf[0].role)
                    pool.insert(pool.end(),recruitWeight(r),r);
                item={Stock::Piece,Plain,pool[random(int(pool.size()))]};
            } else item={Stock::Piece,drawPiece(shelf[0].material)};
        }
        else {
            std::vector<Stock> pool;
            for(auto type:{Stock::Magician,Stock::Empress,Stock::Wheel})
                if(type!=shelf[0].type && !(full && type==Stock::Wheel)) pool.push_back(type);
            if(!replayOldTarot_) {
                // 基础塔罗的单品权重为新牌的两倍。已有操作目标时才投放强化与复制。
                auto base=pool;
                pool.insert(pool.end(),base.begin(),base.end());
                bool upgrade=false,clone=false,swap=false;
                for(int i=0;i<5;++i) upgrade|=canEnhance(i);
                for(int i=2;i<=pieces();++i) {
                    clone|=materials[i]!=materials[1];
                    swap|=numbers[i]!=numbers[1];
                }
                if(!plain_ && shelf[0].type!=Stock::Emperor) pool.push_back(Stock::Emperor);
                for(auto type:{Stock::Lovers,Stock::Justice,Stock::Moon,Stock::Star,Stock::Sun}) {
                    if(type==shelf[0].type || (type==Stock::Star && !upgrade) ||
                       (type==Stock::Moon && !clone) || (type==Stock::Justice && !swap)) continue;
                    pool.push_back(type);
                }
            }
            item={pool[random(int(pool.size()))]};
        }
    }
    if(oldStock_) return;
    const bool first=stage==0 && refreshes==0;
    const bool featured=std::any_of(shelf.begin(),shelf.end(),[&](Item item) {
        return item.role>=Guardian && (!first || rolePrices[item.role]<=coins);
    });
    if(!featured && (first || dryShelves_>=2)) {
        // 首店尽量提供买得起的兵种。保底只替换一个货位，不额外送棋子。
        int slot=random(2);
        if(shelf[1-slot].role || shelf[slot].material) slot=1-slot;
        std::vector<int> pool;
        for(int r=Guardian;r<Roles;++r) {
            if(r==shelf[1-slot].role || (first && rolePrices[r]>std::max(5,coins))) continue;
            pool.insert(pool.end(),recruitWeight(r),r);
        }
        if(!pool.empty()) shelf[slot]={Stock::Piece,Plain,pool[random(int(pool.size()))]};
        dryShelves_=0;
    } else dryShelves_=featured?0:dryShelves_+1;
}
void Run::shop() {
    for(int i=0;i<3;++i) offers[i]=drawLaw(i);
    if(!replayOldShop_) restock();
}
RoutePlan Run::plan(Route route) const {
    RoutePlan p;
    if(route<Route::Normal || route>Route::Rest) return p;
    p.route=route;
    if(phase!=Phase::Shop || stage<0 || stage>=stages-1) return p;
    int node=stage+1;
    bool skip=route==Route::Event || route==Route::Rest;
    if(node%3==2 && route!=Route::Normal) return p;
    if(skip && node%3==1 && (trail[stage]==Route::Event || trail[stage]==Route::Rest)) return p;
    p.destination=node+int(skip);
    if(p.destination>=stages) return p;
    p.allowed=true;
    p.steps=initialSteps(p.destination);
    p.target=originalDifficulty_?originalTargets[p.destination]:targets[p.destination];
    if(route==Route::Elite) p.target=oldBoard_?p.target*5/4:0;
    if(route==Route::Rest) p.steps+=3;
    if(route==Route::Event) {
        // 事件由种子和节点决定，查看路线不消耗掷骰或商店的随机数。
        auto key=seed_^(0x9e3779b9u*std::uint32_t(node));
        key^=key>>16; key*=0x7feb352du; key^=key>>15;
        p.encounter=Encounter(key%3);
        switch(p.encounter) {
            case Encounter::Cache: p.gold=6; p.steps-=2; break;
            case Encounter::Reactor: p.factor=1.35; p.steps-=2; break;
            case Encounter::Workshop: p.gold=3; ++p.steps; break;
        }
    }
    return p;
}
int Run::target() const {
    if(duel()) return rival.score+1;
    constexpr int oldTargets[]={800,1200,2000,2500,3500,5000,6000,8000,12000};
    if(replayOldBalance_ || oldTargetStage_==stage) return oldTargets[stage];
    if(stage==8 && !singularity()) return 17000;
    if(active.route==Route::Elite) return active.target;
    return originalDifficulty_ || originalStage_==stage?originalTargets[stage]:targets[stage];
}
int Run::price(int slot) const {
    int id=offers[slot];
    return id<0?0:replayOldBalance_?3+id/6:lawPrice(id);
}
int Run::resale(int slot) const {
    int id=laws[slot];
    return id<0?0:(replayOldBalance_?3+id/6:lawPrice(id))/2;
}
void Run::reward() {
    int type=random(10);
    if(type<4) prize={Kind::Law,drawLaw(shopReward?3:0)};
    else if(type<7 || std::all_of(patterns.begin(),patterns.begin()+patternCount(),[](bool v){return v;}))
        prize={Kind::Material,1+random(Materials-1)};
    else {
        int id=random(patternCount());
        while(patterns[id]) id=(id+1)%patternCount();
        prize={Kind::Pattern,id};
    }
    phase=Phase::Reveal;
}
void Run::clearStage() {
    stepIncome=steps/(replayOldBalance_?2:3);
    interestIncome=replayOldBalance_?std::min(5,coins/5):std::min(3,coins/6);
    income=(replayOldBalance_?4+2*(stage%3):5+stage%3)+stepIncome+interestIncome+eliteBonus();
    // 固定支付一次契约费用，增加骷髅数量不会追加费用。
    pactCost=!oldPact_ && has(BonePact) && std::any_of(board.begin(),board.end(),
        [&](int v){ return v>0 && roles[v]==Skeleton; }) ? 2 : 0;
    income-=pactCost;
    coins+=income;
    phase=(stage==stages-1 || (classic_ && stage==8)) ? Phase::Complete : Phase::Clear;
}
Run::Rival Run::opponent(int node) const {
    // 预览不推进随机数。按关卡逐槽补全流派，均使用双方共用的定律。
    static constexpr int decks[][5]={
        {Speed,Relativity,Odd,Perfect,Constant},
        {Fission,Implosion,Afterglow,Hole,Survivor},
        {Adjacent,Harmonics,Prime,Universe,Constant},
        {Attrition,Survivor,Predator,LastStand,Mass}
    };
    Rival r;
    auto key=seed_^((node+1)*0x9e3779b9u);
    key^=key>>16;
    r.style=int(key%std::size(decks));
    int count=std::clamp(1+(node+1)/3,1,5);
    r.enhanced=std::max(0,(node+1)/3-1);
    std::copy_n(decks[r.style],count,r.laws.begin());
    return r;
}
Run Run::bluePerspective() const {
    // 旋转棋盘后复用玩家的计分逻辑。红方盾牌数字可能已经被塔罗改写。
    Run view;
    view.board.fill(0);
    view.stage=stage;
    view.localSwap_=localSwap_;
    view.oldPortal_=oldPortal_;
    view.oldBoard_=oldBoard_;
    int end=size()*size()-1;
    for(int k=0;k<=end;++k) view.board[end-k]=-board[k];
    view.blueRoles=roles;
    view.actions_={actions_[1],actions_[0]};
    for(int i=0;i<17;++i) {
        view.lastCast_[16-i]=lastCast_[i];
        view.used_[16-i]=used_[i];
        view.grave_[16-i]=grave_[i];
    }
    view.roles=blueRoles;
    view.laws=rival.laws;
    std::fill_n(view.upgraded.begin(),rival.enhanced,true);
    view.streak=rival.streak;
    view.die=aiDie;
    view.turns=std::max(0,turns-1);
    view.steps=steps+1;
    view.previous_=rival.previous;
    view.sacrifices_=rival.sacrifices;
    return view;
}
void Run::finishDuel() {
    if(score>rival.score) clearStage();
    else phase=Phase::Failed;
}
void Run::computer() {
    const int n=size();
    aiDie=1+random(pieces());
    int best=-100000;
    reply={};
    auto candidates=moves(aiDie,false);
    if(candidates.empty() && !oldBoard_ && stage>0) {
        for(int d=1;d<=pieces() && candidates.empty();++d) {
            candidates=moves(d,false);
            if(!candidates.empty()) aiDie=d;
        }
        if(candidates.empty()) {
            aiDie=0;
            rival.last={};
            phase=Phase::Play;
            return;
        }
    }
    if(duel()) {
        auto view=bluePerspective();
        int end=n*n-1;
        for(auto candidate:candidates) {
            int dest=arrival(candidate);
            int victim=board[candidate.to];
            auto points=view.evaluate({end-candidate.from,end-candidate.to,candidate.partner<0?-1:end-candidate.partner},victim>0?number(victim):0);
            // 兼顾本手计分、吃敌与抢占终点，不预读下一次骰子。
            int value=points.total+20*(victim>0)+6*(2*n-dest%n-dest/n)+250*points.win;
            if(value>best) {
                best=value;
                reply=candidate;
                rival.last=points;
            }
        }
    } else for(auto requested:candidates) {
        auto fx=effect(requested);
        Move m{requested.from,fx.landing(requested.to)};
        int v=board[requested.to];
        int x=m.to%n,y=m.to/n;
        int value=random(12)+2*(2*n-x-y)+(m.from-m.to==n+1?4:0);
        if(fx.revive) value+=32;
        if(fx.swap) {
            if(localSwap_) value+=25;
            else {
                // 优先把后排棋子换到接近终点又能继续前进的位置。
                int src=requested.origin();
                value=16+2*(src%n+src/n-x-y)+random(5);
            }
        }
        if(v>0) value+=fx.shield?12:25+2*(x+y);
        if(v<0 && (!fx.swap || localSwap_)) value-=25;
        if(stage>=3) {
            for(int i=0;i<n*n;++i) if(i!=requested.to && board[i]>0) {
                int dx=x-i%n,dy=y-i/n;
                if(dx>=0 && dy>=0 && dx<=1 && dy<=1) value-=7;
            }
        }
        if((!fx.stayed() && !m.to) || (!fx.shield && v>0 && std::count_if(board.begin(),board.end(),[](int a){return a>0;})==1))
            value+=1000;
        if(value>best) { best=value; reply=requested; }
    }
    if(reply.from<0) { phase=Phase::Failed; return; }
    reply=resolve(reply,candidates);
    ability=effect(reply);
    if(duel()) {
        rival.score+=rival.last.total;
        rival.previous=-board[reply.from];
        if(!ability.swap && board[reply.to]<0) ++rival.sacrifices;
    }
    if(!ability.shield && board[reply.to]>0 && has(Evolution)) ++deaths_;
    place(reply,ability);
    phase=Phase::Play;
    if(!replayOldRoles_ && boss()==2 && survivors()<=3) released_=true;
    if((!ability.stayed() && !reply.to) || std::none_of(board.begin(),board.end(),[](int v){return v>0;})) {
        if(duel()) ++rival.streak;
        else steps=std::max(0,steps-(originalDifficulty_?3:2));
        streak=0;
        phase=steps?Phase::Lost:Phase::Failed;
    }
}

bool Run::canEnhance(int slot) const {
    if(slot<0 || slot>=5 || upgraded[slot]) return false;
    int id=laws[slot];
    return id>=0 && (id<Symmetry || id>=KineticReset);
}
bool Run::canClaim(int arg) const {
    if(phase!=Phase::Reveal) return false;
    if(arg==-1) return true;
    int src=arg/10,dst=arg%10;
    switch(prize.kind) {
        case Kind::Law: return arg>=0 && arg<5;
        case Kind::Material: return arg>=1 && arg<=pieces() && (oldMaterial_ || materials[arg]!=prize.id);
        case Kind::Recruit: return arg>=1 && arg<=pieces() && roles[arg]!=prize.id;
        case Kind::Pattern: return true;
        case Kind::Enhance: return canEnhance(arg);
        case Kind::Bias: return arg>=1 && arg<=pieces() && arg!=favored;
        default: break;
    }
    if(src<1 || src>pieces() || dst<1 || dst>pieces()) return false;
    if(prize.kind==Kind::Renumber) return numbers[src]!=dst;
    if(prize.kind==Kind::Swap) return numbers[src]!=numbers[dst];
    return prize.kind==Kind::Clone && materials[src]!=Plain && materials[src]!=materials[dst];
}

bool Run::execute(Action a,int arg) {
    switch(a) {
    case Action::Open:
        if(!replayLegacy_ || phase!=Phase::Tarot) return false;
        reward();
        return true;
    case Action::Claim:
        if(!canClaim(arg)) return false;
        if(arg==-1) coins+=2;
        else switch(prize.kind) {
            case Kind::Law: laws[arg]=prize.id; upgraded[arg]=false; break;
            case Kind::Material: materials[arg]=prize.id; break;
            case Kind::Recruit: roles[arg]=prize.id; break;
            case Kind::Pattern: patterns[prize.id]=true; break;
            case Kind::Renumber: numbers[arg/10]=arg%10; break;
            case Kind::Swap: std::swap(numbers[arg/10],numbers[arg%10]); break;
            case Kind::Clone: materials[arg%10]=materials[arg/10]; break;
            case Kind::Enhance: upgraded[arg]=true; break;
            case Kind::Bias: favored=arg; break;
        }
        if(!shopReward && has(Rewind)) { steps+=3; bonusSteps=3; }
        phase=shopReward ? Phase::Shop : Phase::Play;
        shopReward=false;
        return true;
    case Action::TarotPack: {
        if(phase!=Phase::Shop || coins<tarotPrice) return false;
        if(replayOldShop_) {
            if(oldTarotBought_) return false;
            oldTarotBought_=shopReward=true;
            coins-=tarotPrice;
            reward();
            return true;
        }
        if(arg<0 || arg>=int(shelf.size()) || !shelf[arg].tarot()) return false;
        if(shelf[arg].type==Stock::Emperor) {
            std::vector<int> pool;
            for(int r=Deserter;r<Roles;++r)
                if(std::count(roles.begin()+1,roles.begin()+1+pieces(),r)!=pieces())
                    pool.insert(pool.end(),recruitWeight(r),r);
            prize={Kind::Recruit,pool[random(int(pool.size()))]};
        } else if(shelf[arg].type>=Stock::Lovers)
            prize={Kind(int(shelf[arg].type)-int(Stock::Magician)),0};
        else if(shelf[arg].type==Stock::Magician) prize={Kind::Law,drawLaw(3)};
        else if(shelf[arg].type==Stock::Empress) {
            // 只排除全队已装备的材质，保留给多个棋子装备同种材质的机会。
            const bool uniform=std::all_of(materials.begin()+1,materials.begin()+1+pieces(),
                [&](int m){ return m==materials[1]; });
            prize={Kind::Material,drawPiece(!oldMaterial_ && uniform?materials[1]:Plain)};
        }
        else {
            std::vector<int> pool;
            for(int i=0;i<patternCount();++i) if(!patterns[i]) pool.push_back(i);
            if(pool.empty()) return false;
            prize={Kind::Pattern,pool[random(int(pool.size()))]};
        }
        coins-=tarotPrice;
        shelf[arg]={};
        shopReward=true;
        phase=Phase::Reveal;
        return true;
    }
    case Action::Flip:
        if(!canFlip()) return false;
        swapped=0; fall=-1;
        --flips;
        die=pieces()+1-die;
        return true;
    case Action::Roll:
    case Action::Reroll: {
        if(phase!=Phase::Play) return false;
        if(a==Action::Roll ? die!=0 : (!die || !rerolls)) return false;
        if(a==Action::Roll) terrainTick();
        else { swapped=0; fall=-1; }
        // 被禁的走法不进入选择集。若某点数完全锁死，自动从可走点数中抽取。
        std::vector<int> dice;
        for(int d=1;d<=pieces();++d) if(!moves(d).empty()) dice.push_back(d);
        if(dice.empty()) {
            if(duel()) {
                --steps; ++turns;
                last={}; played={}; aim=-1;
                phase=Phase::Reply;
                return true;
            }
            steps=std::max(0,steps-(originalDifficulty_?3:2));
            streak=0;
            phase=steps?Phase::Lost:Phase::Failed;
        } else {
            rerolledTurn_=a==Action::Reroll;
            if(rerolledTurn_) --rerolls;
            if(favored && std::find(dice.begin(),dice.end(),favored)!=dice.end()) dice.push_back(favored);
            die=dice[random(int(dice.size()))];
        }
        return true;
    }
    case Action::Play: {
        if(phase!=Phase::Play || !die || arg<0) return false;
        Move m{arg/49%49,arg%49,arg/(49*49)-1};
        const auto legal=moves(die);
        if(std::none_of(legal.begin(),legal.end(),[&](Move v){return v.encode()==arg;})) return false;
        aim=m.to;
        m=resolve(m,legal);
        last=evaluate(m);
        ability=effect(m);
        if(!ability.shield && demon(board[m.to])) slain_|=board[m.to]==-1?1u:2u;
        if(!replayOldRoles_) {
            if(!ability.stayed() && boss()==1 && m.to==12 && (localSwap_ || !ability.swap)) released_=true;
            if(oldBoard_ && boss()==4 && (m.to==10 || m.to==22)) released_=true;
            if(oldBoard_ && boss()==5) {
                if(m.to==10) locks_|=1;
                if(m.to==22) locks_|=2;
                released_=locks_==3;
            }
            if(boss()==2 && survivors()<=3) released_=true;
            if(singularity()) {
                auto now=field();
                if(!ability.stayed() && now.weak[m.to]) openedWave_=now.phase;
            }
        } else if(singularity()) {
            auto now=field();
            freeSteps_=now.weak[m.to]?2:std::max(0,freeSteps_-1);
            wave_=1+std::min(2,3*score/target());
            ++orbit_;
        }
        coins-=last.fee;
        score+=last.total;
        --steps;
        ++turns;
        int id=board[m.from],hit=ability.shield || ability.swap?0:board[m.to];
        rerolledTurn_=false;
        if(hit>0) ++sacrifices_;
        if(hit && has(Entropy)) ++captures_;
        if(hit>0 && has(Evolution)) ++deaths_;
        if(materials[id]==Gold && gold_<5) { ++coins; ++gold_; }
        if(materials[id]==Glass && !random(5)) materials[id]=Plain;
        earlier_=previous_;
        previous_=number(id);
        place(m,ability);
        played=m;
        die=0;
        if(last.win) {
            coins+=2;
            ++streak;
            if(has(Expansion)) ++wins_;
            if(has(Perpetual)) {
                int refund=std::min(2,10-bonusSteps);
                steps+=refund;
                bonusSteps+=refund;
            }
        }
        if(duel()) {
            if(last.win) {
                rival.streak=0;
                if(!steps) finishDuel();
                else phase=Phase::Won;
            } else phase=Phase::Reply;
        } else if(score>=target()) clearStage();
        else if(!steps) phase=Phase::Failed;
        else phase=last.win?Phase::Won:Phase::Reply;
        return true;
    }
    case Action::Reply:
        if(phase!=Phase::Reply) return false;
        computer();
        if(duel() && !steps) finishDuel();
        return true;
    case Action::RewindBattle:
        if(arg || !canRewind()) return false;
        ++rewinds_;
        if(!originalDifficulty_) {
            originalStage_=oldTargetStage_=-1;
            if(active.route!=Route::Elite) active.target=targets[stage];
        }
        beginStage();
        coins=opening_.coins;
        materials=opening_.materials;
        captures_=opening_.captures;
        wins_=opening_.wins;
        deaths_=opening_.deaths;
        steps=opening_.steps;
        bonusSteps=opening_.bonus;
        rerolls=opening_.rerolls;
        score=streak=gold_=0;
        round=1;
        rival.score=rival.streak=0;
        // 按回溯序号派生独立序列，首次兼容旧存档，不受回溯前所走步数影响。
        random_=opening_.rng^(0x9e3779b9u*rewinds_);
        if(!random_) random_=1;
        deal();
        return true;
    case Action::ChooseRoute:
        if(phase!=Phase::Shop || arg<0 || arg>int(Route::Rest)) return false;
        [[fallthrough]];
    case Action::Next:
        if(phase==Phase::Won || phase==Phase::Lost) {
            ++round;
            deal();
            phase=Phase::Play;
        } else if(phase==Phase::Clear) {
            phase=Phase::Shop;
            refreshes=0;
            oldTarotBought_=false;
            shop();
        } else if(phase==Phase::Shop) {
            // 旧存档的 Next 与普通路线完全等价。
            auto choice=plan(a==Action::Next?Route::Normal:Route(arg));
            if(!choice.allowed) return false;
            trail[stage+1]=choice.route;
            active=choice;
            stage=choice.destination;
            rival=duel()?opponent(stage):Rival{};
            beginStage();
            bonusSteps+=std::max(0,choice.steps-steps);
            steps=choice.steps;
            coins+=choice.gold;
            streak=score=gold_=0;
            round=1;
            deal();
            if(replayLegacy_) { phase=Phase::Tarot; steps=20; bonusSteps=0; }
            rememberOpening();
        } else return false;
        return true;
    case Action::BuyPiece: {
        const int slot=arg/10, number=arg%10;
        if(!replayOldShop_ && (arg<0 || slot>=int(shelf.size()) || shelf[slot].type!=Stock::Piece)) return false;
        if(!replayOldShop_ && shelf[slot].role!=Regular) {
            int role=shelf[slot].role;
            if(phase!=Phase::Shop || number<1 || number>pieces() || role<=Regular || role>=Roles ||
               roles[number]==role || coins<rolePrices[role]) return false;
            coins-=rolePrices[role];
            roles[number]=role;
            shelf[slot]={};
            return true;
        }
        const int material=replayOldShop_?slot:shelf[slot].material;
        if(phase!=Phase::Shop || material<=Plain || material>=Materials ||
           number<1 || number>pieces() || materials[number]==material) return false;
        constexpr int oldPrices[]={0,5,5,7,6,6};
        const int cost=replayOldBalance_?oldPrices[material]:piecePrices[material];
        if(coins<cost) return false;
        coins-=cost;
        materials[number]=material;
        if(!replayOldShop_) shelf[slot]={};
        return true;
    }
    case Action::Buy: {
        if(phase!=Phase::Shop || arg<0 || arg>=3 || offers[arg]<0 || coins<price(arg)) return false;
        auto empty=std::find(laws.begin(),laws.end(),-1);
        if(empty==laws.end()) return false;
        coins-=price(arg);
        *empty=offers[arg];
        offers[arg]=-1;
        return true;
    }
    case Action::Refresh:
        if(phase!=Phase::Shop || coins<2+refreshes) return false;
        coins-=2+refreshes++;
        shop();
        return true;
    case Action::Sell:
        if(phase!=Phase::Shop || arg<0 || arg>=5 || laws[arg]<0) return false;
        coins+=resale(arg);
        upgraded[arg]=false;
        laws[arg]=-1;
        return true;
    }
    return false;
}
bool Run::act(Action a,int arg) {
    if(!execute(a,arg)) return false;
    // 保留首次回溯前的合法状态和旧版历史前缀。后续尝试只需记录最新序号。
    if(a==Action::RewindBattle && !plain_) {
        if(retryIndex_<0) retryIndex_=int(events_.size());
        events_.resize(retryIndex_);
        if(!localSwap_) localSwapEvents_=std::min(localSwapEvents_,retryIndex_);
        if(!oldPortal_) oldPortalEvents_=std::min(oldPortalEvents_,retryIndex_);
        if(!oldStock_) oldStockEvents_=std::min(oldStockEvents_,retryIndex_);
        if(!originalDifficulty_) originalEvents_=std::min(originalEvents_,retryIndex_);
        if(!oldMaterial_) oldMaterialEvents_=std::min(oldMaterialEvents_,retryIndex_);
        if(!oldPact_) oldPactEvents_=std::min(oldPactEvents_,retryIndex_);
        arg=int(rewinds_-1);
    }
    events_.push_back({a,arg});
    return true;
}

// 保存已接受的动作，加载时通过同一套规则校验并恢复，避免重复开奖。
bool Run::save(const std::filesystem::path& path) const {
    std::error_code ec;
    if(path.has_parent_path()) std::filesystem::create_directories(path.parent_path(),ec);
    if(ec) return false;
    auto temp=path;
    temp+=".tmp";
    std::ofstream f(temp);
    f<<"PARADOX18 "<<localSwapEvents_<<' '<<oldPortalEvents_<<' '<<oldStockEvents_<<' '<<originalEvents_<<' '<<oldMaterialEvents_<<' '<<oldPactEvents_<<' '<<plainEvents_<<' '<<fixedStepEvents_<<' '<<oldBoardEvents_<<' '<<classicEvents_<<' '<<oldRoleEvents_<<' '<<oldTarotEvents_<<' '<<oldPoolEvents_<<' '<<oldBalanceEvents_<<' '<<oldShopEvents_<<' '<<legacyEvents_<<' '<<seed_<<' '<<events_.size()<<'\n';
    for(auto e:events_) f<<int(e.action)<<' '<<e.arg<<'\n';
    f<<"END\n";
    f.close();
    if(!f) return false;
    std::filesystem::rename(temp,path,ec);
    return !ec;
}
bool Run::load(const std::filesystem::path& path) {
    std::ifstream f(path);
    std::string version;
    std::uint32_t seed;
    int count;
    int legacy=0;
    // 每个版本增加一段沿用旧规则的历史前缀，已生成的货架不能重抽。
    int oldShop=0,oldBalance=0,oldPool=0,oldTarot=0,oldRoles=0;
    if(!(f>>version) || version.compare(0,7,"PARADOX")!=0 ||
       (version.size()!=8 && version.size()!=9)) return false;
    int format=0;
    for(auto c:version.substr(7)) {
        if(c<'0' || c>'9') return false;
        format=format*10+c-'0';
    }
    if(format<1 || format>18 || version[7]=='0') return false;
    int swapPrefix=0;
    if(format>=18 && !(f>>swapPrefix)) return false;
    int portalPrefix=0;
    if(format>=17 && !(f>>portalPrefix)) return false;
    int stockPrefix=0;
    if(format>=16 && !(f>>stockPrefix)) return false;
    int difficultyPrefix=0;
    if(format>=15 && !(f>>difficultyPrefix)) return false;
    int materialPrefix=0;
    if(format>=14 && !(f>>materialPrefix)) return false;
    int pactPrefix=0;
    if(format>=13 && !(f>>pactPrefix)) return false;
    int plainPrefix=0,fixedPrefix=0;
    if(format>=12 && !(f>>plainPrefix)) return false;
    if(format>=11 && !(f>>fixedPrefix)) return false;
    int boardPrefix=0;
    if(format>=10 && !(f>>boardPrefix)) return false;
    int classic=0;
    if(format>=9 && !(f>>classic)) return false;
    if(format>=7 && !(f>>oldRoles)) return false;
    if(format>=6 && !(f>>oldTarot)) return false;
    if(format>=5 && !(f>>oldPool)) return false;
    if(format>=4 && !(f>>oldBalance)) return false;
    if(format>=3 && !(f>>oldShop)) return false;
    if(format>=2 && !(f>>legacy)) return false;
    if(!(f>>seed>>count) || !seed || count<0 || count>4096) return false;
    if(format<2) legacy=count;
    if(format<3) oldShop=count;
    if(format<4) oldBalance=count;
    if(format<5) oldPool=count;
    if(format<6) oldTarot=count;
    if(format<18) swapPrefix=count;
    if(format<17) portalPrefix=count;
    if(format<16) stockPrefix=count;
    if(format<15) difficultyPrefix=count;
    if(format<14) materialPrefix=count;
    if(format<13) pactPrefix=count;
    if(format<12) plainPrefix=count;
    if(format<11) fixedPrefix=count;
    if(format<10) boardPrefix=count;
    if(format<9) classic=count;
    if(format<7) oldRoles=count;
    if(legacy<0 || legacy>oldShop || oldShop>oldBalance || oldBalance>oldPool || oldPool>oldTarot || oldTarot>oldRoles || oldRoles>classic || classic>boardPrefix || boardPrefix>fixedPrefix || fixedPrefix>plainPrefix || plainPrefix>pactPrefix || pactPrefix>materialPrefix || materialPrefix>difficultyPrefix || difficultyPrefix>stockPrefix || stockPrefix>portalPrefix || portalPrefix>swapPrefix || swapPrefix>count) return false;
    Run candidate(seed);
    candidate.localSwapEvents_=swapPrefix;
    candidate.localSwap_=swapPrefix>0;
    candidate.oldPortalEvents_=portalPrefix;
    candidate.oldPortal_=portalPrefix>0;
    candidate.oldStockEvents_=stockPrefix;
    candidate.oldStock_=stockPrefix>0;
    candidate.originalEvents_=difficultyPrefix;
    candidate.originalDifficulty_=difficultyPrefix>0;
    candidate.oldMaterialEvents_=materialPrefix;
    candidate.oldMaterial_=materialPrefix>0;
    candidate.oldPactEvents_=pactPrefix;
    candidate.oldPact_=pactPrefix>0;
    candidate.plainEvents_=plainPrefix;
    candidate.plain_=plainPrefix>0;
    candidate.fixedStepEvents_=fixedPrefix;
    candidate.fixedSteps_=fixedPrefix>0;
    candidate.oldBoardEvents_=boardPrefix;
    candidate.oldBoard_=boardPrefix>0;
    candidate.classicEvents_=classic;
    candidate.classic_=classic>0;
    candidate.oldRoleEvents_=oldRoles;
    candidate.replayOldRoles_=oldRoles>0;
    candidate.oldTarotEvents_=oldTarot;
    candidate.replayOldTarot_=oldTarot>0;
    candidate.oldPoolEvents_=oldPool;
    candidate.replayOldPool_=oldPool>0;
    candidate.legacyEvents_=legacy;
    candidate.oldBalanceEvents_=oldBalance;
    candidate.replayOldBalance_=oldBalance>0;
    candidate.oldShopEvents_=oldShop;
    candidate.replayOldShop_=oldShop>0;
    if(legacy) {
        candidate.steps=20; // 保留旧版本进行中关卡的步数
        candidate.phase=Phase::Tarot;
        candidate.replayLegacy_=true;
    }
    for(int i=0;i<count;++i) {
        int a,arg;
        if(!(f>>a>>arg) || a<0 || a>int(format>=10 && i>=boardPrefix?Action::RewindBattle:format>=8?Action::ChooseRoute:Action::BuyPiece)) return false;
        if(format>=12 && i>=plainPrefix && Action(a)==Action::RewindBattle) {
            if(arg<0 || candidate.retryIndex_>=0) return false;
            candidate.rewinds_=std::uint32_t(arg);
            arg=0;
        }
        if(!candidate.act(Action(a),arg)) return false;
        if(i+1==swapPrefix) candidate.localSwap_=false;
        if(i+1==portalPrefix) candidate.oldPortal_=false;
        if(i+1==stockPrefix) candidate.oldStock_=false;
        if(i+1==difficultyPrefix) {
            candidate.originalDifficulty_=false;
            candidate.originalStage_=candidate.stage;
        }
        if(i+1==materialPrefix) candidate.oldMaterial_=false;
        if(i+1==pactPrefix) candidate.oldPact_=false;
        if(i+1==plainPrefix) candidate.plain_=false;
        if(i+1==fixedPrefix) candidate.fixedSteps_=false;
        if(i+1==boardPrefix) {
            candidate.oldBoard_=false;
            if(candidate.boss()==4) {
                if(std::find(candidate.board.begin(),candidate.board.end(),-1)==candidate.board.end()) candidate.slain_|=1;
                if(std::find(candidate.board.begin(),candidate.board.end(),-8)==candidate.board.end()) candidate.slain_|=2;
            }
        }
        if(i+1==classic) candidate.classic_=false;
        if(i+1==legacy) {
            candidate.replayLegacy_=false;
            if(candidate.phase==Phase::Tarot) candidate.beginStage();
        }
        // 重放旧事件时保持历史随机数顺序，仅在新旧规则边界生成混合货架。
        if(i+1==oldShop) {
            candidate.replayOldShop_=false;
            if(candidate.phase==Phase::Shop || (candidate.phase==Phase::Reveal && candidate.shopReward))
                candidate.restock();
        }
        if(i+1==oldRoles) {
            candidate.replayOldRoles_=false;
            if(candidate.boss()==2 && candidate.survivors()<=3) candidate.released_=true;
            if(candidate.phase==Phase::Play && candidate.die && candidate.moves(candidate.die).empty())
                candidate.die=0;
        }
        if(i+1==oldTarot) {
            candidate.replayOldTarot_=false;
            candidate.oldFinal_=candidate.stage==8;
        }
        if(i+1==oldPool) candidate.replayOldPool_=false;
        if(i+1==oldBalance) {
            // 旧版部分按原有阈值、抽卡概率、收支重放，当前关保留原目标。
            candidate.replayOldBalance_=false;
            candidate.oldTargetStage_=candidate.stage;
        }
    }
    if(!(f>>version) || version!="END") return false;
    *this=std::move(candidate);
    return true;
}
}
