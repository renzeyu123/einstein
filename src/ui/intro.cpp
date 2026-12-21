#include "ui/canvas_transform.hpp"
#include "ui/preferences.hpp"
#include "ui/intro.hpp"
#include "ui/poster.hpp"
#include "raymath.h"
#include <cmath>
#include <filesystem>

namespace einstein::ui {
namespace {
constexpr ::Color black{16,16,16,255}, red{183,11,30,255}, white{249,249,249,255};
float ease(float a,float b,float t) {
    const float f=std::clamp((t-a)/(b-a),0.f,1.f);
    return f*f*(3-2*f);
}
void rays(Vector2 center,float radius,float angle,::Color color) {
    auto point=[&](float a,float r) {
        return Vector2{center.x+std::cos(a)*r,center.y+std::sin(a)*r};
    };
    for(int i=0;i<42;++i) {
        float a=angle+2*PI*i/42;
        DrawTriangle(point(a,radius*(1+.13f*(i%5))),point(a+.048f,2100),point(a-.048f,2100),color);
    }
}
void sticker(Font font,const char* text,float x,float y,float size,float angle,::Color ink,::Color paper) {
    auto w=MeasureTextEx(font,text,size,2).x;
    DrawRectanglePro({x,y,w+30,size+10},{15,5},angle,paper);
    DrawTextPro(font,text,{x,y},{},angle,size,2,ink);
}
void sprite(Texture2D tex,Rectangle rect) {
    if (IsTextureValid(tex))
        DrawTexturePro(tex,{0,0,float(tex.width),float(tex.height)},rect,{},0,WHITE);
}

// 在立绘的原始坐标中分帧绘制眼睑、下巴和舌头，保留胡须的锯齿边缘。
void portrait(const Resources& r,float x,float y,float scale,int frame,float glance=0) {
    auto at=[&](float u,float v){return Vector2{x+scale*u,y+scale*v};};
    sprite(r.dealer(),{x,y,1254*scale,1254*scale});
    if (!IsTextureValid(r.dealer())) return;
    auto shape=[&](::Color color,Vector2 center,std::initializer_list<Vector2> border) {
        auto prev=*(border.end()-1);
        for(auto p:border) {
            auto a=at(prev.x,prev.y),b=at(p.x,p.y),c=at(center.x,center.y);
            if ((a.x-c.x)*(b.y-c.y)>(b.x-c.x)*(a.y-c.y)) std::swap(a,b);
            DrawTriangle(c,a,b,color);
            prev=p;
        }
    };
    if (frame==0) {
        shape(white,{554,450},{{483,473},{512,409},{553,409},{603,435},{610,458},{553,475},{490,481}});
        shape(white,{389,490},{{345,479},{378,453},{410,473},{411,504},{351,520}});
        DrawLineEx(at(488,475),at(605,455),9*scale,black);
        DrawLineEx(at(346,521),at(412,502),9*scale,black);
    } else if (glance>0) {
        // 用眼白遮住原稿瞳孔，沿上下眼睑保留黑色轮廓。
        constexpr ::Color sclera{254,254,254,255};
        shape(sclera,{555,449},{{505,459},{521,434},{542,426},{559,428},
              {578,437},{586,454},{563,466},{542,472},{510,474}});
        shape(sclera,{391,490},{{359,503},{363,480},{375,470},{395,469},
              {412,480},{410,502},{393,509},{365,514}});
        auto pupil=[&](float u,float v,float radius) {
            DrawCircleV(at(u,v),scale*radius,black);
            DrawCircleV(at(u-radius*.32f,v-radius*.45f),scale*radius*.26f,sclera);
        };
        pupil(559-35*glance,452+3*glance,16);
        pupil(398-24*glance,492+3*glance,13);
    }
    shape({254,254,254,255},{486,738},{{401,708},{455,692},{551,673},{585,685},{566,782},
                           {516,849},{463,804},{435,765}});
    shape(black,{487,692},{{405,695},{449,686},{502,674},{554,668},{591,680},
                          {534,702},{471,710},{426,706}});
    if (frame<3) return;
    constexpr float lengths[]={0,0,0,.31f,.66f,1.08f,1};
    float h=lengths[std::min(frame,6)];
    for(int edge:{1,0}) {
        float b=edge*10.f;
        shape(edge?black : ::Color{228,15,38,255},{490,689+58*h},
              {{449-b,698},{477,685},{494,683},{499,703},{509,681},{544,677},{558+b,686},
               {538+b,688+87*h},{525+b,688+123*h},{516+b,688+137*h},{504+b*.5f,688+146*h+b*.7f},
               {490,688+148*h+b},{477-b*.5f,688+145*h+b*.7f},{466-b,688+136*h},
               {449-b,688+106*h},{440-b,688+53*h}});
    }
}
void closeups(const Layout& l,const Resources& r,float t) {
    constexpr float cuts[]={.85f,1.23f,1.61f};
    for(int i=0;i<3;++i) {
        if(t<cuts[i]) break;
        float shift=1500*(1-ease(cuts[i],cuts[i]+.15f,t));
        float y=300.f*i;
        auto box=l.rect(shift,y,1440,290);
        BeginScissorMode(int(box.x),int(box.y),int(box.width),int(box.height));
        DrawRectangle(0,int(y),1440,290,i==1 ? black : red);
        if (i==0) portrait(r,-150+80*t,-120,1.46f,0);
        if (i==1) portrait(r,-505,-701,2.45f,t<1.46f ? 0:2);
        if (i==2) {
            sprite(r.arm(),{120,382,990,1075});
            drawIntroDie({917,745},158,(2-t)*1.4f);
        }
        sticker(r.latin(),i==0?"01 / MIND":i==1?"02 / SIGHT":"03 / CHANCE",
                i==1?76:1075,y+118,52,-7,white,i==1?red:black);
        EndScissorMode();
    }
}
void punchline(const Resources& r,float t,float glance) {
    const float pop=ease(2.43f,2.59f,t);
    constexpr float accent=2.43f;
    const int frame=std::clamp(3+int(std::floor((t-accent)*12)),2,6);
    if(t>=accent) rays({880,440},450-100*pop,t*.07f,white);
    const float snap=std::sin(PI*pop);
    portrait(r,392-224*pop-19*snap,22-336*pop-24*snap,.94f+.46f*pop+.036f*snap,frame,glance);
    if (t>=accent) {
        const char* word="GENIUS?";
        float x=31;
        for(int i=0;i<7;++i) {
            const char letter[]={word[i],0};
            float size=i==6?166.f:(i%2?102.f:123.f);
            float y=610-20*i+(i%2?31:0)+480*(1-ease(2.43f+.025f*i,2.55f+.025f*i,t));
            sticker(r.latin(),letter,x,y,size,i%2?5:-12,i%2?black:white,i%2?white:black);
            x+=MeasureTextEx(r.latin(),letter,size,2).x+27;
        }
    }
    if(t>=3.05f) {
        // 掌心先与骰子共同上抬，出手后骰子独立向镜头飞来。
        const float lift=ease(3.05f,3.28f,t);
        const float release=std::clamp((t-3.25f)/.19f,0.f,1.f);
        const float wrist=-19+24*lift-12*release;
        auto pivot=Vector2{155+205*lift,1430-575*lift+84*release};
        auto hand=r.arm();
        if (IsTextureValid(hand))
            DrawTexturePro(hand,{0,0,float(hand.width),float(hand.height)},
                {pivot.x,pivot.y,930,1010},{290,882},wrist,WHITE);
        const float a=wrist*DEG2RAD;
        Vector2 center{pivot.x+131*std::cos(a)+362*std::sin(a),
                       pivot.y+131*std::sin(a)-362*std::cos(a)};
        center.x+=(720-center.x)*release;
        center.y+=(450-center.y)*release-410*release*(1-release);
        drawIntroDie(center,132+1370*release*release,.13f*(1-lift)-release);
    }
}
void showdown(const BoardArt& art,const Resources& r,float t) {
    float p=ease(3.42f,4.45f,t);
    float a=-.65f+.92f*p;
    Camera3D camera{{7*std::sin(a),4.6f+2*p,7*std::cos(a)},{},{0,1,0},47-21*p,CAMERA_PERSPECTIVE};
    BeginMode3D(camera);
    art.light(Vector3Normalize(camera.position));
    art.draw(BoardArt::Base,{0,-.228f,0},black);
    Vector3 pieces[12];
    constexpr Vector2 start[]={{0,-1},{-1,-1},{-2,0},{-2,-1},{-1,-2},{-2,-2}};
    const float push=ease(3.95f,4.17f,t),knock=ease(4.15f,4.45f,t);
    for(int i=0;i<12;++i) {
        float fall=std::max(0.f,1-(t-3.42f-.046f*(i%6))/.27f);
        float sign=i<6?1:-1;
        auto sq=start[i%6];
        pieces[i]={sq.x*sign,.204f+fall*fall*6,sq.y*sign};
    }
    pieces[0].z+=1.3f*push;
    pieces[6].z+=3*knock;
    pieces[6].y+=4*knock*(1-knock)+knock;
    for(int x=-2;x<=2;x++) for(int z=-2;z<=2;z++)
        art.tile({float(x),-.032f,float(z)},(x+z)%2?black:white,pieces,12);
    for(int i=0;i<12;++i) {
        auto pos=pieces[i];
        art.draw(BoardArt::Piece,pos,i<6?theme::PieceRed:theme::PieceBlue);
        pos.y+=.173f;
        art.digit(r.digits(),i%6+1,pos,{1,0,0},.38f,white);
    }
    EndMode3D();
}
} // namespace

void drawIntro(const Layout& l,const Resources& r,const MainMenu& menu,const BoardArt& art,float t) {
    // 眼神走真实时间，只有镜头和口型在停顿期间保持静止。
    const float glance=ease(2.33f,2.46f,t)*(1-ease(2.82f,2.94f,t));
    t-=std::clamp(t-2.25f,0.f,introHold);
    ClearBackground(t<.85f ? black : red);
    if (t>=5.55f) {
        const float enter=ease(5.55f,introDuration-introHold,t);
        drawPoster(l,r,0,enter);
        menu.drawLabels(l,r,enter);
        return;
    }
    if(t>=3.44f && t<4.45f) showdown(art,r,t);
    if(t>=4.45f) {
        {
            const CanvasTransform canvas({l.position(0,0),{},0,l.scale});
            rays({720,421},185,t*.12f,black);
        }
        drawMenuTitle(l,r,0,ease(4.45f,5.f,t));
        return;
    }
    const CanvasTransform canvas({l.position(0,0),{},0,l.scale});
    if(t<.85f) {
        const float fall=std::min(t/.38f,1.f),bounce=std::clamp((t-.38f)/.245f,0.f,1.f);
        const float y=-224+829*fall*fall-445*bounce*(1-bounce);
        if(t>=.38f) rays({720,700},110+2400*(t-.38f),0,red);
        drawIntroDie({720,y},212,1-ease(0,.625f,t));
        if(t>.625f) DrawCircleV({720,y},44+1460*ease(.65f,.85f,t),red);
    } else if(t<2) closeups(l,r,t);
    else if(t<3.44f) punchline(r,t,glance);
    else {
        const char n[]={char('1'+std::min(5,int((t-3.44f)*6))),0};
        sticker(r.latin(),n,75,143,213,-11,white,black);
        if(t>4.15f) rays({720,486},520-360*ease(4.15f,4.4f,t),0,black);
        const float w=215*ease(4.24f,4.45f,t);
        if(w>0) for(int i=0;i<40;++i)
            DrawRectanglePro({180.f*(i%8)+90,180.f*(i/8)+90,w,w},{w/2,w/2},0,black);
    }
    sticker(r.latin(),"CLICK  /  SKIP",1220,832,25,0,white,black);
}

bool playIntro(Layout& l,const Resources& r,const MainMenu& menu,MouseInput& mouse) {
    BoardArt art;
    Sound music{};
    if(IsAudioDeviceReady()) {
        const auto file=std::filesystem::path(GetApplicationDirectory())/"assets/intro.wav";
        music=LoadSound(file.string().c_str());
        if(IsSoundValid(music)) { SetSoundVolume(music,preferences().music*.02f); PlaySound(music); }
    }
    const auto start=GetTime();
    bool running=true;
    while ((running=!WindowShouldClose())) {
        mouse.beginFrame();
        const float t=float(GetTime()-start);
        if(t>=introDuration || MouseInput::left().press || MouseInput::right().press || GetKeyPressed()) break;
        l.update();
        BeginDrawing();
        drawIntro(l,r,menu,art,t);
        EndDrawing();
    }
    if(IsSoundValid(music)) UnloadSound(music);
    return running;
}
} // namespace einstein::ui
