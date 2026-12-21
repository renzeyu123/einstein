#include "ui/game_menu.hpp"
#include "ui/menu.hpp"
#include <cmath>

namespace einstein::ui {

namespace {
void miniature(const Layout& l,const Resources& r,const Board& board,float x,float y,float step,int chosen=0) {
    using namespace theme;
    for (int row=0;row<5;++row) for (int col=0;col<5;++col) {
        int piece=board.at(col,row);
        float px=x+col*step,py=y+row*step;
        DrawRectangleRec(l.rect(px,py,step-1,step-1),(row+col)%2?Panel: ::Color{65,65,68,255});
        if (!piece) continue;
        bool focus=chosen && piece==chosen;
        if (focus) DrawRectangleRec(l.rect(px,py,step-1,step-1),Cyan);
        float inset=focus?5:1;
        DrawRectangleRec(l.rect(px+inset,py+inset,step-2*inset,step-2*inset),piece>0?PieceRed:PieceBlue);
        auto s=TextFormat("%d",numberOf(piece));
        float size=l.size(step*.89f);
        auto dim=MeasureTextEx(r.digits(),s,size,0);
        DrawTextPro(r.digits(),s,l.position(px+step*.5f,py+step*.5f),{dim.x/2,dim.y/2},0,size,0,TextPrimary);
    }
}
void exampleBoard(const Layout& l,const Resources& r,bool cn) {
    using namespace theme;
    Board board;
    board.set(0,0,1); board.set(1,1,3); board.set(2,1,5);
    board.set(2,2,-2); board.set(4,3,-4);
    miniature(l,r,board,166,209,99,3);
    auto point=[&](int x,int y){return l.position(215+99*x,258+99*y);};
    for (int i=0;i<3;++i) {
        auto p=point(i==0?1:2,i==1?1:2);
        p.x+=l.size(26); p.y-=l.size(26);
        auto color=i==1?::Color{255,137,37,255}: ::Color{37,244,171,255};
        DrawCircleV(p,l.size(16),Panel);
        if (!i) DrawCircleV(p,l.size(10),color);
        else for(int sign:{-1,1}) DrawLineEx({p.x-l.size(8),p.y-l.size(8*sign)},
            {p.x+l.size(8),p.y+l.size(8*sign)},l.size(5),color);
    }

    DrawTextPro(r.latin(),"04   /   PICK  3  OR  5",l.position(767,219),{},-3,l.size(54),l.size(1),TextPrimary);
    const char* lines[]={"红方只剩 1、3、5，掷出 4。","没有 4 号，可选 3 或 5。","选中 3 号后，有三个落点。","向下走入空格。","向右吃己方 5 号。","右下吃蓝方 2 号。"};
    const char* en[]={"Red has 1, 3 and 5. The roll is 4.","No 4 left. Choose 3 or 5.","Piece 3 has three moves.","Down to an empty square.","Right to take your own 5.","Down-right to take blue 2."};
    for (int i=0;i<6;++i) {
        float y=i<2?307+i*43:445+(i-2)*63;
        DrawTextEx(r.font(),cn?lines[i]:en[i],l.position(766,y),l.size(29),1,
            i==4?::Color{255,137,37,255}:i>2?::Color{37,244,171,255}:TextPrimary);
    }
}
}

GameMenu::GameMenu(bool cn, std::filesystem::path folder)
    : cn_(cn), folder_(std::move(folder)) {
    const char* labels[] = {cn?"继续游戏":"RESUME", cn?"保存游戏":"SAVE",
        cn?"读取存档":"LOAD", cn?"操作说明":"HOW TO PLAY", cn?"返回菜单":"MAIN MENU"};
    for (int i=0; i<5; ++i) pause_[i] = {menuItemBounds(i), labels[i]};
    pause_[0].selected = true;
    for (int i=0; i<3; ++i) {
        actions_[i].bounds = {1020, 241.0f+166*i, 230, 62};
        actions_[i].hoverOffset = 9;
    }
    back_ = {{130,764,232,58}, cn?"返回":"BACK"};
    confirm_ = {{970,764,275,58}, cn?"确定":"CONFIRM"};
    confirm_.selected = true;
    example_={{969,764,278,58},cn?"走棋示例":"EXAMPLE"};
    example_.selected=true;
}

std::filesystem::path GameMenu::path(int i) const {
    return folder_ / ("slot-" + std::to_string(i+1) + ".ewn");
}

void GameMenu::open(Screen page, Screen origin) {
    page_ = page;
    diagram_=false;
    example_.text=cn_?"走棋示例":"EXAMPLE";
    origin_ = origin;
    pending_ = -1;
    message_ = "";
    if (page == Screen::SaveGame || page == Screen::LoadGame) {
        for (int i=0; i<3; ++i) {
            slots_[i] = readSlot(path(i));
            actions_[i].text = page == Screen::SaveGame ? (cn_?"保存":"SAVE") : (cn_?"读取":"LOAD");
        }
    }
}

Screen GameMenu::select(int i, BoardView& board, bool confirmed) {
    pending_ = -1;
    slots_[i] = readSlot(path(i));
    const Slot& slot = slots_[i];
    if (page_ == Screen::SaveGame) {
        if (!confirmed && slot.status != SlotStatus::Empty) {
            pending_ = i;
            message_ = cn_?"覆盖这个存档?":"Overwrite this save?";
        } else if (writeSlot(path(i),board.state())) {
            slots_[i] = readSlot(path(i));
            if (origin_==Screen::ExitConfirm || origin_==Screen::ReplaceConfirm)
                return Screen::LeaveConfirmed;
            message_ = cn_?"保存成功":"Game saved";
        } else message_ = cn_?"保存失败，请检查目录权限":"Save failed. Check permissions.";
    } else if (slot.status == SlotStatus::Empty) {
        message_ = cn_?"该位置没有存档":"No save in this slot";
    } else if (slot.status == SlotStatus::Invalid) {
        message_ = cn_?"无法读取，当前对局保留":"Load failed. Current game kept.";
    } else if (board.active() && !confirmed) {
        pending_ = i;
        message_ = cn_?"读取并替换当前对局?":"Replace current game?";
    } else {
        board.restore(slot.game);
        return Screen::Playing;
    }
    return page_;
}

Screen GameMenu::update(const Layout& layout, float dt, BoardView& board) {
    bool hover = false;
    auto clicked = [&](Button& button) {
        bool hit = button.update(layout,dt);
        hover |= button.hovered;
        return hit;
    };
    Screen next = page_;
    if (page_ == Screen::Paused) {
        constexpr Screen pages[] = {Screen::Playing, Screen::SaveGame, Screen::LoadGame,
                                    Screen::Help, Screen::MainMenu};
        for (int i=0; i<5; ++i)
            if (clicked(pause_[i])) next = pages[i];
    } else if (clicked(back_)) {
        if (pending_ >= 0) {
            pending_ = -1;
            message_ = "";
        } else next = origin_;
    } else if (pending_ >= 0) {
        if (clicked(confirm_)) next = select(pending_,board,true);
    } else if (page_ == Screen::Help) {
        if (clicked(example_)) {
            diagram_=!diagram_;
            example_.text=diagram_?(cn_?"操作说明":"RULES"):(cn_?"走棋示例":"EXAMPLE");
        }
    } else {
        for (int i=0; i<3; ++i)
            if (clicked(actions_[i])) next = select(i,board,false);
    }
    SetMouseCursor(hover ? MOUSE_CURSOR_POINTING_HAND : MOUSE_CURSOR_DEFAULT);
    return next;
}

void GameMenu::draw(const Layout& layout, const Resources& resources, const PageTransition& transition) const {
    Layout l=transition.stage(layout);
    using namespace theme;
    auto label = [&](const char* str,float x,float y,float size,::Color ink=TextPrimary) {
        if (resources.lettering(str,l.position(x,y),l.size(size),l.size(500),-2)) return;
        DrawTextEx(resources.font(),str,l.position(x,y),l.size(size),l.size(1),ink);
    };
    if (page_ == Screen::Paused) {
        drawMenuBackground(layout,resources);
        DrawRectanglePro(l.rect(65,162,445,88),{},-6,Panel);
        DrawTextPro(resources.latin(),"TIME OUT",l.position(98,146),{},-6,l.size(92),l.size(2),TextPrimary);
        for (int i=0;i<5;++i) pause_[i].draw(transition.stage(layout,i),resources);
        label(cn_?"已暂停":"PAUSED",122,681,34,AccentHover);
        return;
    }
    const bool help = page_ == Screen::Help;
    const bool save = page_ == Screen::SaveGame;
    const char* title = help ? (cn_?"操作说明":"HOW TO PLAY") :
        save ? (cn_?"保存游戏":"SAVE GAME") : (cn_?"读取存档":"LOAD GAME");
    DrawTriangle(layout.position(860,0), layout.position(1440,196), layout.position(1440,0),Accent);
    for(int i=0;i<12;++i)
        DrawRectanglePro(layout.rect(960+46*i,-65,20,165),{},-22,i%3?Panel:TextPrimary);
    DrawTextPro(resources.latin(),help?(diagram_?"02 / 02":"01 / 02"):"SLOT  /  03",
                l.position(1090,88),{},7,l.size(56),l.size(2),TextPrimary);
    DrawRectanglePro(l.rect(44,75,16,720),{},-2,Accent);
    label(title,120,46,76);
    DrawTextEx(resources.latin(),help?"RULES  /  05 x 05":save?"ARCHIVE  /  SAVE":"ARCHIVE  /  LOAD",
               l.position(126,137),l.size(27),l.size(2),AccentHover);
    if (help && diagram_) {
        exampleBoard(l,resources,cn_);
    } else if (help) {
        const char* topics[] = {"布阵","掷骰","选子","走棋","吃子","胜负","存档"};
        const char* english[] = {"SETUP","ROLL","PICK","MOVE","TAKE","WIN","SAVE"};
        const char* lines[] = {
            "红方先手。手动布阵时，依次点击两枚己方棋子交换位置。",
            "每回合点击掷骰一次。暂停或读档后，已掷出的点数不变。",
            "优先走同号棋子。缺号时，可选比它小或大的最近编号。",
            "点击金色棋子，再点标记。红方向右、下或右下走一格，蓝方相反。",
            "绿叉吃敌方，橙叉吃己方。再次点击原棋子取消选择。",
            "到达对角终点或吃光对方棋子即可获胜。红方目标 (5,5)，蓝方 (1,1)。",
            "在你的回合点击暂停游戏，选择保存或读取。返回菜单可继续对局。"
        };
        const char* en[] = {
            "Red starts. In manual setup, click two of your pieces to swap them.",
            "Roll once per turn. Pausing and loading preserve the roll.",
            "Use the matching piece, or the closest lower or higher number.",
            "Click a piece and a target. Red moves right, down or both. Blue reverses.",
            "Landing on any piece removes it, even your own. Click the source to cancel.",
            "Reach the opposite corner or capture all opposing pieces.",
            "Pause on your turn to save or load. Resume from the main menu."
        };
        for (int i=0; i<7; ++i) {
            l=transition.stage(layout,i);
            const float y = 210 + i*74;
            DrawRectangleRec(l.rect(120,y-12,1200,2),BackgroundLight);
            const float shift=std::abs(layout.offsetX-l.offsetX);
            if (shift>0) {
                const float width=std::min(shift,l.size(240));
                const auto end=l.position(1320,y-12);
                DrawTriangle(end,{end.x-width,end.y},{end.x-width,end.y+l.size(8)},AccentHover);
            }
            DrawTextEx(resources.digits(),TextFormat("%02d",i+1),l.position(126,y-6),l.size(46),l.size(1),AccentHover);
            label(cn_?topics[i]:english[i],186,y,35);
            label(cn_?lines[i]:en[i],348,y+3,cn_?25:23);
        }
    } else {
        for (int i=0; i<3; ++i) {
            l=transition.stage(layout,i);
            const auto& slot = slots_[i];
            const float y = 200 + 166*i;
            const float gap=std::max(0.f,l.offsetX-layout.offsetX);
            if (gap>0) {
                const auto end=l.position(120,y+144);
                DrawTriangle(end,{end.x,end.y-l.size(144)},
                             {end.x-std::min(gap,l.size(65)),end.y+l.size(8)},Accent);
            }
            DrawRectangleRec(l.rect(120,y,1190,144),BackgroundLight);
            DrawRectangleRec(l.rect(120,y,8,144),pending_==i?TextPrimary:Accent);
            DrawTextPro(resources.digits(),TextFormat("%02d",i+1),l.position(157,y+28),
                        {0,0},-5,l.size(92),l.size(1),TextPrimary);
            if (slot.status == SlotStatus::Valid) {
                const auto& g = slot.game;
                miniature(l,resources,g.board,287,y+9,25);
                label(slot.date.c_str(),460,y+14,26,TextSecondary);
                const char* side = g.humanColor==Color::Red ? (cn_?"执红":"RED") : (cn_?"执蓝":"BLUE");
                const char* level = g.level==AiLevel::Hard ? (cn_?"困难":"HARD") :
                    g.level==AiLevel::Easy ? (cn_?"简单":"EASY") : (cn_?"普通":"NORMAL");
                label(TextFormat("%s   /   AI  %s",side,level),460,y+50,32);
                const char* turn = g.turn==g.humanColor ? (cn_?"你的回合":"YOUR TURN") : (cn_?"计算机回合":"AI TURN");
                label(TextFormat("%s    %s  %s",turn,cn_?"骰子":"DIE",
                    g.dice ? std::to_string(g.dice).c_str() : "-"),460,y+99,23,TextSecondary);
            } else {
                label(slot.status==SlotStatus::Empty ? (cn_?"空存档":"EMPTY") :
                      (cn_?"存档不可用":"UNAVAILABLE"),298,y+48,36,TextSecondary);
            }
            if (pending_<0) actions_[i].draw(l,resources);
            else if (pending_==i) label(cn_?"已选择":"SELECTED",1040,y+47,34,AccentHover);
        }
        label(message_,415,775,28);
        if (pending_>=0) confirm_.draw(l,resources);
    }
    if (help) example_.draw(l,resources);
    back_.draw(transition.stage(layout),resources);
}
} // namespace einstein::ui
