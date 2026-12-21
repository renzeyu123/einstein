#include "ui/preferences.hpp"
#include "ui/paradox_view.hpp"
#include "ui/app.hpp"
#include "ui/study.hpp"
#include "ui/intro.hpp"
#include "ui/background_music.hpp"
#include "ui/transition.hpp"
#include "ui/poster.hpp"
#include "ui/mouse.hpp"
#include "ui/board_view.hpp"
#include <cstdlib>
#include <ctime>
#include "ui/menu.hpp"
#include "ui/game_menu.hpp"
#include "ui/button.hpp"
#include "ui/screen.hpp"
#include "ui/layout.hpp"
#include "ui/resources.hpp"
#include "ui/theme.hpp"
#include "raylib.h"

namespace einstein {

int runApp() {

    // ==================== 窗口初始化 ====================

    SetConfigFlags(
        FLAG_WINDOW_RESIZABLE |
        FLAG_WINDOW_HIGHDPI |
        FLAG_MSAA_4X_HINT
    );

    InitWindow(1280, 800, "EinStein Chess");

    SetExitKey(KEY_NULL);
    SetWindowMinSize(960, 600);
    SetTargetFPS(60);
    InitAudioDevice();
    std::srand(static_cast<unsigned>(std::time(nullptr)));

    {

        // ==================== 初始化资源 ====================

        ui::MouseInput mouse;
        ui::Resources resources;
        ui::Layout layout;
        ui::PageTransition transition;

        const bool cn = resources.hasChinese();

        // ==================== 初始化页面 ====================

        ui::MainMenu mainMenu(resources);
        ui::NewGameMenu setup(resources);
        ui::BoardView board(resources);
        const char* home = std::getenv("HOME");
#if defined(_WIN32)
        // Windows 没有 ~/Library/Application Support，改放到 %APPDATA%。
        const char* appData = std::getenv("APPDATA");
        const auto root = std::filesystem::path(appData ? appData : (home ? home : GetApplicationDirectory()));
        const auto saves = root / "EinsteinChess/Saves";
#else
        const auto root = std::filesystem::path(home ? home : GetApplicationDirectory());
        const auto saves = root / "Library/Application Support/EinsteinChess/Saves";
#endif
        ui::GameMenu gameMenu(cn,saves);
        ui::Editor editor(cn,saves/"practice.ewn");
        ui::Review review(cn);
        ui::ParadoxView paradoxView(saves/"paradox.run");
        ui::BoardView practice(resources);
        ui::Screen reviewOrigin=ui::Screen::Playing;
        ui::Button log{{915,827,342,48},cn?"棋谱与分析":"REPLAY / AI"};
        log.hoverOffset=0;
        log.angle=-2;
        log.cameraControl=true;
        const auto checkpoint=saves/"auto.ewn";
        GameState recovered;
        bool restored=loadCheckpoint(checkpoint,recovered);
        if (restored) board.restore(recovered);
        auto revision=board.revision();
        bool saveFailed=false;
        const auto canReview=[](ui::Screen page) {
            return page==ui::Screen::Playing || page==ui::Screen::Practice;
        };

        ui::Screen currentScreen = ui::Screen::MainMenu;

        // 单独的存档选择页使取消关窗后仍能回到原来的菜单和存档槽。
        ui::GameMenu leaveMenu(cn,saves);
        ui::Screen returnTo = ui::Screen::MainMenu;
        bool choosingSlot = false;
        ui::Button save{{120,440,360,60},cn?"先保存":"SAVE FIRST"};
        ui::Button discard{{120,535,360,60},cn?"放弃对局":"DISCARD"};
        ui::Button cancel{{120,630,360,60},cn?"取消":"CANCEL"};
        save.selected=true;

        bool quit = false;
        ui::Settings settings(saves.parent_path()/"preferences.txt");
        ui::Button options{{1203,841,140,40},cn?"设置":"OPTIONS"};
        options.hoverOffset=0;
        options.angle=-2;
        options.cameraControl=true;
        ui::Screen settingsOrigin=ui::Screen::MainMenu;
        if (ui::preferences().motion && !ui::playIntro(layout,resources,mainMenu,mouse)) quit=true;
        ui::BackgroundMusic music;
        bool pendingMenuEntry=false;

        // ==================== 游戏主循环 ====================

        while (!quit) {

            mouse.beginFrame();
            layout.update();

            const float dt = GetFrameTime();
            music.handleInput(layout,mouse);
            transition.advance(dt);
            // 先保存显示页，涵盖关窗弹窗及弹窗中的存档选择页。
            const auto visiblePage = [&] {
                if (choosingSlot) return ui::Screen::SaveGame;
                if (currentScreen==ui::Screen::Practice && practice.showingResult()) return ui::Screen::GameOver;
                if (currentScreen==ui::Screen::Playing && board.showingResult()) return ui::Screen::GameOver;
                return currentScreen;
            };
            const auto oldPage = visiblePage();
            if (transition.active() && ui::MouseInput::left().press) {
                if (transition.blocksInput()) mouse.consumeLeftPress();
                transition.finish();
            }
            if (pendingMenuEntry && (!transition.blocksInput() ||
                                     (transition.dropping() && transition.dropPosition()<.38f))) {
                mainMenu.enter();
                pendingMenuEntry=false;
            }
            if (WindowShouldClose()) {
                if (!board.active() && currentScreen!=ui::Screen::Formation) break;
                if (currentScreen!=ui::Screen::ExitConfirm) {
                    returnTo=currentScreen==ui::Screen::ReplaceConfirm ? ui::Screen::NewGame : currentScreen;
                    currentScreen=ui::Screen::ExitConfirm;
                    choosingSlot=false;
                    // 关窗时清理按下状态，避免松开后误触弹窗。
                    save.pressed=discard.pressed=cancel.pressed=false;
                }
            }
            const auto previous = currentScreen;
            if (canReview(currentScreen) && log.update(layout,dt)) {
                reviewOrigin=currentScreen;
                review.open(currentScreen==ui::Screen::Practice?practice.state():board.state());
                currentScreen=ui::Screen::Review;
                mouse.consumeLeftPress();
            }

            // ==================== 更新页面 ====================

            switch (currentScreen) {

                case ui::Screen::MainMenu:

                    currentScreen = mainMenu.update(
                        layout,
                        dt,
                        board.active(),
                        restored && board.state().phase==Phase::Layout,
                        !board.state().history.empty()
                    );
                    if (currentScreen==ui::Screen::Paradox) paradoxView.open();
                    if (currentScreen==ui::Screen::Review) {
                        reviewOrigin=ui::Screen::MainMenu;
                        review.open(board.state());
                    }
                    if (currentScreen==ui::Screen::Formation || currentScreen==ui::Screen::Playing)
                        restored=false;
                    break;
                case ui::Screen::Paradox:
                    if(!transition.blocksInput() && paradoxView.update(layout,dt))
                        currentScreen=ui::Screen::MainMenu;
                    break;
                case ui::Screen::Review:
                    if(review.update(layout,dt)) currentScreen=reviewOrigin;
                    break;
                case ui::Screen::Editor: {
                    auto result=editor.update(layout,dt);
                    if(result==ui::Editor::Back) currentScreen=ui::Screen::MainMenu;
                    if(result==ui::Editor::Start) {
                        practice.practiceFrom(editor.position());
                        currentScreen=ui::Screen::Practice;
                    }
                    break;
                }
                case ui::Screen::Practice:
                    if(!transition.blocksInput() && practice.update(layout,dt)!=ui::Screen::Playing)
                        currentScreen=ui::Screen::Editor;

                    break;

                case ui::Screen::Settings:
                    if (settings.update(layout,dt)) currentScreen=settingsOrigin;
                    break;
                case ui::Screen::NewGame:
                    currentScreen = setup.update(layout, dt);
                    if (currentScreen == ui::Screen::Playing || currentScreen == ui::Screen::Formation) {
                        if (board.active()) currentScreen = ui::Screen::ReplaceConfirm;
                        else board.begin(setup.config());
                    }
                    break;

                case ui::Screen::Formation:
                case ui::Screen::Playing:
                    // 棋盘露出后再开始 AI 回合，不让转场遮住掷骰或落子。
                    if (!transition.blocksInput()) currentScreen = board.update(layout, dt);
                    break;

                case ui::Screen::ReplaceConfirm:
                case ui::Screen::ExitConfirm:
                {
                    const bool exiting=currentScreen==ui::Screen::ExitConfirm;
                    bool confirmed=false;
                    if (choosingSlot) {
                        auto result=leaveMenu.update(layout,dt,board);
                        choosingSlot=result==ui::Screen::SaveGame;
                        confirmed=result==ui::Screen::LeaveConfirmed;
                    } else {
                        if (board.active() && save.update(layout,dt)) {
                            leaveMenu.open(ui::Screen::SaveGame,currentScreen);
                            choosingSlot=true;
                        } else if (discard.update(layout,dt)) {
                            confirmed=true;
                        } else if (cancel.update(layout,dt)) {
                            currentScreen=returnTo;
                        }
                        const bool hover=(board.active() && save.hovered) || discard.hovered || cancel.hovered;
                        SetMouseCursor(hover ? MOUSE_CURSOR_POINTING_HAND : MOUSE_CURSOR_DEFAULT);
                    }
                    if (confirmed) {
                        if (exiting) {
                            if (!choosingSlot && board.active()) {
                                std::error_code ec;
                                std::filesystem::remove(checkpoint,ec);
                            }
                            quit=true;
                        }
                        else {
                            board.begin(setup.config());
                            currentScreen=board.active() ? ui::Screen::Playing : ui::Screen::Formation;
                        }
                    }
                    break;
                }

                case ui::Screen::Paused:
                case ui::Screen::Help:
                case ui::Screen::SaveGame:
                case ui::Screen::LoadGame:
                    currentScreen = gameMenu.update(layout, dt, board);
                    break;

                default:
                    currentScreen = ui::Screen::MainMenu;
                    break;
            }

            if (quit) break;
            if (board.revision()!=revision) {
                revision=board.revision();
                restored=false;
                saveFailed=!writeCheckpoint(checkpoint,board.state());
            }
            if (previous==ui::Screen::Formation && currentScreen==ui::Screen::NewGame) {
                std::error_code ec;
                std::filesystem::remove(checkpoint,ec);
                restored=false;
            }
            if (previous==currentScreen && (currentScreen==ui::Screen::MainMenu || currentScreen==ui::Screen::Paused)) {
                if (options.update(layout,dt)) {
                    settingsOrigin=currentScreen;
                    currentScreen=ui::Screen::Settings;
                    options.pressed=options.hovered=false;
                } else if (options.hovered) SetMouseCursor(MOUSE_CURSOR_POINTING_HAND);
            }
            if (previous==currentScreen && canReview(currentScreen) && log.hovered) SetMouseCursor(MOUSE_CURSOR_POINTING_HAND);
            if (currentScreen != previous) {
                pendingMenuEntry = currentScreen==ui::Screen::MainMenu;
                if (currentScreen==ui::Screen::ReplaceConfirm || currentScreen==ui::Screen::ExitConfirm)
                    returnTo=previous;
                SetMouseCursor(MOUSE_CURSOR_DEFAULT);
                const bool menuPage=currentScreen==ui::Screen::Paused || currentScreen==ui::Screen::Help ||
                                    currentScreen==ui::Screen::SaveGame || currentScreen==ui::Screen::LoadGame;
                if (menuPage && previous!=ui::Screen::ExitConfirm) gameMenu.open(currentScreen,previous);
            }

            if (oldPage != visiblePage()) {
                if (oldPage==ui::Screen::GameOver && currentScreen==ui::Screen::Playing &&
                    board.state().phase==Phase::Over) transition.finish();
                else {
                    transition.start(oldPage,visiblePage());
                    if (visiblePage()==ui::Screen::GameOver)
                    {
                        const auto& result=currentScreen==ui::Screen::Practice?practice.state():board.state();
                        if (previous!=ui::Screen::Review) ui::cue(result.winner==int(result.humanColor)?ui::Cue::Win:ui::Cue::Loss);
                    }
                    else if (transition.active()) ui::cue(ui::Cue::Switch);
                    if (!ui::preferences().motion) transition.finish();
                }
            }

            // ==================== 绘制页面 ====================

            music.update(visiblePage(),dt,paradoxView.musicBoss());
            BeginDrawing();

            ClearBackground(ui::theme::Background);

            if (transition.dropping()) {
                ui::drawDrop(layout,resources,mainMenu,setup,transition.dropPosition());
            } else switch (currentScreen) {

                case ui::Screen::MainMenu:

                    mainMenu.draw(layout, resources);

                    break;

                case ui::Screen::Paradox:
                    paradoxView.draw(layout,resources);
                    break;
                case ui::Screen::Review:
                    review.draw(layout,resources,transition);
                    break;
                case ui::Screen::Editor:
                    editor.draw(layout,resources,transition);
                    break;
                case ui::Screen::Practice:
                    practice.draw(layout,resources,transition);
                    break;
                case ui::Screen::Settings:
                    settings.draw(layout,resources);
                    break;
                case ui::Screen::NewGame:
                    setup.draw(layout, resources);
                    break;

                case ui::Screen::Formation:
                case ui::Screen::Playing:
                    board.draw(layout, resources,transition);
                    break;

                case ui::Screen::ReplaceConfirm:
                case ui::Screen::ExitConfirm: {
                    if (choosingSlot) {
                        leaveMenu.draw(layout,resources,transition);
                        break;
                    }
                    ui::drawMenuBackground(layout,resources);
                    const auto panel=transition.stage(layout);
                    const char* question = currentScreen==ui::Screen::ReplaceConfirm
                        ? (cn?"开始新局？":"START NEW GAME?")
                        : (cn?"退出程序？":"EXIT GAME?");
                    if (!resources.lettering(question,panel.position(120,299),layout.size(65),layout.size(370),-3))
                        DrawTextEx(resources.font(),question,panel.position(120,302),layout.size(48),
                                   layout.size(2),ui::theme::TextPrimary);
                    if (board.active()) {
                        DrawRectangleRec(panel.rect(106,370,380,42),ui::theme::Panel);
                        DrawTextEx(resources.font(),cn?"是否先保存当前对局？":"Save the current game first?",
                            panel.position(120,377),layout.size(26),layout.size(1),ui::theme::TextSecondary);
                        save.draw(transition.stage(layout,0),resources);
                    }
                    discard.text=board.active() ? (cn?"放弃对局":"DISCARD GAME")
                                                : (cn?"确认退出":"EXIT");
                    discard.draw(transition.stage(layout,1),resources);
                    cancel.draw(transition.stage(layout,2),resources);
                    break;
                }

                case ui::Screen::Paused:
                case ui::Screen::Help:
                case ui::Screen::SaveGame:
                case ui::Screen::LoadGame:
                    gameMenu.draw(layout, resources,transition);
                    break;
                default:
                    break;
            }

            if (currentScreen==ui::Screen::MainMenu || currentScreen==ui::Screen::Paused)
                options.draw(layout,resources);
            if (currentScreen==ui::Screen::MainMenu) {
                if (restored && !transition.dropping()) {
                    const char* message=board.state().phase==Phase::Over?(cn?"上局已结束，可查看棋谱":"LAST GAME AVAILABLE"):
                        (cn?"已恢复进度，点击继续游戏":"RESTORED / CONTINUE");
                    DrawRectangleRec(layout.rect(327,832,445,40),ui::theme::Panel);
                    DrawTextEx(resources.font(),message,layout.position(342,835),layout.size(26),1,ui::theme::TextPrimary);
                }
            }
            if (canReview(currentScreen)) {
                log.draw(layout,resources);
            }
            if (saveFailed) DrawTextEx(resources.font(),cn?"自动保存失败":"AUTOSAVE FAILED",
                layout.position(47,8),layout.size(27),1,ui::theme::AccentHover);
            transition.draw(layout);
            if (transition.effect()==ui::PageTransition::Effect::Roll &&
                transition.progress()<.31f) {
                setup.drawLabels(transition.stage(layout),resources);
            }
            ui::Button::drawClickEffect(layout);
            music.drawToggle(layout);
            EndDrawing();
        }

    } // 自动释放资源

    if (IsAudioDeviceReady()) CloseAudioDevice();
    CloseWindow();

    return 0;
}

} // namespace einstein