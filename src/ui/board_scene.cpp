#include "ui/preferences.hpp"
#include "ui/mouse.hpp"
#include "raymath.h"
#include "rlgl.h"
#include "ui/board_scene.hpp"
#include "ui/figurine.hpp"
#include <algorithm>
#include <cmath>

namespace einstein::ui {
namespace {
using namespace theme;
constexpr ::Color ink{10,10,14,255}, ivory{251,246,229,255}, gold{255,213,31,255};
constexpr ::Color mint{37,244,171,255}, orange{255,137,37,255};
constexpr float inclination=60*DEG2RAD;
// 一次性校准 60° 镜头。绘制、投影和反向射线始终共用固定倍率。
const float verticalScale=1.f/std::sin(inclination);
constexpr float markerRadius=.15f, hoverRadius=.18f;
constexpr float pieceHeight=.94f, radius=.357f;
constexpr float strike=.43f, captureDuration=.58f;
constexpr Rectangle area{0,58,846,738};
constexpr Vector2 pivot{area.x+area.width/2,area.y+area.height/2};


bool at(Pos p, int x, int y) { return p.x == x && p.y == y; }
float smooth(float t) { return t*t*(3-2*t); }

void box(float x,float y,float z,float width,float height,float depth,::Color color) {
    DrawCube({x,y,z},width,height,depth,color);
}

// 虚拟轨迹球，边缘平滑过渡到双曲面，拖出棋盘后仍可连续旋转。
Vector3 arc(Vector2 p) {
    const float x=(p.x-pivot.x)/260, y=(pivot.y-p.y)/260;
    const float d=x*x+y*y;
    return Vector3Normalize({x,y,d<.5f ? std::sqrt(1-d) : .5f/std::sqrt(d)});
}

void frame(float x,float z,float r,float width,::Color color) {
    for (int sign : {-1,1}) {
        box(x+sign*r,.012f,z,width,.016f,2*r+width,color);
        box(x,.012f,z+sign*r,2*r,.016f,width,color);
    }
}
} // namespace

Quaternion BoardScene::home() {
    return QuaternionMultiply(QuaternionFromAxisAngle({0,1,0},-10*DEG2RAD),
                              QuaternionFromAxisAngle({1,0,0},-inclination));
}

void BoardScene::setOrientation(Quaternion orientation) {
    orientation_=target_=QuaternionNormalize(orientation);
}

Vector2 BoardScene::squareCenter(const Layout& l,Pos p) const {
    return project({p.x-2.f,0,p.y-2.f},camera(l));
}

Vector2 BoardScene::marker(const Camera3D& cam,Pos square,bool occupied,float u) const {
    const int x=square.x,y=square.y;
    const float height=occupied ? lift_[x][y]+.64f : 0.f;
    Vector2 p=project({x-2.f,height,y-2.f},cam);
    if (occupied) {
        p.x+=.34f*u;
        p.y-=.2f*u;
    }
    return p;
}

Vector2 BoardScene::project(Vector3 position,const Camera3D& cam) const {
    Vector2 p=GetWorldToScreen(position,cam);
    const float mid=GetScreenHeight()*.5f;
    p.y=mid+(p.y-mid)*verticalScale;
    return p;
}

Ray BoardScene::pointerRay(Vector2 mouse,const Camera3D& cam) const {
    const float mid=GetScreenHeight()*.5f;
    mouse.y=mid+(mouse.y-mid)/verticalScale;
    return GetScreenToWorldRay(mouse,cam);
}

bool BoardScene::faceUp() const {
    return Vector3RotateByQuaternion({0,0,1},orientation_).y>.05f;
}

BoardScene::BoardScene() {
    for (auto& button : controls_) {
        button.cameraControl=true;
        button.hoverOffset=button.angle=0;
        button.hoverScale=1.04f;
    }
}

void BoardScene::reset() {
    orientation_=target_=home();
    start_.reset();
    tap_.reset();
    dragging_=right_=false;
    for (auto& button : controls_) {
        button.hoverProgress=0;
        button.hovered=button.pressed=false;
    }
    source_.reset(); drop_.reset();
    flight_=zoom_=1;
    for (auto& row : lift_) for (float& h : row) h=0;
}

void BoardScene::animate(Move move,int captured) {
    captured_=captured;
    move_ = move;
    flight_ = preferences().motion?0:1;
    if (!moving()) cue(captured_ ? Cue::Capture : Cue::Drop);
    settling_ = drop_ && source_ && at(*source_,move.x0,move.y0) && at(*drop_,move.x1,move.y1);
    launch_ = settling_ ? dragPosition_ : Vector3{move.x0-2.f,lift_[move.x0][move.y0],move.y0-2.f};
    lift_[move.x0][move.y0] = 0;
}

float BoardScene::unit() const {
    // 按棋盘对角线一次预留旋转空间，旋转期间不随投影包围盒改变倍率。
    constexpr float diameter=8.f;
    return area.height/(diameter*verticalScale)*zoom_;
}

Camera3D BoardScene::camera(const Layout& l) const {
    const float scale=unit();
    auto world=[&](Vector3 v){return Vector3RotateByQuaternion(v,orientation_);};
    Vector3 focus=world({(DesignWidth/2-pivot.x)/scale,(pivot.y-DesignHeight/2)/(scale*verticalScale),0});
    return {Vector3Add(focus,world({0,0,15})),focus,world({0,1,0}),
            l.height/l.size(scale),CAMERA_ORTHOGRAPHIC};
}

bool BoardScene::update(const Layout& l,float dt,Pos selected,const GameController* play) {
    drop_.reset();
    if (!start_ || !play) source_.reset();
    const auto& input=MouseInput::left();
    const auto& press=input.press;
    const auto& right=MouseInput::right();
    const Vector2 mouse=GetMousePosition();
    const Vector2 m=l.toDesign(mouse);
    bool overControl=false;
    tap_.reset();
    bool clickedControl=false;
    for (int i=0;i<3;++i) {
        auto& button=controls_[i];
        const bool clicked=button.update(l,dt);
        overControl |= button.hovered;
        if (!clicked) continue;
        clickedControl=true;
        if (i==1) {
            target_=home();
            zoom_=1;
        } else target_=QuaternionMultiply(QuaternionFromAxisAngle({0,1,0},i==0 ? -PI/2 : PI/2),target_);
    }
    const bool over=CheckCollisionPointRec(m,area);
    if (over) zoom_=std::clamp(zoom_+GetMouseWheelMove()*.055f,.62f,1.35f);
    const bool focused=IsWindowFocused();
    if (focused_ && !focused) {
        start_.reset();
        dragging_=false;
    } else if (press && CheckCollisionPointRec(l.toDesign(*press),area)) {
        start_=*press;
        right_=dragging_=false;
        source_.reset();
        if(play && faceUp()) {
            auto from=pick(l,*play,*press,selected);
            if(inBoard(from.x,from.y)) {
                auto& state=play->state();
                if(state.phase==Phase::Layout && colorOf(state.board.at(from.x,from.y))==state.humanColor)
                    source_=from;
                for(const auto& move:play->moves())
                    if(at(from,move.x0,move.y0)) source_=from;
            }
        }
    } else if (!start_ && right.press && CheckCollisionPointRec(l.toDesign(*right.press),area)) {
        start_=*right.press;
        dragOrigin_=orientation_;
        right_=dragging_=true;
    }
    focused_=focused;
    bool rotated=false;
    if (start_) {
        const auto& release=right_ ? right.release : input.release;
        const Vector2 p=release.value_or(mouse);
        const bool released=release.has_value();
        if (!dragging_ && !withinTapSlop(*start_,p)) {
            dragOrigin_=orientation_;
            dragging_=true;
        }
        if (dragging_ && source_ && play) {
            // 松手事件可能和最后一次移动同帧，使用事件坐标计算落子动画起点。
            const Ray ray=pointerRay(p,camera(l));
            constexpr float lift=.46f;
            constexpr float centerHeight=lift+pieceHeight*.5f;
            // 正交镜头下沿射线移动不会改变屏幕位置。接近侧视时限制深度，避免穿过近裁面。
            const float distance=std::max(1.f,(centerHeight-ray.position.y)/std::min(-.001f,ray.direction.y));
            const auto center=Vector3Add(ray.position,Vector3Scale(ray.direction,distance));
            dragPosition_={center.x,center.y-pieceHeight*.5f,center.z};
            if (released)
                drop_=CheckCollisionPointRec(l.toDesign(p),area) ? pick(l,*play,p,*source_) : Pos{-1,-1};
        } else if (dragging_) {
            // 固定起点，沿任意路径拖回原位时不累积额外翻滚。
            const auto delta=QuaternionFromVector3ToVector3(arc(l.toDesign(p)),arc(l.toDesign(*start_)));
            setOrientation(QuaternionMultiply(dragOrigin_,delta));
            rotated=true;
        } else if (released) tap_=start_;
        if (released) {
            start_.reset();
            dragging_=false;
        }
    }
    if (!dragSource()) orientation_=!preferences().motion ? target_ : QuaternionNormalize(QuaternionSlerp(orientation_,target_,1-std::exp(-14.f*dt)));
    if (std::abs(Vector4DotProduct(orientation_,target_))>1.f-1e-7f) orientation_=target_;
    const float previous=flight_;
    const float impact=captured_?strike:.90f;
    flight_=preferences().motion?std::min(1.f,flight_+dt/(captured_?captureDuration:settling_?.14f:.28f)):1;
    if (previous<impact && flight_>=impact) cue(captured_?Cue::Capture:Cue::Drop);
    for (int x=0;x<5;++x) for (int y=0;y<5;++y) {
        float& h=lift_[x][y];
        h+=((at(selected,x,y)?.38f:0.f)-h)*(preferences().motion?1-std::exp(-21.f*dt):1);
    }
    return rotated || clickedControl || (!tap_ && overControl);
}

Pos BoardScene::pick(const Layout& l,const GameController& controller,Vector2 mouse,Pos selected) const {
    if (l.scale<=0 || !faceUp()) return {-1,-1};
    const auto& game=controller.state();
    const auto& board=game.board;
    const auto cam=camera(l);
    // 屏幕标记位于棋子之上。极低视角下标记可能重叠，优先最近的中心。
    if (selected.x>=0 && !moving() && !controller.computerTurn()) {
        const float u=l.size(unit());
        float best=hoverRadius*u;
        Pos target{-1,-1};
        for (auto m:controller.moves()) {
            if (!at(selected,m.x0,m.y0)) continue;
            const Pos to{m.x1,m.y1};
            const Vector2 center=marker(cam,to,board.at(to.x,to.y)!=0,u);
            const float distance=Vector2Distance(mouse,center);
            if (distance<=best) {
                best=distance;
                target=to;
            }
        }
        if (target.x>=0) return target;
    }
    Ray ray=pointerRay(mouse,cam);
    Pos hit{-1,-1};
    float nearest=1e6f;
    // 棋子高于棋盘，须优先检测抬起后的实体，包括朝向镜头的侧面。
    for(int x=0;x<5;++x) for(int y=0;y<5;++y) {
        if (!board.at(x,y) || (dragging_ && source_ && at(*source_,x,y))) continue;
        // 底座宽、头盔窄，分别检测，避免高棋子的包围盒遮住后排格子。
        const float h=lift_[x][y];
        auto test=[&](float r,float bottom,float top) {
            BoundingBox bounds{{x-2-r,h+bottom,y-2-r},{x-2+r,h+top,y-2+r}};
            const auto collision=GetRayCollisionBox(ray,bounds);
            if (collision.hit && collision.distance<nearest) {
                nearest=collision.distance;
                hit={x,y};
            }
        };
        test(radius,0,.29f);
        test(.26f,.29f,.68f);
        test(.16f,.68f,pieceHeight);
    }
    if (hit.x>=0) return hit;
    const float d=-ray.position.y/ray.direction.y;
    int x=int(std::floor(ray.position.x+ray.direction.x*d+2.5f));
    int y=int(std::floor(ray.position.z+ray.direction.z*d+2.5f));
    return inBoard(x,y) ? Pos{x,y} : Pos{-1,-1};
}

void BoardScene::draw(const Layout& l,const Resources& resources,const GameController& controller,
                      Pos selected,Pos hover,bool rolling) const {
    if (l.scale<=0) return;
    const Camera3D cam=camera(l);
    const float u=l.size(unit());
    const float pulse=.5f+preferences().motion*.5f*std::sin(float(GetTime())*5);
    const auto& game=controller.state();
    const bool forming=game.phase==Phase::Layout;
    const bool choosing=!rolling && game.phase==Phase::Playing && game.turn==game.humanColor && !moving();
    struct Cell { bool movable=false, target=false; Vector3 anchor{}; };
    Cell cells[5][5]{};
    if (choosing) for (auto m : controller.moves()) {
        cells[m.x0][m.y0].movable=true;
        if (at(selected,m.x0,m.y0)) cells[m.x1][m.y1].target=true;
    }
    const ::Color glow=ColorLerp(gold,ivory,.55f*pulse);
    Vector3 centers[12]{};
    int count=0;
    for (int x=0;x<5;++x) for (int y=0;y<5;++y) {
        if (!game.board.at(x,y)) continue;
        const float a=x-2,b=y-2;
        float px=a,pz=b,h=lift_[x][y];
        if (dragging_ && source_ && at(*source_,x,y)) {
            px=dragPosition_.x;
            pz=dragPosition_.z;
            h=dragPosition_.y;
        } else if (moving() && move_.x1==x && move_.y1==y) {
            const float progress=flight_;
            const float t=smooth(progress);
            px+=(launch_.x-a)*(1-t);
            pz+=(launch_.z-b)*(1-t);
            h=launch_.y*(1-t)+(settling_ ? 0.f : .38f*std::sin(PI*progress));
            if(captured_) {
                const auto dir=Vector3Normalize(Vector3{float(move_.x1-move_.x0),0,float(move_.y1-move_.y0)});
                const float wind=smooth(std::min(1.f,flight_/strike));
                const float land=smooth(std::clamp((flight_-.49f)/.51f,0.f,1.f));
                auto pos=Vector3Lerp(launch_,{a-.58f*dir.x,.14f,b-.58f*dir.z},wind);
                pos=Vector3Lerp(pos,{a,0,b},land);
                px=pos.x; pz=pos.z; h=pos.y+.16f*std::sin(PI*wind);
            }
        }
        if (count<12) centers[count++]={px,h,pz};
        cells[x][y].anchor={px,h,pz};
    }
    const auto view=Vector3RotateByQuaternion({0,0,1},orientation_);
    // 只绕棋子竖轴转身，让盾牌编号在棋盘旋转后仍朝向玩家。
    const auto screenRight=Vector3Normalize(Vector3CrossProduct(cam.up,view));
    const float yaw=std::atan2(view.x-screenRight.z,view.z+screenRight.x);
    constexpr Vector3 right{1,0,0};
    const Rectangle viewport=l.rect(area.x,area.y,area.width,area.height);
    BeginScissorMode(int(viewport.x),int(viewport.y),int(viewport.width),int(viewport.height));
    BeginMode3D(cam);
    Matrix projection=rlGetMatrixProjection();
    projection.m5*=verticalScale;
    rlSetMatrixProjection(projection);
    art_.light(view);
    art_.draw(BoardArt::Base,{0,-.228f,0},{37,37,46,255});
    for (int x=0;x<5;++x) for (int y=0;y<5;++y) {
        const float a=x-2, b=y-2;
        const int piece=game.board.at(x,y);
        auto& cell=cells[x][y];
        if (forming) cell.movable=piece && colorOf(piece)==game.humanColor;
        const bool picked=at(selected,x,y);
        auto tile=(x+y)%2 ? ::Color{86,91,107,255} : ivory;
        if (cell.movable && !forming) tile=ColorLerp(tile,gold,.4f+.18f*pulse);
        if (picked) tile=gold;
        const auto mark=piece && colorOf(piece)==game.turn ? orange : mint;
        if (cell.target) tile=ColorLerp(tile,mark,.55f);
        if (at(hover,x,y)) tile=ColorLerp(tile,TextPrimary,.36f);
        art_.tile({a,-.032f,b},tile,centers,count);
        if (cell.target) frame(a,b,.44f,.076f,mark);
        else if (picked || cell.movable) frame(a,b,.444f,forming?.037f:.071f,picked?ink:glow);
        else if (at(hover,x,y)) frame(a,b,.454f,.042f,TextPrimary);
        if (!piece) continue;
        const bool attacking=moving() && captured_ && move_.x1==x && move_.y1==y;
        const float lean=attacking?-.27f*std::sin(PI*std::min(1.f,flight_/.64f)):0;
        drawFigurine(cam,resources.digits(),cell.anchor,piece,piece>0?PieceRed:PieceBlue,0,lean,false,0,yaw);
    }
    if (faceUp()) {
        for(int i=0;i<5;++i) {
            art_.digit(resources.digits(),i+1,{i-2.f,-.045f,-2.631f},right,.148f,ivory);
            art_.digit(resources.digits(),i+1,{-2.631f,-.045f,i-2.f},right,.148f,ivory);
        }
    }
    // 被吃子只保留在展示层，棋局在走棋时已经提交。
    const Vector3 victim{move_.x1-2.f,0,move_.y1-2.f};
    if (moving() && captured_) {
        const float split=std::clamp((flight_-strike-.055f)/(1-strike-.055f),0.f,1.f);
        drawFigurine(cam,resources.digits(),victim,captured_,captured_>0?PieceRed:PieceBlue,split,0,false,0,yaw);
    }
    EndMode3D();
    if (moving() && captured_ && faceUp())
        drawSlash(project(Vector3Add(victim,{0,.47f,0}),cam),u,(flight_-strike)*captureDuration);

    // 交互标记保持屏幕尺寸，棋盘翻至背面时隐藏。
    if (faceUp()) {
        for(int x=0;x<5;++x) for(int y=0;y<5;++y) {
            const auto& cell=cells[x][y];
            const int piece=game.board.at(x,y);
            if (piece && !(dragging_ && source_)) {
                if (at(selected,x,y) || (cell.movable && !forming && selected.x<0)) {
                    const Vector2 p=project(Vector3Add(cell.anchor,{0,pieceHeight,0}),cam);
                    Vector2 tip{p.x,p.y-.17f*u};
                    const float d=u*(.1f+.025f*pulse);
                    DrawTriangle({tip.x-d,tip.y-d},{tip.x,tip.y},{tip.x+d,tip.y-d},ink);
                    DrawTriangle({tip.x-d,tip.y-1.3f*d},{tip.x,tip.y-.3f*d},{tip.x+d,tip.y-1.3f*d},gold);
                }
            }
            if (cell.target && !(dragging_ && source_ && at(hover,x,y))) {
                const Vector2 p=marker(cam,{x,y},piece!=0,u);
                const float r=u*(at(hover,x,y)?hoverRadius:markerRadius);
                DrawCircleV(p,r,ink);
                if (piece) {
                    const float d=r*.47f;
                    for (int sign : {-1,1})
                        DrawLineEx({p.x-d,p.y-sign*d},{p.x+d,p.y+sign*d},.25f*r,colorOf(piece)==game.turn?orange:mint);
                } else DrawCircleV(p,r*.64f,mint);
            }
        }
    }

    EndScissorMode();
    const bool cn=resources.hasChinese();
    const char* captions[]={cn?"左转":"LEFT",cn?"重置视角":"RESET",cn?"右转":"RIGHT"};
    for(int i=0;i<3;++i) {
        auto button=controls_[i];
        button.text=captions[i];
        button.draw(l,resources);
    }
}
} // namespace einstein::ui
