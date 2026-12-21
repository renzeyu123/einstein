#pragma once
#include "core/board.hpp"
#include "ai/ai.hpp"
#include "ai/search.hpp"
#include <vector>

namespace einstein {
    enum class Phase {Layout,Playing,Over};

    struct PlayedMove {
        Move move;
        int piece, captured, dice;
        SearchStats analysis{};
    };

    struct GameState {
        Board board;              //棋盘
        Phase phase=Phase::Layout;//布局/对局中/结束
        Color turn=Color::Red;//当前行动方
        Color humanColor=Color::Red;//人类玩家颜色
        int dice=0;//本回合未投掷
        std::vector<PlayedMove> history;
        int winner=-1;//赢家：-1表示未结束
        AiLevel level=AiLevel::Normal;//AI难度（存档 v2 起保存）
    };

    // 每条记录保留被覆盖的棋子，倒推初始局面时无需随机数或搜索。
    inline Board boardAt(const GameState& game, std::size_t ply) {
        Board board=game.board;
        for (auto i=game.history.size();i>ply;--i) {
            const auto& step=game.history[i-1];
            const auto m=step.move;
            board.set(m.x0,m.y0,step.piece);
            board.set(m.x1,m.y1,step.captured);
        }
        return board;
    }
}