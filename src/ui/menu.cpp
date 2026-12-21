#include "ui/canvas_transform.hpp"
#include "ui/preferences.hpp"
#include "ui/menu.hpp"
#include "ui/poster.hpp"
#include <cmath>

namespace einstein::ui
{
    namespace
    {
        using namespace theme;
        // 图集中的悖论模式在最后一行，菜单中紧跟棋谱复盘。
        constexpr int rowIndex[]={0,1,2,3,4,5,7,8,6};

        // 使用统一的绕序绘制三角形，便于组合斜切色块和骰子各面。
        void triangle(Vector2 a, Vector2 b, Vector2 c, ::Color color)
        {
            if ((b.x - a.x) * (c.y - a.y) > (c.x - a.x) * (b.y - a.y))
                std::swap(b, c);
            DrawTriangle(a, b, c, color);
        }

        void quad(Vector2 a, Vector2 b, Vector2 c, Vector2 d, ::Color color)
        {
            triangle(a, b, c, color);
            triangle(c, d, a, color);
        }

        // 图集以两倍设计尺寸导出。标题占前 176 行，下面依次是九行菜单。
        void drawCommand(const Layout &l, const Resources& resources, const Button &button, int index, bool flash,
                         MenuReentry::Pose motion)
        {
            const auto atlas=resources.menuType();
            const float t = button.hoverProgress;
            const float focus = button.focus();
            const bool down = button.pressed && button.hovered;
            const float scale = down ? PressedScale : 1 + (button.hoverScale - 1) * focus + motion.x/300;
            const float rotation = button.angle + (index%2 ? -1.f : 1.f)*motion.x/32;
            const auto &r = button.bounds;
            const auto center = l.position(r.x + r.width/2 + button.hoverOffset * focus + motion.x,
                                           r.y + r.height/2 + motion.x*.16f);
            const float unit = l.size(scale);
            const float angle = rotation * DEG2RAD;
            auto at = [&](float x, float y) {
                return Vector2{center.x + unit * (x*std::cos(angle) - y*std::sin(angle)),
                               center.y + unit * (x*std::sin(angle) + y*std::cos(angle))};
            };
            // 脉冲只改变底纸、网点和角标，字稿与点击区域不随相位移动。
            constexpr float ends[]={154,150,119,121,123,150,146,119,141};
            const float end=ends[index]+motion.tail;
            const float wave = preferences().motion ? Button::pulse(GetTime()) : 0;
            if (t > 0)
            {
                const float alpha = button.hovered ? 1.f : focus;
                const float lift = 10*wave;
                const auto red = Fade(down ? AccentPressed : AccentHover,alpha);
                quad(at(-181,-27-lift),at(end+20,-25),at(end-8,25+lift),at(-155,32),red);
                // 两排错开的网点沿上下切边展开，避开文字底板。
                for (int i=0;i<14;++i) {
                    const float x = -156+10*i;
                    DrawCircleV(at(x,-24-lift*.68f+.025f*(x+156)),unit*(1+2.5f*wave),Fade(TextPrimary,alpha));
                    DrawCircleV(at(x+5,26),unit*(1+2*wave),Fade(Panel,alpha));
                }
                triangle(at(-181,-27-lift),at(-150,-20),at(-161,14+lift),Fade(TextPrimary,alpha));
            }
            // 闪帧统一覆盖分界线两侧，结束后恢复黑白分区。
            if (flash) {
                quad(at(-161,-28),at(end+9,-24),at(end+3,25),at(-154,28),::Color{176,14,28,255});
            } else {
                quad(at(38,-14),at(end+4,-22),at(end,22),at(40,25),Panel);
                beginInk(resources,InkLayer::Paper);
                quad(at(-143,-19),at(50,-24),at(56,20),at(-148,21),WHITE);
                quad(at(45,-11),at(end,-18),at(end-3,18),at(43,21),WHITE);
                EndShaderMode();
            }
            beginInk(resources,flash ? InkLayer::FlashLabel : InkLayer::Label);
            auto strip = [&](float x,float width,float shift) {
                DrawTexturePro(atlas, {2*x,352.f + 176*index,2*width,176},
                               {center.x,center.y,width*unit,88*unit}, {(160-x-shift)*unit,44*unit},
                               rotation,down ? Cyan : WHITE);
            };
            if (motion.tail==0) strip(0,320,0);
            else {
                // tools/menu_type.py 中最后一个汉字与英文尾标之间的间隙。
                constexpr float splits[]={223,214,217,217,218,217,219,219,220};
                const float split=splits[index];
                strip(0,split,0);
                strip(split,320-split,motion.tail);
            }
            EndShaderMode();
            if (button.hovered)
                triangle(at(end-16,-19),at(end+20+12*wave,-35),at(end+2,-10),Cyan);
        }
    } // namespace

