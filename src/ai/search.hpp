#pragma once
#include <atomic>
#include "core/board.hpp"
#include "core/moves.hpp"

namespace einstein {
enum class Evaluation { Race, Contact, Neural };
inline constexpr Evaluation defaultEvaluation=Evaluation::Neural;
struct SearchStats {
    long long nodes=0, hits=0, cuts=0, extensions=0;
    int reachedDepth=0;
    long long elapsedMs=0;
    bool stopped=false;
    bool hasScore=false; // 超时且未完成首层时没有评分
    double score=0; // 当前行棋方的期望效用，范围 [-1,1]
    bool solved=false; // 最后一层无需静态估值
};

// 按下一手行棋方视角评估掷骰前的局面，包含六个点数的期望。
SearchStats searchBeforeRoll(const Board&,Color next,const std::atomic<bool>* cancel=nullptr);

// 正预算逐层加深并保留最后完整结果，零预算按指定深度和残局策略搜索。
bool searchChooseMove(const Board& b,Color c,int dice,int maxDepth,
                      long long timeBudgetMs,Move& out,SearchStats* stats=nullptr,
                      Evaluation evaluation=defaultEvaluation,
                      const std::atomic<bool>* cancel=nullptr);
}
