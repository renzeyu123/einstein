#include "ui/preferences.hpp"
#include "ui/board_view.hpp"
#include "ui/study.hpp"
#include "core/rules.hpp"
#include "ui/poster.hpp"
#include <cmath>

namespace einstein::ui {
namespace {
constexpr ::Color choiceColor{255,188,0,255};

bool same(Pos p, int x, int y) { return p.x == x && p.y == y; }
} // namespace

BoardView::BoardView(const Resources& resources) : cn_(resources.hasChinese()) {
    action_ = {{890, 569, 330, 64}, ""};
    action_.selected = true;
    replay_ = {{890,427,345,60},cn_?"再来一局":"PLAY AGAIN"};
    replay_.selected=true;
    inspect_ = {{890,540,345,60},cn_?"查看终局":"VIEW BOARD"};
    back_ = {{890, 684, 330, 64}, cn_ ? "返回菜单" : "MENU"};
}

void BoardView::begin(const NewGameConfig& config) {
    practice_.reset();
    controller_.begin(config.side,config.difficulty,config.formation==FormationMode::Manual);
    resetView();
}

void BoardView::restore(const GameState& saved) {
    practice_.reset();
    controller_.restore(saved);
    resetView();
}

void BoardView::practiceFrom(const GameState& saved) {
    practice_=saved;
    controller_.restore(saved);
    resetView();
}

void BoardView::resetView() {
    const auto& saved=state();
    formation_=saved.phase==Phase::Layout ? FormationMode::Manual : FormationMode::Random;
    resultOpen_=saved.phase==Phase::Over;
    replay_.pressed=inspect_.pressed=false;
    scene_.reset();
    rollProgress_=1;
    hover_ = {-1,-1};
    selected_ = {-1,-1};
    lastMove_=saved.history.empty()?std::string{}:describeMove(saved.history.back());
    hint_ = "";
    back_.pressed = action_.pressed = false;
    back_.enabled = true;
    back_.text = resultOpen_ ? (cn_ ? "返回菜单" : "MENU")
                 : state().phase == Phase::Layout ? (cn_ ? "返回设置" : "BACK")
                                              : (cn_ ? "暂停游戏" : "PAUSE");
    if (practice_) back_.text=cn_?"返回编辑":"EDITOR";
    action_.text = state().phase == Phase::Layout ? (cn_ ? "确认布阵" : "CONFIRM")
                                                : (cn_ ? "掷骰" : "ROLL");
}

void BoardView::showMove(const PlayedMove& played) {
    const auto& m=played.move;
    lastMove_=describeMove(played);
    scene_.animate(m,played.captured);
    selected_ = {-1,-1};
    hint_ = "";
    if (!active()) {
        resultOpen_=true;
        back_.text = practice_ ? (cn_?"返回编辑":"EDITOR") : (cn_?"返回菜单":"MENU");
        back_.enabled = true;
    }
}

void BoardView::clickSquare(Pos p) {
    if (!inBoard(p.x,p.y)) {
        hint_=cn_?"落点超出棋盘范围":"Choose a square on the board";
        return;
    }
    const int piece = state().board.at(p.x,p.y);
    const bool own = colorOf(piece) == state().humanColor;
    hint_ = "";
    if (state().phase == Phase::Layout) {
        if (!own) {
            hint_ = cn_ ? "只能交换己方棋子" : "Select your own pieces";
            return;
        }
        if (selected_.x < 0) { selected_ = p; cue(Cue::Select); }
        else {
            if (controller_.swapPieces(selected_,p)) cue(Cue::Drop);
            selected_ = {-1,-1};
        }
        return;
    }

    // 先检测合法落点，避免把吃己子误判成重新选子。
    if (selected_.x >= 0) {
        if (same(selected_,p.x,p.y)) { selected_ = {-1,-1}; return; }
        Move m{selected_.x,selected_.y,p.x,p.y};
        if (auto played=controller_.playHuman(m)) { showMove(*played); return; }
    }
    for (const auto& m : controller_.moves()) {
        if (same(p,m.x0,m.y0)) { selected_ = p; cue(Cue::Select); return; }
    }
    if (selected_.x<0) {
        if (!piece) hint_=cn_?"这是空格，请先选棋子":"Empty square. Pick a piece first";
        else if (!own) hint_=cn_?"不能选择对方棋子":"Select your own piece";
        else hint_=cn_?"编号不符，请选金色棋子":"Pick a highlighted number";
        return;
    }
    const int dx=p.x-selected_.x, dy=p.y-selected_.y;
    if (std::abs(dx)>1 || std::abs(dy)>1)
        hint_=cn_?"每次只能走一格":"Move just one square";
    else if (state().turn==Color::Red)
        hint_=cn_?"红方只能向右、下或右下走":"Red moves right, down or both";
    else hint_=cn_?"蓝方只能向左、上或左上走":"Blue moves left, up or both";
}

void BoardView::rollDie() {
    if (controller_.roll(GetRandomValue(1,6))) {
        rollProgress_=preferences().motion ? 0 : 1;
        cue(Cue::Roll);
    }
}

void BoardView::updateComputer() {
    if (!state().dice) rollDie();
    if (controller_.startComputer()) showMoveAt_=GetTime()+.95;
    if (rollProgress_<1 || GetTime() < showMoveAt_) return;
    if (auto played=controller_.pollComputer()) showMove(*played);
}

const char* BoardView::winReason() const {
    const auto side=state().winner==kRed ? Color::Red : Color::Blue;
    if (onGoal(state().board,side))
        return cn_?"到达对角终点":"Reached the opposite corner";
    return cn_?"吃光对方棋子":"Captured all opposing pieces";
}

void BoardView::drawResult(const Layout& layout,const Resources& resources,const PageTransition& transition) const {
    const auto l=transition.stage(layout);
    using namespace theme;
    const bool won=state().winner==static_cast<int>(state().humanColor);
    auto text=[&](const char* str,float y,float size,::Color color) {
        if (resources.lettering(str,l.position(890,y),l.size(size*1.14f),l.size(450),-3)) return;
        DrawTextEx(resources.font(),str,l.position(890,y),l.size(size),l.size(1),color);
    };
    DrawRectangleRec(l.rect(850,65,530,745),Panel);
    DrawRectanglePro(l.rect(838,96,550,94),{0,0},-3,won?Accent:BackgroundLight);
    // 胜利从棋盘外缘向上喷出纸片，落败则沿画面斜向下切。
    const float t=transition.effect()==PageTransition::Effect::Result?transition.progress():1.f;
    if (t<1) for (int i=0;i<36;++i) {
        float x=50+float(i*137%730);
        float y=won?820-(1600+float(i%7)*96)*t+1450*t*t:1100*t-320+float(i%9)*37;
        x+=won?std::sin(i*3.f)*t*165:-270*t;
        auto color=won?(i%3==0?choiceColor:i%3==1?AccentHover:TextPrimary):TextDisabled;
        DrawRectanglePro(layout.rect(x,y,won?11:4,won?27:160),{},won?i*31+t*480:18,Fade(color,1-t*t*t));
    }
    for(int i=0;i<8;++i)
        DrawRectanglePro(l.rect(1270+14*i,80,8,88),{},won?19:-17,i%2?TextPrimary:Panel);
    DrawTextPro(resources.latin(),won?"VICTORY!":"DEFEAT",l.position(875,95),{},-4,
                l.size(87+10*std::sin(t*PI)),l.size(3),won?TextPrimary:AccentHover);
    text(state().winner==kRed ? (cn_?"红方获胜":"RED WINS") : (cn_?"蓝方获胜":"BLUE WINS"),216,53,TextPrimary);
    text(winReason(),292,28,choiceColor);
    text(lastMove_.c_str(),352,21,TextSecondary);
    replay_.draw(transition.stage(layout,0),resources);
    inspect_.draw(transition.stage(layout,1),resources);
    back_.draw(transition.stage(layout,2),resources);
}

Screen BoardView::update(const Layout& layout, float dt) {
    rollProgress_=!preferences().motion ? 1 : std::min(1.f,rollProgress_+dt/.68f);
    if (resultOpen_ && !scene_.moving()) {
        back_.enabled=true;
        if (replay_.update(layout,dt)) {
            if (practice_) { controller_.restore(*practice_); resetView(); return Screen::Playing; }
            auto side=state().humanColor==Color::Red ? FirstMoveChoice::HumanRed : FirstMoveChoice::HumanBlue;
            begin({side,state().level,formation_});
            return active()?Screen::Playing:Screen::Formation;
        }
        if (inspect_.update(layout,dt)) {
            resultOpen_=false;
            back_.text=cn_?"返回结算":"RESULTS";
        }
        if (back_.update(layout,dt)) return Screen::MainMenu;
        SetMouseCursor(replay_.hovered || inspect_.hovered || back_.hovered ?
                       MOUSE_CURSOR_POINTING_HAND : MOUSE_CURSOR_DEFAULT);
        return Screen::Playing;
    }
    const bool forming = state().phase == Phase::Layout;
    const bool thinking = controller_.computerTurn();
    const bool boardInput = forming || (active() && !thinking && rollProgress_>=1 && state().dice != 0);
    const bool cameraInput = scene_.update(layout,dt,selected_,boardInput?&controller_:nullptr);
    if (auto from=scene_.dragSource()) {
        selected_=*from;
        if (auto drop=scene_.drop()) clickSquare(*drop);
    }
    hover_ = {-1,-1};
    back_.enabled = !thinking && !(resultOpen_ && scene_.moving());
    if (back_.update(layout,dt)) {
        if (forming) return Screen::NewGame;
        if (state().phase==Phase::Over) {
            resultOpen_=true;
            back_.text=practice_ ? (cn_?"返回编辑":"EDITOR") : (cn_?"返回菜单":"MENU");
            return Screen::Playing;
        }
        return Screen::Paused;
    }
    const auto tap = scene_.tap();
    const Vector2 pointer = scene_.pointer();
    const Pos p = boardInput && !cameraInput ? scene_.pick(layout,controller_,pointer,selected_) : Pos{-1,-1};
    const bool showAction = forming || (active() && !thinking && !state().dice);
    if (showAction && action_.update(layout,dt)) {
        hint_ = "";
        if (forming) {
            selected_ = {-1,-1};
            if (!controller_.confirmLayout()) return Screen::Formation;
            back_.text = cn_ ? "暂停游戏" : "PAUSE";
            action_.text = cn_ ? "掷骰" : "ROLL";
        } else {
            // 玩家已点击掷骰时，立即收尾上一步落子，不再等动画结束。
            scene_.finishMove();
            rollDie();
        }
    }
    if (boardInput && tap && scene_.faceUp() && !cameraInput)
        clickSquare(p);
    if (thinking && !scene_.moving()) updateComputer();
    if (boardInput) hover_ = p;
    const bool hover = cameraInput || back_.hovered || (showAction && action_.hovered) ||
                       (boardInput && inBoard(p.x,p.y));
    SetMouseCursor(hover ? MOUSE_CURSOR_POINTING_HAND : MOUSE_CURSOR_DEFAULT);
    return state().phase == Phase::Layout ? Screen::Formation : Screen::Playing;
}

void BoardView::draw(const Layout& l, const Resources& resources,const PageTransition& transition) const {
    using namespace theme;
    const bool forming = state().phase == Phase::Layout;
    const bool human = state().turn == state().humanColor;
    auto label = [&](const char* str, float x,float y,float size,::Color ink=TextPrimary) {
        if (resources.lettering(str,l.position(x,y),l.size(size*1.15f),l.size(450),-3)) return;
        DrawTextEx(resources.font(),str,l.position(x,y),l.size(size),l.size(1),ink);
    };
    // 漫画斜切底色、网点和对局信息栏。
    DrawTriangle(l.position(0,245),l.position(0,780),l.position(836,25),Accent);
    DrawTriangle(l.position(0,812),l.position(812,448),l.position(812,246),Accent);
    for (int row=0;row<12;++row) for(int col=0;col<24;++col)
        DrawCircleV(l.position(14+col*15,294+row*15),l.size((12-row)*.34f),AccentPressed);
    DrawRectangleRec(l.rect(850,65,530,745),Panel);
    if (!resultOpen_ || scene_.moving())
        DrawRectanglePro(l.rect(850,85,537,81),{0,0},-3,Accent);
    scene_.draw(l,resources,controller_,selected_,hover_,rollProgress_<1);
    DrawTextEx(resources.latin(),practice_?"POSITION LAB   /   TEST":"EINSTEIN   /   05 x 05",l.position(52,19),l.size(36),l.size(2),TextPrimary);
    label(cn_?"拖棋走子  /  拖空格旋转  /  滚轮缩放":"DRAG PIECE  /  RIGHT DRAG TO ROTATE",495,30,19,TextSecondary);
    if (resultOpen_ && !scene_.moving()) {
        drawResult(l,resources,transition);
        return;
    }
    const char* level = state().level==AiLevel::Hard ? (cn_?"困难":"HARD") :
                        state().level==AiLevel::Easy ? (cn_?"简单":"EASY") : (cn_?"普通":"NORMAL");
    DrawTextPro(resources.latin(),"SFNL AI   /",l.position(890,99),{0,0},-3,l.size(48),l.size(2),TextPrimary);
    label(level,1080,91,39);

    const char* side = state().humanColor==Color::Red ? (cn_?"玩家红方   AI 蓝方":"YOU RED / AI BLUE")
                                                     : (cn_?"玩家蓝方   AI 红方":"YOU BLUE / AI RED");
    label(side,890,190,33);
    label(cn_?"红方先手":"RED MOVES FIRST",890,242,23,TextSecondary);
    if (forming) {
        label(cn_?"手动布阵":"FORMATION",890,316,52);
        label(cn_?"点击两枚己方棋子交换位置":"Pick two pieces to swap",890,405,28);
    } else if (!active() && !scene_.moving()) {
        label(winReason(),890,399,27,choiceColor);
        label(state().winner==kRed ? (cn_?"红方获胜":"RED WINS") : (cn_?"蓝方获胜":"BLUE WINS"),890,316,54);
    } else if (active()) {
        label(human ? (cn_?"你的回合":"YOUR TURN") : (cn_?"计算机回合":"AI TURN"),890,300,52);
        if (!human && state().dice) {
            label(cn_?"思考中":"THINKING",890,571,31,TextSecondary);
            for (int i=0;i<5;++i) {
                const float beat=preferences().motion?.5f+.5f*std::sin(GetTime()*9-i*.85f):.45f;
                const float height=10+30*beat;
                DrawRectanglePro(l.rect(1080+20*i,591,12,height),{0,l.size(height/2)},9,
                                 beat>.65f ? AccentHover : TextPrimary);
            }
        }
        if (state().dice && rollProgress_>=1) {
            std::string info = cn_?"可选  ":"MOVE  ";
            for (int n: controller_.numbers()) info += std::to_string(n)+"  ";
            const int die=state().dice;
            label(TextFormat("%s  %d    /    %s",cn_?"骰子":"DIE",die,info.c_str()),978,394,30);
        }
    }
    if (rollProgress_>=1) label(lastMove_.c_str(),890,467,22,TextSecondary);
    if (active() && state().dice) drawTurnDie(l,state().dice,rollProgress_);
    if (!scene_.faceUp())
        label(cn_?"拖动棋盘或点击重置视角":"Drag the board or click RESET",890,514,24,choiceColor);
    else label(hint_,890,514,24,choiceColor);
    if (scene_.faceUp() && !forming && active() && human && state().dice && rollProgress_>=1) {
        label(selected_.x<0 ? (cn_?"点击金色高亮棋子":"Select a gold piece")
                            : (cn_?"再次点击取消选择":"Click again to cancel"),890,571,27,choiceColor);
        if (selected_.x>=0)
            label(cn_?"圆点走棋  绿叉吃敌  橙叉吃己":"DOT MOVE   X TAKE   ORANGE OWN",890,616,24,TextSecondary);
    }
    if (forming || (active() && human && !state().dice)) action_.draw(l,resources);
    back_.draw(l,resources);
}
} // namespace einstein::ui
