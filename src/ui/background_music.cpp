#include "ui/preferences.hpp"
#include "ui/background_music.hpp"
#include "ui/mouse.hpp"
#include <filesystem>

namespace einstein::ui {
namespace {
Rectangle toggle(const Layout& l) { return l.rect(1376,838,48,46); }
}

BackgroundMusic::BackgroundMusic() {
    if (!IsAudioDeviceReady()) return;
    namespace fs=std::filesystem;
    // 常规曲目与五段原创首领循环均随包分发。
    // 不再读取 references/p5r_music（P5R 官方 OST，仅作本地参考）。
    const auto app=fs::path(GetApplicationDirectory());
    fs::path dir=app/"assets/bgm";
    std::error_code ec;
    if (!fs::is_directory(dir,ec)) {
        for (auto base : {app/"..",app/"../..",fs::path(".")}) {
            auto candidate=base/"assets/bgm";
            if (fs::is_directory(candidate,ec)) { dir=candidate; break; }
        }
    }
    if (!fs::is_directory(dir,ec)) return;
    constexpr const char* files[]={"funk_game_loop.ogg","funky_chunk.ogg","loopster.ogg",
        "newton.wav","pauli.wav","singularity.wav","maxwell.wav","laplace.wav"};
    static_assert(std::size(files)==Count);
    for (int i=0;i<Count;++i) {
        auto path=(dir/files[i]).string();
        if (!FileExists(path.c_str())) continue;
        auto& music=channels_[i].stream;
        music=LoadMusicStream(path.c_str());
        if (!IsMusicValid(music)) continue;
        music.looping=true;
        SetMusicVolume(music,0);
        available_=true;
    }
}

BackgroundMusic::~BackgroundMusic() {
    for (auto& ch:channels_)
        if (IsMusicValid(ch.stream)) UnloadMusicStream(ch.stream);
}

void BackgroundMusic::update(Screen page,float dt,int boss) {
    if (!available_) return;
    bool quiet=false;
    switch(page) {
        case Screen::MainMenu: case Screen::NewGame: current_=Menu; break;
        case Screen::Paradox:
            current_=boss>=1 && boss<=5 ? Track(Newton+boss-1) : Match;
            if(!IsMusicValid(channels_[current_].stream)) current_=Match;
            break;
        case Screen::Practice: case Screen::Playing: case Screen::Formation: current_=Match; break;
        case Screen::GameOver: current_=Result; break;
        default: quiet=true; break; // 暂停、说明、存档、确认框沿用当前音乐
    }
    if (!IsMusicValid(channels_[current_].stream)) {
        for (int i=0;i<Count;++i)
            if (IsMusicValid(channels_[i].stream)) { current_=Track(i); break; }
    }
    const float step=std::clamp(dt,0.f,.1f)/.65f;
    for (int i=0;i<Count;++i) {
        auto& ch=channels_[i];
        auto& stream=ch.stream;
        if (!IsMusicValid(stream)) continue;
        const float target=i==current_ ? (quiet ? .4f : 1.f) : 0.f;
        if (target==0 && ch.gain==0) continue;
        ch.gain+=std::clamp(target-ch.gain,-step,step);
        SetMusicVolume(stream,muted_ ? 0.f : .0064f*preferences().music*ch.gain);
        if (ch.gain==0 && target==0) {
            if (i>=Result) StopMusicStream(stream);
            else { PauseMusicStream(stream); ch.paused=true; }
            continue;
        }
        if (ch.paused) {
            ResumeMusicStream(stream);
            ch.paused=false;
        } else if (!IsMusicStreamPlaying(stream)) PlayMusicStream(stream);
        UpdateMusicStream(stream);
    }
}

void BackgroundMusic::handleInput(const Layout& l,MouseInput& mouse) {
    if (!available_) return;
    const auto press=MouseInput::left().press;
    const bool click=press && CheckCollisionPointRec(*press,toggle(l));
    if (click) mouse.consumeLeftPress();
    if (click || IsKeyPressed(KEY_M)) muted_=!muted_;
}

void BackgroundMusic::drawToggle(const Layout& l) const {
    if (!available_) return;
    const bool hover=CheckCollisionPointRec(GetMousePosition(),toggle(l));
    DrawRectanglePro(l.rect(1400,861,48,40),{l.size(24),l.size(20)},-6,theme::Panel);
    const auto color=hover ? theme::Cyan : theme::TextPrimary;
    DrawRectangleRec(l.rect(1385,856,8,11),color);
    DrawTriangle(l.position(1387,861),l.position(1399,872),l.position(1399,850),color);
    if (muted_) {
        for (int side:{-1,1})
            DrawLineEx(l.position(1404,861+side*5),l.position(1415,861-side*5),l.size(3),theme::AccentHover);
    } else {
        for (int radius:{9,15})
            DrawRing(l.position(1399,861),l.size(radius-3),l.size(radius),-45,45,12,color);
    }
}
}
