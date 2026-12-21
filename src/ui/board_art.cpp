#include <algorithm>
#include "ui/board_art.hpp"
#include "raymath.h"
#include "rlgl.h"
#include <cmath>
#include <vector>

namespace einstein::ui {
namespace {
// 圆角方形沿高度扫掠，上下倒角共用连续的曲面法线。
Mesh bevel(float half,float height,float corner,float edge) {
    struct Vertex { Vector3 p,n; };
    std::vector<Vertex> verts;
    std::vector<unsigned short> indices;
    constexpr int segments=8, stride=4*(segments+1);
    for(int side : {-1,1}) for(int j=0;j<=5;++j) {
        const float t=(side<0 ? j-5 : j)*PI/10;
        const float r=corner-edge+edge*std::cos(t);
        const float y=side*(height-edge)+edge*std::sin(t);
        for(int k=0;k<4;++k) for(int i=0;i<=segments;++i) {
            float a=(k+float(i)/segments)*PI/2;
            float x=std::cos(a),z=std::sin(a);
            float cx=(k==0||k==3 ? 1:-1)*(half-corner);
            float cz=(k<2 ? 1:-1)*(half-corner);
            verts.push_back({{cx+x*r,y,cz+z*r},{x*std::cos(t),std::sin(t),z*std::cos(t)}});
        }
    }
    auto tri=[&](int a,int b,int c){ for(int v : {a,b,c}) indices.push_back(v); };
    const int last=int(verts.size())-stride;
    for(int i=0;i<stride;++i) {
        int next=(i+1)%stride;
        for(int row=0;row<last;row+=stride) {
            int a=row+i,b=row+next;
            tri(a,a+stride,b+stride);
            tri(a,b+stride,b);
        }
        if(i>0 && next!=0) {
            tri(0,i,next);
            tri(last,last+next,last+i);
        }
    }
    Mesh mesh{};
    mesh.vertexCount=int(verts.size());
    mesh.triangleCount=int(indices.size()/3);
    mesh.vertices=static_cast<float*>(MemAlloc(verts.size()*3*sizeof(float)));
    mesh.normals=static_cast<float*>(MemAlloc(verts.size()*3*sizeof(float)));
    mesh.indices=static_cast<unsigned short*>(MemAlloc(indices.size()*sizeof(unsigned short)));
    std::copy(indices.begin(),indices.end(),mesh.indices);
    int n=0;
    for(auto v:verts) {
        for(float f:{v.p.x,v.p.y,v.p.z}) mesh.vertices[n++]=f;
        int m=n-3;
        for(float f:{v.n.x,v.n.y,v.n.z}) mesh.normals[m++]=f;
    }
    UploadMesh(&mesh,false);
    return mesh;
}

constexpr auto vertex=R"glsl(#version 330
in vec3 vertexPosition;
in vec3 vertexNormal;
uniform mat4 mvp,matModel;
out vec3 local,world,normal;
void main(){
    local=vertexPosition;
    world=(matModel*vec4(local,1)).xyz;
    normal=vertexNormal;
    gl_Position=mvp*vec4(local,1);
}
)glsl";

constexpr auto fragment=R"glsl(#version 330
in vec3 local,world,normal;
uniform vec4 colDiffuse;
uniform int surface,count;
uniform vec3 viewDir,centers[12];
out vec4 result;
float rounded(vec2 p,float c){
    vec2 q=abs(p)-c;
    return length(max(q,0.0))+min(max(q.x,q.y),0.0)+c;
}
float stripe(float x,float w){
    float aa=max(fwidth(x)*.6,.001);
    return 1.-smoothstep(w-aa,w+aa,abs(x));
}
float grain(vec2 p){
    vec3 a=fract(p.xyx*vec3(.1031,.1030,.0973));
    a+=dot(a,a.yzx+33.33);
    return fract((a.x+a.y)*a.z)-.5;
}
void main(){
    vec3 n=normalize(normal);
    vec3 light=normalize(vec3(-.55,1.,-.48));
    vec3 ray=reflect(-viewDir,n);
    vec3 base=colDiffuse.rgb;
    float gloss=.26;
    vec2 uv=world.xz+world.y*vec2(.27,.9);
    float noise=grain(floor(uv*185.));
    float brush=grain(floor(uv*vec2(5.,330.)));
    float shadow=1.;
    if(surface==0){
        float rim=rounded(local.xz,2.61);
        base+=.042*brush+.022*noise;
        base=mix(base,vec3(.88,.012,.12),stripe(local.y+.023,.039));
        base=mix(base,vec3(.88,.82,.72),stripe(rim-2.742,.013));
        base=mix(base,vec3(.95,.035,.15),stripe(rim-2.531,.012));
        if(local.y<-.17){
            float d=abs(local.x)+abs(local.z);
            base+=vec3(.52,.008,.05)*(stripe(d-1.,.055)+stripe(d-1.18,.014));
        }
        gloss=.48;
    }else if(surface==1){
        base+=noise*.04+brush*.018+.02*sin(uv.x*3.+uv.y);
        float border=rounded(local.xz,.435);
        base*=1.-.17*stripe(border-.454,.005);
        // CPU 已筛出投影与当前格相交的棋子。
        for(int i=0;i<count;i++){
            vec2 p=world.xz-centers[i].xz;
            float h=centers[i].y;
            float dist=rounded(p-vec2(.064,.081)*(1.+h),.21);
            float penumbra=.085+.26*h;
            shadow*=1.-.48*(1.-smoothstep(.32-penumbra,.36+penumbra,dist))/(1.+h);
            shadow*=1.-.48*(1.-smoothstep(.32,.394,rounded(p,.23)))*exp(-8.*h);
        }
    }else{
        float r=rounded(local.xz,.212);
        float band=stripe(local.y+.083,.024);
        base*=.88+.21*n.y+.11*(local.z-local.x);
        base=mix(base,vec3(.044,.043,.071),band);
        base=mix(base,vec3(.96,.79,.48),stripe(local.y+.079,.006));
        if(local.y>.164) {
            base=mix(base,vec3(.99,.91,.75),stripe(r-.265,.007));
            base*=1.-.24*stripe(r-.249,.004);
            base+=.085*(1.-smoothstep(-.12,-.095,local.x*.47+local.z));
        }
        // 主要高光留在倒角，顶面保留数字的对比度。
        gloss=mix(.72,.155,smoothstep(.89,1.,n.y));
    }
    float diffuse=.52+.57*max(dot(n,light),0.)+.085*n.y;
    float fresnel=pow(1.-clamp(dot(viewDir,n),0.,1.),4.);
    float spot=pow(max(dot(ray,light),0.),32.);
    float panel=smoothstep(.89,.96,dot(ray,normalize(vec3(.82,.41,-.58))));
    float strip=1.-smoothstep(.035,.14,abs(ray.x+.34*ray.z+.31+world.x*.06));
    vec3 spec=vec3(1.,.954,.88)*spot+vec3(.72,.86,1.)*(panel+.36*strip+.48*fresnel);
    result=vec4((base*diffuse+spec*gloss)*shadow,1.);
}
)glsl";
}

