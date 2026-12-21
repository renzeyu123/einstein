#pragma once
#include "ui/layout.hpp"
#include "game/paradox.hpp"
#include <cmath>

namespace einstein::ui::paradox_art {
using namespace theme;
using namespace paradox;
inline ::Color rim(int id) {
    int weight=Run::lawWeights[id];
    return weight==8?::Color{136,136,143,255}:weight==4?Cyan:weight==2?AccentHover:TextPrimary;
}

// 斜切的金属面具、肩甲与冠饰。每关的轮廓和后方轨道各自独立。
inline void sentinel(const Layout& l,int boss,float x,float y,float t) {
    auto p=[&](float a,float b){return l.position(x+a,y+b);};
    auto tri=[&](Vector2 a,Vector2 b,Vector2 c,::Color ink) {
        if((b.x-a.x)*(c.y-a.y)>(b.y-a.y)*(c.x-a.x)) std::swap(b,c);
        DrawTriangle(a,b,c,ink);
    };
    auto steel=::Color{174,177,182,255};
    auto light=TextPrimary;
    auto red=AccentHover;
    for(int n=0;n<3;++n) DrawPolyLinesEx(p(0,0),boss==1?6:boss==2?4:boss==4?8:boss==5?3:48,l.size(247+31*n),
        (n%2?-1:1)*t*23+n*14,l.size(n==1?12:4),n==1?red:light);
    DrawCircleV(p(0,0),l.size(222),Panel);
    for(int s:{-1,1}) {
        auto q=[&](float a,float b){return p(s*a,b);};
        auto metal=s==1?steel:light;
        tri(q(0,38),q(495,485),q(0,600),Panel);
        tri(q(42,198),q(288,119),q(457,441),Panel);
        tri(q(52,203),q(291,122),q(155,213),metal);
        tri(q(291,122),q(380,296),q(325,236),steel);
        tri(q(35,156),q(240,69),q(60,276),Panel);
        tri(q(0,251),q(220,89),q(87,228),metal);
        tri(q(0,310),q(161,213),q(0,394),s==1?Accent:red);
        tri(q(0,-192),q(161,-87),q(0,190),metal);
        tri(q(161,-87),q(112,103),q(0,190),s==1?BackgroundLight:steel);
        tri(q(0,-165),q(134,-80),q(0,-34),Panel);
        tri(q(0,-21),q(187,-97),q(0,85),Panel);
        tri(q(0,14),q(113,41),q(0,170),Panel);
        tri(q(15,8),q(133,-46),q(48,20),red);
        tri(q(19,6),q(100,-27),q(47,10),light);
        for(int i=0;i<3;++i) {
            float a=22+i*21;
            tri(q(a,42),q(a+12,35),q(a,146-i*20),metal);
        }
        if(boss==1) {
            tri(q(18,-86),q(90,-315),q(121,-112),metal);
            tri(q(69,-75),q(223,-238),q(114,-54),light);
            tri(q(0,-44),q(0,-366),q(45,-169),s==1?Accent:red);
        } else if(boss==2) {
            for(int i=0;i<4;++i) {
                tri(q(49,-86+33*i),q(332-i*22,-211+77*i),q(134,-36+28*i),i%2?red:metal);
                tri(q(108,-48+33*i),q(284-i*22,-157+77*i),q(94,-7+30*i),Panel);
            }
        } else if(boss==4) {
            // 一对磁极，极性相反。
            for(int i=0;i<3;++i) {
                auto c=q(162+54*i,-82-72*i);
                DrawPoly(c,6,l.size(72),30,Panel);
                DrawPolyLinesEx(c,6,l.size(60),30,l.size(12),s<0?red:Cyan);
            }
            tri(q(0,-139),q(120,-359),q(68,-87),metal);
        } else if(boss==5) {
            for(int i=0;i<4;++i) {
                float a=42+58*i;
                tri(q(a,-68),q(a*1.58f,-397+i*60),q(a+90,-57),i%2?red:metal);
                tri(q(a+9,-80),q(a*1.49f,-321+i*58),q(a+65,-73),Panel);
            }
            tri(q(0,150),q(180,42),q(0,266),red);
        } else {
            tri(q(58,-73),q(227,-344),q(182,-65),metal);
            tri(q(133,-78),q(198,-238),q(149,-13),Accent);
            tri(q(0,188),q(117,42),q(0,237),metal);
        }
    }
    DrawPoly(p(0,-91),4,l.size(50),0,Panel);
    if(boss==3) {
        DrawCircleV(p(0,-91),l.size(39),red);
        DrawCircleV(p(0,-91),l.size(30),Panel);
    } else DrawPoly(p(0,-91),boss==1?4:3,l.size(28),t*40,Cyan);
}
}
