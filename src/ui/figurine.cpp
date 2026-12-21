#include "ui/figurine.hpp"
#include "ui/theme.hpp"
#include "game/paradox.hpp"
#include "raymath.h"
#include "rlgl.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace einstein::ui {
namespace {
enum Paint { Armor, Dark, Rim, Light, Core, Cut, Inlay };
struct Triangle { Vector3 a,b,c; Paint paint; Vector3 normal; };
using Shape=std::vector<Triangle>;
using Face=std::vector<Vector3>;
float distanceToCut(Vector3 p) { return p.y-.68f*p.x+.012f; }

void fan(Shape& mesh,const Face& face,Paint paint,Vector3 normal) {
    for(size_t i=2;i<face.size();++i) mesh.push_back({face[0],face[i-1],face[i],paint,normal});
}

// 每块盔甲沿同一个斜面切开，并用切口交点封住两侧截面。网格只在第一次使用时生成。
struct Sculpt {
    Shape whole,upper,lower;
    void solid(std::vector<Face> faces,Paint paint) {
        Face seam;
        for(auto& face:faces) {
            auto n=Vector3Normalize(Vector3CrossProduct(Vector3Subtract(face[1],face[0]),Vector3Subtract(face[2],face[0])));

            fan(whole,face,paint,n);
            Face up,down;
            auto prev=face.back();
            for(auto v:face) {
                float a=distanceToCut(prev),b=distanceToCut(v);
                if((a>=0)!=(b>=0)) {
                    auto hit=Vector3Lerp(prev,v,a/(a-b));
                    up.push_back(hit);
                    down.push_back(hit);
                    if(std::none_of(seam.begin(),seam.end(),[&](Vector3 p){return Vector3DistanceSqr(p,hit)<1e-9f;}))
                        seam.push_back(hit);
                }
                (b>=0?up:down).push_back(v);
                prev=v;
            }
            fan(upper,up,paint,n);
            fan(lower,down,paint,n);
        }
        if(seam.size()<3) return;
        Vector3 mid{};
        for(auto v:seam) mid=Vector3Add(mid,v);
        mid=Vector3Scale(mid,1.f/seam.size());
        auto angle=[&](Vector3 p){return std::atan2(p.z-mid.z,p.x-mid.x);};
        std::sort(seam.begin(),seam.end(),[&](Vector3 a,Vector3 b){return angle(a)<angle(b);});
        fan(upper,seam,Cut,{0,1,0});
        std::reverse(seam.begin(),seam.end());
        fan(lower,seam,Cut,{0,1,0});
    }
    // 用两圈多边形构成锥台，沿局部竖轴生成头盔、披风、肩甲和四肢。
    void part(Paint paint,Vector3 center,float w,float h,float depth,float taper=1,float tilt=0,int count=12,float pitch=0) {
        Face rings[2];
        for(int k=0;k<2;++k) for(int i=0;i<count;++i) {
            float a=(i+.5f)*2*PI/count;
            float scale=(k?taper:1.f)/std::cos(PI/count);
            float x=w*scale*std::cos(a),y=h*(2*k-1);
            auto local=Vector3RotateByQuaternion({x,y,depth*scale*std::sin(a)},QuaternionFromEuler(pitch,0,tilt));
            rings[k].push_back(Vector3Add(center,local));
        }
        std::vector<Face> faces;
        for(int i=0;i<count;++i) {
            int j=(i+1)%count;
            faces.push_back({rings[0][i],rings[1][i],rings[1][j],rings[0][j]});
        }
        faces.push_back(rings[0]);
        std::reverse(rings[1].begin(),rings[1].end());
        faces.push_back(rings[1]);
        solid(std::move(faces),paint);
    }
    explicit Sculpt(int role=0) {
        // 圆形车制底座，多层收腰，与棋盘平行。
        auto ring=[&](Paint paint,float y,float h,float lo,float hi) {
            part(paint,{0,y+h/2,0},lo,h/2,lo,hi/lo,0,32);
        };
        ring(Dark,-.46f,.034f,.336f,.358f);
        ring(Armor,-.426f,.048f,.358f,.35f);
        ring(Inlay,-.378f,.017f,.35f,.326f);
        ring(Dark,-.361f,.019f,.326f,.304f);
        ring(Armor,-.342f,.056f,.318f,.247f);
        ring(Inlay,-.286f,.018f,.25f,.235f);
        ring(Armor,-.268f,.105f,.23f,.136f);
        // 披风、胸甲、带层叠边缘的肩甲。
        part(Dark,{0,-.063f,-.094f},.237f,.205f,.116f,.72f);
        part(Armor,{0,-.055f,0},.13f,.174f,.117f,1.38f);
        ring(Rim,.117f,.028f,.164f,.147f);
        for(float side:{-1.f,1.f}) {
            part(Dark,{side*.194f,-.014f,.02f},.071f,.105f,.075f,1,side*.24f);
            part(Rim,{side*.19f,.035f,0},.096f,.018f,.129f,1,side*.31f);
            part(Armor,{side*.18f,.084f,0},.101f,.046f,.132f,.74f,side*.31f);
            part(Armor,{side*.167f,.132f,0},.073f,.014f,.094f,.64f,side*.31f);
        }
        // 封闭盔，整块面甲上只保留中脊和一条凹槽。
        part(Armor,{0,.217f,.015f},.111f,.077f,.128f,1.32f);
        part(Dark,{0,.298f,.013f},.145f,.013f,.164f);
        part(Rim,{0,.318f,.01f},.155f,.01f,.175f,.98f);
        part(Armor,{0,.354f,0},.155f,.03f,.17f,.93f);
        part(Armor,{0,.407f,0},.144f,.024f,.158f,.73f);
        part(Armor,{0,.444f,0},.106f,.014f,.116f,.38f);
        part(Rim,{0,.408f,-.024f},.022f,.072f,.133f,.72f,0,8);
        part(Armor,{0,.448f,-.101f},.032f,.051f,.123f,.63f,0,8,.32f);
        // 持剑侧的护手和菱形剑身。
        part(Armor,{-.24f,-.051f,.094f},.067f,.103f,.065f,1,.56f,10);
        part(Dark,{-.265f,-.014f,.168f},.024f,.116f,.025f,1,.19f);
        part(Armor,{-.265f,-.042f,.166f},.066f,.057f,.064f);
        using namespace paradox;
        if(role==Guardian) {
            for(float d:{-1.f,1.f}) {
                part(Rim,{d*.215f,.145f,0},.137f,.085f,.185f,.73f,d*.18f,8);
                part(Core,{d*.215f,.22f,0},.105f,.032f,.146f,.81f,0,8);
            }
            part(Dark,{-.29f,.13f,.17f},.034f,.24f,.034f);
            part(Light,{-.29f,.38f,.17f},.137f,.084f,.097f,1,0,6);
        } else if(role==Mage || role==Necromancer) {
            part(Rim,{-.31f,.16f,.16f},.024f,.39f,.024f);
            if(role==Mage) {
                part(Core,{0,.39f,0},.263f,.026f,.263f,.96f,0,12);
                part(Armor,{0,.542f,0},.18f,.18f,.18f,.025f,.17f,10);
                part(Light,{-.31f,.555f,.16f},.092f,.088f,.092f,.25f,0,6);
                part(Inlay,{-.31f,.435f,.16f},.025f,.039f,.025f,3.6f,0,6);
            } else {
                for(float d:{-1.f,1.f}) part(Dark,{d*.14f,.49f,0},.072f,.15f,.058f,.02f,-d*.38f,6);
                part(Light,{-.195f,.533f,.16f},.155f,.061f,.024f,.73f,-.15f,5);
                part(Light,{-.023f,.456f,.16f},.045f,.103f,.02f,.025f,-2.46f,5);
            }
        } else if(role==Skeleton) {
            part(Light,{0,.318f,.012f},.17f,.123f,.174f,.84f,0,10);
            for(float d:{-1.f,1.f}) part(Dark,{d*.069f,.335f,.16f},.049f,.047f,.035f,1,0,7);
            for(int i=-2;i<=2;++i) part(Light,{i*.037f,.219f,.137f},.014f,.036f,.025f);
            part(Light,{-.28f,.145f,.17f},.031f,.212f,.031f,1,.12f);
            for(float d:{-1.f,1.f}) part(Light,{-.31f+d*.04f,.36f,.17f},.049f,.045f,.05f);
        } else if(role==Switcher) {
            for(float d:{-1.f,1.f}) {
                part(Rim,{-.29f,.16f,.16f},.022f,.27f,.023f,1,d*.38f);
                part(Light,{-.405f,.455f,.16f},.065f,.088f,.045f,.01f,.38f,4);
                part(Core,{-.175f,.455f,.16f},.065f,.088f,.045f,.01f,-.38f,4);
            }
        } else if(role==Gunner) {
            part(Dark,{-.29f,.149f,.13f},.097f,.21f,.097f,1,.16f,12,-.22f);
            part(Rim,{-.325f,.361f,.08f},.115f,.035f,.115f,1,.16f,12,-.22f);
            part(Core,{-.333f,.402f,.07f},.078f,.012f,.078f,1,.16f,12,-.22f);
        } else if(role==Hunter) {
            part(Rim,{-.31f,.148f,.157f},.023f,.236f,.028f);
            for(float side:{-1.f,1.f}) {
                part(Light,{-.26f,.148f+side*.226f,.155f},.024f,.127f,.022f,1,-side*.47f);
                part(Dark,{-.20f,.148f+side*.164f,.155f},.009f,.165f,.01f);
            }
            part(Rim,{-.269f,.148f,.158f},.147f,.012f,.011f);
        } else if(role==Vanguard || role==Cavalry) {
            part(Dark,{-.292f,.102f,.14f},.023f,.374f,.025f,1,.12f);
            part(Light,{-.345f,.526f,.14f},.066f,.102f,.05f,.03f,.12f,5);
            if(role==Cavalry) {
                part(Rim,{-.22f,.376f,.14f},.124f,.048f,.012f,.9f,-.19f,4);
                part(Inlay,{0,.445f,-.041f},.034f,.096f,.153f,.83f,0,8,-.29f);
            }
        } else if(role==Deserter) {
            part(Dark,{-.283f,.115f,.159f},.016f,.223f,.016f);
            part(Light,{-.373f,.287f,.159f},.094f,.067f,.013f,.94f,.12f,4);
        } else if(role==Traitor) {
            for(float side:{-1.f,1.f}) part(Rim,{side*.133f,.416f,0},.056f,.125f,.05f,.04f,-side*.39f,5);
            part(Rim,{-.27f,.06f,.17f},.089f,.014f,.028f);
            part(Light,{-.314f,.178f,.165f},.048f,.134f,.026f,.02f,.32f,4);
        } else {
            part(Rim,{-.282f,.071f,.17f},.109f,.018f,.037f,1,.19f,8);
            part(Light,{-.324f,.288f,.074f},.041f,.219f,.026f,.77f,.19f,4,-.443f);
            part(Light,{-.372f,.537f,-.046f},.032f,.061f,.020f,.016f,.19f,4,-.443f);
        }
        // 向上倾斜的盾牌，编号贴在盾面上。
        for(int layer:{0,1}) {
            float k=layer?.88f:1.f;
            auto paint=layer?Core:Rim;
            auto v=[&](float x,float y) {
                return Vector3Add(shield,Vector3RotateByQuaternion({k*x,k*y,layer?.013f:0.f},shieldRotation()));
            };
            Face front={v(-.171f,.126f),v(-.145f,-.082f),v(0,-.196f),v(.145f,-.082f),v(.171f,.126f),v(0,.17f)};
            Face back;
            for(auto a:front) back.push_back(Vector3Subtract(a,{0,.029f,.031f}));
            std::vector<Face> shell{front};
            for(int i=0;i<6;++i) {
                int j=(i+1)%6;
                shell.push_back({front[j],front[i],back[i],back[j]});
            }
            std::reverse(back.begin(),back.end());
            shell.push_back(back);
            solid(shell,paint);
        }
    }
    static constexpr Vector3 shield{.078f,-.078f,.236f};
    static Quaternion shieldRotation() { return QuaternionFromEuler(-.79f,0,0); }
};
float ease(float x) { x=std::clamp(x,0.f,1.f); return x*x*(3-2*x); }
}