BoardArt::BoardArt()
    : meshes_{bevel(2.8f,.18f,.19f,.055f),bevel(.49f,.032f,.055f,.022f),
              bevel(.357f,.17f,.145f,.064f)},material_(LoadMaterialDefault()) {
    Shader s=LoadShaderFromMemory(vertex,fragment);
    material_.shader=s;
    view_=GetShaderLocation(s,"viewDir");
    pieces_=GetShaderLocation(s,"centers[0]");
    count_=GetShaderLocation(s,"count");
    surface_=GetShaderLocation(s,"surface");
}

BoardArt::~BoardArt() {
    for(auto mesh:meshes_) UnloadMesh(mesh);
    UnloadMaterial(material_);
}

void BoardArt::light(Vector3 view) const {
    SetShaderValue(material_.shader,view_,&view,SHADER_UNIFORM_VEC3);
}

void BoardArt::tile(Vector3 center,::Color color,const Vector3* pieces,int count) const {
    // 用格子半宽和软阴影的最大覆盖范围剔除远处棋子，包括飞行中的投影偏移。
    Vector3 nearby[12];
    int used=0;
    for (int i=0;i<count && used<12;++i) {
        const auto p=pieces[i];
        const float reach=.49f+.36f+.085f+.26f*p.y+.081f*(1+p.y);
        if (std::abs(p.x-center.x)<=reach && std::abs(p.z-center.z)<=reach)
            nearby[used++]=p;
    }
    SetShaderValue(material_.shader,count_,&used,SHADER_UNIFORM_INT);
    if (used) SetShaderValueV(material_.shader,pieces_,nearby,SHADER_UNIFORM_VEC3,used);
    draw(Tile,center,color);
}

void BoardArt::draw(Surface surface,Vector3 center,::Color color,float scale) const {
    int kind=surface;
    SetShaderValue(material_.shader,surface_,&kind,SHADER_UNIFORM_INT);
    material_.maps[MATERIAL_MAP_DIFFUSE].color=color;
    Matrix model=MatrixTranslate(center.x,center.y,center.z);
    model.m0=model.m5=model.m10=scale;
    DrawMesh(meshes_[kind],material_,model);
}

// 将字体图集直接贴在实体表面，近处棋子能自然遮住远处的数字。
void BoardArt::digit(Font font,int value,Vector3 center,Vector3 right,float height,::Color color) const {
    Rectangle r=GetGlyphAtlasRec(font,'0'+value);
    if(r.height<=0) return;
    Vector3 down={-right.z,0,right.x};
    auto point=[&](float s,float t){
        auto p=Vector3Add(center,Vector3Add(Vector3Scale(right,(s-.5f)*height*r.width/r.height),
                                           Vector3Scale(down,(t-.5f)*height)));
        rlTexCoord2f((r.x+s*r.width)/font.texture.width,(r.y+t*r.height)/font.texture.height);
        rlVertex3f(p.x,p.y,p.z);
    };
    rlSetTexture(font.texture.id);
    rlBegin(RL_QUADS);
    rlColor4ub(color.r,color.g,color.b,color.a);
    point(0,0); point(0,1); point(1,1); point(1,0);
    rlEnd();
    rlSetTexture(0);
}
}
