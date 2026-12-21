#include "ui/preferences.hpp"
#include "ui/mouse.hpp"
#include "ui/menu.hpp"
#include <fstream>
#include <cmath>
#include <array>

namespace einstein::ui {
namespace {
Preferences prefs;
std::array<Sound,8> notes{};
Sound sounds[int(Cue::Count)]{};
constexpr const char* names[]={"hover_01","confirm_01","whoosh_fast_01","dice_roll_01",
    "piece_select_01","piece_place_01","capture_enemy_01","victory_01","defeat_01"};
static_assert(sizeof(names)/sizeof(*names)==int(Cue::Count));
Rectangle slider(int i) { return {592,228.f+120*i,474,64}; }
}
const Preferences& preferences() { return prefs; }

void cue(Cue event) {
    Sound s=sounds[int(event)];
    if (!prefs.effects || !IsSoundValid(s)) return;
    if (event==Cue::Hover && IsSoundPlaying(s)) return;
    const float gain=event==Cue::Hover?.18f:event==Cue::Switch?.33f:.62f;
    SetSoundVolume(s,prefs.effects*.01f*gain);
    PlaySound(s);
}

void scoreNote(int index) {
    if(!prefs.effects || index<0 || index>=int(notes.size())) return;
    auto s=notes[index];
    if(!IsSoundValid(s)) return;
    SetSoundVolume(s,prefs.effects*.003f);
    PlaySound(s);
}

Settings::Settings(std::filesystem::path file):path_(std::move(file)) {
    Preferences loaded;
    std::ifstream in(path_);
    prefs={};
    if (in>>loaded.music>>loaded.effects>>loaded.motion>>loaded.fullscreen &&
        loaded.music>=0 && loaded.music<=100 && loaded.effects>=0 && loaded.effects<=100)
        prefs=loaded;
    if (prefs.fullscreen!=IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE)) ToggleBorderlessWindowed();
    if (!IsAudioDeviceReady()) return;
    // 短促的上行琶音，最后两个音用于计分落点和超额奖励。
    constexpr float hz[]={330,392,494,587,659,784,988,1175};
    std::array<short,14400> pcm{};
    for(int k=0;k<int(notes.size());++k) {
        for(int j=0;j<int(pcm.size());++j) {
            float t=j/48000.f, a=2*PI*hz[k]*t;
            float envelope=std::min(1.f,t*260)*std::exp(-18*t)*std::min(1.f,(.3f-t)*80);
            pcm[j]=short(19000*envelope*(std::sin(a)+.32f*std::sin(2*a)+.16f*std::sin(3*a)));
        }
        notes[k]=LoadSoundFromWave(Wave{unsigned(pcm.size()),48000,16,1,pcm.data()});
    }
    for (int i=0;i<int(Cue::Count);++i) {
        auto path=std::filesystem::path(GetApplicationDirectory())/"assets/sfx"/(std::string(names[i])+".ogg");
        if (FileExists(path.string().c_str())) sounds[i]=LoadSound(path.string().c_str());
    }
}
Settings::~Settings() {
    for(auto& s:notes) { if(IsSoundValid(s)) UnloadSound(s); s={}; }
    for (auto& s:sounds) {
        if (IsSoundValid(s)) UnloadSound(s);
        s={};
    }
}
void Settings::save() {
    std::error_code ec;
    std::filesystem::create_directories(path_.parent_path(),ec);
    std::ofstream out(path_);
    out<<prefs.music<<' '<<prefs.effects<<' '<<prefs.motion<<' '<<prefs.fullscreen<<'\n';
    out.close();
    saved_=bool(out);
}
bool Settings::update(const Layout& l,float dt) {
    const auto& input=MouseInput::left();
    bool hover=false;
    for(int i=0;i<2;++i) {
        auto r=slider(i);
        r.x-=12; r.width+=24;
        if (input.press && CheckCollisionPointRec(l.toDesign(*input.press),r)) dragging_=i;
        hover|=CheckCollisionPointRec(l.toDesign(GetMousePosition()),r);
    }
    if (dragging_>=0) {
        auto r=slider(dragging_);
        float x=l.toDesign(input.release.value_or(GetMousePosition())).x;
        (dragging_==0?prefs.music:prefs.effects)=std::clamp(int(100*(x-r.x)/r.width+.5f),0,100);
        if (input.release || !IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
            dragging_=-1;
            save();
            cue(Cue::Click);
        }
        return false;
    }
    if (window_.update(l,dt)) {
        ToggleBorderlessWindowed();
        prefs.fullscreen=IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE);
        save();
    }
    if (motion_.update(l,dt)) { prefs.motion=!prefs.motion; save(); }
    bool leave=back_.update(l,dt);
    SetMouseCursor(hover||window_.hovered||motion_.hovered||back_.hovered ?
        MOUSE_CURSOR_POINTING_HAND:MOUSE_CURSOR_DEFAULT);
    return leave;
}
void Settings::draw(const Layout& l,const Resources& r) const {
    using namespace theme;
    drawMenuBackground(l,r);
    DrawRectangleRec({0,0,l.width,l.height},Fade(Panel,.72f));
    DrawRectanglePro(l.rect(85,133,1240,640),{},-3,Accent);
    DrawRectanglePro(l.rect(112,100,1210,615),{},-1,Panel);
    const bool cn=r.hasChinese();
    auto text=[&](const char* s,float x,float y,float size,::Color color) {
        DrawTextPro(r.font(),s,l.position(x,y),{},-2,l.size(size),l.size(1),color);
    };
    DrawTextPro(r.latin(),"OPTIONS",l.position(133,47),{},-5,l.size(108),l.size(2),TextPrimary);
    const char* labels[]={"背景音乐","交互音效","全屏显示","动画效果"};
    const char* namesEn[]={"MUSIC","EFFECTS","FULLSCREEN","ANIMATION"};
    for(int i=0;i<4;i++){
        float y=260+120*i;
        DrawTextEx(r.digits(),TextFormat("0%d",i+1),l.position(170,y-31),l.size(55),1,AccentHover);
        text(cn?labels[i]:namesEn[i],261,y-22,38,TextPrimary);
        if (i>=2) continue;
        int value=i==0?prefs.music:prefs.effects;
        auto s=slider(i);
        DrawRectangleRec(l.rect(s.x,y-9,s.width,18),TextDisabled);
        DrawRectangleRec(l.rect(s.x,y-9,s.width*value/100,18),AccentHover);
        DrawRectanglePro(l.rect(s.x+s.width*value/100,y,18,42),{l.size(9),l.size(21)},9,TextPrimary);
        text(TextFormat("%d%%",value),1112,y-20,31,TextPrimary);
    }
    auto toggle=[&](Button b,bool on) {
        b.selected=on;
        b.text=cn?(on?"开启":"关闭"):(on?"ON":"OFF");
        b.draw(l,r);
    };
    toggle(window_,prefs.fullscreen);
    toggle(motion_,prefs.motion);
    Button back=back_;
    back.text=cn?"返回":"BACK";
    back.draw(l,r);
    if (!saved_) text(cn?"保存失败":"SAVE FAILED",560,632,24,AccentHover);
}
}
