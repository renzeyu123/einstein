#pragma once
#include "raylib.h"

namespace einstein::ui {
// anchor 位于格面。split 为 0 时显示完整棋偶，正值为斜切后的归一化时间。
void drawFigurine(const Camera3D&,Font,Vector3 anchor,int piece,::Color tint,float split=0,float lean=0,bool showcase=false,int role=0,float yaw=0);
void drawSlash(Vector2 center,float unit,float elapsed);
}
