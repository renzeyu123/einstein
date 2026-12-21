#pragma once
#include "game/game_controller.hpp"
#include <optional>
#include "ui/board_art.hpp"
#include "ui/layout.hpp"
#include "ui/button.hpp"
#include "ui/resources.hpp"

namespace einstein::ui {

// 相机和动画只保存显示状态，棋盘始终从 GameState 读取。
class BoardScene {
public:
    BoardScene();
    void reset();
    bool faceUp() const;
    std::optional<Vector2> tap() const { return tap_; }
    Vector2 pointer() const {
        if (start_ && !dragging_) return *start_;
        return tap_.value_or(GetMousePosition());
    }
    void animate(Move move,int captured=0);
    void finishMove() { flight_ = 1; }
    bool moving() const { return flight_ < 1; }
    bool update(const Layout& layout, float dt, Pos selected,const GameController* play=nullptr);
    std::optional<Pos> dragSource() const { return dragging_ || drop_ ? source_ : std::nullopt; }
    std::optional<Pos> drop() const { return drop_; }
    // 相机控制和坐标投影也供独立场景测试使用。
    void setOrientation(Quaternion orientation);
    Vector2 squareCenter(const Layout& layout,Pos square) const;
    Pos pick(const Layout& layout, const GameController& controller, Vector2 mouse, Pos selected) const;
    void draw(const Layout& layout, const Resources& resources, const GameController& controller,
              Pos selected, Pos hover, bool rolling=false) const;

private:
    BoardArt art_;
    static Quaternion home();
    Vector2 marker(const Camera3D& cam,Pos square,bool occupied,float unit) const;
    Vector2 project(Vector3 position, const Camera3D& cam) const;
    Ray pointerRay(Vector2 mouse, const Camera3D& cam) const;
    Quaternion orientation_ = home(), target_ = orientation_;
    std::optional<Vector2> start_, tap_;
    std::optional<Pos> source_,drop_;
    Quaternion dragOrigin_ = home();
    bool right_ = false, focused_ = false;
    float zoom_ = 1;
    float lift_[5][5]{};
    Move move_{};
    int captured_=0;
    float flight_ = 1;
    // 世界坐标以棋子底面为基准，和阴影着色器一致。
    Vector3 dragPosition_{}, launch_{};
    bool settling_ = false;
    bool dragging_ = false;
    Button controls_[3]{{{139,805,152,54}},{{313,805,194,54}},{{529,805,152,54}}};
    float unit() const;
    Camera3D camera(const Layout& layout) const;
};
} // namespace einstein::ui
