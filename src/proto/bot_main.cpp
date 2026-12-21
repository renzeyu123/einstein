// ============================================================
// Botzone 参赛 Bot
//
// 协议要点（见 wiki: EinStein）：
//   1. 每次被调用时从 stdin 读【一行】JSON：
//        {"requests":[...], "responses":[...]}
//   2. 当前该回答的是 requests[responses.size()]
//   3. 往 stdout 写【一行】JSON：{"response": {...}}
//   4. 进程每次都会重启，所以不能依赖全局状态
//
// 【最关键的坑：坐标系转置】
//   Botzone 的坐标是 (行, 列)：x 表示行（向下增大），y 表示列。
//   本项目内部是 board[x][y]，x 表示列（向右增大），y 表示行。
//   因此：
//        Botzone 的 (bx, by)  ==  内部的 (x=by, y=bx)
//   三个必须转换的位置：
//        a) 读 board 的嵌套数组
//        b) 输出走法的 x0/y0/x1/y1
//        c) 布局的 region（本实现按序号用，无需转换）
//
// 【stdout 卫生】
//   除了那一行 JSON，stdout 不能有任何输出。
//   所有调试信息走 stderr。
// ============================================================

#include "proto/json.hpp"
#include "ai/ai.hpp"
#include "ai/search.hpp"
#include "core/board.hpp"
#include "core/moves.hpp"
#include "core/rules.hpp"
#include "core/types.hpp"

#include <cstdio>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <string>

using namespace einstein;
using namespace proto;

namespace {
// Botzone 单步限时 1 秒，预留 250 毫秒给进程启动、协议处理和调度。
constexpr long long kThinkMs = 750;
// 每手至少消耗一格曼哈顿距离，12 枚棋子的总剩余距离最多 96 格。
constexpr int kMaxDepth = 96;
}

namespace {

// ---------------- 读一行（可能很长，缓冲区按需翻倍） ----------------
std::string readLine() {
    std::string line;
    int c;
    line.reserve(8192);
    while ((c = std::fgetc(stdin)) != EOF) {
        if (c == '\n') break;
        line.push_back((char)c);
        // 防御：异常大的输入直接截断，避免吃光内存
        if (line.size() > (1u << 22)) break;      // 4MB
    }
    return line;
}

// ---------------- 从 Botzone 的 board 读出内部棋盘 ----------------
// Botzone: board[bx][by]，bx 是行（0..4），by 是列（0..4）
// 内部:    board[x][y]，x 是列，y 是行
// 所以 内部 set(x=by, y=bx, v)
bool readBoardFromProto(const JValue& req, Board& out) {
    const JValue* bj = getMember(req, "board");
    if (!bj || bj->type != JType::Arr || arraySize(*bj) != 5) return false;

    out.clear();
    for (int bx = 0; bx < 5; ++bx) {              // bx = 行
        const JValue* row = getIndex(*bj, bx);
        if (!row || row->type != JType::Arr || arraySize(*row) != 5) return false;
        for (int by = 0; by < 5; ++by) {          // by = 列
            const JValue* cell = getIndex(*row, by);
            if (!cell || cell->type!=JType::Num || !(cell->num>=-6 && cell->num<=6) ||
                cell->num!=static_cast<int>(cell->num)) return false;
            // ★ 转置：Botzone 的 (行,列) → 内部的 (列,行)
            out.set(by, bx, cell->asInt(0));
        }
    }
    return true;
}

// ---------------- 布局阶段 ----------------
// Botzone 的 region 顺序与本项目的 preRegion 顺序一致：
//   红方 (0,0)(0,1)(0,2)(1,0)(1,1)(2,0)  在 Botzone 坐标下
//   转置后正好是内部的 (0,0)(1,0)(2,0)(0,1)(1,1)(0,2) = preRegion[kRed]
// 所以直接按序号给排列即可，不需要转换坐标。
void handleLayout(const JValue& req) {
    int color = getInt(req, "color", 0);

    // 开局表给出的推荐布阵；若不可用则退回固定顺序。
    int layout[6];
    for (int i = 0; i < 6; ++i) layout[i] = i + 1;
    if (color == kRed || color == kBlue) {
        AiOpeningLayout((color == kRed) ? Color::Red : Color::Blue, layout);
    }

    std::printf("{\"response\":{\"layout\":[%d,%d,%d,%d,%d,%d]}}\n",
                layout[0], layout[1], layout[2], layout[3], layout[4], layout[5]);
}

// ---------------- 走子阶段 ----------------
void handleMove(const JValue& req, std::chrono::steady_clock::time_point start) {
    int color = getInt(req, "color", -1);
    int dice  = getInt(req, "dice", 0);

    if ((color != kRed && color != kBlue) || dice < 1 || dice > 6) {
        std::fprintf(stderr, "[bot] color/dice 非法: color=%d dice=%d\n", color, dice);
        std::printf("{\"response\":{}}\n");
        return;
    }

    Board b;
    if (!readBoardFromProto(req, b)) {
        std::fprintf(stderr, "[bot] board 解析失败\n");
        std::printf("{\"response\":{}}\n");
        return;
    }

    if (!isValidPosition(b)) {
        std::fprintf(stderr, "[bot] board 非法（重复编号？）\n");
        std::printf("{\"response\":{}}\n");
        return;
    }

    // 迭代加深，超时则使用上一层完整搜索的走法。
    Move mv;
    const auto spent = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now()-start).count();
    const long long budget = spent < kThinkMs ? kThinkMs-spent : 1;
    if (!searchChooseMove(b, (color == kRed) ? Color::Red : Color::Blue, dice,
                          kMaxDepth, budget, mv)) {
        std::fprintf(stderr, "[bot] 没有合法走法\n");
        std::printf("{\"response\":{}}\n");
        return;
    }

    // ★ 转置：内部 (x=列, y=行) → Botzone (x=行, y=列)
    std::printf("{\"response\":{\"x0\":%d,\"y0\":%d,\"x1\":%d,\"y1\":%d}}\n",
                mv.y0, mv.x0, mv.y1, mv.x1);
}

}  // namespace

int main() {
    const auto start = std::chrono::steady_clock::now();
    std::string line = readLine();
    if (line.empty()) {
        // 没有输入：不输出任何东西，安全退出
        return 0;
    }

    JValue root;
    std::string err;
    if (!parseJson(line, root, err)) {
        std::fprintf(stderr, "[bot] JSON 解析失败: %s\n", err.c_str());
        std::printf("{\"response\":{}}\n");
        return 0;
    }

    const JValue* requests  = getMember(root, "requests");
    const JValue* responses = getMember(root, "responses");

    if (!requests || requests->type != JType::Arr) {
        std::fprintf(stderr, "[bot] 缺少 requests\n");
        std::printf("{\"response\":{}}\n");
        return 0;
    }

    // 当前该回答的是 requests[responses.size()]
    int turn = responses ? arraySize(*responses) : 0;

    if (turn >= arraySize(*requests)) {
        std::fprintf(stderr, "[bot] 回合数越界: turn=%d n=%d\n", turn, arraySize(*requests));
        std::printf("{\"response\":{}}\n");
        return 0;
    }

    const JValue* req = getIndex(*requests, turn);
    if (!req) {
        std::printf("{\"response\":{}}\n");
        return 0;
    }

    std::string phase = getStr(*req, "phase", "");
    if (phase == "layout") {
        handleLayout(*req);
    } else if (phase == "move") {
        handleMove(*req, start);
    } else {
        std::fprintf(stderr, "[bot] 未知 phase: %s\n", phase.c_str());
        std::printf("{\"response\":{}}\n");
    }

    return 0;
}
