#pragma once

#include "raylib.h"
#include "ui/layout.hpp"
#include "ui/resources.hpp"
#include "ui/theme.hpp"

namespace einstein::ui {
    struct Button {
        Rectangle bounds{};
        const char* text="";

        bool hovered=false;
        bool pressed=false;
        bool enabled=true;
        bool selected=false;

        float hoverProgress=0.0f;

        float angle=theme::ButtonAngle;
        float hoverOffset = theme::HoverOffset;
        float hoverScale = theme::HoverScale;

        Vector2 pressPoint{};
        bool cameraControl=false;

        float focus() const;
        static float pulse(double seconds);
        static void drawClickEffect(const Layout& layout);
        bool update(const Layout& layout,float dt,Rectangle extraHitArea={});

        void draw(
            const Layout& layout,
            const Resources& resources, bool menuStyle=false
        ) const;
        
    };

}