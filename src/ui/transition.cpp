#include "ui/transition.hpp"
#include "ui/poster.hpp"
#include <cmath>

namespace einstein::ui {
namespace {
bool board(Screen s) { return s==Screen::Playing || s==Screen::Practice || s==Screen::Formation; }
bool confirm(Screen s) { return s==Screen::ReplaceConfirm || s==Screen::ExitConfirm; }
void tri(Vector2 a, Vector2 b, Vector2 c, ::Color color) {
    if ((b.x-a.x)*(c.y-a.y)>(b.y-a.y)*(c.x-a.x)) std::swap(b,c);
    DrawTriangle(a,b,c,color);
}
}
void PageTransition::start(Screen from,Screen to) {
    elapsed_=0;
    reverse_=to==Screen::MainMenu || (to==Screen::Paused && !board(from)) ||
             (board(to) && from==Screen::Paused) || confirm(from);
    auto play=[&](Effect e,float duration){effect_=e;duration_=duration;};
    if(from==to || (board(from) && board(to))) play(Effect::None,0);
    else if((from==Screen::MainMenu && to==Screen::NewGame) ||
            (from==Screen::NewGame && to==Screen::MainMenu)) play(Effect::Drop,reverse_ ? 1.25f : 1.6f);
    else if(to==Screen::GameOver) play(Effect::Result,.74f);
    else if(to==Screen::SaveGame || to==Screen::LoadGame) play(Effect::Archive,.91f);
    else if(to==Screen::Review || to==Screen::Editor) play(Effect::Study,.92f);
    else if(to==Screen::Help) play(Effect::Rules,1.02f);
    else if(to==Screen::Paused) play(Effect::Pause,.72f);
    else if(confirm(to)) play(Effect::Confirm,.56f);
    else if(board(to) && (from==Screen::NewGame || from==Screen::Editor || from==Screen::ReplaceConfirm))
        play(Effect::Roll,1.15f);
    else if(board(to)) play(Effect::Resume,.68f);
    else play(Effect::Star,reverse_ ? .72f : .84f);
}

Layout PageTransition::stage(const Layout& l,int row) const {
    if (!active()) return l;
    Layout out=l;
    // 延迟只作用于同一时间轴上的各行，跨帧或跳过都能直接求出当前位置。
    auto enter=[&](float start,float duration) {
        float t=std::clamp((progress()-start)/duration,0.f,1.f);
        float u=1-t;
        return u*u*(1-1.45f*t);
    };
    auto move=[&](float x,float y,float amount) {
        out.offsetX+=l.size(x*amount);
        out.offsetY+=l.size(y*amount);
    };
    const float margin=std::max(0.f,l.offsetX)/std::max(.001f,l.scale);
    switch(effect_) {
    case Effect::Roll: {
        const float u=std::min(progress()/.31f,1.f);
        move(-720-margin,138,u*u);
        break;
    }
    case Effect::Study:
        if(row<0) move(-750-margin,90,enter(0,.57f));
        else move(1450+margin,-92,enter(.07f+.075f*row,.52f));
        break;
    case Effect::Archive:
        if(row<0) move(-520,35,enter(0,.42f));
        else move(1440+margin,-90,enter(.085f+row*.12f,.55f));
        break;
    case Effect::Rules:
        if(row<0) move(-520,-55,enter(0,.4f));
        else move(-1420-margin,48,enter(.045f+row*.069f,.43f));
        break;
    case Effect::Pause:
        if(row<0) move(-500,95,enter(.19f,.58f));
        else move(-510-margin,78,enter(.055f*row,.61f));
        break;
    case Effect::Confirm:
        move(-640-margin,85,enter(row<0 ? 0.f : .12f+.07f*row,.59f));
        break;
    case Effect::Result:
        move(630+margin,-52,enter(row<0 ? 0.f : .13f+.08f*row,.57f));
        break;
    default: break;
    }
    return out;
}
void PageTransition::advance(float dt) {
    elapsed_=std::min(duration_,elapsed_+std::max(dt,0.f));
}
void PageTransition::draw(const Layout& l) const {
    if(!active() || dropping()) return;
    const float p=progress(),span=std::hypot(l.width,l.height);
    if(effect_==Effect::Roll) {
        drawRoll(l,p);
        return;
    }
    if(effect_==Effect::Resume) {
        // 两条暂停符号向左右分开，露出原棋盘。
        const float u=p*p*(3-2*p);
        for(int sign : {-1,1}) {
            float x=l.width*.5f+sign*(l.width*.67f+l.height*.17f)*u;
            const float w=l.width*.8f+l.height*.22f;
            const float h=span*2;
            auto slab=[&](float dx,::Color ink){
                DrawRectanglePro({x+sign*l.size(dx),l.height*.5f,w,h},
                                 {sign>0 ? 0.f : w,h/2},12,ink);
            };
            slab(-28,theme::TextPrimary);
            slab(-18,theme::AccentHover);
            slab(4,theme::Panel);
            DrawRectanglePro({x+sign*l.size(67),l.height*.5f,l.size(57),l.size(230)},
                             {l.size(28),l.size(115)},12,theme::Accent);
        }
        return;
    }
    if(effect_!=Effect::Star) return;
    const float t=p;
    const float radius=span*1.46f*t*t;
    const float angle=-1.84f+(reverse_ ? -1 : 1)*.62f*t;
    auto vertex=[&](int i,float r) {
        const float a=angle+i*PI/5;
        if(i%2) r*=.46f;
        return Vector2{l.width*.5f+r*std::cos(a),l.height*.5f+r*std::sin(a)};
    };
    auto ring=[&](float r,float outer,::Color color) {
        for(int i=0;i<10;++i) {
            auto a=vertex(i,r),b=vertex(i+1,r),c=vertex(i+1,outer),d=vertex(i,outer);
            tri(a,b,c,color);tri(a,c,d,color);
        }
    };
    const float w=l.size(1+std::sin(PI*t)*.44f);
    ring(radius,radius+32*w,theme::Background);
    ring(radius+32*w,radius+65*w,theme::TextPrimary);
    ring(radius+65*w,radius+168*w,theme::Accent);
    ring(radius+168*w,span*3,theme::Background);
}
}
