#pragma once

#include "ui/button.hpp"
#include "ui/screen.hpp"
#include "ui/layout.hpp"
#include "ui/resources.hpp"

#include "game/setup.hpp"
#include "ai/ai.hpp"

#include <array>

namespace einstein::ui {

    // 布阵方式
    enum class FormationMode {
        Random,
        Manual
    };

    // 新局配置
    struct NewGameConfig {

        // 玩家阵营
        FirstMoveChoice side = FirstMoveChoice::HumanRed;

        // AI 难度
        AiLevel difficulty = AiLevel::Normal;

        // 布阵方式
        FormationMode formation = FormationMode::Random;
    };


    class NewGameMenu {

    public:

        // 初始化设置页面
        explicit NewGameMenu(const Resources& resources);

        // 更新交互
        Screen update(
            const Layout& layout,
            float dt
        );

        // 绘制页面
        void drawLabels(const Layout& layout,const Resources& resources) const;
        void draw(
            const Layout& layout,
            const Resources& resources
        ) const;

        // 获取当前对局配置
        const NewGameConfig& config() const {
            return config_;
        }

    private:

        // 保存当前设置
        NewGameConfig config_;

        // 阵营按钮
        std::array<Button, 3> sideButtons_;

        // 难度按钮
        std::array<Button, 3> difficultyButtons_;

        // 布阵按钮
        std::array<Button, 2> formationButtons_;

        // 返回按钮
        Button backButton_;

        // 开始对局按钮
        Button startButton_;

        // 是否支持中文
        bool hasChinese_ = false;

        // 同步按钮选中状态
        void syncSelection();

    };

}