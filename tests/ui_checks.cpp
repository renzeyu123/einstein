#include "ui/board_view.hpp"
#include "ui/paradox_view.hpp"
#include "ui/mouse.hpp"
#include "ui/preferences.hpp"
#include "ui/study.hpp"
#include "ui/game_menu.hpp"
#include "ui/menu.hpp"
#include "ui/intro.hpp"
#include "rlgl.h"
#include "ui/transition.hpp"
#include "raymath.h"
#include <cmath>
#include <iostream>
#include <fstream>

struct GLFWwindow;
using Click=void(*)(GLFWwindow*,int,int,int);
using Motion=void(*)(GLFWwindow*,double,double);
extern "C" GLFWwindow* glfwGetCurrentContext();
extern "C" Click glfwSetMouseButtonCallback(GLFWwindow*,Click);
extern "C" Motion glfwSetCursorPosCallback(GLFWwindow*,Motion);

#define REQUIRE(x) do { if (!(x)) { std::cerr << __LINE__ << " failed " #x "\n"; return 1; } } while(false)

static int check() {
    using namespace einstein;
    using namespace einstein::ui;
    Layout l;
    l.update();
    PageTransition animation;
    REQUIRE(!animation.active());
    animation.start(Screen::MainMenu,Screen::NewGame);
    REQUIRE(animation.dropping() && animation.dropPosition()==0);
    animation.advance(.8f);
    REQUIRE(std::abs(animation.dropPosition()-.5f)<.001f && animation.blocksInput());
    animation.advance(.81f);
    REQUIRE(!animation.active() && animation.dropPosition()==1);
    animation.start(Screen::NewGame,Screen::MainMenu);
    REQUIRE(animation.dropPosition()==1);
    animation.advance(1.26f);
    REQUIRE(!animation.active() && animation.dropPosition()==0);
    animation.start(Screen::Formation,Screen::Playing);
    REQUIRE(!animation.active());
    using Effect=PageTransition::Effect;
    struct Route { Screen from,to; Effect effect; };
    constexpr Route routes[]={
        {Screen::NewGame,Screen::Playing,Effect::Roll},
        {Screen::NewGame,Screen::Formation,Effect::Roll},
        {Screen::Playing,Screen::Paused,Effect::Pause},
        {Screen::Paused,Screen::Playing,Effect::Resume},
        {Screen::MainMenu,Screen::Editor,Effect::Study},
        {Screen::MainMenu,Screen::Review,Effect::Study},
        {Screen::Editor,Screen::Practice,Effect::Roll},
        {Screen::Practice,Screen::Review,Effect::Study},
        {Screen::Review,Screen::Practice,Effect::Resume},
        {Screen::MainMenu,Screen::Help,Effect::Rules},
        {Screen::Paused,Screen::SaveGame,Effect::Archive},
        {Screen::MainMenu,Screen::LoadGame,Effect::Archive},
        {Screen::Playing,Screen::ExitConfirm,Effect::Confirm},
        {Screen::NewGame,Screen::ReplaceConfirm,Effect::Confirm},
        {Screen::Playing,Screen::GameOver,Effect::Result},
        {Screen::Help,Screen::MainMenu,Effect::Star}
    };
    for (auto r:routes) {
        animation.start(r.from,r.to);
        REQUIRE(animation.effect()==r.effect && animation.blocksInput());
        animation.advance(.2f);
        if (r.effect==Effect::Study || r.effect==Effect::Archive || r.effect==Effect::Rules || r.effect==Effect::Pause)
            REQUIRE(animation.stage(l,0).offsetX!=animation.stage(l,2).offsetX);
        animation.finish();
        REQUIRE(!animation.blocksInput() && animation.effect()==Effect::None);
        REQUIRE(animation.stage(l,2).offsetX==l.offsetX && animation.stage(l,2).offsetY==l.offsetY);
    }
    MouseInput mouse;
    Resources resources;
    REQUIRE(resources.hasChinese());
    REQUIRE(IsShaderValid(resources.posterInk()));
    REQUIRE(IsTextureValid(resources.dealer()) && IsTextureValid(resources.arm()));
    REQUIRE(resources.digits().texture.id != GetFontDefault().texture.id);
    REQUIRE(resources.latin().texture.id != GetFontDefault().texture.id);
    BeginDrawing();
    const bool hasLettering = resources.lettering("再来一局",{0,0},50,240);
    EndDrawing();
    REQUIRE(hasLettering);
    BoardScene scene;
    GameController game;
    GameState state;
    state.phase=Phase::Playing;
    state.dice=2;
    state.board.set(2,2,2);
    state.board.set(2,4,-4);
    game.restore(state);
    const Pos selected{2,2};
    auto center=[&](int x,int y){return scene.squareCenter(l,{x,y});};
    auto edge=Vector2Subtract(center(3,2),center(2,2));
    auto other=Vector2Subtract(center(2,3),center(2,2));
    REQUIRE(std::abs(Vector2Length(edge)-Vector2Length(other))<.01f);
    REQUIRE(std::abs(Vector2DotProduct(Vector2Normalize(edge),Vector2Normalize(other)))<.0001f);
    auto pivot=center(2,2);
    // 默认镜头下，头盔投影已越过旧圆盘的上缘。
    auto helmet=scene.pick(l,game,{pivot.x,pivot.y-.52f*Vector2Length(edge)},{-1,-1});
    REQUIRE(helmet.x==2 && helmet.y==2);
    int count=0;
    for(int angle=0;angle<360;angle+=15) for(int pitch:{15,20,25,30,40,60,78,90}) {
        scene.setOrientation(QuaternionMultiply(QuaternionFromAxisAngle({0,1,0},angle*DEG2RAD),
                                                QuaternionFromAxisAngle({1,0,0},-pitch*DEG2RAD)));
        REQUIRE(Vector2Distance(center(2,2),pivot)<.01f);
        for (auto m:game.moves()) {
            auto hit=scene.pick(l,game,center(m.x1,m.y1),selected);
            REQUIRE(hit.x==m.x1 && hit.y==m.y1);
            ++count;
        }
    }
    // 正交视角下，绕同一轴只改变朝向，纵向补偿不能跟着俯仰角变化。
    for (int pitch:{15,30,60,90}) {
        scene.setOrientation(QuaternionFromAxisAngle({1,0,0},-pitch*DEG2RAD));
        float expected=Vector2Length(edge)*std::sin(pitch*DEG2RAD)/std::sin(60*DEG2RAD);
        REQUIRE(std::abs(Vector2Distance(center(2,3),pivot)-expected)<.01f);
    }
    scene.setOrientation(QuaternionFromAxisAngle({1,0,0},PI/2));
    REQUIRE(scene.pick(l,game,pivot,selected).x<0);
    scene.reset();
    for (int y=0;y<5;++y) for(int x=0;x<5;++x) {
        auto hit=scene.pick(l,game,center(x,y),{-1,-1});
        REQUIRE(hit.x==x && hit.y==y);
    }

    auto window=glfwGetCurrentContext();
    REQUIRE(window);
    auto click=glfwSetMouseButtonCallback(window,nullptr);
    glfwSetMouseButtonCallback(window,click);
    auto motion=glfwSetCursorPosCallback(window,nullptr);
    glfwSetCursorPosCallback(window,motion);
    REQUIRE(click && motion);
    auto move=[&](Vector2 p){motion(window,p.x,p.y);};
    auto tap=[&](Vector2 p,float offset){
        move(p);click(window,0,1,0);move({p.x+offset,p.y});click(window,0,0,0);
        move(l.position(800,120));mouse.beginFrame();
    };
    // 拖动中原格不能残留红子，棋子实体须与指针同步，松手之前不提交走棋。
    for(int pitch:{25,60,90}) {
        scene.reset();
        scene.setOrientation(QuaternionMultiply(QuaternionFromAxisAngle({0,1,0},36*DEG2RAD),
                                                QuaternionFromAxisAngle({1,0,0},-pitch*DEG2RAD)));
        move(pivot); click(window,0,1,0); mouse.beginFrame();
        scene.update(l,.016f,{-1,-1},&game);
        const auto pointer=Vector2Lerp(center(3,1),center(4,1),.6f);
        move(pointer); mouse.beginFrame();
        scene.update(l,.016f,{-1,-1},&game);
        REQUIRE(scene.dragSource() && !scene.drop() && game.state().history.empty());
        BeginDrawing();
        ClearBackground(theme::Background);
        scene.draw(l,resources,game,selected,{-1,-1});
        rlDrawRenderBatchActive();
        Image image=LoadImageFromScreen();
        EndDrawing();
        auto redPixels=[&](Vector2 p) {
            int red=0;
            for(int y=-20;y<=20;y+=2) for(int x=-20;x<=20;x+=2) {
                auto c=GetImageColor(image,int((p.x+l.size(x))*image.width/l.width),
                                           int((p.y+l.size(y))*image.height/l.height));
                if(c.r>110 && c.g<c.r*.45f && c.b<c.r*.65f) ++red;
            }
            return red;
        };
        const int held=redPixels(pointer), original=redPixels(pivot);
        UnloadImage(image);
        REQUIRE(held>100 && original<10);
        move(center(3,2)); click(window,0,0,0); mouse.beginFrame();
        scene.update(l,.016f,selected,&game);
        REQUIRE(scene.drop() && scene.drop()->x==3 && scene.drop()->y==2);
    }
    scene.reset();
    REQUIRE(IsTextureValid(resources.menuType()));
    REQUIRE(resources.menuType().width == 1120 && resources.menuType().height == 1936);
    MenuReentry wave;
    wave.select(0,0);
    REQUIRE(wave.pose(0,.030).x < -47 && wave.pose(5,.030).x==0);
    REQUIRE(wave.pose(0,.082).x>11);
    const auto before=wave.pose(1,.043);
    wave.select(3,.043);
    REQUIRE(wave.pose(1,.043).x==before.x);
    REQUIRE(std::abs(wave.pose(1,.043).tail-before.tail)<.0001f);
    wave.select(3,.090);
    for (int i=0;i<6;++i) {
        REQUIRE(wave.pose(i,.163).x==0 && wave.pose(i,.163).tail==0);
    }
    MainMenu menu(resources);
    // 骰子落定时，中心黑点两侧必须在窗口中央对称出现白色骰面。
    {
        BoardArt art;
        BeginDrawing();
        drawIntro(l,resources,menu,art,.625f);
        rlDrawRenderBatchActive();
        Image frame=LoadImageFromScreen();
        EndDrawing();
        auto sample=[&](float x) {
            auto p=l.position(x,605);
            return GetImageColor(frame,int(p.x*frame.width/l.width),int(p.y*frame.height/l.height)).g;
        };
        const bool centered=sample(650)>200 && sample(720)<50 && sample(790)>200;
        UnloadImage(frame);
        REQUIRE(centered);
    }
    move(l.position(486,85));
    mouse.beginFrame();
    REQUIRE(menu.update(l,.016f,true)==Screen::MainMenu);
    move(l.position(378,319));
    mouse.beginFrame();
    REQUIRE(menu.update(l,.016f,true)==Screen::MainMenu);
    tap(l.position(378,319),0);
    REQUIRE(menu.update(l,.016f,true)==Screen::LoadGame);
    menu.enter();

    animation.start(Screen::MainMenu,Screen::Paused);
    tap(l.position(230,308),0);
    REQUIRE(MouseInput::left().press && animation.blocksInput());
    mouse.consumeLeftPress();
    animation.finish();
    REQUIRE(menu.update(l,.016f,true)==Screen::MainMenu);
    REQUIRE(!animation.active());
    tap(l.position(455,163),0);
    REQUIRE(menu.update(l,.016f,false,true)==Screen::Formation);
    constexpr Screen destinations[] = {Screen::NewGame, Screen::Playing, Screen::SaveGame,
                                       Screen::LoadGame, Screen::Editor, Screen::Review, Screen::Paradox, Screen::Help, Screen::ExitConfirm};
    tap(l.position(310,475),0);
    REQUIRE(menu.update(l,.016f,true)==Screen::MainMenu);
    for (int i=0; i<MenuReentry::count; ++i) {
        tap(l.position(486-35*i,85+78*i),3);
        REQUIRE(menu.update(l,.016f,true,false,true) == destinations[i]);
        mouse.beginFrame();
        REQUIRE(menu.update(l,.016f,true) == Screen::MainMenu);
    }
    REQUIRE(std::abs(Button::pulse(0)-1)<.0001f);
    REQUIRE(std::abs(Button::pulse(.225))<.0001f);
    REQUIRE(std::abs(Button::pulse(.45)-Button::pulse(0))<.0001f);
    Button button{{100,100,200,60},"TEST"};
    move(l.position(160,130));
    REQUIRE(!button.update(l,.04f) && std::abs(button.focus()-.5f)<.001f);
    move(l.position(800,120));
    REQUIRE(!button.update(l,.02f) && button.focus()<.5f);
    move(l.position(160,130));
    REQUIRE(!button.update(l,.08f) && button.focus()==1);
    REQUIRE(!button.update(l,.45f) && button.focus()==1);
    click(window,0,1,0);
    mouse.beginFrame();
    REQUIRE(!button.update(l,.016f) && button.pressed);
    move(l.position(800,120));
    click(window,0,0,0);
    mouse.beginFrame();
    REQUIRE(!button.update(l,.016f) && !button.pressed);
    mouse.beginFrame();
    REQUIRE(!button.update(l,.1f) && button.focus()==0);
    Button camera{{100,100,200,60},"CAMERA"};
    camera.cameraControl=true;
    move(l.position(160,130));click(window,0,1,0);mouse.beginFrame();
    REQUIRE(camera.update(l,.016f));
    click(window,0,0,0);mouse.beginFrame();
    REQUIRE(!camera.update(l,.016f));
    mouse.beginFrame();
    button.angle=0;
    for(int i=0;i<100;++i){
        tap(l.position(299,130),9);
        REQUIRE(button.update(l,.016f));
        mouse.beginFrame();
        REQUIRE(!button.update(l,.016f));
    }
    tap(l.position(299,130),100);
    REQUIRE(!button.update(l,.016f));
    BoardView board(resources);
    board.restore(state);
    tap(pivot,14);
    board.update(l,.016f);
    tap(pivot,0);
    board.update(l,.016f);
    tap(center(2,3),6);
    board.update(l,.016f);
    REQUIRE(board.state().board.at(2,3)==2);
    BeginDrawing();
    ClearBackground(theme::Background);
    board.draw(l,resources);
    EndDrawing();
    // 验证捕获动画与判胜分离，关闭动效也能直接进入结算。
    auto folder=std::filesystem::temp_directory_path()/("einstein-ui-"+std::to_string(GetRandomValue(0,1000000000)));
    auto file=folder/"prefs";
    REQUIRE(std::filesystem::create_directory(folder));
    for (bool animate:{true,false}) {
        Settings settings(file);
        REQUIRE(preferences().motion==animate);
        GameState capture;
        capture.phase=Phase::Playing;
        capture.dice=3;
        capture.board.set(1,1,3);
        capture.board.set(2,2,-4);
        board.restore(capture);
        tap(center(1,1),0); board.update(l,.016f);
        tap(center(2,2),0); board.update(l,.016f);
        REQUIRE(board.state().winner==kRed && board.state().board.at(2,2)==3);
        REQUIRE(board.showingResult()==!animate);
        mouse.beginFrame();
        board.update(l,.65f);
        REQUIRE(board.showingResult());
        if (animate) {
            tap(l.position(592,260),0); settings.update(l,.016f);
            tap(l.position(1066,380),0); settings.update(l,.016f);
            tap(l.position(980,623),0); settings.update(l,.016f);
        }
        REQUIRE(preferences().music==0 && preferences().effects==100 && !preferences().motion);
        GameMenu help(true,folder);
        help.open(Screen::Help,Screen::Paused);
        tap(l.position(1080,790),0);
        REQUIRE(help.update(l,.016f,board)==Screen::Help);
        tap(l.position(240,790),0);
        REQUIRE(help.update(l,.016f,board)==Screen::Paused);
    }
    // 一次按下移动松开仅提交一手，复盘导航不改变正式盘面。
    GameState drag;
    drag.phase=Phase::Playing;
    drag.dice=3;
    drag.board.set(1,1,3);
    drag.board.set(2,2,-4);
    board.restore(drag);
    move(center(1,1)); click(window,0,1,0); mouse.beginFrame(); board.update(l,.016f);
    move(l.position(850,370)); click(window,0,0,0); mouse.beginFrame(); board.update(l,.016f);
    REQUIRE(board.state().history.empty() && board.state().dice==3);
    board.restore(drag);
    move(center(1,1)); click(window,0,1,0); mouse.beginFrame(); board.update(l,.016f);
    move(center(2,2)); mouse.beginFrame(); board.update(l,.016f);
    REQUIRE(board.state().history.empty());
    click(window,0,0,0); mouse.beginFrame(); board.update(l,.016f);
    REQUIRE(board.state().history.size()==1 && board.state().winner==kRed);
    Review review(true);
    review.open(board.state());
    REQUIRE(review.ply()==1 && review.playerWinRate()==1.0);
    tap(l.position(438,806),0);
    REQUIRE(!review.update(l,.016f) && review.ply()==0);
    tap(l.position(707,806),0);
    REQUIRE(!review.update(l,.016f) && review.ply()==1 && board.state().board.at(2,2)==3);
    // 双方都错过一步取胜。每手后的优势方反转，不应沿用旧评分或把实走替换成最优走法。
    GameState trace;
    trace.phase=Phase::Playing;
    trace.board.set(4,3,1);
    trace.board.set(0,1,-2);
    trace.history={{{3,3,4,3},1,0,1},{{1,1,0,1},-2,0,2}};
    trace.history.back().analysis.hasScore=true;
    trace.history.back().analysis.score=1;
    auto rated=[&](double expected) {
        const auto deadline=GetTime()+2;
        while(!review.playerWinRate() && GetTime()<deadline) {
            mouse.beginFrame();
            review.update(l,.016f);
            WaitTime(.001);
        }
        return review.playerWinRate()==expected;
    };
    for(auto level:{AiLevel::Easy,AiLevel::Normal,AiLevel::Hard}) {
        trace.level=level;
        for(auto side:{einstein::Color::Red,einstein::Color::Blue}) {
            trace.humanColor=side;
            const double redWin=side==einstein::Color::Red ? 1 : 0;
            review.open(trace);
            REQUIRE(rated(redWin));
            tap(l.position(438,806),0); review.update(l,.016f);
            REQUIRE(review.ply()==1 && rated(1-redWin));
            tap(l.position(438,806),0); review.update(l,.016f);
            REQUIRE(review.ply()==0 && rated(redWin));
            tap(l.position(707,806),0); review.update(l,.016f);
            REQUIRE(review.playerWinRate()==1-redWin);
        }
    }
    {
        const auto path=folder/"paradox.run";
        ParadoxView adventure(path);
        adventure.open();
        auto press=[&](int x,int y) { tap(l.position(x,y),0); return adventure.update(l,.016f); };
        REQUIRE(!press(1040,729));
        paradox::Run saved;
        REQUIRE(saved.load(path) && saved.phase==paradox::Phase::Play && saved.coins==0);
        REQUIRE(saved.rerolls==2 && !saved.die);
        REQUIRE(!press(1110,786));
        REQUIRE(saved.load(path) && saved.die);
        int die=saved.die;
        REQUIRE(press(152,829));
        adventure.open();
        REQUIRE(!press(1040,729));
        REQUIRE(!press(341,829));
        REQUIRE(!press(651,825));
        REQUIRE(!press(1153,830));
        REQUIRE(saved.load(path) && saved.die==die);
        const auto first=saved.moves(die).front();
        auto square=[&](int cell) {
            const float x=cell%5-2,z=cell/5-2;
            return l.position(394+106*(x*std::cos(.145f)+z*std::sin(.145f)),
                              450+106*std::sin(.99f)*(z*std::cos(.145f)-x*std::sin(.145f)));
        };
        auto from=square(first.from),to=square(first.to);
        move(from);click(window,0,1,0);mouse.beginFrame();adventure.update(l,.016f);
        move(to);mouse.beginFrame();adventure.update(l,.016f);
        REQUIRE(saved.load(path) && saved.steps==15);
        click(window,0,0,0);mouse.beginFrame();adventure.update(l,.016f);
        REQUIRE(saved.load(path) && saved.steps==14 && saved.score>0 && saved.phase==paradox::Phase::Reply);
        mouse.beginFrame();adventure.update(l,1.f);
        REQUIRE(saved.load(path) && saved.steps==14 && saved.aiDie>0 && saved.phase==paradox::Phase::Play);
        BeginDrawing();
        ClearBackground(theme::Panel);
        adventure.draw(l,resources);
        EndDrawing();
        mouse.beginFrame(); adventure.update(l,1.f);
        REQUIRE(!press(650,829) && !press(484,615));
        REQUIRE(saved.load(path) && saved.steps==14 && saved.canRewind());
        REQUIRE(!press(650,829) && !press(899,615));
        REQUIRE(saved.load(path) && saved.steps==15 && saved.score==0 && saved.canRewind());
        auto retry=saved.board;
        REQUIRE(!press(650,829) && !press(899,615));
        REQUIRE(saved.load(path) && saved.board!=retry && saved.steps==15 && saved.canRewind());
        // v15 已生成的右侧女皇不能被新保底改写。验证 F 按钮、读档和换关。
        std::ofstream(path)<<"PARADOX15 0 0 0 0 0 0 0 0 0 0 0 0 0 25 27\n"
            "2 0\n3 306\n4 0\n2 0\n3 106\n4 0\n2 0\n3 6\n4 0\n2 0\n3 251\n4 0\n"
            "2 0\n3 55\n4 0\n2 0\n3 506\n4 0\n2 0\n3 306\n4 0\n2 0\n3 605\n4 0\n"
            "2 0\n3 856\n5 0\nEND\n";
        REQUIRE(saved.load(path) && saved.shelf[1].type==paradox::Stock::Empress);
        adventure.open();
        REQUIRE(!press(1040,729) && !press(1249,474));
        REQUIRE(saved.load(path) && saved.phase==paradox::Phase::Reveal && saved.prize.kind==paradox::Kind::Material);
        const int material=saved.prize.id;
        mouse.beginFrame(); adventure.update(l,3.f);
        REQUIRE(!press(879,648));
        REQUIRE(saved.load(path) && saved.phase==paradox::Phase::Shop && saved.materials[6]==material);
        REQUIRE(saved.materials[5]==paradox::Plain && saved.act(paradox::Action::Next));
        REQUIRE(saved.save(path) && saved.load(path) && saved.materials[6]==material);
        // 实际购买换位师，3 号在格 0，交换格 2 和格 10，换位师本人不动。
        paradox::Run swapGame(1);
        for(int arg:{51,106,251,6,301,506,806,6}) {
            REQUIRE(swapGame.act(paradox::Action::Roll) && swapGame.act(paradox::Action::Play,arg));
            if(swapGame.phase==paradox::Phase::Reply) REQUIRE(swapGame.act(paradox::Action::Reply));
            if(swapGame.phase==paradox::Phase::Lost || swapGame.phase==paradox::Phase::Won)
                REQUIRE(swapGame.act(paradox::Action::Next));
        }
        REQUIRE(swapGame.act(paradox::Action::Next) && swapGame.shelf[0].role==paradox::Switcher);
        REQUIRE(swapGame.act(paradox::Action::BuyPiece,3) && swapGame.act(paradox::Action::Next));
        REQUIRE(swapGame.act(paradox::Action::Roll) && swapGame.die==3 && swapGame.save(path));
        adventure.open();
        REQUIRE(!press(1040,729));
        auto selectCell=[&](int cell){tap(square(cell),0);return adventure.update(l,.016f);};
        REQUIRE(!selectCell(0) && !selectCell(2) && !selectCell(2));
        REQUIRE(saved.load(path) && saved.board==swapGame.board && saved.die==3);
        REQUIRE(!selectCell(2) && !selectCell(10));
        std::swap(swapGame.board[2],swapGame.board[10]);
        REQUIRE(saved.load(path) && saved.board==swapGame.board && saved.ability.swap);
        REQUIRE(saved.steps==swapGame.steps-1 && saved.history(1)==3 && saved.played.partner==2);
        std::filesystem::remove(path);
    }
    Editor editor(true,folder/"test.ewn");
    auto edit=[&](float x,float y){tap(l.position(x,y),0);return editor.update(l,.016f);};
    edit(838,608);
    REQUIRE(edit(1120,795)==Editor::Stay);
    edit(258,338); edit(789,272); edit(479,556);
    edit(852,466);
    REQUIRE(edit(1120,795)==Editor::Start && editor.position().dice==1);
    REQUIRE(editor.position().board.at(1,1)==1 && editor.position().board.at(3,3)==-1);
    edit(1010,607); edit(838,608); edit(1230,605);
    REQUIRE(editor.position().board.at(1,1)==1);
    std::filesystem::remove(folder/"test.ewn");
    std::filesystem::remove(file);
    std::filesystem::remove(folder);
    std::cout << count << " target picks, back face, tap, drag and move passed\n";
    return 0;
}

int main(){
    SetConfigFlags(FLAG_WINDOW_HIDDEN|FLAG_WINDOW_HIGHDPI);
    InitWindow(1280,800,"Einstein UI checks");
    if (!IsWindowReady()) return 1;
    int status=check();
    CloseWindow();
    return status;
}
