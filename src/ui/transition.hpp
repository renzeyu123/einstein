#pragma once
#include "ui/layout.hpp"
#include "ui/screen.hpp"

namespace einstein::ui {
class PageTransition {
public:
    enum class Effect { None, Drop, Roll, Study, Archive, Rules, Pause, Confirm, Result, Resume, Star };
    void start(Screen from,Screen to);
    void advance(float dt);
    void finish() { elapsed_=duration_; }
    bool active() const { return elapsed_<duration_; }
    Effect effect() const { return active() ? effect_ : Effect::None; }
    bool dropping() const { return effect()==Effect::Drop; }
    float progress() const { return duration_>0 ? elapsed_/duration_ : 1.f; }
    float dropPosition() const { return reverse_ ? 1-progress() : progress(); }
    bool blocksInput() const { return active() && (dropping() || progress()<.9f); }
    // 只移动绘制坐标，按钮命中仍使用页面的最终布局。
    Layout stage(const Layout& layout,int row=-1) const;
    void draw(const Layout& layout) const;
private:
    float elapsed_=0,duration_=0;
    bool reverse_=false;
    Effect effect_=Effect::None;
};
}