    void drawMenuTitle(const Layout &l, const Resources &resources,float arrival,float reveal)
    {
        using namespace theme;

        const Font &font = resources.font();
        auto label = [&](const char *text, float x, float y, float size, float spacing, float angle, ::Color ink)
        {
            DrawTextPro(size <= SubtitleSize ? resources.latin() : font, text, l.position(x, y), {0, 0}, angle, l.size(size), l.size(spacing), ink);
        };
        const float shift=(1-arrival)*(1-arrival);
        const CanvasTransform title({l.position(1187-467*shift,97+321*shift),l.position(1187,97),0,1+1.24f*shift});
        quad(l.position(942,78),l.position(1410,12),l.position(1397,161),l.position(968,178),Panel);
        if (IsTextureValid(resources.menuType())) {
            // 字稿共用一张图集，按五段交错切入，落定后整图绘制以消除接缝。
            const int count=reveal>=1 ? 1 : 5;
            for (int i=0;i<count;++i) {
                const float f=std::clamp(2*reveal-.25f*i,0.f,1.f);
                const float dy=(i%2 ? 430 : -430)*(1-f)*(1-f);
                DrawTexturePro(resources.menuType(),{1120.f*i/count,0,1120.f/count,352},
                               l.rect(1187,97+dy,451.f/count,142),
                               {l.size(225.5f-451.f*i/count),l.size(71)},-5,WHITE);
            }
        } else
            label(resources.hasChinese()?"爱因斯坦棋":"EinStein Chess",975,67,68,1,-5,TextPrimary);
        const float dx=500*(1-reveal)*(1-reveal);
        quad(l.position(1098+dx,174),l.position(1410+dx,195),l.position(1390+dx,239),l.position(1082+dx,208),Panel);
        quad(l.position(1108+dx,165),l.position(1425+dx,185),l.position(1396+dx,225),l.position(1097+dx,199),TextPrimary);
        label("EINSTEIN  CHESS",1136+dx,166,29,4,4,Background);
    }

    static void engineBadge(const Layout& l,const Resources& resources) {
        using namespace theme;
        quad(l.position(32,783),l.position(284,759),l.position(268,812),l.position(18,835),Panel);
        DrawTextPro(resources.latin(),"SFNL ENGINE",l.position(54,787),{},-6,l.size(25),l.size(3),TextSecondary);
    }

    static void drawCommandTitle(const Layout& l,const Resources& resources) {
        // 右下角的大字避开骰子的垂直下落路径。
        const char* letters="CHESS";
        constexpr float offsets[]={0,110,181,273,362};
        constexpr float levels[]={0,15,-9,-14,-36};
        constexpr float sizes[]={217,181,208,188,226};
        constexpr float angles[]={-10,4,-7,-14,6};
        for (int i=0;i<5;++i) {
            const char glyph[]={letters[i],0};
            const auto p=l.position(884+offsets[i],685+levels[i]);
            auto draw=[&](float dx,float dy,::Color color) {
                DrawTextPro(resources.latin(),glyph,{p.x+l.size(dx),p.y+l.size(dy)},
                            {0,0},angles[i],l.size(sizes[i]),0,color);
            };
            for (int j=0;j<8;++j) draw(9*std::cos(j*PI/4),9*std::sin(j*PI/4),Background);
            draw(0,0,{194,194,194,255});
        }
    }

    void drawMenuBackground(const Layout& l,const Resources& resources) {
        drawPoster(l,resources,0);
        drawMenuTitle(l,resources,1);
        engineBadge(l,resources);
    }

    MainMenu::MainMenu(const Resources &resources)
    {

        hasChinese_ = resources.hasChinese();

        buttons_ = {{{menuItemBounds(0), hasChinese_ ? "开始新局" : "NEW GAME"},
                     {menuItemBounds(1), hasChinese_ ? "继续游戏" : "CONTINUE"},
                     {menuItemBounds(2), hasChinese_ ? "保存游戏" : "SAVE GAME"},
                     {menuItemBounds(3), hasChinese_ ? "读取存档" : "LOAD GAME"},
                     {menuItemBounds(4), hasChinese_ ? "局面编辑" : "EDITOR"},
                     {menuItemBounds(5), hasChinese_ ? "棋谱复盘" : "REPLAY"},
                     {menuItemBounds(6), hasChinese_ ? "操作说明" : "HOW TO PLAY"},
                     {menuItemBounds(7), hasChinese_ ? "退出程序" : "EXIT"},
                     {menuItemBounds(8), hasChinese_ ? "悖论模式" : "ROGUE"}}};
        {
            constexpr float centers[] = {486,455,407,378,334,310,265,241,206};
            constexpr float angles[] = {-1.76f,1.47f,-1.51f,.91f,-1.56f,1.23f,-1.2f,1.6f,-2.1f};
            for (std::size_t i = 0; i < buttons_.size(); ++i)
            {
                buttons_[i].bounds = {centers[rowIndex[i]]-150,53.f+78*rowIndex[i],300,64};
                buttons_[i].angle = angles[i];
            }
        }
    }
    void MainMenu::enter()
    {
        messageUntil_ = 0;
        enteredAt_ = preferences().motion ? GetTime() : -1;
        reentry_ = {};
        flashUntil_ = -1;
        for (auto& button : buttons_) {
            button.pressed = button.hovered = false;
            button.hoverProgress = 0;
        }
    }