void drawFigurine(const Camera3D& cam,Font font,Vector3 anchor,int value,::Color tint,float split,float lean,bool showcase,int role,float yaw) {
    static const std::array<Sculpt,paradox::Roles> models={
        Sculpt(0),Sculpt(1),Sculpt(2),Sculpt(3),Sculpt(4),Sculpt(5),Sculpt(6),
        Sculpt(7),Sculpt(8),Sculpt(9),Sculpt(10),Sculpt(11)};
    const auto& figure=models[role];
    if(split>=1) return;
    Vector3 view=Vector3Normalize(Vector3Subtract(cam.position,cam.target));
    Vector3 right=Vector3Normalize(Vector3CrossProduct(cam.up,view));
    auto center=Vector3Add(anchor,{0,.468f,0});
    // 甲胄沿用商店材质色，实战盾面保留红方标识。
    const ::Color inlay=value>0 && (!ColorIsEqual(tint,theme::PieceRed)) ? tint : ::Color{227,208,164,255};
    const auto core=value>0 && !showcase?theme::PieceRed:tint;
    auto shadeTint=[&](float k) { return ::Color{(unsigned char)(tint.r*k),(unsigned char)(tint.g*k),(unsigned char)(tint.b*k),255}; };
    const ::Color colors[]={tint,shadeTint(.38f),{227,208,164,255},{218,231,250,255},{(unsigned char)(core.r*.71f),(unsigned char)(core.g*.71f),(unsigned char)(core.b*.71f),255},{255,247,175,255},inlay};
    const auto key=Vector3Normalize({-.53f,.84f,.43f});
    const auto half=Vector3Normalize(Vector3Add(view,key));
    auto render=[&](const Shape& shape,int side) {
        float t=split;
        float flight=1-(1-t)*(1-t);
        float scale=1-ease((t-.48f)/.52f);
        float rot=lean+side*flight*1.21f;
        auto q=QuaternionFromEuler(side*t*.9f,yaw+side*flight*.62f+(value>0?.11f:-.27f),rot);
        Vector3 offset={-side*.66f*flight,side*.53f*flight+1.8f*t*(1-t)-.55f*t*t,.6f*flight};
        auto point=[&](Vector3 v) {
            auto p=Vector3Add(center,Vector3Scale(Vector3RotateByQuaternion(v,q),scale));
            p=Vector3Add(p,Vector3Add(Vector3Scale(right,offset.x),Vector3Add(Vector3Scale(cam.up,offset.y),Vector3Scale(view,offset.z))));
            rlVertex3f(p.x,p.y,p.z);
        };
        rlBegin(RL_TRIANGLES);
        for(auto& f:shape) {
            auto c=colors[f.paint];
            auto n=Vector3RotateByQuaternion(f.normal,q);
            float light=.48f+.57f*std::max(0.f,Vector3DotProduct(n,key));
            float gloss=std::pow(std::max(0.f,Vector3DotProduct(n,half)),28.f);
            float edge=1-std::abs(Vector3DotProduct(view,n));
            float shine=gloss*(f.paint==Core?18.f:148.f)+43*edge*edge;
            auto shade=[&](int b){return static_cast<unsigned char>(std::min(255.f,b*light+shine));};
            rlColor4ub(shade(c.r),shade(c.g),shade(c.b),255);
            point(f.a);point(f.b);point(f.c);
        }
        rlEnd();
        if(!side && value!=0) {
            auto rec=GetGlyphAtlasRec(font,'0'+std::abs(value));
            float h=.222f,w=h*rec.width/rec.height;
            rlSetTexture(font.texture.id);
            rlBegin(RL_QUADS);
            rlColor4ub(255,255,255,255);
            for(auto uv:{Vector2{0,0},Vector2{0,1},Vector2{1,1},Vector2{1,0}}) {
                rlTexCoord2f((rec.x+uv.x*rec.width)/font.texture.width,(rec.y+uv.y*rec.height)/font.texture.height);
                point(Vector3Add(Sculpt::shield,Vector3RotateByQuaternion({(uv.x-.5f)*w,(.5f-uv.y)*h+.009f,.018f},Sculpt::shieldRotation())));
            }
            rlEnd();
            rlSetTexture(0);
        }
    };
    if(split>0) { render(figure.upper,1); render(figure.lower,-1); }
    else render(figure.whole,0);
}

