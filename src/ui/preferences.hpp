#pragma once
#include "ui/button.hpp"
#include <filesystem>

namespace einstein::ui {
struct Preferences {
    int music=50, effects=50;
    bool motion=true, fullscreen=false;
};
const Preferences& preferences();
enum class Cue { Hover, Click, Switch, Roll, Select, Drop, Capture, Win, Loss, Count };
void cue(Cue event);
void scoreNote(int index);

class Settings {
public:
    explicit Settings(std::filesystem::path file);
    ~Settings();
    Settings(const Settings&)=delete;
    Settings& operator=(const Settings&)=delete;
    bool update(const Layout&,float dt);
    void draw(const Layout&,const Resources&) const;
private:
    std::filesystem::path path_;
    Button back_{{135,748,230,60},"BACK"};
    Button window_{{870,469,280,62},""};
    Button motion_{{870,592,280,62},""};
    int dragging_=-1;
    bool saved_=true;
    void save();
};
}
