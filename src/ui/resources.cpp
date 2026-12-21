#include "ui/resources.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace einstein::ui
{
    namespace
    {
        constexpr char kMenuText[] =
#include "ui_chars.inc"
        ;

        Texture2D loadSheet(const char* name)
        {
            const auto path = std::filesystem::path(GetApplicationDirectory()) / "assets" / name;
            auto sheet = LoadTexture(path.string().c_str());
            if (IsTextureValid(sheet)) {
                GenTextureMipmaps(&sheet);
                SetTextureFilter(sheet,TEXTURE_FILTER_TRILINEAR);
            }
            return sheet;
        }

        Font loadDisplayFont(const char* name, int size)
        {
            const auto path = std::filesystem::path(GetApplicationDirectory()) / "assets/fonts" / name;
            Font font = LoadFontEx(path.string().c_str(),size,nullptr,0);
            if (!IsFontValid(font) || font.texture.id == GetFontDefault().texture.id)
                return GetFontDefault();
            SetTextureFilter(font.texture,TEXTURE_FILTER_BILINEAR);
            return font;
        }

        // 只加载界面需要的字形，避免把整套中文字体都放进显存。
        Font loadUiFont()
        {
            int count = 0;
            const std::string text = kMenuText;
            int *raw = LoadCodepoints(text.c_str(), &count);
            if (!raw || count <= 0)
            {
                UnloadCodepoints(raw);
                return {};
            }
            std::vector<int> codepoints(raw, raw + count);
            UnloadCodepoints(raw);

            for (int ch = 32; ch <= 126; ++ch)
                codepoints.push_back(ch);
            std::sort(codepoints.begin(), codepoints.end());
            codepoints.erase(std::unique(codepoints.begin(), codepoints.end()), codepoints.end());

            const auto folder = std::filesystem::path(GetApplicationDirectory()) / "assets/fonts";
            for (auto name : {"UI-Body.ttf","NotoSansSC-Black.ttf"}) {
                Font f = LoadFontEx((folder/name).string().c_str(),112,codepoints.data(),
                                    static_cast<int>(codepoints.size()));
                if (IsFontValid(f) && f.texture.id != GetFontDefault().texture.id) return f;
            }
            return {};
        }
    }

    Resources::Resources()
    {
        digits_ = loadDisplayFont("barlow_condensed_black.ttf",160);
        latin_ = loadDisplayFont("anton_regular.ttf",96);
        dealer_=loadSheet("professor.png");
        posterInk_=LoadShaderFromMemory(nullptr,R"GLSL(#version 330
            in vec2 fragTexCoord;
            in vec4 fragColor;
            uniform sampler2D texture0;
            uniform vec4 boundary;
            out vec4 finalColor;
            void main() {
                vec4 texel=texture(texture0,fragTexCoord);
                float light=texel.r;
                bool left=dot(gl_FragCoord.xy,boundary.xy)<boundary.z;
                vec3 black=vec3(.063);
                vec3 grey=vec3(.76);
                vec3 red=vec3(.88,.035,.10);
                vec3 rgb;
                if (boundary.w<1.5)
                    rgb=mix(black,left ? red : vec3(.77),light);
                else if (boundary.w<2.5)
                    rgb=mix(black,left ? grey : red,smoothstep(.12,.68,light));
                else if (boundary.w<3.5)
                    rgb=left ? texel.rgb : mix(vec3(.96),black,light);
                else if (boundary.w<4.5)
                    rgb=left ? black : vec3(.96);
                else
                    rgb=mix(vec3(.69,.055,.11),vec3(1.),light);
                finalColor=vec4(rgb,texel.a)*fragColor;
            }
        )GLSL");
        arm_=loadSheet("palm.png");
        font_ = loadUiFont();
        hasChinese_ = IsFontValid(font_) &&
                      IsTextureValid(font_.texture) &&
                      font_.texture.id != GetFontDefault().texture.id;

        if (hasChinese_)
        {
            menuType_ = loadSheet("menu_type.png");
            lettering_ = loadSheet("ui_type.png");
            posterType_ = loadSheet("paradox_type.png");
            SetTextureFilter(
                font_.texture,
                TEXTURE_FILTER_BILINEAR);
        }
        else
        {
            TraceLog(LOG_WARNING, "Chinese font unavailable");

            font_ = GetFontDefault();
        }
    }

    // 与主菜单相同的三套中文、两套英文。按完整字串测宽后再旋转排版。
    bool Resources::posterText(const char* text,Vector2 anchor,float height,float maxWidth,
                               float angle,::Color ink,bool centered,bool display) const {
        if(!IsTextureValid(posterType_) || !text || !*text) return false;
        struct Glyph { int code; Rectangle faces[3]; };
        static constexpr Glyph table[]={
#include "paradox_type.inc"
        };
        struct Cut { Rectangle src; float x,y,w,h,tilt; bool tile; };
        Cut cuts[128];
        int count=0;
        const int len=GetCodepointCount(text);
        const bool shortWord=len<=7;
        const bool strong=display || shortWord;
        const float variation=strong?1.f:.28f;
        float cursor=0;
        constexpr float heights[]={1,.79f,.94f,.87f,1,.81f,.96f};
        constexpr float shifts[]={0, .05f,-.045f,.045f,-.014f,.02f,-.03f};
        constexpr float tilts[]={-4,6,-3,4,-5,3,1};
        for(auto c=text;*c;) {
            int bytes=0;
            int code=GetCodepointNext(c,&bytes);
            c+=bytes;
            if(code==' ') {cursor+=.26f; continue;}
            auto g=std::lower_bound(std::begin(table),std::end(table),code,
                                    [](const Glyph& entry,int cp){return entry.code<cp;});
            if(g==std::end(table) || g->code!=code || count>=128) return false;
            int i=count%7;
            bool latin=code<128;
            bool number=code>='0' && code<='9';
            int face=latin?int(i%2 && !number):(strong?i%3:0);
            auto src=g->faces[face];
            bool small=code=='.'||code==','||code==0x3002||code==0xff0c||code==0x3001;
            float size=(.92f+variation*(heights[i]-.92f))*(display?.87f:.82f);
            float w=latin?size*std::clamp(src.width/src.height,.22f,.99f):size;
            float h=latin?size:size*std::min(1.f,src.height/46.f);
            if(small) w=h=.15f;
            if(code=='-' || code=='+' || code=='=') { w=.5f; h=code=='+'?.52f:.15f; }
            bool tile=strong && len>1 && i==1 && !small && !number && (code>127 || (code>='A' && code<='Z'));
            float pad=tile?.066f:0;
            cuts[count++]={src,cursor+w*.5f+pad,.5f+(small?.27f:shifts[i]*variation),
                           w,h,tilts[i]*variation,tile};
            cursor+=w+2*pad+(latin?.065f:.094f);
        }
        float unit=std::min(height,maxWidth/std::max(.1f,cursor));
        float ca=std::cos(angle*DEG2RAD),sa=std::sin(angle*DEG2RAD);
        for(int j=0;j<count;++j) {
            auto& cut=cuts[j];
            float x=(cut.x-(centered?cursor*.5f:0))*unit;
            float y=(cut.y-.5f)*unit+(centered?0:height*.5f);
            Rectangle dest={anchor.x+x*ca-y*sa,anchor.y+x*sa+y*ca,unit*cut.w,unit*cut.h};
            float tilt=angle+cut.tilt;
            auto color=ink;
            if(cut.tile) {
                float w=dest.width+unit*.12f,h=dest.height+unit*.124f;
                DrawRectanglePro({dest.x,dest.y,w,h},{w*.5f,h*.5f},tilt,ink);
                color=ink.r+ink.g+ink.b<220?WHITE:BLACK;
                color.a=ink.a;
            }
            DrawTexturePro(posterType_,cut.src,dest,{dest.width*.5f,dest.height*.5f},tilt,color);
        }
        return true;
    }

    bool Resources::lettering(const char* text, Vector2 anchor, float height, float maxWidth,
                              float angle, bool centered, float opacity, ::Color tint) const
    {
        if (!IsTextureValid(lettering_)) return false;
        struct Entry { std::string_view label; Rectangle source; };
        static constexpr Entry entries[] = {
#include "ui_type.inc"
        };
        for (const auto& entry : entries) {
            if (entry.label != text) continue;
            const auto src = entry.source;
            const float scale = std::min(height/src.height,maxWidth/src.width);
            const float w = scale*src.width, h = scale*src.height;
            const Vector2 origin = centered ? Vector2{w/2,h/2} : Vector2{};
            DrawTexturePro(lettering_,src,{anchor.x,anchor.y,w,h},origin,angle,Fade(tint,opacity));
            return true;
        }
        return false;
    }

    Resources::~Resources()
    {
        for (auto f : {digits_,latin_})
            if (f.texture.id != GetFontDefault().texture.id) UnloadFont(f);
        if (IsShaderValid(posterInk_)) UnloadShader(posterInk_);
        if (IsTextureValid(dealer_)) UnloadTexture(dealer_);
        if (IsTextureValid(arm_)) UnloadTexture(arm_);
        if (IsTextureValid(lettering_)) UnloadTexture(lettering_);
        if (IsTextureValid(posterType_)) UnloadTexture(posterType_);
        if (IsTextureValid(menuType_)) UnloadTexture(menuType_);
        if (hasChinese_)
        {
            UnloadFont(font_);
        }
    }
}