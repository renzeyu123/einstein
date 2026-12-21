#include "ui/preferences.hpp"
#include "ui/poster.hpp"
#include "ui/menu.hpp"
#include "ui/new_game.hpp"
#include "raymath.h"
#include <cmath>

namespace einstein::ui {
namespace {
constexpr float divide=611, slope=.42f;
}
void beginInk(const Resources& res,InkLayer layer) {
    const auto shader=res.posterInk();
    Layout l;
    l.update();
    // gl_FragCoord 的原点在左下角，分界线和窗口逻辑坐标共用设计尺寸。
    const float line[]={l.width/GetRenderWidth(),-slope*l.height/GetRenderHeight(),
                        l.offsetX+l.size(divide)+slope*(l.offsetY-l.height),float(layer)};
    SetShaderValue(shader,GetShaderLocation(shader,"boundary"),line,SHADER_UNIFORM_VEC4);
    BeginShaderMode(shader);
}
namespace {
using namespace theme;
constexpr ::Color ink{16,16,16,255}, grey{194,194,194,255}, paper{245,244,245,255};
constexpr ::Color red{176,14,28,255}, dark{88,15,18,255};
float smooth(float a,float b,float t) {
    float f=std::clamp((t-a)/(b-a),0.f,1.f);
    return f*f*(3-2*f);
}
void tri(Vector2 a,Vector2 b,Vector2 c,::Color color) {
    if ((b.x-a.x)*(c.y-a.y)>(b.y-a.y)*(c.x-a.x)) std::swap(b,c);
    DrawTriangle(a,b,c,color);
}
void star(Vector2 center,float radius,float angle,::Color color) {
    auto vertex=[&](int i) {
        float a=angle+i*PI/5, r=i%2 ? .416f*radius : radius;
        return Vector2{center.x+r*std::cos(a),center.y+r*std::sin(a)};
    };
    for (int i=0;i<10;++i) tri(center,vertex(i),vertex(i+1),color);
}
void field(const Layout& l,float camera) {
    DrawRectangleRec({0,0,l.width,l.height},ink);
    // 星带在远景，近景人物和菜单上移时产生视差。
    auto p=[&](float x,float y){return l.position(x,y-camera*610);};
    auto stripe=[&](float y,float slope,float h,::Color color) {
        auto a=p(-3000,y-3000*slope), b=p(4500,y+4500*slope);
        auto c=Vector2{b.x,b.y+l.size(h)}, d=Vector2{a.x,a.y+l.size(h)};
        tri(a,b,c,color); tri(c,d,a,color);
    };
    stripe(530,-.27f,495,grey);
    stripe(591,-.27f,19,ink);
    stripe(730,-.27f,22,ink);
    stripe(777,-.27f,12,ink);
    auto emblem=[&](float x,float y,float r,float a) {
        for(int i=0;i<10;++i)
            star(p(x,y),l.size(r*(1-i*.074f)),a,i%2 ? ink : grey);
    };
    emblem(1090,189,790,-1.76f);
    emblem(1514,513,537,-1.83f);
    emblem(536,690,493,-1.27f);
    emblem(1030,1056,480,-1.47f);
    const auto edge=[&](float y) {return Vector2{l.offsetX+l.size(divide)-slope*(y-l.offsetY),y};};
    auto panel=[&](float y,float h,::Color color) {
        const Vector2 a{0,y},b=edge(y),c=edge(y+h),d{0,y+h};
        tri(a,b,c,color);tri(a,c,d,color);
    };
    panel(0,l.height,dark);
    // 红区条带在分界上收口，保持右半边黑白。
    for(int i=-3;i<=3;++i) {
        const float y=l.offsetY+l.size(335*i-camera*210);
        auto a=edge(y),b=edge(y+l.size(131));
        Vector2 c{0,y+l.size(384)},d{0,y+l.size(153)};
        tri(a,b,c,red);tri(a,c,d,red);
    }
    star(p(-78,454),l.size(304),-.51f,{113,9,20,255});
    star(p(-78,454),l.size(254),-.51f,dark);
    if(camera>0) {
        const float shift=(1-camera)*1270;
        auto a=l.position(-700,shift-400),b=l.position(920,shift-230);
        auto c=l.position(620,shift+1080),d=l.position(-700,shift+1150);
        tri(a,b,c,ink);tri(a,c,d,ink);
    }
}

// 旋转正交立方体。只绘制朝向镜头的三个面，相对面点数之和为七。
void drawCubeFaces(Vector2 center,float side,Quaternion q) {
    Vector3 axes[3]={{1,0,0},{0,1,0},{0,0,1}};
    for(auto& axis:axes) axis=Vector3RotateByQuaternion(axis,q);
    for(int i=0;i<3;++i) {
        auto n=axes[i],u=axes[(i+1)%3],v=axes[(i+2)%3];
        const float sign=n.z>0 ? 1.f : -1.f;
        const int values[]={3,2,1};
        const int value=sign>0 ? values[i] : 7-values[i];
        auto at=[&](float x,float y) {
            return Vector2{center.x+side*(.5f*n.x*sign+x*u.x+y*v.x),
                           center.y+side*(.5f*n.y*sign+x*u.y+y*v.y)};
        };
        auto face=[&](float r,::Color color) {
            tri(at(-r,-r),at(r,-r),at(r,r),color);
            tri(at(-r,-r),at(r,r),at(-r,r),color);
        };
        face(.502f,ink);
        face(.465f,i==1 ? grey : i==0 ? red : paper);
        auto pip=[&](float x,float y) {
            const float radius=value==1 ? .205f : .089f;
            Vector2 prev=at(x+radius,y);
            for(int k=1;k<=32;++k) {
                float a=2*PI*k/32;
                auto next=at(x+radius*std::cos(a),y+radius*std::sin(a));
                tri(at(x,y),prev,next,i==0 ? paper : ink);
                prev=next;
            }
        };
        if (value%2) pip(0,0);
        if (value>=2) {pip(-.257f,-.257f);pip(.257f,.257f);}
        if (value>=4) {pip(.257f,-.257f);pip(-.257f,.257f);}
        if (value==6) {pip(.257f,0);pip(-.257f,0);}
    }
}

void die(Vector2 center,float side,float flight,float roll) {
    drawCubeFaces(center,side,QuaternionFromEuler(.51f+flight*2*PI,.68f+flight*2*PI,roll-.19f));
}

// 骰子先加速下落，镜头追上后将它带到下方的设置页。
constexpr float pageDistance=1270;
float cameraY(float t) { return pageDistance*smooth(.135f,.89f,t); }
}

void drawTurnDie(const Layout& l,int value,float t) {
    if (value<1 || value>6) return;
    // 正面依次对应 +Z、+Y、+X、-X、-Y、-Z，先对准点数，再叠加翻滚。
    constexpr Vector2 angles[]={{0,0},{PI/2,0},{0,-PI/2},{0,PI/2},{-PI/2,0},{PI,0}};
    const auto face=angles[value-1];
    const auto target=QuaternionFromEuler(face.x,face.y,0);
    const float remaining=1-t;
    const float spin=remaining*remaining;
    const float arc=t<.72f ? t/.72f : (t-.72f)/.28f;
    const float height=4*arc*(1-arc)*(t<.72f ? 65.f : 10.f);
    const float x=925+244*spin;
    const float y=413+128*spin-height+40*std::sin(PI*t);
    const float size=62+30*std::sin(PI*t);
    const auto rotation=QuaternionFromEuler(.16f+spin*PI*2,.22f-spin*PI*3,-.08f+spin*PI);
    if (t<1) {
        const float trail=std::sin(PI*t);
        for (int i=-1;i<=1;++i) {
            const float offset=i*18.f;
            tri(l.position(x+6,y+offset-5),l.position(x+6,y+offset+5),
                l.position(x+30+(i ? 93 : 140)*trail,y+offset+36*trail),i ? red : paper);
        }
    }
    drawCubeFaces(l.position(x,y),l.size(size),QuaternionMultiply(rotation,target));
}

void drawIntroDie(Vector2 center,float side,float spin) {
    drawCubeFaces(center,side,QuaternionFromEuler(2*PI*spin,3*PI*spin,-.14f*spin));
}

void drawPosterField(const Layout& l) { field(l,0); }

void drawPoster(const Layout& l,const Resources& res,float t,float arrival) {
    const float camera=cameraY(t);
    field(l,camera/pageDistance+.35f*(1-arrival));
    const float slide=1-smooth(.01f,.76f,arrival);
    if (camera<1080) {
        auto sprite=[&](Texture2D tex,InkLayer layer,Rectangle dest) {
            if(!IsTextureValid(tex)) return;
            beginInk(res,layer);
            DrawTexturePro(tex,{0,0,float(tex.width),float(tex.height)},dest,{0,0},0,TextPrimary);
            EndShaderMode();
        };
        // 前景手掌与后方半身像使用同一镜头，不再围绕假定的肘关节旋转。
        sprite(res.dealer(),InkLayer::Portrait,l.rect(615+910*slide,48-camera,865,865));
        sprite(res.arm(),InkLayer::Arm,l.rect(-960*slide,-camera,930,1010));
        // 让前景的衣摆和袖口延伸至两页之间的星带。
        auto p=[&](float x,float y) {return l.position(x,y-camera);};
        tri(p(0,1070),p(1570,846),p(1470,1104),ink);
        tri(p(-220,932),p(598,1098),p(-250,1102),ink);
        tri(p(94,983),p(970,1066),p(431,1165),red);
    }

    const float flight=smooth(.035f,.84f,t);
    const float follow=smooth(.20f,.91f,t);
    const float bob=preferences().motion*7*std::sin(2.5*GetTime())*(1-smooth(0,.16f,t));
    const float settle=std::sin(PI*smooth(.86f,1,t));
    // 最初几帧骰子相对镜头下坠，之后镜头超前，将骰子稳定在设置页视线中心。
    const float lag=48*smooth(.035f,.24f,t)*(1-follow);
    auto center=l.position(707+323*follow,725-950*(1-smooth(.18f,.87f,arrival))+bob+lag-285*follow+12*settle);
    const float side=l.size(117+208*smooth(.32f,.94f,t));
    if (flight>0 && flight<1) {
        const float tail=std::sin(PI*flight);
        for(int i=-3;i<=3;++i) {
            const float x=center.x+l.size(29*i),y=center.y-side*.27f;
            tri({x,y},{x+l.size(8*tail),y},{x-l.size(100*tail),y-l.size((320-26*i)*tail)},
                i%2 ? paper : red);
        }
    }
    die(center,side,flight+1-smooth(.18f,.87f,arrival),-.12f*(1-follow));
}

void drawRoll(const Layout& l,float t) {
    // 设置页上的骰子弹向棋盘中心，落点向外按格揭开棋局。
    const float fall=smooth(0,.52f,t);
    const float impact=smooth(.46f,.71f,t);
    const auto center=l.position(1030-607*fall,440-13*fall-216*std::sin(PI*fall));
    const float cell=l.size(148);
    if(cell<1) return;
    const auto origin=l.position(423,427);
    if(t<.35f) field(l,1);
    if(t>=.25f) {
        const int nx=int(l.width/cell)+1,ny=int(l.height/cell)+1;
        for(int y=0;y<ny;++y) for(int x=0;x<nx;++x) {
            const float cx=(x+.5f)*cell,cy=(y+.5f)*cell;
            float d=std::hypot(cx-origin.x,cy-origin.y)/std::hypot(l.width,l.height);
            float open=smooth(.49f+.32f*d,.69f+.32f*d,t);
            float size=(cell+1)*(1-open);
            if(size<=0) continue;
            // 先显出斜向格纹，再让冲击波从骰子落点逐圈点亮色块。
            const float wave=smooth(.37f+.32f*d,.49f+.32f*d,t);
            const auto base=(x+y)%2 ? dark : ink;
            const auto color=ColorLerp(base,(x+y)%2 ? AccentHover : red,wave);
            DrawRectanglePro({cx,cy,size,size},{size/2,size/2},open*48,
                              Fade(color,smooth(.25f,.35f,t)));
        }
    }
    if(t>.45f && t<.87f) {
        const float r=smooth(.45f,.87f,t);
        star(origin,l.size(485*r),-.4f+r*.35f,Fade(red,1-r));
        star(origin,l.size(306*r),-.4f+r*.35f,Fade(paper,1-r));
    }
    if(impact<1) die(center,l.size((325-167*fall)*(1-impact)),fall,fall*PI*.5f);
}

void drawDrop(const Layout& l,const Resources& resources,const MainMenu& menu,const NewGameMenu& setup,float t) {
    drawPoster(l,resources,t);
    Layout page=l;
    page.offsetY-=l.size(cameraY(t));
    if(t<.85f) menu.drawLabels(page,resources);
    page.offsetY+=l.size(pageDistance);
    if(t>.14f) setup.drawLabels(page,resources);
}
}
