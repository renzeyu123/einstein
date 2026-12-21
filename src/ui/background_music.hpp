#pragma once
#include "ui/screen.hpp"
#include "ui/layout.hpp"
#include <array>

namespace einstein::ui {
class MouseInput;
class BackgroundMusic {
public:
    BackgroundMusic();
    ~BackgroundMusic();
    BackgroundMusic(const BackgroundMusic&) = delete;
    BackgroundMusic& operator=(const BackgroundMusic&) = delete;
    void update(Screen page,float dt,int boss=0);
    void handleInput(const Layout&,MouseInput&);
    void drawToggle(const Layout&) const;

private:
    enum Track { Menu, Match, Result, Newton, Pauli, Singularity, Maxwell, Laplace, Count };
    struct Channel {
        Music stream{};
        float gain=0;
        bool paused=false;
    };
    std::array<Channel,Count> channels_{};
    Track current_=Menu;
    bool available_=false;
    bool muted_=false;
};
}
