#pragma once
#include "raylib.h"
#include <optional>

namespace einstein::ui {

// 使用窗口逻辑坐标，轻按容差不随 Retina 倍率或界面缩放改变。
inline bool withinTapSlop(Vector2 start, Vector2 point) {
    constexpr float radius = 10.f;
    const float dx = point.x - start.x, dy = point.y - start.y;
    return dx*dx + dy*dy <= radius*radius;
}

// 同一帧可以同时收到按下和松开，两者的鼠标坐标可能不同。
struct ClickFrame {
    std::optional<Vector2> press;
    std::optional<Vector2> release;
};

class MouseInput {
public:
    MouseInput();
    ~MouseInput();
    MouseInput(const MouseInput&) = delete;
    MouseInput& operator=(const MouseInput&) = delete;

    void beginFrame();
    void consumeLeftPress();
    static const ClickFrame& left();
    static const ClickFrame& right();
};
}
