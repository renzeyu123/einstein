#pragma once
#include "ui/layout.hpp"
#include "ui/menu_reentry.hpp"
#include "ui/resources.hpp"
#include "ui/button.hpp"
#include "ui/screen.hpp"
#include <array>

namespace einstein::ui {
// 返回设计坐标。绘制与命中检测时再通过 Layout 转成窗口坐标。
inline Rectangle menuItemBounds(int index) {
    return {theme::MenuLeft,
            theme::MenuTop + index * (theme::MenuItemHeight + theme::MenuItemGap),
            theme::MenuItemWidth, theme::MenuItemHeight};
}

void drawMenuTitle(const Layout&,const Resources&,float arrival,float reveal=1);
void drawMenuBackground(const Layout& layout, const Resources& resources);

class MainMenu {
    public:
        // 初始化主菜单按钮
        explicit MainMenu(const Resources& resources);

        void enter();

        //处理鼠标交互
        Screen update(const Layout& layout,float dt,bool hasGame,bool hasLayout=false,bool hasHistory=false);

        // 绘制主菜单
        void drawLabels(const Layout& layout,const Resources& resources,float arrival=1) const;
        void draw(const Layout& layout, const Resources& resources) const;

    private:
        std::array<Button, MenuReentry::count> buttons_;

        const char* message_="";

        MenuReentry reentry_;
        double flashUntil_ = -1;
        double enteredAt_ = -1;
        double messageUntil_=0.0;

        bool hasChinese_=false;
};
} // namespace einstein::ui
