#pragma once
#include "core/types.hpp"
namespace einstein {
    struct Board {
        int cell[kSize][kSize]{};//棋盘

        void clear();             //全部置0
        int at(int x,int y) const;//越界返回0
        void set(int x,int y,int piece);//越界忽略
    };

    //用preRegion做开局棋盘
    Board makeRandomBoard();//随机布局
    bool makeBoardFromLayout(const int redLayout[6],const int blueLayout[6],Board& out);

    //查询
    bool findPiece(const Board& b,Color c,int number,Pos& out);
    bool hasPiece(const Board& b,Color c,int number);
    int countPieces(const Board& b,Color c);
    bool isValidPosition(const Board& b);
}