void drawSlash(Vector2 center,float unit,float elapsed) {
    if(elapsed<-.055f || elapsed>.43f) return;
    auto point=[&](float x,float y){return Vector2{center.x+unit*(.827f*x+.562f*y),center.y+unit*(-.562f*x+.827f*y)};};
    float t=std::max(0.f,elapsed/.43f);
    for(int i=0;i<14;++i) {
        float angle=2*PI*i/14+.27f;
        float r=(.15f+(1-(1-t)*(1-t))*(.91f+.17f*(i%4)));
        float x=r*std::cos(angle),y=r*std::sin(angle),w=.044f*(1-t);
        DrawTriangle(point(x-w,y-w),point(x,y+w),point(x+w*2,y-w),i%2?WHITE: ::Color{255,184,37,255});
    }
    float width=1-ease((elapsed-.048f)/.19f);
    if(width<=0) return;
    auto streak=[&](float thickness,float reach,::Color c) {
        float tip=reach*(2*ease((elapsed+.055f)/.085f)-1);
        auto a=point(-reach,0),b=point(tip,0),u=point((tip-reach)*.5f,-thickness*width),d=point((tip-reach)*.5f,thickness*width);
        DrawTriangle(a,d,b,c);
        DrawTriangle(a,b,u,c);
    };
    streak(.145f,1.55f,{16,16,16,255});
    streak(.107f,1.48f,{255,53,74,255});
    streak(.062f,1.39f,WHITE);
}
}
