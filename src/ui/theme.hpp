#pragma once
#include "raylib.h"

namespace einstein::ui::theme {

// 显式使用 Raylib 的颜色类型，避免与棋局的 Color 枚举混淆。
inline constexpr ::Color Background = {16, 16, 16, 255};
inline constexpr ::Color BackgroundLight = {37, 37, 37, 255};
inline constexpr ::Color Panel = {8, 8, 8, 255};
inline constexpr ::Color Overlay = {0, 0, 0, 180};
inline constexpr ::Color TextPrimary = {255, 255, 255, 255};
inline constexpr ::Color TextSecondary = {208, 208, 208, 255};
inline constexpr ::Color TextDisabled = {103, 103, 103, 255};
// 参照 P5R 实机帧采样（menu_open/submenu 红色像素中位值 159-167,0,24-29）调暗。
// 原先 230,0,45 过亮，画面红色面积偏大时显得刺眼。
inline constexpr ::Color Accent = {170, 0, 30, 255};
// 悬停高亮保留亮红，形成"平时暗、悬停亮"的对比。
inline constexpr ::Color AccentHover = {255, 23, 68, 255};
inline constexpr ::Color AccentPressed = {120, 0, 22, 255};
inline constexpr ::Color Divider = TextPrimary;
inline constexpr ::Color PieceRed = {230, 33, 54, 255};
inline constexpr ::Color PieceBlue = {23, 105, 224, 255};
inline constexpr ::Color PieceNumber = TextPrimary;

inline constexpr float TitleSize = 102.0f;
inline constexpr float SubtitleSize = 24.0f;
inline constexpr float MenuSize = 36.0f;
inline constexpr float HeadingSize = 32.0f;
inline constexpr float BodySize = 20.0f;
inline constexpr float CaptionSize = 16.0f;
inline constexpr float SmallSize = 14.0f;

inline constexpr float DesignWidth = 1440.0f;
inline constexpr float DesignHeight = 900.0f;
inline constexpr float MenuLeft = 120.0f;
inline constexpr float MenuTop = 280.0f;
inline constexpr float MenuItemWidth = 280.0f;
inline constexpr float MenuItemHeight = 56.0f;
inline constexpr float MenuItemGap = 12.0f;
inline constexpr float CornerRadius = 12.0f;

// P5R 选中项水平位移约为屏宽 3-5%（1080p 下 50-60px），1440 设计稿下约 40-60。
inline constexpr float HoverOffset = 40.0f;
inline constexpr float HoverDuration = 0.08f;
inline constexpr float PulsePeriod = 0.45f;
inline constexpr float ClickDuration = 0.15f;
inline constexpr ::Color Cyan = {38, 235, 233, 255};
inline constexpr float HoverScale = 1.08f;
inline constexpr float PressedScale = 0.94f;
inline constexpr float ButtonAngle = -5.0f;
inline constexpr float ShadowOffset = 6.0f;
inline constexpr float TransitionDuration = 0.30f;
inline constexpr float CameraDuration = 0.85f;

} // namespace einstein::ui::theme
