#pragma once
#include "raylib.h"
#include "rlgl.h"

namespace einstein::ui {
// 在当前窗口的逻辑坐标变换上叠加镜头，保留 BeginDrawing 建立的 Retina 缩放。
class CanvasTransform {
public:
    explicit CanvasTransform(Camera2D camera) {
        rlPushMatrix();
        rlTranslatef(camera.offset.x,camera.offset.y,0);
        rlRotatef(camera.rotation,0,0,1);
        rlScalef(camera.zoom,camera.zoom,1);
        rlTranslatef(-camera.target.x,-camera.target.y,0);
    }
    ~CanvasTransform() { rlPopMatrix(); }
    CanvasTransform(const CanvasTransform&)=delete;
    CanvasTransform& operator=(const CanvasTransform&)=delete;
};
}
