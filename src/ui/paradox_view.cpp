#include "ui/paradox_view.hpp"
#include "ui/figurine.hpp"
#include "ui/law_art.hpp"
#include "ui/mouse.hpp"
#include "ui/preferences.hpp"
#include "ui/poster.hpp"
#include "raymath.h"
#include <algorithm>
#include <cmath>
#include <random>

namespace einstein::ui {
namespace {
using namespace theme;
using namespace paradox;
using State=paradox::Phase;
constexpr float bossDuration=2.65f,clearDuration=1.78f;
constexpr float impact=.22f, splitAt=.285f, captureEnd=.79f, warpDuration=.32f;
float progress(float x) {
    x=std::clamp(x,0.f,1.f);
    return x*x*(3-2*x);
}
struct Info {const char* title; const char* rule;};
constexpr Info laws[]={
    {"动能","每次行动基础分 +25"},{"势能","每前进一格 +20 分，斜走算两格"},
    {"质能方程","吃子加分为被吃编号的平方乘 5"},{"光速","斜走基础分 +50"},
    {"万有引力","每枚存活己子 +8 基础分"},{"核裂变","吃己子基础分 +100"},
    {"数字宇宙","基础分增加骰点乘 15"},{"奇数定律","移动奇数编号，倍率 +3"},
    {"偶数定律","移动偶数编号，倍率 +3"},{"质数定律","移动质数编号，倍率 +4"},
    {"对称性","编号与骰点之和等于面数加一，倍率 +7"},{"捕食者","吃敌子倍率 +4"},
    {"幸存者","每少一枚己子，倍率 +1"},{"完美主义","己方全员存活，倍率 +6"},
    {"相对论","斜向移动得分 x1.5"},{"黑洞","吃己子得分 x2.5"},
    {"奇点","只剩一枚己子时得分 x4"},{"反物质","吃同号敌子得分 x5"},
    {"绝对零度","最后三步得分 x3"},{"时间膨胀","本局五步内获胜，该步得分 x4"},
    {"宇宙常数","每步得分 x1.5"},{"熵增","持有时每吃一子，此后倍率 +0.5"},
    {"宇宙膨胀","持有时每胜一局，此后乘数 +0.2"},{"进化论","持有时每失一子，此后基础分 +5"},
    {"对称宇宙","每局两次翻转点数，正反之和为面数加一"},
    {"时间机器","每关开始时额外获得 3 步"},
    {"永动机","获胜返还 2 步，每关额外步数合计上限 10"},
    {"备用骰","每关额外获得 1 次重掷"},
    {"概率云","每关额外获得 2 次重掷，可与备用骰叠加"},
    {"动量回收","本关每已用一次重掷，每步基础分 +20"},
    {"振荡增幅","本关每已用一次重掷，每步倍率 +0.75"},
    {"储能","本关每剩一次重掷，每步倍率 +1"},
    {"电容","每剩一次重掷，基础分 +16"},
    {"放电","本步重掷得分 x2.5，未重掷 x0.9"},
    {"余烬","本局每失一子，后续基础分 +12，献祭另加 18"},
    {"内爆","吃己子，倍率 +4"},
    {"接力","相邻编号基础分 +145，差 3 以上 x0.8"},
    {"谐振","与上步同号或相邻，倍率 +4"},
    {"储备金","每枚金币基础分 +6，最多 +60"},
    {"金本位","每2金倍率+1（限5），不足4金仅 x0.75"},
    {"损耗","每少一枚己子，基础分 +14"},
    {"背水一战","己子剩三枚或更少，得分 x2.5"},
    {"借来的时间","每步得分 x1.75，每关少 3 步"},
    {"封骰","每步得分 x1.75，失去全部重掷"},
    {"嗜战","吃敌得分 x2.75，其余 x0.75"},
    {"休战","不吃子得分 x2，吃子 x0.6"},
    {"杠杆","花 1 金币得分 x2，没钱 x0.75"},
    {"倒计时","最后三步 x4，其余 x0.85"},
    {"重甲阵列","每名未破甲的己方重装骑士，基础分 +45"},
    {"奥术聚焦","法师远程击杀得分 x3"},
    {"灵魂回路","复活时基础分 +150，倍率 +3"},
    {"白骨契约","每枚己方骷髅倍率 +2，有骷髅过关少 2 金币"},
    {"移形换影","换位师交换位置时基础分 +80"}
};
struct BuildPath { const char* title; const char* hint; };
constexpr BuildPath paths[]={
    {"",""},
    {"重掷","放电配合动量回收可叠加收益。使用封骰后无法重掷，放电每步只剩 x0.9"},
    {"献祭","吃己子可同时触发核裂变、内爆和黑洞，余烬从下一步生效"},
    {"连号","连续移动相邻编号可同时触发接力和谐振，也可配合等差数列"},
    {"经济","保留 10 金币吃满收益，杠杆会消耗本金，可搭配黄金棋子"},
    {"残兵","损耗与幸存者按缺员数叠加，剩三枚时背水一战生效"}
};
constexpr Info materials[]={
    {"普通","无改造"},{"黄金","移动获得 1 金币，每关最多 5 枚"},
    {"玻璃","得分 x2，行动后有 20% 概率破碎"},
    {"钢铁","存活时所有己子倍率 +1"},{"火焰","吃子基础分 +80"},{"水晶","移动时倍率 +4"}
};
constexpr Info roles[]={
    {"骑士","右、下、右下走一格，可吃子"},
    {"逃兵","八向移动一格，只能走空格"},
    {"叛徒","正常走空格，八向仅吃己子，献祭 x2"},
    {"先锋","右或下直走一至两格，不可跳子或斜走"},
    {"猎手","八向有敌必吃，否则正常走空格"},
    {"炮手","右或下走一空格，四向隔一子吃敌 x2"},
    {"骑兵","只能向终点方向跳日字，不吃己子"},
    {"重装骑士","每盘挡一次敌袭，双方原地，攻击得 0 分"},
    {"法师","只走空格，蓄满 5 步可原地射杀距离 2 至 3 格的敌人"},
    {"亡灵法师","蓄满 6 步走空格，原格复活最近阵亡的己子"},
    {"骷髅","不能被吃或献祭，自身行动得分 x0.6"},
    {"换位师","正常前进吃敌，或任选两枚己子交换位置"}
};
static_assert(std::size(roles)==Roles);
constexpr const char* blueRules[]={
    "左、上、左上走一格", "八向移动一格，只走空格", "正常走空格，八向只吃蓝子",
    "向左或上走一至两格，不能跳子", "八向有敌必吃，否则正常走空格",
    "左或上走一空格，四向隔子吃红子", "向左上方向跳日字，不能吃蓝子",
    "每盘可抵挡一次攻击","只走空格，每 5 步可射杀 2 至 3 格外红子",
    "每 6 步走空格可复活蓝子","无法被吃，行动得分 x0.6","可任选两枚蓝子交换位置"
};
static_assert(std::size(blueRules)==Roles);
constexpr Info patterns[]={
    {"直线轨道","横走或竖走得分 x1.5"},{"斜向轨道","斜走得分 x1.5"},
    {"共振","连续移动同一编号，倍率 +3"},{"等差数列","连续三个编号等差且不重复，得分 x2"},
    {"斐波那契","前两次移动编号之和等于本次，得分 x4"},{"交替","相邻两次移动编号奇偶不同，倍率 +2"},
    {"仪式","远程击杀或复活得分 x1.5"},{"易位","换位师交换位置时倍率 +2"}
};
static_assert(std::size(laws)==Laws && std::size(materials)==Materials && std::size(patterns)==Patterns);
constexpr ::Color dyes[]={PieceRed,{248,154,20,255},{240,103,148,255},{126,126,139,255},{252,76,14,255},{170,66,226,255}};
constexpr const char* rivals[]={"光速突袭","献祭引擎","连号共振","残兵反击"};
constexpr const char* bosses[]={"红方先手，抵达右下角或吃光蓝方即可获胜","牛顿  /  到达中心前禁止斜走","泡利  /  剩三枚己子前禁止吃己子","奇点  /  禁止进入中心格",
    "麦克斯韦   /   双妖截流","拉普拉斯   /   Laplace 变换"};
constexpr const char* arcana[]={"I   THE MAGICIAN","III   THE EMPRESS","X   WHEEL OF FORTUNE",
    "VI   THE LOVERS","XI   JUSTICE","XVIII   THE MOON","XVII   THE STAR","XIX   THE SUN","IV   THE EMPEROR"};
constexpr Info powers[]={
    {"同号改写","改写一枚棋子的数字，可与其他棋子同号"},
    {"数字交换","交换两枚棋子的数字，各自保留材质"},
    {"镜像复制","把一枚棋子的特殊材质复制给另一枚"},
    {"定律强化","强化一张计分定律，每次触发额外乘 1.5"},
    {"幸运骰面","选一个点数，掷出权重翻倍，替换原偏好"}
};
bool paired(Kind k) { return k==Kind::Renumber || k==Kind::Swap || k==Kind::Clone; }
Info prizeInfo(Prize p) {
    if(p.kind==Kind::Recruit) return roles[p.id];
    if(p.kind>=Kind::Renumber) return powers[int(p.kind)-int(Kind::Renumber)];
    return p.kind==Kind::Law?laws[p.id]:p.kind==Kind::Material?materials[p.id]:patterns[p.id];
}
constexpr float stockX(int i) { return 53+260*i+(i>=3?35:0); }
constexpr int stockButton(int i) { return i<3?3+i:11+i-3; }
constexpr const char* tarotNames[]={"魔术师","女皇","命运之轮","恋人","正义","月亮","星星","太阳","皇帝"};
constexpr const char* tarotRules[]={"随机定律","随机棋子材质","随机移动规律","改写数字，可同号","交换两枚数字","复制特殊材质","强化计分定律","指定骰面加权","随机招募一个兵种"};
const char* rarity(int weight) {
    return weight==8?"普通":weight==4?"稀有":weight==2?"史诗":"传说";
}
struct Print {
    const Layout& l;
    const Resources& r;
    void plate(float x,float y,float w,float h,::Color color,float angle=0) const {
        DrawRectanglePro(l.rect(x,y,w,h),{},angle,color);
    }
    void line(const char* s,float x,float y,float h,float w,::Color color=TextPrimary,float angle=0,bool title=false) const {
        if(!r.posterText(s,l.position(x,y),l.size(h),l.size(w),angle,color,false,title))
            rule(s,x,y,h,w,color,angle);
    }
    void rule(const char* s,float x,float y,float h,float w,::Color color=TextPrimary,float angle=0) const {
        Font f=r.font();
        float width=MeasureTextEx(f,s,h,1).x;
        float scale=std::min(1.f,w/std::max(1.f,width));
        DrawTextPro(f,s,l.position(x,y),{},angle,l.size(h*scale),l.size(scale),color);
    }
    void title(const char* s,float x,float y,float h,float w,float a=-3,::Color c=TextPrimary) const {
        line(s,x,y,h,w,c,a,true);
    }
    void arc(float x,float y,float w,float h,int symbol,float t) const {
        plate(x+10,y+12,w,h,AccentHover);
        plate(x-6,y-6,w+12,h+12,TextPrimary);
        plate(x,y,w,h,Panel);
        auto center=l.position(x+w*.5f,y+h*.5f);
        float radius=l.size(w*.38f);
        DrawPoly(center,4,radius*1.16f,0,Accent);
        for(int i=0;i<4;++i)
            DrawPolyLinesEx(center,4+symbol,radius*(1-.15f*i),i*16+t,l.size(3),i==2?Cyan:TextPrimary);
        DrawCircleV(center,radius*.31f,TextPrimary);
        DrawCircleV(center,radius*.19f,Panel);
        DrawCircleV({center.x+radius*.06f,center.y-radius*.07f},radius*.064f,TextPrimary);
    }
};
}
ParadoxView::ParadoxView(std::filesystem::path file):file_(std::move(file)) {}
int ParadoxView::musicBoss() const {
    if(page_==Page::Intro || page_==Page::Confirm) return 0;
    switch(run_.phase) {
        case State::Play: case State::Reply: case State::Won: case State::Lost: return run_.boss();
        default: return capture_.victim || tally_.active ? run_.boss() : 0;
    }
}
void ParadoxView::open() {
    page_=Page::Intro;
    if(!saveFailed_) resume_=run_.load(file_) && run_.phase!=State::Complete && (run_.phase!=State::Failed || run_.canRewind());
    else resume_=run_.phase!=State::Complete && (run_.phase!=State::Failed || run_.canRewind());
    configure();
}
void ParadoxView::configure() {
    shop_={};
    tally_={};
    capture_={};
    bossLeft_=clearLeft_=0;
    source_=-1;
    buttons_={};
    for(int i=1;i<=run_.pieces();++i) pieceLabels_[i]=TextFormat("%c  %d",'A'+i-1,run_.number(i));
    swapFirst_=selected_=pressed_=hover_=sale_=-1;
    exchange_={};
    dragging_=false;
    age_=0;
    roll_=0;
    message_.clear();
    auto add=[&](int i,float x,float y,float w,const char* s,bool primary=false,float h=54) {
        Button& b=buttons_[i];
        b.bounds={x,y,w,h};
        b.angle=i%2?1.4f:-1.4f;
        b.hoverOffset=0;
        b.hoverScale=1.035f;
        b.text=s;
        b.selected=primary;
    };
    add(0,66,804,188,"返回菜单");
    if(page_==Page::Intro) {
        add(1,880,698,328,resume_?"继续冒险":"开始冒险",true,67);
        if(resume_) add(2,553,713,239,"重新开始");
    } else if(page_==Page::Confirm) {
        add(1,775,561,290,"确认重开",true);
        add(2,385,560,240,"取消");
    } else if(page_==Page::Rewind) {
        add(1,374,595,262,"取消");
        add(2,774,591,323,"确认回溯",true);
    } else if(page_==Page::Rival) {
        add(1,1020,797,310,run_.phase==State::Shop?"返回路线":"返回对决",true);
    } else if(page_==Page::Routes) {
        if(route_==int(Route::Elite)) add(7,653,795,282,"对手构筑");
        add(1,320,801,220,"返回商店");
        add(2,1058,793,279,"确认出发",true);
        for(int i=0;i<4;++i) add(3+i,108+335*i,564,202,"选择",i==route_);
    } else if(page_==Page::Pieces) {
        add(1,340,800,238,"返回商店");
        add(2,1105,796,256,"确认购买",true);
        buttons_[2].enabled=false;
        for(int i=1;i<=run_.pieces();++i) add(7+i,100+(i-1)*158,625,128,pieceLabels_[i].c_str());
    } else if(page_==Page::Inventory) {
        add(1,1005,800,300,"返回冒险",true);
        add(2,532,800,270,"计分规则");
    } else if(page_==Page::Rules) {
        add(1,1005,800,300,"返回冒险",true);
        add(2,532,800,270,"查看构筑");
    } else {
        switch(run_.phase) {
        case State::Tarot: break; // 仅旧存档重放期间存在
        case State::Reveal:
            add(2,1000,797,285,"换成金币");
            revealButtons();
            break;
        case State::Play:
        case State::Reply:
            buttons_[0].bounds={40,805,155,54};
            add(2,218,807,155,"查看构筑");
            if(run_.duel()) add(4,395,805,155,"对手构筑");
            if(run_.phase==State::Play) {
                add(5,573,804,166,"时光回溯");
                if(!run_.die) add(1,952,759,312,"掷骰",true,65);
                else {
                    if(run_.rerolls) add(1,981,758,152,"重掷");
                    if(run_.canFlip()) add(3,1158,756,155,"翻转",true);
                }
            }
            break;
        case State::Shop:
            for(int i=0;i<3;++i) if(run_.offers[i]>=0)
                add(stockButton(i),stockX(i)+32,450,178,"购买",true);
            for(int i=0;i<2;++i) if(run_.shelf[i].type!=Stock::Sold)
                add(stockButton(i+3),stockX(i+3)+32,450,178,run_.shelf[i].tarot()?"开奖":"选编号",true);
            for(int i=0;i<5;++i) if(run_.laws[i]>=0) add(6+i,110+251*i,634,222,laws[run_.laws[i]].title);
            add(1,1040,790,258,run_.plan(Route::Elite).allowed?"选择路线":"挑战首领",true);
            add(2,635,794,178,"刷新");
            break;
        case State::Failed:
            add(1,935,671,294,"重新冒险",!run_.canRewind());
            if(run_.canRewind()) add(5,935,567,294,"时光回溯",true);
            break;
        case State::Complete: add(1,987,792,326,"再来一次",true); break;
        case State::Clear: add(1,987,792,326,"进入商店",true); break;
        default:
            add(1,935,671,294,"继续开局",true);
            if(run_.canRewind()) add(5,935,567,294,"时光回溯");
            break;
        }
    }
}
void ParadoxView::revealButtons() {
    Kind k=run_.prize.kind;
    auto put=[&](int i,float x,float y,float w,const char* text,bool enabled,bool active=true) {
        auto& b=buttons_[i];
        b={}; b.bounds={x,y,w,54}; b.text=text; b.enabled=enabled;
        b.selected=active; b.angle=i%2?1.4f:-1.4f; b.hoverOffset=0;
    };
    if(k==Kind::Law || k==Kind::Enhance) {
        for(int i=0;i<5;++i) {
            int law=run_.laws[i];
            put(3+i,637+(i%3)*242,532+(i/3)*89,218,law<0?"空卡槽":laws[law].title,
                run_.canClaim(i),k==Kind::Enhance || law<0);
        }
    } else if(k==Kind::Pattern) put(1,765,562,317,"收下加成",true);
    else {
        static const char* ids[]={"1","2","3","4","5","6","7","8"};
        bool digit=k==Kind::Bias || (k==Kind::Renumber && source_>0);
        for(int i=1;i<=run_.pieces();++i) {
            bool enabled=run_.canClaim(source_>0?source_*10+i:i);
            if(paired(k) && source_<0)
                for(int j=1;j<=run_.pieces();++j) enabled|=run_.canClaim(i*10+j);
            put(2+i,643+((i-1)%4)*169,516+((i-1)/4)*104,135,
                digit?ids[i-1]:pieceLabels_[i].c_str(),enabled);
        }
        if(source_>0) put(11,332,790,220,"重新选择",true,false);
        else buttons_[11]={};
    }
}
void ParadoxView::resultCue() {
    if(preferences().motion && (run_.phase==State::Clear || run_.phase==State::Complete))
        clearLeft_=clearDuration;
    if(run_.phase==State::Clear || run_.phase==State::Complete || run_.phase==State::Won) cue(Cue::Win);
    else if(run_.phase==State::Failed || run_.phase==State::Lost) cue(Cue::Loss);
}
void ParadoxView::commit(Action a,int arg) {
    const bool launch=(a==Action::Next || a==Action::ChooseRoute) && run_.phase==State::Shop;
    const auto before=run_.board;
    const auto oldLaws=run_.laws;
    const int changed=a!=Action::Claim || arg<1?0:
        run_.prize.kind==Kind::Material?arg:run_.prize.kind==Kind::Clone?arg%10:0;
    const int oldMaterial=changed>0 && changed<=run_.pieces()?run_.materials[changed]:Plain;
    const bool rolePurchase=a==Action::BuyPiece && run_.shelf[arg/10].role!=Regular;
    const int coins=run_.coins;
    const bool dragged=dragging_;
    if(!run_.act(a,arg)) {
        message_="金币不足或卡槽已满，请先出售定律";
        return;
    }
    if(a==Action::BuyPiece || a==Action::ChooseRoute || a==Action::RewindBattle) page_=Page::Run;
    saveFailed_=!run_.save(file_);
    configure();
    if(changed) message_=TextFormat("%s   /   %s  >  %s",pieceLabels_[changed].c_str(),
        materials[oldMaterial].title,materials[run_.materials[changed]].title);
    // 商店只播放已保存的交易。跳过或读档都不重新抽取奖励。
    if(preferences().motion) {
        if(a==Action::RewindBattle) cue(Cue::Switch);
        if(launch && run_.boss()) { bossLeft_=run_.boss()>=3?4.2f:bossDuration; cue(Cue::Switch); }
        if(a==Action::TarotPack) shop_={a,1.52f};
        else if(a==Action::Refresh || (a==Action::Next && run_.phase==State::Shop))
            shop_={a,.58f};
        else if(a==Action::Buy) {
            int slot=int(std::find(oldLaws.begin(),oldLaws.end(),-1)-oldLaws.begin());
            shop_={a,.57f,arg,slot,run_.coins-coins,laws[run_.laws[slot]].title};
        } else if(a==Action::BuyPiece) {
            shop_={a,.74f,arg%10,-1,run_.coins-coins,rolePurchase?roles[run_.roles[arg%10]].title:materials[run_.materials[arg%10]].title};
        } else if(a==Action::Sell) {
            shop_={a,.48f,arg,-1,run_.coins-coins,laws[oldLaws[arg]].title};
        } else if(a==Action::Claim && run_.phase==State::Shop) {
            bool equip=arg>=0 && run_.prize.kind==Kind::Law;
            shop_={a,.66f,changed?changed:arg,equip?arg:-1,run_.coins-coins,
                   changed?materials[run_.materials[changed]].title:prizeInfo(run_.prize).title};
        }
        if(shop_.end && a!=Action::TarotPack) cue(Cue::Switch);
    }
    // 先保存实际棋局，演出只使用被覆盖的棋偶快照，不再次提交走法。
    if(a==Action::Play || a==Action::Reply) {
        const auto move=a==Action::Reply?run_.reply:run_.played;
        if(run_.ability.swap && preferences().motion) exchange_=move;
        const int entry=move.to>=0 && run_.ability.exit>=0?run_.portal(move.to):move.to;
        const int victim=entry>=0 && !run_.ability.shield && !run_.ability.swap?before[entry]:0;
        if(a==Action::Play && preferences().motion) {
            retreatFrom_=move.from;
            retreatDragged_=dragged;
            float start=victim?impact:.025f;
            float bank=start+run_.last.count*Tally::interval;
            bool burst=!run_.duel() && run_.last.total>run_.target();
            tally_={true,burst,start,bank,bank+(burst?.95f:.4f),move.to};
        }
        if(victim && preferences().motion) {
            capture_={{move.from,entry},victim,victim>0?dyes[run_.materials[victim]]:PieceBlue,dragged};
            return;
        }
        cue(victim?Cue::Capture:Cue::Drop);
    } else if(a==Action::Roll || a==Action::Reroll || a==Action::Flip) {
        cue(Cue::Roll);
        roll_=.38f;
    } else if(a==Action::TarotPack) cue(Cue::Switch);
    if(!tally_.active) resultCue();
}
bool ParadoxView::activate(int i) {
    if(!i) return true;
    if(page_==Page::Intro && resume_ && i==2) { page_=Page::Confirm; configure(); return false; }
    if(page_==Page::Confirm && i==2) { page_=Page::Intro; configure(); return false; }
    if(page_==Page::Rewind) {
        if(i==2) commit(Action::RewindBattle);
        else { page_=Page::Run; configure(); }
        return false;
    }
    if(page_==Page::Run && i==5 && run_.canRewind()) {
        page_=Page::Rewind;
        configure();
        return false;
    }
    if(page_==Page::Rival) {
        page_=run_.phase==State::Shop?Page::Routes:Page::Run;
        configure();
        return false;
    }
    if(page_==Page::Routes) {
        if(i==1) { page_=Page::Run; configure(); }
        else if(i==2) commit(Action::ChooseRoute,route_);
        else if(i==7) { page_=Page::Rival; configure(); }
        else if(i>=3 && i<=6) {
            route_=i-3;
            float age=age_;
            configure();
            age_=age;
        }
        return false;
    }
    if(page_==Page::Pieces) {
        if(i==1) { page_=Page::Run; configure(); return false; }
        const auto item=run_.shelf[shelfSlot_];
        if(i==2) {
            if(buttons_[2].enabled) commit(Action::BuyPiece,Run::pieceOrder(shelfSlot_,selected_));
            return false;
        }
        selected_=i-7;
        for(int j=8;j<=7+run_.pieces();++j) buttons_[j].selected=j-7==selected_;
        buttons_[2].enabled=selected_>0 && !run_.equipped(item,selected_) &&
            run_.coins>=Run::itemCost(item);
        return false;
    }
    if(page_==Page::Inventory || page_==Page::Rules) {
        page_=i==1 ? Page::Run : page_==Page::Inventory ? Page::Rules : Page::Inventory;
        configure();
        return false;
    }
    if(page_!=Page::Run || run_.phase==State::Failed || run_.phase==State::Complete) {
        if(page_==Page::Confirm || !resume_ || page_==Page::Run) {
            run_=Run(std::random_device{}());
            saveFailed_=!run_.save(file_);
        }
        page_=Page::Run;
        configure();
        return false;
    }
    switch(run_.phase) {
    case State::Reveal: {
        auto k=run_.prize.kind;
        if(i==2) commit(Action::Claim,-1);
        else if(i==11) { source_=-1; revealButtons(); }
        else if(paired(k) && source_<0) { source_=i-2; revealButtons(); }
        else if(paired(k)) commit(Action::Claim,source_*10+i-2);
        else commit(Action::Claim,i==1?0:i-3+int(k==Kind::Material || k==Kind::Recruit || k==Kind::Bias));
        break;
    }
    case State::Shop:
        if(i!=sale_) sale_=-1;
        if(i==1 && run_.plan(Route::Elite).allowed) {
            route_=0;
            page_=Page::Routes;
            configure();
        } else if(i==1) commit(Action::Next);
        else if(i==2) commit(Action::Refresh);
        else if(i==11 || i==12) {
            shelfSlot_=i-11;
            if(run_.shelf[shelfSlot_].type==Stock::Piece) { page_=Page::Pieces; configure(); }
            else if(run_.coins<Run::tarotPrice) message_="金币不足";
            else commit(Action::TarotPack,shelfSlot_);
        }
        else if(i<6) commit(Action::Buy,i-3);
        else if(sale_==i) commit(Action::Sell,i-6);
        else { sale_=i; message_.clear(); }
        break;
    case State::Play: case State::Reply:
        if(i==4 && run_.duel()) { page_=Page::Rival; configure(); }
        else if(i==2) { page_=Page::Inventory; configure(); }
        else if(i==3) commit(Action::Flip);
        else commit(run_.die?Action::Reroll:Action::Roll);
        break;
    default: commit(Action::Next); break;
    }
    return false;
}
Camera3D ParadoxView::camera(const Layout& l) const {
    float unit=530.f/run_.size();
    auto rotation=QuaternionMultiply(QuaternionFromAxisAngle({0,1,0},-.145f),QuaternionFromAxisAngle({1,0,0},-.99f));
    auto world=[&](Vector3 v){ return Vector3RotateByQuaternion(v,rotation); };
    auto focus=world({326/unit,0,0});
    return {Vector3Add(focus,world({0,0,15})),focus,world({0,1,0}),l.height/l.size(unit),CAMERA_ORTHOGRAPHIC};
}
int ParadoxView::pick(const Layout& l,Vector2 p) const {
    if(l.scale<=0) return -1;
    int n=run_.size();
    const auto cam=camera(l);
    const auto ray=GetScreenToWorldRay(p,cam);
    float offset=(n-1)*.5f;
    for(int i=0;i<n*n;++i) if(run_.board[i] && !(dragging_ && i==lifted())) {
        auto center=GetWorldToScreen({i%n-offset,i==lifted()?.18f:0.f,i/n-offset},cam);
        float u=l.size(530.f/n);
        if(std::abs(p.x-center.x)<.35f*u && p.y>center.y-.52f*u && p.y<center.y+.30f*u) return i;
    }
    float t=-ray.position.y/ray.direction.y;
    int x=int(std::floor(ray.position.x+t*ray.direction.x+n*.5f));
    int y=int(std::floor(ray.position.z+t*ray.direction.z+n*.5f));
    return x>=0 && y>=0 && x<n && y<n ? y*n+x : -1;
}
bool ParadoxView::update(const Layout& l,float dt) {
    if(l.scale<=0) return false;
    float previous=age_;
    age_+=dt;
    if(bossLeft_>0 || clearLeft_>0) {
        bool boss=bossLeft_>0;
        auto& left=boss?bossLeft_:clearLeft_;
        if(!preferences().motion || MouseInput::left().press) { left=0; return false; }
        float elapsed=(boss?(run_.boss()>=3?4.2f:bossDuration):clearDuration)-left;
        auto crossed=[&](float at){return elapsed<at && elapsed+dt>=at;};
        if(boss) {
            if(crossed(.28f)) cue(Cue::Capture);
            if(crossed(.77f)) cue(Cue::Drop);
        } else {
            for(int i=0;i<4;++i) if(crossed(.41f+i*.24f)) scoreNote(2+i);
            if(crossed(1.48f)) scoreNote(7);
        }
        left=std::max(0.f,left-dt);
        return false;
    }
    if(shop_.end>0) {
        if(!preferences().motion || MouseInput::left().press) {
            shop_={};
            return false;
        }
        auto note=[&](float at,int pitch) {
            if(previous<at && age_>=at) scoreNote(pitch);
        };
        if(shop_.action==Action::TarotPack) {
            note(.14f,0); note(.38f,2); note(.65f,4); note(.77f,7);
        } else if(shop_.action==Action::Refresh || shop_.action==Action::Next) {
            for(int i=0;i<5;++i) note(.09f+i*.075f,i+1);
        } else note(shop_.target>=0?.36f:.12f,shop_.coins>0?3:6);
        if(age_>=shop_.end) shop_={};
        return false;
    }
    if(capture_.victim || tally_.active) {
        // 跳过只改变显示时间，棋局和存档在提交时已经结算。
        bool skip=!preferences().motion || MouseInput::left().press.has_value();
        if(capture_.victim) {
            if(!skip && previous<impact && age_>=impact) cue(Cue::Capture);
            if(skip || age_>=captureEnd+(run_.ability.exit>=0?warpDuration:0.f)) capture_={};
        }
        if(tally_.active) {
            int note=-1;
            for(int i=0;i<run_.last.count;++i) {
                float when=tally_.start+i*Tally::interval;
                if(previous<when && age_>=when) note=i;
            }
            if(previous<tally_.bank && age_>=tally_.bank) note=tally_.overkill?7:6;
            if(!skip && note>=0) scoreNote(note);
            if(skip || age_>=tally_.end) tally_={};
        }
        if(!capture_.victim && !tally_.active) {
            resultCue();
            if(run_.phase==State::Reply) commit(Action::Reply);
        }
        return false;
    }
    roll_=preferences().motion?std::max(0.f,roll_-dt):0;
    bool hand=false;
    for(int i=0;i<int(buttons_.size());++i) {
        auto& b=buttons_[i];
        if(!b.bounds.width) continue;
        Rectangle card{};
        if(page_==Page::Run && run_.phase==State::Shop && ((i>=3 && i<=5) || i==11 || i==12))
            card={stockX(i<=5?i-3:i-8),207,242,312};
        if(page_==Page::Routes && i>=3 && i<=6) card={56.f+335*(i-3),295,309,345};
        if(b.update(l,dt,card)) return activate(i);
        hand|=b.hovered;
    }
    if(page_==Page::Run && run_.phase==State::Reply && age_>(preferences().motion?.84f:.16f))
        commit(Action::Reply);
    if(page_==Page::Run && run_.phase==State::Play && !run_.die)
        hover_=pick(l,GetMousePosition());
    if(page_==Page::Run && run_.phase==State::Play && run_.die) {
        const auto& input=MouseInput::left();
        auto legal=run_.moves(run_.die);
        auto source=[&](int p){return std::any_of(legal.begin(),legal.end(),[&](Move m){return m.from==p;});};
        auto first=[&](int p){return p>=0 && std::any_of(legal.begin(),legal.end(),[&](Move m){
            return m.from==selected_ && m.partner==p;
        });};
        auto target=[&](int p){return std::any_of(legal.begin(),legal.end(),[&](Move m){
            return m.from==selected_ && m.partner==swapFirst_ && m.to==p;
        });};
        hover_=pick(l,GetMousePosition());
        hand|=source(hover_) || target(hover_) || first(hover_);
        if(input.press) {
            start_=*input.press;
            pressed_=pick(l,start_);
            dragging_=false;
        }
        if(!dragging_ && pressed_>=0 && !withinTapSlop(start_,input.release.value_or(GetMousePosition()))) {
            if(first(pressed_)) {
                swapFirst_=pressed_;
                dragging_=true;
            } else if(source(pressed_)) {
                swapFirst_=-1;
                selected_=pressed_;
                dragging_=true;
            }
        }
        if(input.release && pressed_>=0) {
            int p=pick(l,*input.release);
            if(!dragging_ && p==pressed_ && p>=0 && (p==swapFirst_ || (swapFirst_<0 && first(p)))) {
                swapFirst_=p==swapFirst_?-1:p;
                message_.clear();
                cue(Cue::Select);
            } else if((dragging_ || p==pressed_) && target(p)) {
                commit(Action::Play,Move{selected_,p,swapFirst_}.encode());
            } else if(!dragging_ && source(p) && p==pressed_) {
                swapFirst_=-1;
                selected_=selected_==p?-1:p;
                message_.clear();
                cue(Cue::Select);
            } else message_=run_.boss()?"只能沿高亮路线移动，请留意禁令":"请选择金色棋子和绿色落点";
            dragging_=false;
            pressed_=-1;
        }
    }
    SetMouseCursor(hand?MOUSE_CURSOR_POINTING_HAND:MOUSE_CURSOR_DEFAULT);
    return false;
}

void ParadoxView::board(const Layout& l,const Resources& r) const {
    auto cam=camera(l);
    int n=run_.size();
    float half=(n-1)*.5f,scale=n/5.f;
    std::array<bool,49> source{},target{};
    for(auto m:run_.moves(run_.die)) {
        source[m.from]=true;
        if(m.from==selected_) {
            if(m.partner==swapFirst_) target[m.to]=true;
            if(swapFirst_<0 && m.partner>=0) target[m.partner]=true;
        }
    }
    const bool cutting=capture_.victim!=0;
    const auto attack=capture_.move;
    const int landing=run_.ability.landing(attack.to);
    const bool warpCut=cutting && landing!=attack.to;
    const int attacker=cutting?run_.board[run_.ability.spell?attack.from:landing]:0;
    const int style=run_.roleOf(attacker);
    const auto side=Vector3Normalize(Vector3CrossProduct(cam.up,Vector3Subtract(cam.position,cam.target)));
    auto at=[&](int i){return Vector3{i%n-half,0,i/n-half};};
    const auto direction=cutting?Vector3Normalize(Vector3Subtract(at(attack.to),at(attack.from))):Vector3{};
    const auto view=Vector3Normalize(Vector3Subtract(cam.position,cam.target));
    if(cutting) {
        // 镜头稍向受击格推进，击中时短暂停顿并回弹。
        float focus=progress(age_/impact)*(1-progress((age_-.46f)/.33f));
        float shock=std::clamp(1-(age_-impact)/.16f,0.f,1.f);
        auto shift=Vector3Scale(at(attack.to),focus*.13f);
        if(age_>=impact) shift.x+=.069f*shock*std::sin(146*(age_-impact));
        cam.position=Vector3Add(cam.position,shift);
        cam.target=Vector3Add(cam.target,shift);
        // 保持棋盘视觉中心不随整窗的投影中心横移。
        const float zoom=.095f*focus;
        const auto compensate=Vector3Scale(Vector3CrossProduct(cam.up,view),-326.f*n/530.f*zoom);
        cam.position=Vector3Add(cam.position,compensate);
        cam.target=Vector3Add(cam.target,compensate);
        cam.fovy*=1-zoom;
    }
    Vector3 centers[16]{},coords[49]{};
    int count=0;
    for(int i=0;i<n*n;++i) if(run_.board[i]) {
        Vector3 p={i%n-half,i==lifted()?.18f:0.f,i/n-half};
        if(i==lifted() && dragging_) {
            auto ray=GetScreenToWorldRay(GetMousePosition(),cam);
            p=Vector3Add(ray.position,Vector3Scale(ray.direction,(.37f-ray.position.y)/ray.direction.y));
        } else if(cutting && i==landing) {
            p=at(attack.to);
            float lunge=progress((age_-.07f)/.15f);
            float land=progress((age_-.32f)/.35f);
            float gap=capture_.dragged?.58f:Vector3Distance(at(attack.from),p);
            float reach=.63f, lift=0, strafe=0;
            const float flight=progress(age_/.32f);
            const float arc=4*flight*(1-flight);
            switch(style) {
                case Gunner: // 先开炮，命中后才进占目标格。
                    reach=gap+.18f*(1-progress((age_-impact)/.12f));
                    break;
                case Cavalry: lift=1.65f*arc; reach=.14f; break;
                case Vanguard: lunge=progress((age_-.12f)/.10f); reach=.34f; break;
                case Hunter: lift=.56f*arc; strafe=.58f*std::sin(2*PI*flight); reach=.24f; break;
                case Traitor: strafe=-.75f*arc; reach=.12f; break;
                default: break;
            }
            p=Vector3Subtract(p,Vector3Scale(direction,(gap+(reach-gap)*lunge)*(1-land)));
            p=Vector3Add(p,Vector3Scale(side,strafe));
            p.y+=lift;
            if(warpCut) {
                float u=progress((age_-captureEnd)/warpDuration);
                p=Vector3Lerp(p,at(landing),u);
                p.y+=.84f*std::sin(PI*u);
            }
            p=Vector3Add(p,Vector3Scale(view,.32f*std::sin(PI*progress(age_/.67f))));
        }
        if(exchange_.to>=0 && age_<.42f && (i==exchange_.origin() || i==exchange_.to)) {
            const bool forward=i==exchange_.to;
            float u=progress(age_/.42f),arc=std::sin(PI*u);
            p=Vector3Lerp(at(forward?exchange_.origin():exchange_.to),at(i),u);
            p.y+=arc*(forward?1.32f:.14f);
            p=Vector3Add(p,Vector3Scale(side,(forward?.42f:-.42f)*arc));
        }
        if(roll_>0 && run_.swapped && !dragging_) {
            int axis=run_.swapped==1?i/n:i%n;
            if(axis==2 || axis==4) {
                float u=progress(roll_/.38f);
                (run_.swapped==1?p.z:p.x)+=(axis==2?2:-2)*u;
                if(axis==2) p.y+=1.2f*std::sin(PI*u);
            }
        }
        if(!cutting && !run_.ability.swap && tally_.active && i==tally_.destination && run_.aim!=i && age_<.29f) {
            float u=progress(age_/.29f);
            p=Vector3Lerp(at(run_.aim),p,u);
            p.y+=.84f*std::sin(PI*u);
        } else if(!cutting && tally_.active && i==tally_.destination && run_.board[i]>0 &&
           run_.roles[run_.board[i]]==Deserter && age_<.3f) {
            float u=progress(age_/.3f);
            if(!retreatDragged_) p=Vector3Lerp(at(retreatFrom_),p,u);
            p=Vector3Add(p,Vector3Scale(side,.25f*std::sin(2*PI*u)));
            p.y+=.29f*std::sin(PI*u);
        }
        coords[i]=centers[count++]=p;
    }
    if(cutting && age_<splitAt+.18f) centers[count++]=at(attack.to);
    auto clip=l.rect(10,109,747,689);
    BeginScissorMode(int(clip.x),int(clip.y),int(clip.width),int(clip.height));
    BeginMode3D(cam);
    art_.light(Vector3Normalize(Vector3Subtract(cam.position,cam.target)));
    auto field=run_.field(),next=run_.field(true);
    art_.draw(BoardArt::Base,{0,-.05f-.18f*scale,0},{39,39,46,255},scale);
    for(int i=0;i<n*n;++i) {
        float x=i%n-half,z=i/n-half;
        ::Color color=(i%n+i/n)%2?::Color{85,90,108,255}: ::Color{251,246,230,255};
        if(field.weak[i]) color={23,142,153,255};
        if(field.locked[i]) color=i==24?Panel:Accent;
        if(i==run_.reply.to && !field.locked[i] && !field.weak[i]) color={163,206,255,255};
        if(source[i]) color={255,198,39,255};
        if(target[i]) color=i==hover_?Cyan: ::Color{44,232,149,255};
        if(i==swapFirst_) color=Cyan;
        if(field.locked[i] && run_.crumbling()) {
            if(i==run_.fall && roll_>0)
                art_.tile({x,-.032f-.62f*progress(1-roll_/.38f),z},AccentPressed,centers,count);
            continue;
        }
        const int axis=run_.swapAxis()==1?i/n:i%n;
        if(run_.shifting() && !run_.swapIn() && (axis==2 || axis==4)) color=axis==2?Cyan:AccentHover;
        art_.tile({x,-.032f,z},color,centers,count);
        if(run_.portal(i)>=0) {
            auto ink=(i==16 || i==32)?Cyan:AccentHover;
            if(hover_>=0 && target[hover_] && run_.arrival({selected_,hover_})==i) ink=GOLD;
            for(int k=0;k<3;++k) {
                float radius=.39f-k*.09f;
                DrawCylinderEx({x,.017f+k*.008f,z},{x,.024f+k*.008f,z},radius,radius,24,k==1?ink:Panel);
            }
        }
        if(field.locked[i]) {
            for(int sign:{1,-1}) for(int w=-2;w<=2;++w)
                DrawLine3D({x-.36f,.025f,z-.36f*sign+.018f*w},{x+.36f,.025f,z+.36f*sign+.018f*w},i==24?AccentHover:TextPrimary);
        }
        if(next.locked[i] && !field.locked[i]) {
            for(int sign:{-1,1}) for(int w=0;w<8;++w) {
                float d=sign*(.46f-.018f*w);
                auto edge=w<2 || w>=6?Panel:TextPrimary;
                DrawLine3D({x-.43f,.02f,z+d},{x+.43f,.02f,z+d},edge);
                DrawLine3D({x+d,.02f,z-.43f},{x+d,.02f,z+.43f},edge);
            }
        }
        if(field.weak[i]) {
            for(int sx:{-1,1}) for(int sz:{-1,1}) for(int w=0;w<6;++w) {
                float d=.43f-w*.025f;
                DrawLine3D({x+d*sx,.025f,z},{x,.025f,z+d*sz},w==0 || w==5?Panel:Cyan);
            }
        }
        int v=run_.board[i];
        if(!v) continue;
        const int job=run_.roleOf(v);
        bool armor=job==Guardian && !run_.spent(v);
        if(armor || ((job==Mage || job==Necromancer) && !run_.cooldown(v))) {
            auto center=Vector3Add(coords[i],{0,.12f,0});
            for(int k=0;k<3;++k) DrawCircle3D(center,.38f+.012f*k,{1,0,0},90,armor?GOLD:MAGENTA);
        }
        if(v<0 && run_.roleOf(v)!=Regular) {
            auto center=Vector3Add(coords[i],{0,.045f,0});
            for(int k=0;k<4;++k) DrawCircle3D(center,.39f+k*.016f,{1,0,0},90,k?Cyan:Panel);
        }
        if(run_.demon(v)) {
            for(int d:{-1,1}) {
                DrawCylinderEx({x+d*.13f,.77f,z},{x+d*.34f,1.22f,z},.14f,0,8,AccentHover);
                DrawCylinderEx({x+d*.21f,.94f,z},{x+d*.34f,1.23f,z},.09f,0,8,GOLD);
            }
            DrawCircle3D({x,.04f,z},.45f,{1,0,0},90,AccentHover);
        }
        const float tilt=cutting && i==landing ? -.24f*std::sin(PI*progress(age_/.44f)):0.f;
        drawFigurine(cam,r.digits(),coords[i],run_.number(v),v>0?dyes[run_.materials[v]]:PieceBlue,0,tilt,false,run_.roleOf(v));
    }
    if(cutting) {
        float split=std::clamp((age_-splitAt)/(captureEnd-splitAt),0.f,1.f);
        drawFigurine(cam,r.digits(),at(attack.to),run_.number(capture_.victim),capture_.tint,split,0,false,run_.roleOf(capture_.victim));
    }
    if(cutting && (style==Gunner || style==Mage) && age_<=impact) {
        auto muzzle=Vector3Add(coords[style==Mage?attack.from:landing],{0,.68f,0});
        auto shell=Vector3Lerp(muzzle,Vector3Add(at(attack.to),{0,.5f,0}),progress((age_-.04f)/.18f));
        if(age_>.04f) DrawCylinderEx(muzzle,shell,.026f,.08f,8,AccentHover);
        DrawSphere(shell,.14f,TextPrimary);
    }
    EndMode3D();
    if(tally_.active && age_<.54f) {
        auto fx=run_.ability;
        if(fx.shield || fx.revive || fx.swap) {
            float u=progress(age_/.54f);
            auto hit=GetWorldToScreen(Vector3Add(at(fx.revive?run_.played.from:run_.played.to),{0,.42f,0}),cam);
            DrawPolyLinesEx(hit,fx.shield?6:4,l.size(19+45*u),45+90*u,l.size(6*(1-u)),fx.shield?GOLD:Cyan);
        }
    }
    if((warpCut && age_>=captureEnd) ||
       (!cutting && !run_.ability.spell && tally_.active && run_.aim>=0 && run_.aim!=run_.played.to && age_<.45f)) {
        auto start=GetWorldToScreen(at(warpCut?attack.to:run_.aim),cam);
        auto finish=GetWorldToScreen(at(warpCut?landing:run_.played.to),cam);
        DrawLineEx(start,finish,l.size(6),Panel);
        DrawLineEx(start,finish,l.size(3),Cyan);
        DrawPolyLinesEx(start,4,l.size(17),0,l.size(4),AccentHover);
    }
    if(cutting) {
        auto hit=GetWorldToScreen(Vector3Add(at(attack.to),{0,.468f,0}),cam);
        float unit=l.height/cam.fovy, elapsed=age_-impact;
        if(style==Mage || style==Gunner || style==Cavalry || style==Vanguard) {
            float u=progress(elapsed/.36f);
            if(elapsed>=0 && u<1) {
                for(int k=0;k<2;++k)
                    DrawPolyLinesEx(hit,style==Vanguard?4:style==Cavalry?6:24,
                        unit*(.23f+u*(1.26f-.39f*k)),45+u*33,unit*.09f*(1-u),k?Cyan:TextPrimary);
                if(style==Mage || style==Gunner) DrawCircleV(hit,unit*.58f*(1-u),Fade(AccentHover,1-u));
            }
        } else {
            drawSlash(hit,unit,elapsed);
            if(style==Hunter) drawSlash({hit.x,hit.y+.24f*unit},unit*.84f,elapsed-.085f);
            if(style==Traitor && std::abs(elapsed)<.18f)
                DrawPolyLinesEx(hit,3,unit*(.95f-2*elapsed),90+500*elapsed,unit*.075f,AccentHover);
        }
    }
    EndScissorMode();
}

void ParadoxView::draw(const Layout& l,const Resources& r) const {
    if(l.scale<=0) return;
    drawPosterField(l);
    Print g{l,r};
    const auto& a=run_;
    const float t=preferences().motion?age_:10.f;
    const float spin=preferences().motion?float(std::fmod(GetTime()*10,360.)):0;
    auto heading=[&](const char* label) {
        g.plate(54,66,635,104,Panel,-4);
        g.title(label,88,52,98,563,-4);
        g.plate(1015,60,354,72,Panel,3);
        g.title(TextFormat("STAGE  %02d / %02d     $ %d",a.stage+1,Run::stages,a.coins),1046,70,48,297,3);
    };
    const float anim=preferences().motion?age_:0;
    if(bossLeft_>0) {
        const char* names[]={"","NEWTON","PAULI","SINGULARITY","MAXWELL","LAPLACE"};
        float duration=a.boss()>=3?4.2f:bossDuration;
        float u=duration-bossLeft_;
        float exit=progress((u-duration+.3f)/.3f);
        float offset=890*(1-progress(u/.32f)+exit);
        int boss=a.boss();
        g.plate(-140,151,1770,780,Accent,-13);
        g.plate(-10,675,1620,306,Panel,-7);
        for(int i=0;i<7;++i) g.plate(-42,221+i*29,962,5,Panel,-13);
        paradox_art::sentinel(l,boss,1055+offset,423+10*std::sin(u*3),u);
        float x=62-1110*(1-progress((u-.10f)/.33f)+exit);
        g.plate(x,139,467,96,Panel,-6);
        g.title(TextFormat("BOSS   /   %02d",a.stage+1),x+29,140,76,389,-6,Cyan);
        g.plate(x-44,269,895,187,Panel,-6);
        g.title(names[boss],x+8,250,178,790,-6);
        float y=487+580*(1-progress((u-.46f)/.31f));
        g.plate(x-19,y,819,118,TextPrimary,-4);
        g.line(a.singularity()?"奇点   /   三阶段固定封锁":bosses[boss],x+22,y+14,54,736,Panel,-4);
        if(boss==4 || boss==5) {
            g.plate(x-12,614,868,71,Panel,-1);
            g.line(boss==4?"击杀带角的蓝方 1、8 号。每只存活的妖扣 10% 得分。":
                "双方有 40% 概率改落其他合法格。只有一格时必定命中。",x+18,630,30,814,Cyan);
        } else if(a.singularity()) {
            g.plate(x-12,619,868,184,Panel,-1);
            g.line("红叉禁入，白框为下一阶段封锁。每过三分之一增加封锁。",x+18,622,28,803);
            g.line("踩青色菱形解除现有外围封锁，该步 x1.5。中心始终禁入。",x+18,672,28,805,Cyan);
        }
        g.line(TextFormat("目标  %d    /    %d 步    /    %d 次重掷",a.target(),a.steps,a.rerolls),x+20,a.singularity()?721:692,38,748);
        g.plate(x+20,781,705*std::max(0.f,1-u/duration),7,Cyan);
        g.line("点击跳过",x+20,801,24,186);
        return;
    }
    if(page_==Page::Intro) {
        g.plate(52,209,1299,281,Panel,-6);
        g.plate(447,464,880,169,Accent,-5);
        g.title("PARADOX    /    ROGUE",114,141,46,580,-6,Cyan);
        g.title("GOD DOES NOT",114,207,119,899,-6);
        g.title("PLAY DICE.",116,320,153,757,-6);
        if(t>.34f) g.title("BUT YOU DO.",524+530*std::pow(std::max(0.f,1-(t-.34f)*4),2),447,139,761,-5);
        drawIntroDie(l.position(1110,238),l.size(146),.12f+std::max(0.f,1-t*1.5f));
        g.plate(89,652,779,54,Panel,-3);
        g.line("悖论模式   /   用有限的步数打出最高分，挑战五章十五关",119,657,29,705,TextPrimary,-3);
    } else if(page_==Page::Confirm) {
        g.plate(196,246,1055,457,Panel,-2);
        g.title("RESET THE UNIVERSE?",291,298,90,913);
        g.line("重新开始将覆盖本次冒险的进度，标准对局不受影响。",309,450,32,875);
    } else if(page_==Page::Rewind) {
        g.plate(122,192,1204,554,Accent,-3);
        g.plate(112,176,1204,558,Panel,-3);
        g.title("REWIND",193,169,146,724,-5);
        g.line("时光回溯",927,174,60,312,Cyan,-4);
        g.line(TextFormat("第 %02d 关   /   不限次数   /   放弃当前 %d 分",a.stage+1,a.score),212,333,43,1021);
        g.line("恢复本关开战时的金币、棋子、步数和重掷次数，重新布阵并更换骰序。",213,423,29,1008,TextSecondary);
        g.line(a.duel()?"双方分数和连胜清零，精英卡组保持不变。":"本关所有棋局的进度清零，保留之前的通关和购物记录。",213,487,29,990,Cyan);
    } else if(page_==Page::Rival) {
        heading("RIVAL");
        bool scouting=a.phase==State::Shop;
        auto enemy=scouting?a.opponent(a.stage+1):a.rival;
        g.plate(62,187,1318,89,Panel,-1);
        g.line(rivals[enemy.style],94,202,47,352,Cyan,-2);
        g.line(scouting?"双方按相同规则计分，赢下对决额外获得 7 金币":
            TextFormat("蓝方 %d 分    /    连胜 x%.1f    /    上一手 +%d",enemy.score,Run::chainFor(enemy.streak),enemy.last.total),
            496,209,30,816);
        for(int i=0;i<5;++i) {
            int id=enemy.laws[i];
            float x=63+265*i,y=311+8*(i%2);
            g.plate(x+6,y+7,246,302,enemy.last.fired[i]?AccentHover:Cyan);
            g.plate(x,y,246,302,Panel);
            if(id<0) { g.title("EMPTY",x+34,y+115,53,178,-3,TextDisabled); continue; }
            g.line(i<enemy.enhanced?"强化 x1.5":rarity(Run::lawWeights[id]),x+15,y+11,24,173,Cyan);
            paradox_art::printLaw(l,id,x+13,y+51,220,anim,i<enemy.enhanced);
            g.line(laws[id].title,x+14,y+151,33,219);
            g.rule(laws[id].rule,x+13,y+204,23,221);
            if(enemy.last.fired[i]) g.line("上步触发",x+14,y+252,24,205,AccentHover);
        }
        g.plate(62,658,1318,102,Panel,-1);
        g.line("步数用完后总分更高者获胜，平局由精英守关。单局获胜保留分数并增加己方连胜倍率。",90,669,26,1256);
        g.line("单局失败不扣步，重置自己的连胜。最后一步若未结束棋局，蓝方仍可回应。",90,711,23,1256,TextSecondary);
    } else if(page_==Page::Routes) {
        heading("ROUTE");
        auto plan=a.plan(Route(route_));
        auto event=a.plan(Route::Event);
        const char* names[]={"普通战","精英战","事件","休息站"};
        const char* labels[]={"FIGHT","ELITE","EVENT","REST"};
        const char* events[]={"秘密金库","反应堆","修理铺"};
        const char* offers[]={"金币 +6   /   下战 -2 步","得分 x1.35   /   下战 -2 步","金币 +3   /   下战 +1 步"};
        g.plate(59,186,1316,82,Panel,-1);
        for(int k=0;k<Run::stages;++k) {
            float x=110+87*k,y=236-1.5f*k;
            bool boss=k%3==2;
            bool skipped=k<plan.destination && (k>a.stage || a.trail[k]==Route::Rest || a.trail[k]==Route::Event);
            auto color=k==plan.destination?Cyan:k<=a.stage?TextSecondary:boss?AccentHover:TextPrimary;
            if(k+1<Run::stages) g.plate(x+34,y-3,19,5,k<plan.destination?AccentHover:BackgroundLight,-1);
            DrawPoly(l.position(x,y),boss?4:6,l.size(boss?37:30),0,color);
            g.title(skipped?"X":TextFormat("%02d",k+1),x-16,y-16,32,34,0,Panel);
        }
        for(int i=0;i<4;++i) {
            auto option=a.plan(Route(i));
            bool chosen=i==route_;
            float x=56+335*i,y=300+65*(1-progress((t-.055f*i)/.3f))-7*buttons_[3+i].focus();
            float tilt=i%2?1.5f:-1.5f;
            g.plate(x+7,y+8,309,337,chosen?Cyan:Accent,tilt);
            g.plate(x,y,309,337,Panel,tilt);
            if(chosen) g.plate(x-4,y+8,317,66,Accent,-3);
            g.title(labels[i],x+20,y+12,55,162,-4);
            const int motifs[]={LastStand,Perfect,Universe,Rewind};
            paradox_art::printLaw(l,motifs[i],x+40,y+81,225,anim);
            g.line(names[i],x+196,y+22,29,105,chosen?TextPrimary:Cyan,-3);
            const char* detail=i==1?rivals[a.opponent(option.destination).style]:i==0?TextFormat("目标 %d    /    %d 步",option.target,option.steps):
                i==2?events[int(event.encounter)]:"跳过一战，恢复体力";
            g.line(detail,x+24,y+178,25,260);
            g.line(i==0?"常规结算":i==1?"比总分   /   通关金币 +7":
                i==2?offers[int(event.encounter)]:"下一战 +3 步",x+24,y+216,23,263,TextSecondary);
        }
        g.plate(58,678,1317,81,Panel,-1);
        if(plan.route==Route::Elite) {
            g.line(TextFormat("精英对决   /   第 %02d 关   /   %d×%d   /   %d 步",plan.destination+1,Run::boardSide(plan.destination),Run::boardSide(plan.destination),plan.steps),84,699,30,710,Cyan,-1);
            g.line("结束时总分必须高于蓝方，平局未过关",762,691,25,565);
        } else {
        g.line(TextFormat("%s   /   第 %02d 关%s   /   %d×%d   /   目标 %d   /   %d 步",names[route_],plan.destination+1,
            plan.destination%3==2?" 首领":"",Run::boardSide(plan.destination),Run::boardSide(plan.destination),plan.target,plan.steps),84,699,30,730,Cyan,-1);
        g.line(plan.destination>a.stage+1?"跳过本战，放弃本战结算和商店":"每章可跳过一战，首领必须挑战",838,691,25,505);
        }
    } else if(page_==Page::Pieces) {
        heading("ARMORY");
        auto item=a.shelf[shelfSlot_];
        int material=item.material;
        auto info=item.role?roles[item.role]:materials[material];
        auto current=[&](int i){return item.role?roles[a.roles[i]].title:materials[a.materials[i]].title;};
        auto ink=item.role?Cyan:dyes[material];
        g.plate(75,190,1296,302,Accent,-1);
        g.plate(62,178,1296,302,Panel,-1);
        g.plate(66,500,1310,260,Panel,-.4f);
        g.title(item.role?"CLASS":"MATERIAL",407,200,67,384,-3,Cyan);
        g.title(TextFormat("$ %d",Run::itemCost(item)),item.role?813:1110,196,76,181);
        g.line(info.title,408,269,76,600,ink);
        g.line(info.rule,409,377,32,item.role?614:870);
        if(item.role) {
            // 用实际合法走法生成示意图。默认关卡不施加 Boss 禁令。
            Run example;
            example.roles[1]=item.role;
            example.board.fill(0);
            example.board[12]=1;
            example.board[6]=2;
            example.board[13]=-1;
            example.board[14]=-2;
            example.board[23]=-3;
            if(item.role==Gunner) example.board[13]=3;
            if(item.role==Switcher) { example.board[0]=4; example.board[24]=5; }
            std::array<bool,25> can{};
            for(auto m:example.moves(1)) can[m.to]=true;
            for(int i=0;i<25;++i) {
                float x=1081+46*(i%5),y=189+46*(i/5);
                int v=example.board[i];
                g.plate(x,y,43,43,can[i]?Cyan:BackgroundLight);
                if(v) {
                    auto center=l.position(x+21,y+21);
                    DrawCircleV(center,l.size(17),v>0?AccentHover:PieceBlue);
                    if(i==12) DrawPoly(center,4,l.size(11),0,TextPrimary);
                } else if(can[i]) DrawCircleV(l.position(x+21,y+21),l.size(5),Panel);
            }
            g.line(item.role==Switcher?"任选两枚红子换位":item.role==Mage?"蓄力后可点远敌施法":"青格可走   红己蓝敌",1070,423,21,258,Cyan);
        }
        float unit=262;
        Camera3D cam{{0,3,9},{0,0,0},{0,1,0},l.height/l.size(unit),CAMERA_ORTHOGRAPHIC};
        BeginMode3D(cam);
        drawFigurine(cam,r.digits(),{(245-720)/unit,0,0},selected_>0?a.number(selected_):0,dyes[material],0,0,true,item.role);
        EndMode3D();
        g.line(item.role?"仅替换兵种，保留材质和盾牌数字":"仅替换材质，保留兵种和盾牌数字",100,541,29,1180,TextSecondary);
        for(int i=1;i<=a.pieces();++i)
            g.line(current(i),134+(i-1)*158,695,25,104,
                item.role?Cyan:a.materials[i]?dyes[a.materials[i]]:TextSecondary);
        g.plate(603,785,470,84,Panel,-1);
        if(a.coins<Run::itemCost(item)) g.line("金币不足",636,801,34,402,AccentHover);
        else if(selected_<1) g.line("请选择编号",636,801,34,402);
        else if(a.equipped(item,selected_)) g.line("已装备",636,801,34,402);
        else g.line(TextFormat("%s   %s  >  %s    $ %d",pieceLabels_[selected_].c_str(),current(selected_),
                info.title,Run::itemCost(item)),636,800,32,410,Cyan);
    } else if(page_==Page::Rules) {
        heading("SCORING");
        g.plate(62,178,1314,580,Panel);
        g.line("基础分  x  基础倍率  x  特殊乘数  x  连胜倍率",111,206,37,1155,Cyan);
        const char* lines[]={
            "5×5、6×6、7×7 棋盘分别有 15、17、19 步。回溯不限次数，精英战结束时须领先。",
            "直走 10 分，斜走 15 分，吃蓝子 +40，吃红子 +20，进入敌方角区 +25。",
            "获胜 +100，到达对角 +100，消灭敌子 +150。所有事件可以叠加。",
            "初始倍率 1。吃敌 +1，吃己 +0.5，同号吃敌 +2，以小吃大 +1，独子和获胜各 +2。",
            "赢棋后保留步数和分数，连胜倍率为 1.5、2、3、4、5。输棋重置倍率，非精英战另扣两步。",
            "每关基础重掷 2 次，封骰会禁用重掷。翻转不算重掷。杠杆按走棋前金币扣费。",
            "材质、兵种和定律跨关保留。数字规律按实际编号计算。金色格可选，绿色格可走。"
        };
        for(int i=0;i<7;++i) g.line(lines[i],112,285+i*56,27,1194,i%2?TextSecondary:TextPrimary);
        g.line("牛顿占中心解禁，泡利剩三枚己子解禁，奇点踩青色菱形解除当前外围封锁。同关换局不重置。",112,671,23,1194,Cyan);
        g.line("麦克斯韦妖每只扣 10% 得分。拉普拉斯让双方有 40% 概率改走该棋子的另一合法格。",112,705,22,1194,Cyan);
        g.line("蓝方青环标记特殊兵种，悬停查看走法。首关全为骑士，之后每章出现概率依次为 5%、10%、15%、20%、25%。",112,732,20,1194);
    } else if(page_==Page::Inventory) {
        heading("BUILD");
        if(a.favored) g.line(TextFormat("幸运骰面 %d",a.favored),731,82,32,248,Cyan);
        g.plate(62,178,1314,580,Panel);
        g.line("定律卡   /   五个独立槽位",101,198,28,530,Cyan);
        for(int i=0;i<5;++i) if(a.laws[i]>=0) {
            auto info=laws[a.laws[i]];
            paradox_art::printLaw(l,a.laws[i],98,248+52*i,98,anim,a.upgraded[i]);
            g.line(TextFormat("%s%s",info.title,a.upgraded[i]?" +":""),207,253+52*i,25,137,a.upgraded[i]?Cyan:TextPrimary);
            g.rule(TextFormat("%s%s",info.rule,a.upgraded[i]?"   x1.5":""),355,256+52*i,22,381,TextSecondary);
        }
        g.line("棋子改造   /   字母为身份，数字可重复",769,198,28,561,Cyan);
        for(int i=1;i<=a.pieces();++i) {
            auto info=materials[a.materials[i]];
            auto role=roles[a.roles[i]];
            g.line(TextFormat("%c%d  %s / %s",'A'+i-1,a.number(i),role.title,info.title),769,215+i*41,22,197);
            g.line(a.roles[i]?role.rule:info.rule,980,216+i*41,21,359,TextSecondary);
        }
        g.line("行动规律   /   按实际移动编号触发",101,556,26,641,Cyan);
        int j=0;
        for(int i=0;i<Patterns;++i) if(a.patterns[i]) {
            g.line(TextFormat("%s   %s",patterns[i].title,patterns[i].rule),102+627*(j%2),603+42*(j/2),21,609);
            ++j;
        }
        if(!j) g.line("尚未获得规律加成",102,615,24,450,TextSecondary);
    } else if(a.phase==State::Reveal) {
        heading("THE ORACLE");
        int type=int(a.prize.kind);
        auto info=prizeInfo(a.prize);
        bool opening=shop_.end>0 && shop_.action==Action::TarotPack;
        float settle=opening?progress((t-1.04f)/.48f):1.f;
        if(opening) {
            float rise=progress(t/.36f);
            float flip=progress((t-.47f)/.36f);
            bool face=flip>=.5f;
            float cx=720-414*settle,cy=465+520*(1-rise);
            float w=343*std::max(.022f,std::abs(std::cos(PI*flip)));
            float burst=progress((t-.65f)/.22f)*(1-settle);
            g.plate(0,0,1440,900,Fade(Panel,.76f*(1-settle)));
            for(int i=0;i<22;++i) {
                float angle=i*PI/11+t*.34f;
                auto ray=[&](float r,float b){return l.position(cx+r*std::cos(angle+b),cy+r*std::sin(angle+b));};
                DrawTriangle(ray(145,-.14f),ray(145,.14f),ray(146+burst*(i%2?408:286),0),i%2?Accent:TextPrimary);
            }
            if(!face) {
                float x=cx-w*.5f,y=cy-242;
                g.plate(x+8,y+10,w,485,Panel);
                g.plate(x-5,y-5,w+10,495,TextPrimary);
                g.plate(x,y,w,485,Accent);
                for(int j=0;j<5;++j) {
                    float f=1-.16f*j;
                    DrawEllipseLines(int(l.position(cx,cy).x),int(l.position(cx,cy).y),l.size(w*.44f*f),l.size(212*f),Panel);
                }
                if(w>180) g.title("?",cx-50,cy-102,190,116,-7);
            } else {
                g.arc(cx-w*.5f,cy-242,w,485,type,spin+180*(1-flip));
                if(w>300) {
                    g.title(arcana[type],cx-141,cy-213,37,286,0);
                    g.title("DESTINY",cx-116,cy+127,81,252,0);
                }
                if(t>.81f && settle<.95f) {
                    float x=858+464*(1-progress((t-.81f)/.18f))+620*settle;
                    g.plate(x,534,514,122,Panel,-7);
                    g.plate(x+8,542,488,101,Accent,-7);
                    g.line(info.title,x+36,550,61,423,TextPrimary,-7);
                }
            }
            g.line("点击跳过",1180,799,26,185);
        } else {
            g.arc(134.5f,223,343,485,type,spin);
            g.title(arcana[type],165,252,37,286,0);
            g.title("DESTINY",190,592,81,252,0);
        }
        if(settle>.38f) {
            float shift=940*(1-progress((settle-.38f)/.62f));
            g.plate(shift+531,176,860,587,Panel,-1);
            if(type==0) paradox_art::printLaw(l,a.prize.id,shift+1040,218,280,anim);
            g.title(type==0?"LAW":type==1?"MATERIAL":type==2?"PATTERN":type==8?"RECRUIT":"ARCANA",shift+621,216,57,614,-2,Cyan);
            g.line(info.title,shift+620,278,66,type==0?395:707);
            g.rule(info.rule,shift+623,375,31,712);
            const char* prompt=type==0?"选择槽位，替换会移除原卡和强化":type==1?"选择棋子替换材质，相同材质不可选":
                type==2?"独立生效，不占定律槽位":type==6?"仅强化计分收益，不抵消减益或费用":
                type==5?"先选要复制的材质，再选择要替换的棋子":type==8?"选择转职棋子，保留原材质和数字":type==7?"选择幸运点数，重掷同样生效":"先选棋子，字母区分身份，数字为盾牌编号";
            if(source_>0) prompt=TextFormat("已选 %s   /   %s",pieceLabels_[source_].c_str(),
                type==3?"点击新数字，同号棋子均可走":type==4?"选择交换对象":"选择要覆盖材质的棋子");
            g.line(prompt,shift+626,448,25,716,TextSecondary);
            if(type==1 || type==8 || paired(a.prize.kind)) for(int i=0;i<a.pieces();++i) {
                const char* desc=type==8?roles[a.roles[i+1]].title:materials[a.materials[i+1]].title;
                if(type==1 && a.materials[i+1]==a.prize.id) desc="已装备";
                if(type==3 && source_>0)
                    desc=TextFormat("已有 %d 枚",int(std::count(a.numbers.begin()+1,a.numbers.begin()+1+a.pieces(),i+1)));
                g.line(desc,shift+665+(i%4)*169,578+(i/4)*104,22,112);
            }
            g.plate(shift+637,785,313,62,Panel,-2);
            g.line("放弃奖励可换 2 金币",shift+663,792,26,272);
        }
    } else if(a.phase==State::Shop) {
        bool dealing=shop_.end>0 && (shop_.action==Action::Refresh || shop_.action==Action::Next);
        heading("THE LAB");
        if(!shop_.end) { g.plate(711,74,271,60,Panel,-2); g.line("青色标出同流派",740,83,26,227,Cyan); }
        std::string combo;
        g.plate(53,160,761,40,Panel);
        g.line("定律卡",72,161,27,179,Cyan);
        g.title("LAWS",194,161,29,152,0);
        g.plate(868,160,502,40,Accent);
        g.line("棋子  /  塔罗牌",890,161,27,320);
        g.title("WILD",1240,161,29,122,0);
        for(int i=0;i<5;++i) {
            float deal=dealing?progress((t-i*.075f)/.28f):1.f;
            if(deal<=0) continue;
            float x=stockX(i);
            auto& b=buttons_[stockButton(i)];
            float y=211+(1-deal)*147-6*std::sin(PI*deal)-5*b.focus();
            g.plate(x+6,y+7,242,307,b.hovered?Cyan:Accent);
            g.plate(x,y,242,307,Panel);
            if(!b.bounds.width) { g.title("SOLD",x+27,y+103,77,192); continue; }
            Item item=i<3?Item{}:a.shelf[i-3];
            bool tarot=item.tarot();
            int id=i<3?a.offers[i]:item.material;
            int cost=i<3?a.price(i):tarot?Run::tarotPrice:Run::itemCost(item);
            g.title(TextFormat("$ %d",cost),x+158,y+10,37,77,0,cost>a.coins?AccentHover:TextPrimary);
            int weight=i<3?Run::lawWeights[id]:item.role?Run::roleWeights[item.role]:Run::pieceWeights[id];
            if(!tarot && weight<=2) g.plate(x+7,y+10,86,35,Accent,-3);
            g.line(tarot?"塔罗":item.role?"兵种":rarity(weight),x+15,y+12,25,120,
                   tarot || weight==4?Cyan:weight==8?TextSecondary:TextPrimary);
            if(i<3) {
                auto edge=paradox_art::rim(id);
                g.plate(x,y,5,307,edge);
                g.plate(x,y,242,3,edge);
                if(weight==1) {
                    for(int j=0;j<6;++j) {
                        float z=std::fmod(anim*.34f+j*.173f,1.f);
                        auto point=l.position(x+230-10*std::sin(PI*z),y+275-255*z);
                        DrawPoly(point,4,l.size(2+3*std::sin(PI*z)),0,Cyan);
                    }
                }
                if(weight<=2) {
                    float pulse=preferences().motion?.5f+.5f*std::sin(anim*4+i):.5f;
                    g.plate(x+239,y,3,307,edge);
                    g.plate(x+8+pulse*154,y,72,4,weight==1?Cyan:TextPrimary);
                }
                paradox_art::printLaw(l,id,x+12,y+48,218,anim);
                if(b.hovered) combo=TextFormat("%s    /    %s",laws[id].title,laws[id].rule);
                int path=pathOf(id);

                if(path) {
                    bool related=a.hasPath(path);
                    g.line(paths[path].title,x+163,y+140,21,68,related?Cyan:TextSecondary);
                    if(b.hovered) {
                        combo=paths[path].hint;
                        for(int held:a.laws) if(pathOf(held)==path) {
                            combo=TextFormat("已持有 %s    /    %s",laws[held].title,paths[path].hint);
                            break;
                        }
                    }
                }
                g.line(laws[id].title,x+14,y+135,32,146);
                const char* rule=laws[id].rule;
                // 优先在逗号处断句，保持 +25、x1.5 等数值完整。
                const char* cut=rule;
                const char* space=nullptr;
                for(int j=0;*cut;++j) {
                    int bytes=0;
                    int cp=GetCodepointNext(cut,&bytes);
                    if(cp==' ') space=cut;
                    cut+=bytes;
                    if(cp==0xff0c) break;
                    if(j==12 && *cut) {
                        if(space) cut=space;
                        break;
                    }
                }
                g.rule(std::string(rule,cut).c_str(),x+15,y+174,22,211);
                if(*cut) {
                    bool downside=(id>=BorrowedTime && id<=Countdown) || id==BonePact || id==Adjacent || id==Discharge || id==GoldStandard;
                    g.rule(cut,x+15,y+202,22,211,downside?::Color{255,137,147,255}:TextPrimary);
                }
            } else if(tarot) {
                int k=int(item.type)-int(Stock::Magician);
                g.arc(x+85,y+52,69,87,k,spin);
                g.line(tarotNames[k],x+20,y+154,31,208);
                g.rule(tarotRules[k],x+20,y+196,21,207,TextSecondary);
            } else {
                float unit=112;
                Camera3D cam{{0,3,9},{0,0,0},{0,1,0},l.height/l.size(unit),CAMERA_ORTHOGRAPHIC};
                BeginMode3D(cam);
                drawFigurine(cam,r.digits(),{(x+121-720)/unit,(450-y-150)*1.054f/unit,0},0,dyes[id],0,0,true,item.role);
                EndMode3D();
                if(item.role && b.hovered) combo=roles[item.role].rule;
                g.line(item.role?roles[item.role].title:TextFormat("%s棋子",materials[id].title),x+18,y+154,31,211);
                g.rule(item.role?roles[item.role].rule:materials[id].rule,x+18,y+196,21,208,TextSecondary);
            }
        }
        g.plate(62,548,1319,203,Panel);
        int inspect=sale_>=6?sale_-6:-1;
        for(int i=0;i<5;++i)
            if(a.laws[i]>=0 && buttons_[6+i].hovered) inspect=i;
        if(inspect>=0) {
            int id=a.laws[inspect];
            bool pending=sale_==6+inspect;
            g.plate(91,560,1213,45,BackgroundLight,-.2f);
            g.line(TextFormat("%s   /   %s",laws[id].title,rarity(Run::lawWeights[id])),
                   108,563,27,310,Cyan);
            g.line(a.upgraded[inspect]?"已强化   收益 x1.5":"未强化",462,565,24,327,TextSecondary);
            g.plate(878,557,426,51,pending?AccentHover:Accent,-.4f);
            g.line(TextFormat("%s    +%d 金币",pending?"再次点击确认出售":"点击准备出售",a.resale(inspect)),
                   905,562,26,377);
        } else g.line("持有定律    /    悬停看效果，点击两次出售",113,563,27,760,Cyan);
        for(int i=0;i<5;++i) if(a.laws[i]>=0) {
            g.plate(110+251*i,619,222,5,a.upgraded[i]?Cyan:paradox_art::rim(a.laws[i]));
            if(i==inspect) g.plate(102+251*i,624,238,73,sale_==i+6?AccentHover:Cyan);
            if(a.upgraded[i]) g.title("+",315+251*i,596,30,30,-4,Cyan);
        }
        for(int i=0;i<5;++i) if(a.laws[i]<0) g.line("空卡槽",166+251*i,649,23,120,TextDisabled);
        if(shop_.end && !dealing) {
            float u=progress(t/.36f);
            if(shop_.target>=0) {
                float dest=110+251*shop_.target;
                float x=shop_.action==Action::Claim?182:stockX(shop_.origin)+10;
                x+=(dest-x)*u;
                float y=310+324*u-126*std::sin(PI*u);
                float scale=1+.26f*std::sin(PI*u)+.09f*std::sin(PI*progress((t-.36f)/.2f));
                float w=222*scale;
                x-=(w-222)*.5f;
                g.plate(x-5,y-6,w+10,71,Cyan,-2);
                g.plate(x,y,w,61,Accent,-2);
                g.line(shop_.label,x+15,y+5,37,w-28,TextPrimary,-2);
            }
            if(shop_.coins && shop_.action!=Action::BuyPiece) {
                g.plate(756,80,220,68,Panel,-4);
                g.title(TextFormat("%+d  $",shop_.coins),796,78-12*u,58,154,-4,shop_.coins>0?Cyan:TextPrimary);
            }
            if(shop_.action==Action::BuyPiece || (shop_.action==Action::Claim && !shop_.coins && shop_.target<0)) {
                float y=406-24*progress(t/.18f);
                g.plate(421,y,602,115,Panel,-4);
                g.plate(436,y+9,576,94,AccentHover,-4);
                const char* text=shop_.action==Action::BuyPiece
                    ?TextFormat("%s   /   %s   %d $",pieceLabels_[shop_.origin].c_str(),shop_.label,shop_.coins)
                    :(a.prize.kind==Kind::Material || a.prize.kind==Kind::Clone || a.prize.kind==Kind::Recruit)
                    ?TextFormat("%s   /   %s",pieceLabels_[shop_.origin].c_str(),shop_.label)
                    :TextFormat("+   %s",shop_.label);
                g.line(text,487,y+12,56,475,TextPrimary,-4);
            }
            g.line("点击跳过",1163,703,23,155,TextSecondary);
        } else if(inspect>=0) {
            int id=a.laws[inspect];
            g.line("定律效果",105,704,24,143,Cyan);
            g.rule(laws[id].rule,266,701,27,1030,TextPrimary);
        } else if(!combo.empty() && message_.empty()) g.rule(combo.c_str(),112,704,24,1206,Cyan);
        else g.line(message_.c_str(),112,704,24,1075);
        g.plate(296,795,245,56,Panel,-1);
        g.line("刷新全部货位",327,803,28,205);
        g.plate(818,792,149,54,Panel);
        g.title(TextFormat("$ %d",2+a.refreshes),846,797,40,114);
    } else if(tally_.active || capture_.victim || a.phase==State::Play || a.phase==State::Reply) {
        g.plate(11,158,754,671,Panel,-3);
        g.plate(36,43,708,95,Panel,-3);
        g.title(TextFormat("%02d   /   %s",a.stage+1,a.boss()?"BOSS":a.active.route==Route::Elite?"ELITE":"PARADOX"),67,51,65,432);
        g.title(TextFormat("D%d    $ %d",a.pieces(),a.coins),532,35,47,184,-3,Cyan);
        if(a.favored) g.title(TextFormat("LUCKY  %d",a.favored),533,88,30,160,-3,Cyan);
        board(l,r);
        g.plate(770,57,602,808,Accent,-1.6f);
        g.plate(754,43,603,802,Panel,-1.6f);
        if(!a.duel()) {
            g.title("SCORE",804,66,53,196);
            g.line(TextFormat("目标  %d",a.target()),1082,62,30,247);
        }
        const bool tally=tally_.active;
        const float deposit=tally?progress((age_-tally_.bank)/.31f):1.f;
        const int visible=a.score-int(std::round((1-deposit)*a.last.total));
        const float pop=std::sin(PI*deposit);
        if(a.duel()) {
            g.title("DUEL",805,55,50,169);
            g.line(rivals[a.rival.style],1000,56,31,310,Cyan);
            g.line("我方",808,111,26,80);
            g.title(TextFormat("%d",visible),899,99-5*pop,60,210,-2,TextPrimary);
            g.line("蓝方",808,178,26,80,Cyan);
            g.title(TextFormat("%d",a.rival.score),899,164,60,210,-2,Cyan);
            g.line(TextFormat("+%d",a.rival.last.total),1094,177,25,86,Cyan);
        } else g.title(TextFormat("%06d",visible),806,125-8*pop,99+15*pop,359,-3,pop>.1f?Cyan:TextPrimary);
        g.title(TextFormat("%02d",a.steps),1194,113,83,120,0,Cyan);
        g.line("剩余步数",1194,202,23,131);
        g.plate(810,245,494,15,a.duel()?Cyan:BackgroundLight);
        float share=a.duel()?(visible+a.rival.score?float(visible)/(visible+a.rival.score):.5f):
                    float(std::min(visible,a.target()))/a.target();
        g.plate(810,245,494.f*share,15,AccentHover);
        g.line(TextFormat("第 %d 局   x%.1f    重掷 %d/%d   已用 %d",a.round,a.multiplier(),a.rerolls,a.rerollLimit(),a.spentRerolls()),810,279,28,517);
        if(a.singularity()) {
            auto f=a.field();
            const char* phaseName[]={"","引力","双环","坍缩"};
            g.line(TextFormat("奇点 %d   /   %s",f.phase,phaseName[f.phase]),810,314,25,209,Cyan);
            g.line(f.weak[10]?"红叉禁入   白框预警":"外围已解除",1042,314,24,287);
            g.line(f.weak[10]?"踩青色菱形解除当前外围封锁，该步 x1.5":
                f.phase==3?"仅中心禁入":"白框是下一阶段新增禁区，中心始终禁入",810,347,21,516,TextSecondary);
        } else if(a.laplace()) {
            g.line("Laplace 变换   /   双方均受影响",810,312,25,520,Cyan);
            g.line("瞄准格 60%    其他绿格均分 40%    唯一格必中",810,348,21,523,TextSecondary);
        } else if(a.boss()==4) {
            g.line(TextFormat("麦克斯韦妖   /   剩 %d 只    得分 %d%%",a.demons(),100-10*a.demons()),810,312,25,520,Cyan);
            g.line(a.demons()?"击杀带角的蓝子，每只当步恢复 10%，同关不复活":"双妖已消灭，本关恢复全额计分",810,348,21,520,TextSecondary);
        } else if(a.shifting() || a.crumbling() || a.portals()) {
            const char* mode=a.shifting()?"行列置换":a.stage==13?"传送阵 + 塌陷":a.crumbling()?"塌陷":"传送阵";
            g.line(TextFormat("%s    /    %s",mode,a.active.factor>1?"得分 x1.35":a.duel()?TextFormat("分差 %+d",visible-a.rival.score):"双方生效"),810,312,25,520,Cyan);
            int wait=a.shifting()?a.swapIn():a.collapseIn();
            const char* when=wait?TextFormat("再走 %d 步后",wait):"下次掷骰时";
            const char* note=a.shifting()?TextFormat("%s交换第 3、5 %s",when,a.swapAxis()==1?"行":"列"):
                a.crumbling()?TextFormat("%s白框空格塌陷%s",when,a.portals()?"，同色环传送":"，双方禁入"):
                "先吃子再传送，出口有子则停在入口";
            g.line(note,810,348,21,520,TextSecondary);
        } else if(a.boss()==1 || a.boss()==2) {
            g.line(a.released()?"本关禁令已解除":bosses[a.boss()],810,312,25,520,Cyan);
            g.line(a.released()?"同关换局不会重新封锁":a.boss()==1?"踩中心青色菱形，从下一步起可斜走":
                TextFormat("现存 %d 枚红子，减至 3 枚解禁",a.survivors()),810,348,21,520,TextSecondary);
        } else if(a.duel()) {
            g.line(TextFormat("分差 %+d    /    对手连胜 x%.1f    /    胜出 +7 金币",visible-a.rival.score,Run::chainFor(a.rival.streak)),810,326,24,519,Cyan);
        } else g.line(a.eliteBonus()?"旧版精英战   /   通关金币 +5":a.active.factor>1?"反应堆   /   本关得分 x1.35":
            a.active.route==Route::Rest?"休息站   /   本关初始步数 +3":bosses[a.boss()],810,328,24,518,TextSecondary);
        auto points=a.last;
        bool preview=false;
        int low=0,high=0,count=0;
        for(auto m:a.moves(a.die)) if(m.from==selected_ && m.partner==swapFirst_) {
            // 点选第一枚友军只是开始选择，拖动换位师才预览直接交换。
            if(swapFirst_<0 && !dragging_ && a.effect(m).swap) continue;
            if(a.laplace() && hover_>=0) {
                auto actual=a.effect(m),aimed=a.effect({selected_,hover_,swapFirst_});
                if(actual.spell!=aimed.spell || actual.swap!=aimed.swap) continue;
            }
            auto candidate=a.preview(m);
            low=count?std::min(low,candidate.total):candidate.total;
            high=std::max(high,candidate.total);
            ++count;
            if(m.to==hover_) { points=candidate; preview=true; }
        }
        const bool uncertain=preview && a.laplace() && count>1;
        const float clock=age_-tally_.start;
        const int beat=tally && clock>=0 ? std::min(int(clock/Tally::interval),points.count-1) : -1;
        const int slot=beat>=0 ? points.beats[beat].slot : -1;
        const float phase=beat<0 ? 1.f:std::min(1.f,clock/Tally::interval-beat);
        const float jump=std::sin(PI*phase);
        ScoreValue shown=points;
        if(tally) shown=beat<0?ScoreValue{}:points.beats[beat].value;
        std::string detail;
        bool lawHint=false;
        if(uncertain) detail=TextFormat("命中 60%%   /   得分范围 %d 至 %d",low,high);

        if(a.singularity() && hover_>=0 && a.field().weak[hover_] && preview)
            detail="该步得分 x1.5，解除现有外围封锁";
        if(hover_>=0 && a.board[hover_]<0 && !uncertain) {
            int v=a.board[hover_],role=a.roleOf(v);
            detail=TextFormat("蓝 %d  %s%s   %s",-v,a.demon(v)?"妖 · ":"",roles[role].title,blueRules[role]);
        }
        if(hover_>=0 && a.board[hover_]>0 && !preview) {
            int piece=a.board[hover_];
            auto role=roles[a.roles[piece]];
            detail=TextFormat("%s  %s / %s   %s",pieceLabels_[piece].c_str(),role.title,materials[a.materials[piece]].title,
                a.roles[piece]?role.rule:materials[a.materials[piece]].rule);
        }
        if(!uncertain && hover_>=0 && a.board[hover_]) {
            int v=a.board[hover_],job=a.roleOf(v);
            if(job==Guardian) detail+=a.spent(v)?"  /  已破甲":"  /  护甲完好";
            if(job==Mage || job==Necromancer)
                detail+=a.cooldown(v)?TextFormat("  /  还需 %d 步",a.cooldown(v)):"  /  已就绪";
        }
        if(preview && !uncertain) {
            auto fx=a.effect({selected_,hover_,swapFirst_});
            if(a.portal(hover_)>=0) {
                detail=fx.exit<0?"出口有子，停在入口":TextFormat("%s传送至第 %d 行第 %d 列",
                    a.board[hover_]?"吃子后":"",fx.exit/7+1,fx.exit%7+1);
            }
            if(fx.shield) detail=fx.spell?"消耗法术破甲，双方原地，得 0 分":"破甲，双方原地，得 0 分";
            else if(fx.spell) detail="原地远程击杀，施法后重新蓄力 5 步";
            else if(fx.swap) detail="交换位置，不会触发献祭";
            else if(fx.revive) detail=TextFormat("原格复活 %s，重新蓄力 6 步",pieceLabels_[fx.revive].c_str());
        }
        if(selected_>=0 && a.roleOf(a.board[selected_])==Switcher && !dragging_) {
            if(swapFirst_<0 && !preview) {
                detail="点两枚己子换位，或拖动换位师直接交换";
            } else if(swapFirst_>=0 && !preview) {
                detail=TextFormat("已选 %s，再选一枚己子，再点原棋取消",pieceLabels_[a.board[swapFirst_]].c_str());
            }
        }
        for(int i=0;i<5;++i) {
            auto id=a.laws[i];
            float x=803+105*i;
            if(id>=0 && CheckCollisionPointRec(l.toDesign(GetMousePosition()),{x,392,94,97})) { lawHint=true; detail=std::string(laws[id].rule)+(a.upgraded[i]?"   /   强化 x1.5":""); }
            bool fired=points.fired[i] && (!tally || i<=slot);
            bool current=i==slot && age_<tally_.bank;
            float y=392-(current?9+15*jump:0);
            if(current) g.plate(x-5,y+4,102,98,Cyan,-4);
            g.plate(x,y,94,97,current?TextPrimary:fired?Accent:BackgroundLight,i%2?2:-2);
            if(id<0) g.title(TextFormat("%02d",i+1),x+9,y+5,31,72,0,TextDisabled);
            if(id>=0) {
                g.plate(x,y+95,94,4,paradox_art::rim(id));
                paradox_art::printLaw(l,id,x+4,y+9,86,anim,a.upgraded[i]);
                if(a.upgraded[i]) g.title("+",x+74,y+1,21,19,0,Cyan);
            }
            g.line(id<0?"空槽":laws[id].title,x+7,y+54,23,82,current?Panel:TextPrimary);
        }
        if(tally && beat>0) g.title(TextFormat("CHAIN  x%d",beat),810,510,48,211,-2);
        else g.line(uncertain?"命中得分":preview?"预计得分":tally?"本步得分":"上步得分",808,525,26,190,TextSecondary);
        g.title(TextFormat("+%d",shown.total),1056,507-8*jump,61+13*jump,262,-2,Cyan);
        g.line(TextFormat("%d  x  %.2f  x  %.2f  x  %.1f",shown.base,shown.mult,shown.factor,shown.chain),810,580,26,511);
        if(preview && points.fee) g.line("-1 金币",1180,606,22,135,AccentHover);
        if(tally) {
            g.plate(803,644,523,69,Accent,-1);
            const char* label=a.aim==a.played.to?"落子计分":a.laplace()?"变换偏移   /   按实际落点计分":capture_.victim && age_<captureEnd?"吃子后传送":"传送完成";
            if(age_>=tally_.bank) label=TextFormat("本步合计   +%d",points.total);
            else if(beat>0) {
                const auto& prev=points.beats[beat-1].value;
                const char* name=laws[a.laws[slot]].title;
                if(a.upgraded[slot] && (shown.base!=prev.base || shown.mult!=prev.mult)) name=TextFormat("%s x1.5",name);
                if(shown.base!=prev.base) label=TextFormat("%s    基础分 +%d",name,shown.base-prev.base);
                else if(shown.mult!=prev.mult) label=TextFormat("%s    倍率 +%.1f",name,shown.mult-prev.mult);
                else label=TextFormat("%s    得分 x%.2f",name,shown.factor/prev.factor);
            }
            if(beat>0 && a.laws[slot]==Leverage && points.fee && age_<tally_.bank)
                label=TextFormat("杠杆   -1 金币   x%.3g",shown.factor/points.beats[beat-1].value.factor);
            g.line(label,830,654,34,460);
            g.line("点击跳过",1149,754,23,158,TextSecondary);
            if(beat==0) {
                int cell=tally_.destination,n=a.size();
                float h=(n-1)*.5f;
                auto at=l.toDesign(GetWorldToScreen({cell%n-h,0,cell/n-h},camera(l)));
                float x=std::clamp(at.x-72,55.f,558.f),y=at.y-106-phase*41;
                g.plate(x,y,161,57,Panel,-6);
                g.title(TextFormat("+%d",shown.total),x+16,y,52,134,-6);
            }
            if(tally_.overkill && age_>=tally_.bank) {
                float u=progress((age_-tally_.bank)/.15f);
                float x=65-805*(1-u);
                for(int i=0;i<18;++i) {
                    float angle=i*PI/9;
                    auto p=[&](float r,float b){return l.position(x+327+r*std::cos(angle+b),421+r*std::sin(angle+b));};
                    DrawTriangle(p(130,-.16f),p(130,.16f),p((i%2?290:342)*u,0),i%2?Panel:Accent);
                }
                g.plate(x,365,660,159,Panel,-8);
                g.plate(x+13,377,638,136,AccentHover,-8);
                g.title("OVERKILL!",x+48,359,147,566,-8);
                g.plate(x+173,496,355,79,Panel,-6);
                g.title(TextFormat("+%d",points.total),x+210,490,76,294,-6,Cyan);
            }
        } else {
            const char* hint=capture_.victim?(capture_.victim>0?"红方棋偶被斩开":"蓝方棋偶被斩开"):a.phase==State::Reply?"电脑行动中":!a.die?"点击掷骰，红方朝右下移动":"点击或拖动金色格上的棋子";
            g.plate(801,639,526,82,BackgroundLight,-1);
            if(roll_>0 && a.pieces()==6) drawIntroDie(l.position(852,674),l.size(54),roll_*3);
            else g.title(a.die?TextFormat("%d",roll_>0?1+int(roll_*40)%a.pieces():a.die):"?",829,641,68,77,0,Cyan);
            if(lawHint && message_.empty()) g.rule(detail.c_str(),912,659,26,394);
            else g.line(!message_.empty()?message_.c_str():detail.empty()?hint:detail.c_str(),912,659,26,394);
            if(!a.duel() && a.aiDie && a.reply.to>=0 && a.phase==State::Play) {
                g.plate(388,802,172,61,Panel);
                int cell=a.ability.stayed()?a.reply.from:a.reply.to;
                if(a.reply.partner>=0) cell=a.reply.to==a.reply.from?a.reply.partner:a.reply.from;
                int v=a.board[cell];
                g.line(TextFormat("蓝方 %d   /   %d 号%s",a.aiDie,-v,roles[a.roleOf(v)].title),395,818,21,158);
            }
            if(a.has(Symmetry) && a.die) g.line(TextFormat("翻转余 %d",a.flips),810,729,19,142,Cyan);
            if(a.history(1)) g.line(TextFormat("最近编号  %s%d",a.history(2)?TextFormat("%d  >  ",a.history(2)):"",a.history(1)),793,763,20,166);
        }
    } else {
        if(a.phase==State::Complete || a.phase==State::Clear) {
            float u=clearDuration-clearLeft_;
            float x=68-1500*(1-progress(u/.31f));
            int bank=a.coins-a.income;
            int stepBonus=a.stepIncome;
            int interest=a.interestIncome;
            int base=a.income-stepBonus-interest;
            float pay=progress((u-.52f)/.96f);
            g.plate(58,96,1304,664,Panel,-2);
            g.plate(x-50,165,1452,158,AccentHover,-5);
            g.title(a.phase==State::Complete?"UNIVERSE CLEARED":a.duel()?"DUEL WON":a.boss()?"BOSS DOWN":"STAGE CLEAR",x+20,141,151,1210,-5);
            g.title(TextFormat("%06d",int(std::round(a.score*progress(u/.65f)))),110,334,128,585,-4,Cyan);
            g.line(a.duel()?TextFormat("蓝方 %d    /    领先 %d",a.rival.score,a.score-a.rival.score):TextFormat("目标 %d    /    超出 %d",a.target(),a.score-a.target()),120,490,36,542);
            g.line(TextFormat("剩余 %d 步    /    最后一手 +%d",a.steps,a.last.total),120,560,32,554,TextSecondary);
            g.plate(752,293,4,410,AccentHover,4);
            g.title(TextFormat("STAGE  %02d   /   %02d",a.stage+1,Run::stages),120,634,56,562,-3,Cyan);
            for(int k=0;k<Run::stages;++k) g.plate(123+36*k,710-k*2,29,9,k<=a.stage?AccentHover:BackgroundLight,-3);
            if(u<1.57f) for(int i=0;i<a.income;++i) {
                float z=(u-.39f-i*.76f/std::max(1,a.income))/.39f;
                if(z<0 || z>1) continue;
                auto center=l.position(1232-322*z,350+233*z-156*std::sin(z*PI));
                DrawCircleV(center,l.size(21),Panel);
                DrawCircleV(center,l.size(17),Cyan);
                DrawPoly(center,4,l.size(10),z*360,Panel);
            }
            if(a.pactCost) g.line("过关奖励已扣白骨契约 2 金币",799,533,23,483,AccentHover);
            const char* lines[]={a.duel()?"含精英奖励 +7":a.eliteBonus()?"含精英奖励 +5":"过关奖励","剩余步数奖励","金币利息"};
            int gains[]={base,stepBonus,interest};
            for(int i=0;i<3;++i) {
                float slide=720*(1-progress((u-.24f-i*.24f)/.24f));
                g.line(lines[i],799+slide,317+78*i,34,310);
                g.title(TextFormat("+ %d",gains[i]),1173+slide,311+78*i,53,126,-4,Cyan);
            }
            g.plate(773,575,525,114,Accent,-3);
            g.title(TextFormat("$ %d",bank+int(std::round(pay*a.income))),811,578,81,279,-3);
            g.title(TextFormat("+%d",a.income),1134,578,62,144,-3,Cyan);
            if(clearLeft_>0) {
                g.plate(988,793,296,65,Panel);
                g.line("点击跳过",1062,801,31,192);
                return;
            }
        } else {
            bool win=a.phase==State::Won, lost=a.phase==State::Lost;
            const char* label=win?"VICTORY":lost?"DEFEAT":"RUN OVER";
            g.plate(70,138,1284,617,Panel,-3);
            g.plate(53,205,1150,158,Accent,-4);
            g.title(label,110,185,148,1032,-4);
            g.title(a.duel()?TextFormat("%d  VS  %d",a.score,a.rival.score):TextFormat("%d / %d",a.score,a.target()),142,401,106,739);
            g.line(TextFormat("剩余 %d 步    /    金币 %d    /    最后一手 +%d 分",a.steps,a.coins,a.last.total),145,539,31,1071);
            g.line(win?TextFormat("新棋局倍率 x%.1f，步数和分数保留",a.multiplier()):a.duel()?(lost?"本局战败，己方连胜重置，不扣步":a.score==a.rival.score?"平局由精英守关":"总分落后蓝方"):
                lost?"战败扣除两步，连胜倍率重置":a.canRewind()?"步数耗尽，可回溯重试":"步数耗尽，冒险结束",145,628,30,749,Cyan);
        }
    }
    if(!capture_.victim && !tally_.active) {
        for(int i=0;i<int(buttons_.size());++i) {
            if(!buttons_[i].bounds.width) continue;
            if(shop_.end>0) {
                if(shop_.action==Action::TarotPack || (shop_.target>=0 && i==6+shop_.target)) continue;
                if((shop_.action==Action::Refresh || shop_.action==Action::Next) && ((i>=3 && i<=5) || i==11 || i==12)
                   && age_<.24f+(i<=5?i-3:i-8)*.075f) continue;
            }
            buttons_[i].draw(l,r,true);
        }
    }
    if(saveFailed_) g.line("冒险保存失败",325,855,24,537,AccentHover);
}
}
