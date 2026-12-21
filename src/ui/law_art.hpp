#pragma once
#include "ui/paradox_art.hpp"

namespace einstein::ui::paradox_art {
// 200 × 80 的套色版画。商店、构筑、战斗栏及塔罗奖励共用同一张原画。
inline void printLaw(const Layout& l,int id,float left,float top,float width,float t,bool enhanced=false) {
    float scale=width/200;
    auto p=[&](float x,float y){return l.position(left+x*scale,top+y*scale);};
    auto s=[&](float x){return l.size(x*scale);};
    auto line=[&](float x,float y,float u,float v,float w,::Color c){
        DrawLineEx(p(x,y),p(u,v),s(w),c);
    };
    auto poly=[&](float x,float y,int n,float r,float a,::Color c){DrawPoly(p(x,y),n,s(r),a,c);};
    auto ring=[&](float x,float y,int n,float r,float a,float w,::Color c){
        DrawPolyLinesEx(p(x,y),n,s(r),a,s(w),c);
    };
    auto tri=[&](float x,float y,float u,float v,float m,float n,::Color c){
        if((u-x)*(n-y)>(v-y)*(m-x)) DrawTriangle(p(x,y),p(m,n),p(u,v),c);
        else DrawTriangle(p(x,y),p(u,v),p(m,n),c);
    };
    constexpr auto W=TextPrimary,K=Panel,R=AccentHover,C=Cyan;
    int weight=Run::lawWeights[id];
    auto ink=enhanced?C:rim(id);
    DrawRectangleV(p(0,0),{s(200),s(80)},BackgroundLight);
    tri(0,79,137,0,194,0,Accent);
    tri(11,80,182,17,124,80,AccentPressed);
    for(int i=0;i<6;++i) line(0,48+5*i,69-i*7,14+8*i,2,i%2?Accent:TextDisabled);
    for(int i=0;i<6;++i)for(int j=0;j<4;++j) poly(155+7*i+j%2*3,52+7*j,6,.8f+.43f*j,0,TextDisabled);
    auto star=[&](float x,float y,float r,::Color c){
        tri(x-r,y+3,x+2,y-4,x+r,y-3,c);tri(x-r,y+3,x-2,y+4,x+r,y-3,c);
        tri(x-3,y,x+4,y-r,x+3,y,c);tri(x-3,y,x-4,y+r,x+3,y,c);
    };
    auto eye=[&](int x,int y,int r){
        for(int d:{-1,1}) tri(x-r,y+4,x+r,y-4,x,y+d*r*.53f,W);
        poly(x,y,20,r*.46f,0,K);poly(x,y,4,r*.29f,0,R);poly(x+4,y-4,8,3,0,W);
    };
    auto die=[&](int x,int y,int n,int r=24){
        poly(x+3,y+3,4,r+3,35,K);poly(x,y,4,r,35,W);
        if(n%2) poly(x,y,10,r*.13f,0,R);
        for(int d:{-1,1}) {
            if(n>1) poly(x+8*d,y+6*d,10,r*.12f,0,K);
            if(n>3) poly(x-6*d,y+8*d,10,r*.12f,0,K);
            if(n==6) poly(x+7*d,y-d,10,r*.12f,0,K);
        }
    };
    auto blade=[&](int x,int d){
        line(x-30*d,71,x+23*d,14,7,K);
        tri(x-16*d,49,x-6*d,58,x+33*d,4,W);
        tri(x-10*d,54,x-6*d,58,x+33*d,4,C);
        line(x-24*d,43,x+2*d,64,6,R);
    };
    auto bolt=[&](int x,int y,::Color color){
        tri(x+4,y-31,x+25,y-31,x-19,y+5,color);
        tri(x-19,y+5,x+17,y-6,x-2,y+8,color);
        tri(x-6,y+2,x+17,y-6,x-26,y+31,color);
    };
    auto coin=[&](int x,int y,int r){
        poly(x,y,12,r,15,W);poly(x,y,12,r-3,15,K);poly(x,y,4,r*.63f,0,R);
        line(x+3,y-r*.6f,x-3,y+r*.6f,3,W);
    };
    auto clock=[&](float a){
        poly(100,40,32,35,0,K);ring(100,40,32,34,0,4,W);
        for(int i=0;i<12;++i) poly(100+26*std::cos(PI*i/6),40+26*std::sin(PI*i/6),4,2,0,C);
        line(100,40,86,34,4,W);line(100,40,100+31*std::cos(a),40+31*std::sin(a),4,R);
    };
    auto atom=[&](int x,int y,int r){
        poly(x,y,24,r,0,K);ring(x,y,24,r,0,3,W);star(x,y,r*.82f,R);
    };
    switch(id) {
        case Motion: for(int x:{46,70,94}) tri(x,22,x+32,40,x,61,W); atom(137,39,24); break;
        case Potential: for(int i=0;i<5;++i) line(46+i*23,74,46+i*23,68-i*12,18,i==4?R:W);star(104,21,18,C);break;
        case Mass: tri(48,70,101,6,155,70,W);tri(101,6,83,70,155,70,K);atom(106,48,16);break;
        case Speed: for(int i=0;i<4;++i) line(35+i*13,63-i*9,165,12,3,W); bolt(116,40,C);break;
        case Gravity: for(int i=1;i<5;++i)ring(100,15,32,15*i,0,2,W);atom(100,42,19);break;
        case Fission: atom(69,49,21);atom(135,29,22);bolt(101,40,C);break;
        case Universe: ring(100,40,12,36,0,3,C); die(100,40,6,34);star(57,25,19,W);star(147,54,14,W);break;
        case Odd: die(71,47,1);die(100,28,3);die(131,47,5);break;
        case Even: die(72,31,2);die(100,50,4);die(131,31,6);break;
        case Prime: for(int i=0;i<5;++i)ring(100,40,5,35-i*6,8+i*12,3,i%2?R:W);break;
        case Mirror: die(69,41,2,31);die(132,41,5,31);line(106,4,94,76,4,C);break;
        case Predator: eye(96,40,51);for(int i=0;i<3;++i)line(136+i*10,8,97+i*10,73,4,R);break;
        case Survivor: for(int i=0;i<5;++i)poly(49+25*i,42,4,14,0,i==2?W:K);blade(100,1);break;
        case Perfect: for(int i=0;i<3;++i)tri(62+i*19,66,54+i*46,8,99+i*19,66,W);poly(101,48,4,13,0,R);break;
        case Relativity: for(int d:{-1,1})for(int i=0;i<3;++i)ring(100+d*30,40,24,32-i*9,0,3,d<0?W:C);break;
        case Hole: poly(100,40,32,36,0,W);poly(100,40,32,32,0,K);tri(20,63,181,16,128,42,R);break;
        case Singularity: for(int i=0;i<6;++i)ring(100,40,4,39-6*i,8*i,3,i%2?R:W);break;
        case Antimatter: atom(78,40,29);poly(121,40,24,29,0,W);star(121,40,23,K);break;
        case Zero: for(int i=0;i<6;++i)line(100,40,100+35*std::cos(i*PI/3),40+35*std::sin(i*PI/3),5,W);ring(100,40,6,23,0,4,C);break;
        case Time: clock(-.8f);for(int i=0;i<3;++i)line(29,45+9*i,97-i*11,34+10*i,3,R);break;
        case Constant: ring(100,40,3,39,30,5,W);eye(100,43,24);break;
        case Entropy: for(int i=0;i<26;++i)poly(42+5*i,40+std::sin(i*7.f)*i,4,9-i*.26f,i*6,i%3?W:R);break;
        case Expansion: for(int i=0;i<8;++i)line(100,40,100+63*std::cos(i*PI/4),40+34*std::sin(i*PI/4),4,W);atom(100,40,15);break;
        case Evolution: for(int i=0;i<14;++i){float d=25*std::sin(i*.53f);line(48+i*8,40-d,48+i*8,40+d,3,W);poly(48+i*8,40+d,6,5,0,C);}break;
        case Symmetry: for(int d:{-1,1})tri(99+3*d,7,99+3*d,73,99+60*d,40,d>0?W:K);eye(99,40,29);break;
        case Rewind: clock(3.8f); for(int i:{75,99})tri(i,26,i,57,i-31,41,C);break;
        case Perpetual: for(int d:{-1,1})ring(100+25*d,40,6,29,0,6,d>0?W:C);bolt(101,40,R);break;
        case Reserve: die(76,43,5,33);line(108,38,150,38,8,W);line(129,17,129,59,8,W);break;
        case Probability: for(int i=0;i<6;++i)die(49+20*i,33+13*(i%2),i+1,19);break;
        case KineticReset: die(91,40,3,36);bolt(125,40,R);break;
        case Resonance: for(int i=0;i<13;++i){int d=6+std::abs(25*std::sin(i));line(40+i*10,40-d,40+i*10,40+d,5,i%2?C:W);}break;
        case Conservation: ring(100,40,6,38,0,5,C);die(100,40,1);break;
        case Capacitor: for(int i=0;i<5;++i)line(63+i*16,62,72+i*16,18,12,i<3?W:R);break;
        case Discharge: bolt(63,40,R);bolt(139,40,C);bolt(101,40,W);break;
        case Afterglow: for(int i=0;i<6;++i)tri(54+i*13,68,85+i*12,8+i%3*13,85+i*13,68,i%2?W:R);break;
        case Implosion: for(int d:{-1,1})tri(100+66*d,9,100+66*d,71,100+5*d,40,W);star(100,40,32,C);break;
        case Adjacent: die(78,49,3,28);die(120,29,4,28);break;
        case Harmonics: for(int i=0;i<4;++i)ring(58+28*i,40,8,25,22,5,i%2?W:C);break;
        case ReserveFund: for(int i=0;i<4;++i)coin(67+i*23,48-i*5,22);break;
        case GoldStandard: coin(100,40,35);star(134,21,16,C);star(67,56,12,W);break;
        case Attrition: blade(78,1);for(int i=0;i<4;++i)poly(104+i*14,43+i*4,4,12-i*2,18*i,W);break;
        case LastStand: blade(100,1);blade(100,-1);eye(100,44,26);break;
        case BorrowedTime: clock(1.2f);bolt(108,40,R);break;
        case FixedFate: die(100,40,6,36);line(65,68,133,12,9,R);break;
        case BloodPact: blade(79,1);tri(128,13,111,47,145,47,R);poly(128,48,18,17,0,R);break;
        case Truce: ring(100,40,32,32,0,5,W);line(100,9,100,72,4,W);for(int d:{-1,1})line(100,38,100+24*d,61,4,W);break;
        case Leverage: line(40,62,157,23,6,W);tri(83,72,119,72,100,45,K);coin(65,34,19);break;
        case Bulwark:
            for(int i:{-1,1,0}) {float u=100+38*i;poly(u,39,5,33,90,i?W:R);ring(u,39,5,26,90,5,K);}
            line(100,20,100,55,6,W);break;
        case SpellPower:
            for(int i=0;i<3;++i) ring(118,37,6,32-8*i,30,3,i==1?R:W);
            tri(14,66,129,30,51,68,R);star(118,37,13,C);break;
        case SoulLink:
            ring(80,40,8,28,0,7,R);ring(119,40,8,28,0,7,W);
            line(100,54,100,26,7,C);line(86,40,114,40,7,C);break;
        case BonePact:
            poly(100,34,9,31,10,W);for(int i:{-1,1}) poly(100+13*i,35,5,10,90,K);
            for(int i=-2;i<=2;++i)line(100+i*8,52,100+i*8,68,5,W);
            tri(96,49,100,40,104,49,R);break;
        case Relay:
            line(44,27,134,27,10,W);tri(130,10,159,27,130,44,W);
            line(66,54,156,54,10,R);tri(70,37,41,54,70,71,R);break;
        case Countdown: clock(-1.57f);for(int j=0;j<3;++j)line(113+j*15,67,124+j*15,31,8,R);break;
    }
    // 稀有卡扫边，史诗附火花，传说再加光带和星芒。
    line(0,79,200,79,2,ink);
    if(weight<=4 || enhanced) {
        float u=std::fmod(t*.58f+.13f*id,1.f);
        line(u*166,79,u*166+34,79,3,W);
        if(weight<=2 || enhanced) for(int i=0;i<5;++i) {
            float f=std::fmod(u+.2f*i,1.f);
            poly(i%2?174+8*std::sin(f*6):22+7*std::cos(f*7),72-f*62,4,4*std::sin(f*PI),0,ink);
        }
        if(weight==1 || enhanced) {
            line(156*u+28,77,156*u+45,3,17,Fade(W,.16f));
            star(160,22,10+4*std::sin(8*t),C);
        }
    }
}
}
