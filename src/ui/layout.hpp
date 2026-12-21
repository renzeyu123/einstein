#pragma once

#include "ui/theme.hpp"
#include <algorithm>

namespace einstein::ui {

struct Layout {
    float width = 0.0f;
    float height = 0.0f;
    float scale = 1.0f;
    float offsetX = 0.0f;
    float offsetY = 0.0f;

    // 每帧开始时调用。使用与鼠标坐标一致的窗口逻辑尺寸。
    void update() {
        width = static_cast<float>(GetScreenWidth());
        height = static_cast<float>(GetScreenHeight());

        const float scaleX = width / theme::DesignWidth;
        const float scaleY = height / theme::DesignHeight;
        scale = std::min(scaleX, scaleY);

        // 等比例缩放后，将设计区域放在窗口中央。
        offsetX = (width - theme::DesignWidth * scale) / 2.0f;
        offsetY = (height - theme::DesignHeight * scale) / 2.0f;
    }

    // 字号、间距和宽高只缩放，不加偏移。
    float size(float value) const {
        return value * scale;
    }

    Vector2 position(float x, float y) const {
        return {offsetX + size(x), offsetY + size(y)};
    }

    Rectangle rect(float x, float y, float w, float h) const {
        const Vector2 origin = position(x, y);
        return {origin.x, origin.y, size(w), size(h)};
    }

    // 将鼠标位置还原为设计坐标，保留设计区域外的坐标。
    Vector2 toDesign(Vector2 point) const {
        if (scale <= 0.0f) return {0.0f, 0.0f};
        return {(point.x - offsetX) / scale, (point.y - offsetY) / scale};
    }
};

} // namespace einstein::ui
