#include "game/setup.hpp"
#include <cstdlib>
namespace einstein {

    GameState newGame(FirstMoveChoice choice) {
        GameState st;

        switch(choice) {
            case FirstMoveChoice::HumanRed:
                st.humanColor=Color::Red;
                break;
            case FirstMoveChoice::HumanBlue:
                st.humanColor=Color::Blue;
                break;
            case FirstMoveChoice::Random:
                st.humanColor=(rand()%2==0) ? Color::Red : Color::Blue;
                break;
            default:
                st.humanColor=Color::Red;
                break;
        }

        // 规则：红方永远先行。人执蓝时，电脑（红方）先走。
        st.turn=Color::Red;

        st.phase=Phase::Layout;   // 还没布阵
        st.board.clear();         // 空棋盘
        st.dice=0;                // 本回合未掷骰
        st.winner=-1;             // 未结束

        return st;
    }
}
