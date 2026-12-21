#include "ui/preferences.hpp"
#include "ui/mouse.hpp"
#include "ui/button.hpp"
#include <algorithm>
#include <cmath>

namespace einstein::ui
{
    namespace
    {

        // 保存最后一次成功操作的屏幕坐标，切页无需等待反馈结束。
        Vector2 clickPoint{};
        double clickTime = -1;

        float smoothstep(float t)
        {
            return t * t * (3.0f - 2.0f * t);
        }

        // 把鼠标绕按钮中心反向旋转，回到水平矩形中做命中测试。
        bool contains(const Button &button, Vector2 mouse, float progress)
        {
            const Rectangle &r = button.bounds;
            const float scale = 1.0f + (button.hoverScale - 1.0f) * progress;
            const float dx = mouse.x - (r.x + r.width / 2 + button.hoverOffset * progress);
            const float dy = mouse.y - (r.y + r.height / 2);
            const float a = button.angle * DEG2RAD;
            const float x = dx * std::cos(a) + dy * std::sin(a);
            const float y = dy * std::cos(a) - dx * std::sin(a);
            return std::abs(x) <= r.width * scale / 2 && std::abs(y) <= r.height * scale / 2;
        }

    } // namespace

    float Button::focus() const { return smoothstep(hoverProgress); }

    float Button::pulse(double seconds)
    {
        return .5f + .5f * std::cos(2*PI*std::fmod(seconds,theme::PulsePeriod)/theme::PulsePeriod);
    }

    void Button::drawClickEffect(const Layout& layout)
    {
        if (!preferences().motion) return;
        const float t = (GetTime()-clickTime)/theme::ClickDuration;
        if (t < 0 || t >= 1) return;
        // 开放中心的放射碎片，不遮住鼠标指向的新内容。
        for (int i=0; i<7; ++i) {
            const float a = i*2*PI/7-.38f;
            auto point = [&](float x,float y) {
                return Vector2{clickPoint.x+layout.size(x*std::cos(a)-y*std::sin(a)),
                               clickPoint.y+layout.size(x*std::sin(a)+y*std::cos(a))};
            };
            const float inner = 10 + t*38;
            const float outer = inner + (i%2 ? 17 : 29)*(1-t);
            const float half = 5*(1-t);
            const ::Color ink = i%3==0 ? theme::Cyan : i%3==1 ? theme::TextPrimary : theme::AccentHover;
            DrawTriangle(point(inner,-half),point(inner,half),point(outer,0),Fade(ink,1-t*t));
        }
    }

    bool Button::update(const Layout &layout, float dt, Rectangle extraHitArea)
    {
        if (!enabled)
        {
            hovered = false;
            pressed = false;
            hoverProgress = 0.0f;
            return false;
        }

        // 悬停按当前坐标显示，点击按事件发生时的坐标判断。
        const auto hit = [&](Vector2 point) {
            const auto mouse = layout.toDesign(point);
            if(extraHitArea.width>0 && CheckCollisionPointRec(mouse,extraHitArea)) return true;
            return contains(*this, mouse, 0) || contains(*this, mouse, smoothstep(hoverProgress));
        };
        const auto& input = MouseInput::left();
        if (input.press) {
            pressPoint = *input.press;
            pressed = hit(pressPoint);
        }
        // 只有从按钮内部按下才享有松手容差，避免相邻菜单项重复触发。
        const auto heldOver = [&](Vector2 point) {
            return hit(point) || (pressed && withinTapSlop(pressPoint,point));
        };
        const bool wasHovered=hovered;
        hovered = heldOver(GetMousePosition());
        const bool clicked = cameraControl ? (input.press && pressed)
                                             : (input.release && pressed && heldOver(*input.release));
        if (!wasHovered && hovered && !clicked && !pressed) cue(Cue::Hover);
        if (clicked) {
            cue(Cue::Click);
            clickPoint = cameraControl ? pressPoint : *input.release;
            clickTime = GetTime();
        }
        if (input.release) pressed = false;

        const float step = preferences().motion ? dt / theme::HoverDuration : 1.f;
        hoverProgress = std::clamp(hoverProgress + (hovered ? step : -step), 0.0f, 1.0f);
        return clicked;
    }

    void Button::draw(const Layout &layout, const Resources &resources,bool menuStyle) const
    {
        const float smooth = smoothstep(hoverProgress);
        const bool down = pressed && hovered;
        const float scale = down ? theme::PressedScale : 1 + (hoverScale - 1) * smooth;
        const Vector2 center = layout.position(
            bounds.x + bounds.width / 2 + hoverOffset * smooth,
            bounds.y + bounds.height / 2);
        const float width = layout.size(bounds.width * scale);
        const float height = layout.size(bounds.height * scale);


        const bool flash = hovered && !down && hoverProgress<1;
        const float wave = preferences().motion && smooth > 0 ? pulse(GetTime()) : 0;
        const float shadow = layout.size(down ? 2.f : theme::ShadowOffset);
        auto plate = [&](float dx,float dy,float w,float h,float tilt,::Color color) {
            DrawRectanglePro({center.x+dx,center.y+dy,w,h},{w/2,h/2},tilt,color);
        };
        plate(shadow,shadow,width,height,angle,theme::Panel);
        if (smooth > 0) {
            plate(layout.size(4+4*wave),layout.size(3),width,height,angle-2,
                  Fade(theme::Cyan,smooth));
            plate(-layout.size(4),-layout.size(1+3*wave),width,height,angle+2,
                  Fade(theme::AccentHover,smooth));
        }
        const ::Color base = cameraControl ? theme::BackgroundLight : selected ? theme::Accent : theme::TextPrimary;
        const ::Color bg = !enabled ? theme::BackgroundLight : down ? theme::AccentPressed :
                           flash ? theme::Panel : ColorLerp(base,theme::AccentHover,smooth);
        plate(0,0,width,height,angle,bg);
        if (smooth > 0) {
            const float a = angle*DEG2RAD;
            auto point = [&](float x,float y) {
                return Vector2{center.x+width*x*std::cos(a)-height*y*std::sin(a),
                               center.y+width*x*std::sin(a)+height*y*std::cos(a)};
            };
            DrawTriangle(point(-.49f,-.47f),point(-.48f,.28f),
                         point(-.39f+.045f*wave,-.24f),Fade(theme::Cyan,smooth));
            DrawTriangle(point(.48f,-.32f),point(.39f-.045f*wave,.42f),
                         point(.49f,.48f),Fade(theme::TextPrimary,smooth));
        }
        const ::Color textColor = !enabled ? theme::TextDisabled :
            cameraControl || selected || flash || down || smooth>.5f ? theme::TextPrimary : theme::Background;
        if (resources.lettering(text,center,height*(cameraControl?.65f:.81f),width*.9f,angle,true,
                                enabled?1.f:.48f,flash ? theme::AccentHover : theme::TextPrimary))
            return;
        if(menuStyle && resources.posterText(text,center,height*.78f,width*.88f,angle,textColor,true,true))
            return;
        const float fontSize = layout.size((cameraControl ? 25.f : theme::MenuSize) * scale);
        const float spacing = layout.size(3.0f * scale);
        const Font &font = resources.font();
        const Vector2 size = MeasureTextEx(font, text, fontSize, spacing);
        DrawTextPro(font, text, center, {size.x / 2, size.y / 2},
                    angle, fontSize, spacing, textColor);
    }

} // namespace einstein::ui