    Screen MainMenu::update(
        const Layout &layout,
        float dt,
        bool hasGame,bool hasLayout,bool hasHistory)
    {

        bool overButton = false;

        Screen nextScreen = Screen::MainMenu;

        for (std::size_t i = 0; i < buttons_.size(); ++i)
        {

            const bool wasHovered = buttons_[i].hovered;
            bool clicked = buttons_[i].update(layout, dt);

            if (buttons_[i].hovered)
            {
                if (!wasHovered && preferences().motion) {
                    const double now = GetTime();
                    flashUntil_ = now + .080;
                    reentry_.select(rowIndex[i],now);
                }
                overButton = true;
            }

            if (!clicked)
            {
                continue;
            }

            switch (i)
            {

            case 0:
                // 开始新局
                nextScreen = Screen::NewGame;
                break;

            case 1:
                // 继续游戏
                if (hasLayout) nextScreen=Screen::Formation;
                else if (hasGame)
                {
                    nextScreen = Screen::Playing;
                }
                else
                {
                    message_ = hasChinese_
                                   ? "当前没有进行中的对局"
                                   : "No active game";

                    messageUntil_ = GetTime() + 1.5;
                }
                break;

            case 2:
                // 保存游戏
                if (hasGame)
                {
                    nextScreen = Screen::SaveGame;
                }
                else
                {
                    message_ = hasChinese_
                                   ? "当前没有进行中的对局"
                                   : "No active game";

                    messageUntil_ = GetTime() + 1.5;
                }
                break;

            case 3:
                // 读取存档
                nextScreen = Screen::LoadGame;
                break;

            case 4:
                nextScreen = Screen::Editor;
                break;
            case 5:
                if (hasHistory) nextScreen = Screen::Review;
                else {
                    message_ = hasChinese_ ? "暂无棋谱，请先走棋或读取存档" : "Play a move or load a save first";
                    messageUntil_ = GetTime()+2;
                }
                break;
            case 6:
                // 操作说明
                nextScreen = Screen::Help;
                break;

            case 8:
                nextScreen=Screen::Paradox;
                break;
            case 7:
                // 退出确认
                nextScreen = Screen::ExitConfirm;
                break;
            }
        }

        SetMouseCursor(
            overButton
                ? MOUSE_CURSOR_POINTING_HAND
                : MOUSE_CURSOR_DEFAULT);

        return nextScreen;
    }
    void MainMenu::draw(
        const Layout &layout,
        const Resources &resources) const
    {

        drawPoster(layout,resources,0);
        drawLabels(layout,resources);
    }
    void MainMenu::drawLabels(const Layout& layout,const Resources& resources,float arrival) const
    {
        drawMenuTitle(layout,resources,arrival);
        Layout words=layout;
        words.offsetY+=layout.size(400*(1-arrival)*(1-arrival));
        drawCommandTitle(words,resources);
        engineBadge(words,resources);

        // 页面入场和选项切换分别计算，两者都不修改点击区域。
        const double now = GetTime();
        const float remaining = std::clamp(1.f-static_cast<float>(now-enteredAt_)/HoverDuration,0.f,1.f);
        const float slide = remaining*remaining;
        {
            const CanvasTransform column({layout.position(260-94*slide,470+24*slide),layout.position(260,470),
                             -4*slide,1-.12f*slide});
            // 悬停项最后绘制，避免相邻行遮挡高亮边缘。
            for (bool foreground : {false,true})
                for (std::size_t i = 0; i < buttons_.size(); ++i)
                {
                    const auto &button = buttons_[i];
                    if (button.hovered != foreground) continue;
                    Layout row=layout;
                    const float wait = std::clamp((1-arrival-.065f*(buttons_.size()-1-rowIndex[i]))/.36f,0.f,1.f);
                    row.offsetX-=layout.size(750*wait*wait);
                    if (IsTextureValid(resources.menuType()))
                        drawCommand(row, resources, button, static_cast<int>(i),
                                    button.hovered && !button.pressed && now < flashUntil_,
                                    reentry_.pose(rowIndex[i],now));
                    else
                        button.draw(row, resources);
                }
        }
        // 绘制临时提示信息
        if (GetTime() < messageUntil_)
        {

            DrawRectangleRec(layout.rect(327,775,426,40),Panel);
            DrawTextEx(
                resources.font(),
                message_,
                layout.position(342,782),
                layout.size(theme::BodySize),
                layout.size(1.0f),
                theme::TextPrimary);
        }
    }

}
// namespace einstein::ui
