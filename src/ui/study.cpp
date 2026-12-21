#include "ui/study.hpp"
#include "ui/mouse.hpp"
#include "ui/poster.hpp"
#include "ui/preferences.hpp"
#include "core/rules.hpp"
#include "game/slots.hpp"
#include <cmath>

namespace einstein::ui {
namespace {
using namespace theme;
constexpr int left=100,top=176,step=109;
void text(const Layout& l,Font f,const char* s,float x,float y,float size,::Color ink=TextPrimary) {
    DrawTextEx(f,s,l.position(x,y),l.size(size),l.size(1),ink);
}
void token(const Layout& l,const Resources& r,int piece,float x,float y,float size) {
    const float d=l.size(size);
    auto p=l.position(x,y);
    DrawRectanglePro({p.x+l.size(3),p.y+l.size(5),d*1.11f,d*1.11f},{d*.555f,d*.555f},-3,Panel);
    DrawRectanglePro({p.x,p.y,d*1.05f,d*1.05f},{d*.525f,d*.525f},-3,TextPrimary);
    DrawRectanglePro({p.x,p.y,d,d},{d/2,d/2},-3,piece>0?PieceRed:PieceBlue);
    auto s=TextFormat("%d",numberOf(piece));
    auto dim=MeasureTextEx(r.digits(),s,d*.83f,0);
    DrawTextPro(r.digits(),s,p,{dim.x/2,dim.y/2},-3,d*.83f,0,TextPrimary);
}
void banner(const Layout& l,const Resources& r,const char* label,float x,float y,float width) {
    DrawRectanglePro(l.rect(x+6,y+5,width,38),{},-2,Accent);
    DrawRectanglePro(l.rect(x,y,width,38),{},-2,TextPrimary);
    DrawTextPro(r.latin(),label,l.position(x+12,y+1),{},-2,l.size(34),l.size(2),Panel);
}
void panel(const Layout& l) {
    DrawRectanglePro(l.rect(710,59,670,668),{},1.7f,Accent);
    DrawRectanglePro(l.rect(682,70,681,659),{},-1.35f,TextPrimary);
    DrawRectanglePro(l.rect(689,76,668,646),{},-1.35f,Panel);
    for(int i=0;i<10;++i) for(int j=0;j<5;++j)
        DrawCircleV(l.position(1230+i*13+(j%2)*6,78+j*12),l.size(4-.65f*j),TextDisabled);
}
void surface(const Layout& l,const Resources& r,const Board& b,const char* title,const char* name,const Move* m=nullptr) {
    DrawRectanglePro(l.rect(30,110,622,646),{},-1.6f,TextPrimary);
    DrawRectanglePro(l.rect(36,112,614,635),{},-1.6f,Panel);
    DrawRectanglePro(l.rect(36,57,568,86),{},-4,Panel);
    DrawRectanglePro(l.rect(29,42,309,85),{},-4,Accent);
    if (!r.lettering(name,l.position(179,76),l.size(81),l.size(279),-4,true))
        text(l,r.font(),name,65,51,47);
    DrawTextPro(r.latin(),title,l.position(351,48),{},-4,l.size(69),l.size(3),TextPrimary);
    for(int y=0;y<5;++y) for(int x=0;x<5;++x) {
        float a=left+x*step,h=top+y*step;
        auto color=(x+y)%2 ? ::Color{62,65,78,255} : ::Color{238,235,220,255};
        if (m && x==m->x0 && y==m->y0) color=TextPrimary;
        if (m && x==m->x1 && y==m->y1) color=Cyan;
        DrawRectangleRec(l.rect(a,h,step-2,step-2),color);
        int p=b.at(x,y);
        if(p) token(l,r,p,a+53,h+53,82);
        if(!x) text(l,r.digits(),TextFormat("%d",y+1),69,h+34,34);
        if(!y) text(l,r.digits(),TextFormat("%d",x+1),a+44,140,31);
    }
    if (m) {
        auto p=l.position(left+53+m->x0*step,top+53+m->y0*step);
        float angle=std::atan2(float(m->y1-m->y0),float(m->x1-m->x0));
        auto at=[&](float x,float y) {
            return Vector2{p.x+l.size(x*std::cos(angle)-y*std::sin(angle)),p.y+l.size(x*std::sin(angle)+y*std::cos(angle))};
        };
        DrawLineEx(at(-24,0),at(22,0),l.size(9),Panel);
        DrawTriangle(at(15,-18),at(15,18),at(40,0),Panel);
    }
}
Button control(Rectangle bounds,const char* label) {
    Button b{bounds,label};
    b.angle=-1.4f;
    b.hoverOffset=0;
    b.hoverScale=1.025f;
    return b;
}
}

std::string describeMove(const PlayedMove& step) {
    const auto& m=step.move;
    std::string line=TextFormat("%s%d   D%d   (%d,%d) > (%d,%d)",step.piece>0?"R":"B",
        numberOf(step.piece),step.dice,m.x0+1,m.y0+1,m.x1+1,m.y1+1);
    if(step.captured) line+=TextFormat("  x %s%d",step.captured>0?"R":"B",numberOf(step.captured));
    return line;
}

Review::Review(bool cn):cn_(cn) {
    const char* labels[]={cn?"初始":"FIRST",cn?"上一步":"PREV",cn?"下一步":"NEXT",cn?"最新":"LAST",cn?"返回":"BACK"};
    for(int i=0;i<5;++i) nav_[i]=control({99.f+252*i,775,212,60},labels[i]);
    nav_[1].angle=nav_[3].angle=1.5f;
}
void Review::open(const GameState& game) {
    game_=game;
    scores_.assign(game_.history.size()+1,std::nullopt);
    ply_=int(game.history.size());
    syncNavigation();
}
Color Review::nextSide() const {
    // 终局的 game.turn 仍指向最后走子者，从棋谱确定下一方。
    if (!ply_) return game_.history.empty()?game_.turn:colorOf(game_.history.front().piece);
    return game_.history[ply_-1].piece>0 ? Color::Blue : Color::Red;
}
std::optional<double> Review::playerWinRate() const {
    if (scores_.empty() || !scores_[ply_] || !scores_[ply_]->hasScore) return std::nullopt;
    const double score=scores_[ply_]->score;
    return .5*(1+(nextSide()==game_.humanColor ? score : -score));
}
void Review::syncNavigation() {
    analyst_.cancel();
    if (!scores_[ply_]) {
        const auto board=boardAt(game_,ply_);
        if (winner(board)!=-1) scores_[ply_]=searchBeforeRoll(board,nextSide());
        else analyst_.submitReview(board,nextSide());
    }
    nav_[0].enabled=nav_[1].enabled=ply_>0;
    nav_[2].enabled=nav_[3].enabled=ply_<int(game_.history.size());
    nav_[1].selected=!nav_[2].enabled;
    nav_[2].selected=nav_[2].enabled;
}
bool Review::update(const Layout& l,float dt) {
    if (auto result=analyst_.poll()) scores_[ply_]=result->stats;
    int n=int(game_.history.size());
    bool hover=false;
    for(int i=0;i<5;++i) {
        auto& b=nav_[i];
        if(b.update(l,dt)) {
            if(i==4) { analyst_.cancel(); return true; }
            ply_=i==0?0:i==1?ply_-1:i==2?ply_+1:n;
            syncNavigation();
        }
        hover|=b.hovered;
    }
    SetMouseCursor(hover?MOUSE_CURSOR_POINTING_HAND:MOUSE_CURSOR_DEFAULT);
    return false;
}
void Review::draw(const Layout& base,const Resources& r,const PageTransition& transition) const {
    drawPosterField(base);
    auto l=transition.stage(base,0);
    auto& steps=game_.history;
    int n=int(steps.size());
    surface(transition.stage(base),r,boardAt(game_,ply_),"REPLAY",cn_?"棋谱复盘":"REVIEW",ply_?&steps[ply_-1].move:nullptr);
    panel(l);
    banner(l,r,"MOVE",715,81,130);
    text(l,r.latin(),TextFormat("%02d / %02d",ply_,n),878,66,58);
    DrawRectanglePro(l.rect(724,152,601,41),{},-.5f,TextSecondary);
    const char* columns[]={cn_?"步":"NO",cn_?"棋子":"PIECE",cn_?"骰点":"DIE",cn_?"起点":"FROM",cn_?"落点":"TO",cn_?"吃子":"TAKEN"};
    constexpr float x[]={746,820,919,1013,1127,1239};
    for(int j=0;j<6;++j) text(l,r.font(),columns[j],x[j],156,22,Panel);
    int start=std::clamp(ply_-3,0,std::max(0,n-6));
    if(!ply_) text(l,r.font(),cn_?"初始局面":"START POSITION",749,202,25,Cyan);
    for(int i=start;i<std::min(start+6,n);++i) {
        const auto row=transition.stage(base,1+(i-start)/2);
        const auto& entry=steps[i];
        const auto& m=entry.move;
        const float y=ply_ ? 207+(i-start)*51 : 240+(i-start)*46;
        if(i==ply_-1) {
            DrawRectanglePro(row.rect(712,y,627,42),{},-.5f,Accent);
            DrawTriangle(row.position(714,y),row.position(710,y+38),row.position(739,y+13),Cyan);
        }
        text(row,r.digits(),TextFormat("%02d",i+1),x[0],y+1,32);
        token(row,r,entry.piece,x[1]+22,y+18,29);
        text(row,r.digits(),TextFormat("%d",entry.dice),x[2]+14,y+1,32);
        text(row,r.font(),TextFormat("(%d,%d)",m.x0+1,m.y0+1),x[3]-6,y+4,23);
        text(row,r.font(),">",1088,y+3,24,TextSecondary);
        text(row,r.font(),TextFormat("(%d,%d)",m.x1+1,m.y1+1),x[4]-6,y+4,23);
        if(entry.captured) token(row,r,entry.captured,x[5]+22,y+18,29);
        else text(row,r.font(),"-",x[5]+16,y+3,23,TextSecondary);
    }
    l=transition.stage(base,3);
    banner(l,r,"AI  /  ANALYSIS",721,531,253);
    const bool playerMoved=ply_ && colorOf(steps[ply_-1].piece)==game_.humanColor;
    const char* mover=playerMoved ? (cn_?"玩家走后":"AFTER YOU") : (cn_?"电脑走后":"AFTER AI");
    text(l,r.font(),ply_ ? TextFormat("#%02d  %s",ply_,mover) : (cn_?"初始局面":"START"),1005,527,26);
    const auto rate=playerWinRate();
    if (!rate) {
        text(l,r.font(),scores_[ply_] ? (cn_?"暂无估值":"UNAVAILABLE") :
             (cn_?"正在分析局面":"ANALYZING..."),750,604,27,TextSecondary);
    } else {
        const auto& a=*scores_[ply_];
        const int tenths=int(std::round(*rate*1000));
        const auto human=game_.humanColor==Color::Red ? PieceRed : PieceBlue;
        const auto ai=game_.humanColor==Color::Red ? PieceBlue : PieceRed;
        text(l,r.font(),TextFormat(cn_?"玩家  %.1f%%":"YOU  %.1f%%",tenths/10.),750,574,29);
        text(l,r.font(),a.reachedDepth ? (cn_?"估计胜率":"ESTIMATE") : (cn_?"终局":"FINAL"),976,579,22,TextSecondary);
        text(l,r.font(),TextFormat(cn_?"电脑  %.1f%%":"AI  %.1f%%",(1000-tenths)/10.),1130,574,29);
        const float split=558*float(*rate);
        DrawRectangleRec(l.rect(750,619,558,18),ai);
        DrawRectangleRec(l.rect(750,619,split,18),human);
        if (split>2 && split<556) DrawRectangleRec(l.rect(748+split,615,4,26),TextPrimary);
        if (a.reachedDepth)
            text(l,r.font(),TextFormat(cn_?"复盘深度 %d    节点 %lld    %lld ms":"DEPTH %d    NODES %lld    %lld ms",
                a.reachedDepth,a.nodes,a.elapsedMs),750,643,21,TextSecondary);
        else text(l,r.font(),*rate==1 ? (cn_?"玩家获胜":"YOU WIN") : (cn_?"电脑获胜":"AI WINS"),750,643,23);
        if (ply_ && !playerMoved) {
            const auto& original=steps[ply_-1].analysis;
            if (original.reachedDepth || original.elapsedMs)
                text(l,r.font(),TextFormat(cn_?"电脑实战深度 %d    节点 %lld    %lld ms":"AI PLAY  DEPTH %d    NODES %lld    %lld ms",
                    original.reachedDepth,original.nodes,original.elapsedMs),750,672,20,TextSecondary);
        }
    }
    for(auto& b:nav_) b.draw(transition.stage(base,4),r);
}

Editor::Editor(bool cn,std::filesystem::path file):cn_(cn),file_(std::move(file)) {
    draft_.phase=Phase::Playing;
    draft_.board=makeRandomBoard();
    for(int i=0;i<4;++i) buttons_[i]=control({750.f+(i%2)*298,344.f+(i/2)*95,261,57},"");
    const char* labels[]={cn?"清空":"CLEAR",cn?"保存局面":"SAVE",cn?"载入局面":"LOAD",cn?"返回":"BACK",cn?"开始试走":"PLAY"};
    for(int i=0;i<3;++i) buttons_[4+i]=control({746.f+196*i,579,176,55},labels[i]);
    buttons_[7]=control({102,775,202,58},labels[3]);
    buttons_[8]=control({1010,766,292,65},labels[4]);
    for(int i:{1,2,5,8}) buttons_[i].angle=1.3f;
    buttons_[8].selected=true;
}
Editor::Action Editor::update(const Layout& l,float dt) {
    const auto& input=MouseInput::left();
    bool hover=false;
    const Rectangle grid{left,top,step*5,step*5};
    auto cursor=l.toDesign(GetMousePosition());
    hover=CheckCollisionPointRec(cursor,grid);
    if(input.press) {
        auto p=l.toDesign(*input.press);
        message_="";
        if (CheckCollisionPointRec(p,grid)) {
            int x=int(p.x-left)/step,y=int(p.y-top)/step;
            auto& b=draft_.board;
            int old=b.at(x,y);
            Pos source{};
            if(findPiece(b,colorOf(brush_),numberOf(brush_),source)) b.set(source.x,source.y,0);
            b.set(x,y,old==brush_?0:brush_);
            cue(Cue::Drop);
        }
    }
    for(int i=0;i<12;++i) {
        Rectangle cell{748.f+(i%6)*96,150.f+(i/6)*84,83,76};
        hover|=CheckCollisionPointRec(cursor,cell);
        if(input.press && CheckCollisionPointRec(l.toDesign(*input.press),cell)) {
            brush_=(i<6?1:-1)*(1+i%6);
            cue(Cue::Select);
        }
    }
    for(int i=0;i<9;++i) {
        auto& b=buttons_[i];
        bool pressed=b.update(l,dt);
        hover|=b.hovered;
        if (!pressed) continue;
        auto flip=[](Color c){return c==Color::Red?Color::Blue:Color::Red;};
        if (i==0) draft_.turn=flip(draft_.turn);
        if (i==1) draft_.humanColor=flip(draft_.humanColor);
        if (i==2) draft_.dice=(draft_.dice+1)%7;
        if (i==3) draft_.level=AiLevel((int(draft_.level)+1)%3);
        if (i==4) draft_.board.clear();
        if (i==7) return Back;
        if (i==6) {
            auto slot=readSlot(file_);
            if(slot.status==SlotStatus::Valid) draft_=slot.game;
            else message_=cn_?"没有可用局面":"NO SAVED POSITION";
        }
        if (i==5 || i==8) {
            if (!isValidPosition(draft_.board) || winner(draft_.board)!=-1) {
                message_=cn_?"双方须有棋子且未到终点":"BOTH SIDES MUST BE ACTIVE";
                continue;
            }
            if(i==8) return Start;
            bool ok=writeSlot(file_,draft_);
            message_=ok?(cn_?"保存成功":"SAVED"):(cn_?"保存失败":"SAVE FAILED");
        }
    }
    SetMouseCursor(hover?MOUSE_CURSOR_POINTING_HAND:MOUSE_CURSOR_DEFAULT);
    return Stay;
}
void Editor::draw(const Layout& base,const Resources& r,const PageTransition& transition) const {
    drawPosterField(base);
    const auto boardLayout=transition.stage(base);
    surface(boardLayout,r,draft_.board,"EDIT",cn_?"局面编辑":"POSITION");
    auto l=transition.stage(base,0);
    panel(l);
    banner(l,r,"PIECES",710,53,145);
    auto cursor=base.toDesign(GetMousePosition());
    if(!transition.active() && CheckCollisionPointRec(cursor,{left,top,step*5,step*5})) {
        int x=int(cursor.x-left)/step,y=int(cursor.y-top)/step;
        DrawRectangleLinesEx(base.rect(left+x*step,top+y*step,step-2,step-2),base.size(6),Cyan);
    }
    text(l,r.font(),cn_?"选编号后点格放置，再点同号移除":"PICK A NUMBER, PLACE IT, REPEAT TO REMOVE",750,104,23);
    l=transition.stage(base,1);
    for(int i=0;i<12;++i) {
        float x=789+(i%6)*96,y=188+(i/6)*84;
        int piece=(i<6?1:-1)*(1+i%6);
        bool hovered=!transition.active() && CheckCollisionPointRec(cursor,{x-41,y-38,83,76});
        if(brush_==piece || hovered) {
            DrawRectanglePro(l.rect(x-46,y-32,83,79),{},-9,brush_==piece?Cyan:TextSecondary);
            DrawTriangle(l.position(x-49,y-42),l.position(x-46,y-15),l.position(x-19,y-37),AccentHover);
        }
        token(l,r,piece,x,y,hovered?70:63);
    }
    banner(transition.stage(base,3),r,"POSITION",715,521,177);
    const char* level=draft_.level==AiLevel::Hard?(cn_?"困难":"HARD"):
        draft_.level==AiLevel::Easy?(cn_?"简单":"EASY"):(cn_?"普通":"NORMAL");
    for(int i=0;i<9;++i) {
        auto b=buttons_[i];
        if(i==0) b.text=draft_.turn==Color::Red?(cn_?"红方行动":"RED TURN"):(cn_?"蓝方行动":"BLUE TURN");
        if(i==1) b.text=draft_.humanColor==Color::Red?(cn_?"玩家执红":"PLAY RED"):(cn_?"玩家执蓝":"PLAY BLUE");
        if(i==2) b.text=draft_.dice?TextFormat(cn_?"骰子%d":"DIE %d",draft_.dice):(cn_?"随机骰子":"RANDOM");
        if(i==3) b.text=level;
        b.draw(transition.stage(base,i<4?2:i<7?3:4),r);
    }
    text(transition.stage(base,3),r.font(),message_,748,667,26,Cyan);
    l=transition.stage(base,4);
    DrawRectanglePro(l.rect(376,794,387,49),{},-2,Panel);
    text(l,r.font(),cn_?"试走不影响正式对局":"PRACTICE ONLY",406,795,24,TextSecondary);
}
}
