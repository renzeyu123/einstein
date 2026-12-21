#include "core/types.hpp"
#include "core/board.hpp"
#include "core/moves.hpp"
#include "core/rules.hpp"
#include "ai/ai.hpp"
#include "game/state.hpp"
#include "game/save.hpp"
#include "game/setup.hpp"

#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <string>

// ---------------------------------------------------------------
// L0 验证：types.hpp 里的数据是否符合作业要求
//
// 作业坐标约定（对外）：
//   x 表示列，从左向右 1..5
//   y 表示行，从上向下 1..5
//   左上角 (1,1)，右下角 (5,5)
//
// 内部坐标（对内）：
//   board[x][y]，x=列 0..4，y=行 0..4
//   toInner/toOuter 是唯一的转换口
// ---------------------------------------------------------------

using namespace einstein;

static int g_pass = 0;
static int g_fail = 0;

#define CHECK(cond, msg)                                                  \
    do {                                                                  \
        if (cond) {                                                       \
            ++g_pass;                                                     \
        } else {                                                          \
            ++g_fail;                                                     \
            std::printf("  [失败] %s   (第 %d 行)\n", msg, __LINE__);      \
        }                                                                 \
    } while (0)

// 打印棋盘（内部 0 基 → 显示作业坐标 1..5）
static void printBoard(const int board[kSize][kSize]) {
    std::printf("\n       ");
    for (int x = 0; x < kSize; ++x) std::printf("x=%d  ", toOuter(x));
    std::printf("\n");

    for (int y = 0; y < kSize; ++y) {          // 外层：行
        std::printf("  y=%d ", toOuter(y));
        for (int x = 0; x < kSize; ++x) {      // 内层：列
            int p = board[x][y];
            if (p == 0) std::printf("  .  ");
            else        std::printf(" %c%d  ", p > 0 ? 'R' : 'B', numberOf(p));
        }
        std::printf("\n");
    }
}

// 用 preRegion 铺一个开局棋盘
static void buildInitialBoard(int board[kSize][kSize]) {
    for (int x = 0; x < kSize; ++x)
        for (int y = 0; y < kSize; ++y)
            board[x][y] = 0;

    for (int i = 0; i < 6; ++i) {
        board[preRegion[kRed][i].x][preRegion[kRed][i].y]   = i + 1;    // 红方正数
        board[preRegion[kBlue][i].x][preRegion[kBlue][i].y] = -(i + 1); // 蓝方负数
    }
}

#include "search_checks.hpp"

int main() {
    checkSearch();
    std::srand(static_cast<unsigned>(std::time(nullptr)));

    std::printf("========== L0 types.hpp 验证 ==========\n\n");

    // ---------- 1. 常量 ----------
    std::printf("[1] 常量\n");
    CHECK(kSize == 5,          "kSize 应为 5");
    CHECK(kLayoutCount == 720, "kLayoutCount 应为 720 (6!)");
    CHECK(kRed == 0 && kBlue == 1, "颜色下标 kRed=0 kBlue=1");
    std::printf("    kSize=%d  kLayoutCount=%d\n", kSize, kLayoutCount);

    // ---------- 2. preRegion 转成作业坐标后逐个核对 ----------
    std::printf("\n[2] preRegion 出发格（作业坐标 1..5）\n");

    // 作业要求：红方左上三角，蓝方右下三角
    const int wantRed[6][2]  = {{1,1},{2,1},{3,1},{1,2},{2,2},{1,3}};
    const int wantBlue[6][2] = {{5,5},{4,5},{3,5},{5,4},{4,4},{5,3}};

    for (int i = 0; i < 6; ++i) {
        int rx = toOuter(preRegion[kRed][i].x),  ry = toOuter(preRegion[kRed][i].y);
        int bx = toOuter(preRegion[kBlue][i].x), by = toOuter(preRegion[kBlue][i].y);
        std::printf("    [%d] 红(%d,%d)  蓝(%d,%d)\n", i, rx, ry, bx, by);
        CHECK(rx == wantRed[i][0] && ry == wantRed[i][1],  "红方出发格与作业要求一致");
        CHECK(bx == wantBlue[i][0] && by == wantBlue[i][1], "蓝方出发格与作业要求一致");
    }

    // ---------- 3. 两方是否都落在各自三角形里 ----------
    std::printf("\n[3] 三角形区域检查\n");
    // 内部 0 基下，左上三角满足 x+y <= 2；右下三角镜像也满足
    for (int i = 0; i < 6; ++i) {
        CHECK(preRegion[kRed][i].x + preRegion[kRed][i].y <= 2,
              "红方棋子都在左上三角");
        CHECK((kSize - 1 - preRegion[kBlue][i].x) +
              (kSize - 1 - preRegion[kBlue][i].y) <= 2,
              "蓝方棋子都在右下三角");
    }

    // ---------- 4. 两方是否中心对称 ----------
    std::printf("\n[4] 中心对称检查（蓝方应为红方绕中心旋转 180 度）\n");
    for (int i = 0; i < 6; ++i) {
        CHECK(preRegion[kBlue][i].x == kSize - 1 - preRegion[kRed][i].x &&
              preRegion[kBlue][i].y == kSize - 1 - preRegion[kRed][i].y,
              "蓝方出发格与红方中心对称");
    }
    std::printf("    检查完成\n");

    // ---------- 5. 6 个格子互不重复 ----------
    std::printf("\n[5] 出发格不重复检查\n");
    for (int c = 0; c < 2; ++c) {
        for (int i = 0; i < 6; ++i) {
            for (int j = i + 1; j < 6; ++j) {
                CHECK(!(preRegion[c][i].x == preRegion[c][j].x &&
                        preRegion[c][i].y == preRegion[c][j].y),
                      "同一方 6 个出发格互不重叠");
            }
        }
    }

    // ---------- 6. Dir 方向 ----------
    std::printf("\n[6] Dir 前进方向（Δx=列，Δy=行）\n");
    // 红方：右(1,0) 下(0,1) 右下(1,1)
    CHECK(Dir[kRed][0].x == 1 && Dir[kRed][0].y == 0, "红方方向1 = 向右");
    CHECK(Dir[kRed][1].x == 0 && Dir[kRed][1].y == 1, "红方方向2 = 向下");
    CHECK(Dir[kRed][2].x == 1 && Dir[kRed][2].y == 1, "红方方向3 = 向右下");
    // 蓝方全部取反
    for (int i = 0; i < 3; ++i) {
        CHECK(Dir[kBlue][i].x == -Dir[kRed][i].x &&
              Dir[kBlue][i].y == -Dir[kRed][i].y,
              "蓝方方向为红方取反");
    }

    // ---------- 7. Goal 目标角 ----------
    std::printf("\n[7] Goal 目标角\n");
    std::printf("    红方目标=(%d,%d)  蓝方目标=(%d,%d)\n",
                toOuter(Goal[kRed].x),  toOuter(Goal[kRed].y),
                toOuter(Goal[kBlue].x), toOuter(Goal[kBlue].y));
    CHECK(Goal[kRed].x == 4 && Goal[kRed].y == 4,   "红方目标 (5,5)");
    CHECK(Goal[kBlue].x == 0 && Goal[kBlue].y == 0, "蓝方目标 (1,1)");

    // ---------- 8. 坐标转换 ----------
    std::printf("\n[8] toInner / toOuter\n");
    for (int c = 1; c <= 5; ++c) {
        CHECK(toInner(c) == c - 1, "toInner 减 1");
        CHECK(toOuter(toInner(c)) == c, "toInner/toOuter 往返一致");
    }

    // ---------- 9. colorOf / numberOf ----------
    std::printf("\n[9] colorOf / numberOf\n");
    CHECK(colorOf(3)  == Color::Red,   "colorOf(3) = Red");
    CHECK(colorOf(-3) == Color::Blue,  "colorOf(-3) = Blue");
    CHECK(colorOf(0)  == Color::None,  "colorOf(0) = None");
    CHECK(numberOf(-5) == 5 && numberOf(6) == 6, "numberOf 取绝对值");

    // ---------- 10. inBoard 边界 ----------
    std::printf("\n[10] inBoard 边界\n");
    CHECK(inBoard(0, 0) && inBoard(4, 4),   "四角在棋盘内");
    CHECK(!inBoard(-1, 0) && !inBoard(0, -1), "负坐标在棋盘外");
    CHECK(!inBoard(5, 0) && !inBoard(0, 5),   "超出 4 在棋盘外");

    // ---------- 11. 铺一盘开局，打印出来用眼睛核对 ----------
    std::printf("\n[11] 开局棋盘（用 preRegion 铺满）\n");
    int board[kSize][kSize];
    buildInitialBoard(board);
    printBoard(board);

    // 棋子数量
    int redCnt = 0, blueCnt = 0;
    for (int x = 0; x < kSize; ++x)
        for (int y = 0; y < kSize; ++y) {
            if (board[x][y] > 0) ++redCnt;
            if (board[x][y] < 0) ++blueCnt;
        }
    std::printf("\n    红方棋子数=%d  蓝方棋子数=%d\n", redCnt, blueCnt);
    CHECK(redCnt == 6 && blueCnt == 6, "双方各 6 枚棋子");

    // 关键坐标抽查
    CHECK(board[0][0] ==  1, "左上角 (1,1) 是 R1");
    CHECK(board[4][4] == -1, "右下角 (5,5) 是 B1");
    CHECK(board[2][0] ==  3, "(3,1) 是 R3");
    CHECK(board[2][4] == -3, "(3,5) 是 B3");

    // ---------- 12. Board 层 ----------
    std::printf("\n[12] Board 容器\n");
    {
        // (a) 随机布阵：双方各 6 枚、编号齐全
        Board b = makeRandomBoard();
        std::printf("    随机开局棋盘：\n");
        printBoard(b.cell);

        CHECK(countPieces(b, Color::Red)  == 6, "红方 6 枚");
        CHECK(countPieces(b, Color::Blue) == 6, "蓝方 6 枚");

        for (int n = 1; n <= 6; ++n) {
            CHECK(hasPiece(b, Color::Red,  n), "红方有该编号");
            CHECK(hasPiece(b, Color::Blue, n), "蓝方有该编号");
        }

        // (b) 所有棋子都必须落在己方三角区内
        for (int x = 0; x < kSize; ++x)
            for (int y = 0; y < kSize; ++y) {
                int p = b.at(x, y);
                if (p > 0) CHECK(x + y <= 2,      "红方棋子都在左上三角");
                if (p < 0) CHECK((kSize-1-x) + (kSize-1-y) <= 2, "蓝方棋子都在右下三角");
            }

        // (c) 越界安全
        CHECK(b.at(-1, 0) == 0, "at(-1,0) 返回 0");
        CHECK(b.at(5, 0)  == 0, "at(5,0) 返回 0");
        CHECK(b.at(0, 5)  == 0, "at(0,5) 返回 0");
        CHECK(b.at(0, -1) == 0, "at(0,-1) 返回 0");

        // (d) findPiece 找不到
        Pos p;
        CHECK(!findPiece(b, Color::Red, 9, p), "9 号不存在，返回 false");

        // (e) 随机性：连跑 30 次，红 1 号位置应出现多种
        {
            int seenPos[6] = {0};      // 记录 6 个出发格各被占用几次
            for (int t = 0; t < 30; ++t) {
                Board r = makeRandomBoard();
                Pos q;
                if (findPiece(r, Color::Red, 1, q)) {
                    for (int i = 0; i < 6; ++i) {
                        if (preRegion[kRed][i].x == q.x &&
                            preRegion[kRed][i].y == q.y) { ++seenPos[i]; break; }
                    }
                }
            }
            std::printf("    红1号在 6 个出发格出现次数:");
            int kinds = 0;
            for (int i = 0; i < 6; ++i) {
                std::printf(" %d", seenPos[i]);
                if (seenPos[i] > 0) ++kinds;
            }
            std::printf("  → 覆盖 %d 个格子\n", kinds);
            CHECK(kinds >= 3, "随机布局有多样性（红1号出现在≥3个格子）");
        }

        // (f) 人工布阵：合法 / 非法
        {
            int good[6] = {6, 5, 4, 3, 2, 1};
            int dup[6]  = {1, 1, 2, 3, 4, 5};
            int bad[6]  = {1, 2, 3, 4, 5, 7};
            int zero[6] = {0, 2, 3, 4, 5, 6};
            Board mb;

            CHECK(makeBoardFromLayout(good, good, mb), "合法布局返回 true");
            CHECK(countPieces(mb, Color::Red)  == 6,   "人工布局红方 6 枚");
            CHECK(countPieces(mb, Color::Blue) == 6,   "人工布局蓝方 6 枚");
            CHECK(mb.at(0, 0) ==  6, "人工布局：红方第0格放6号");
            CHECK(mb.at(2, 0) ==  4, "人工布局：红方第2格放4号");
            CHECK(mb.at(4, 4) == -6, "人工布局：蓝方第0格放-6号");

            CHECK(!makeBoardFromLayout(dup,  good, mb), "重复编号返回 false");
            CHECK(!makeBoardFromLayout(bad,  good, mb), "越界编号(7)返回 false");
            CHECK(!makeBoardFromLayout(zero, good, mb), "含0返回 false");
            CHECK(!makeBoardFromLayout(good, dup,  mb), "蓝方非法也返回 false");
        }

        // (g) clear / set
        {
            Board cb = makeRandomBoard();
            cb.clear();
            CHECK(countPieces(cb, Color::Red)  == 0, "clear 后红方 0 枚");
            CHECK(countPieces(cb, Color::Blue) == 0, "clear 后蓝方 0 枚");

            cb.set(1, 1, 5);
            CHECK(cb.at(1, 1) == 5, "set 写入红方");
            cb.set(1, 1, -5);
            CHECK(cb.at(1, 1) == -5, "set 覆盖为蓝方");
            cb.set(1, 1, 0);
            CHECK(cb.at(1, 1) == 0, "set 0 清空该格");

            cb.set(5, 5, 9);           // 越界，应无效
            CHECK(countPieces(cb, Color::Red) == 0, "越界 set 不写入");
        }
    }


    // ---------- 13. AI 层 ----------
    std::printf("\n[13] AI 三档策略\n");
    {
        AiConfig cfg;
        Move mv;
        Board b;

        // (a) 能一步赢 —— 双方都必须有棋子，否则 winAfterMove 会因"对方被吃光"直接为真
        b.clear();
        b.set(4, 3, 1);                    // 红 1 号差一步到 (4,4)
        b.set(2, 0, -5); b.set(0, 1, -6);  // 蓝方有子
        cfg.level = AiLevel::Normal;
        CHECK(AiChooseMove(b, Color::Red, 1, cfg, mv) && mv.x1 == 4 && mv.y1 == 4,
              "Normal 能一步赢就走");
        cfg.level = AiLevel::Hard; cfg.searchdepth = 3;
        CHECK(AiChooseMove(b, Color::Red, 1, cfg, mv) && mv.x1 == 4 && mv.y1 == 4,
              "Hard 能一步赢就走");

        // (b) 三方向都空时，选 Chebyshev 距离最小的落点（右下）
        b.clear();
        b.set(1, 1, 1);
        b.set(2, 0, -5); b.set(4, 4, -6);
        cfg.level = AiLevel::Normal;
        CHECK(AiChooseMove(b, Color::Red, 1, cfg, mv) && mv.x1 == 2 && mv.y1 == 2,
              "Normal 选距离最小的落点");

        // (c) 空棋盘 —— 无合法走法
        b.clear();
        cfg.level = AiLevel::Normal;
        CHECK(!AiChooseMove(b, Color::Red, 3, cfg, mv), "空棋盘返回 false");

        // (d) Easy 有随机性
        b.clear();
        b.set(2, 2, 2);
        b.set(2, 0, -5); b.set(4, 4, -6);
        cfg.level = AiLevel::Easy;
        {
            int seen[5][5] = {};
            int kinds = 0;
            for (int i = 0; i < 60; ++i) {
                Move m;
                if (AiChooseMove(b, Color::Red, 2, cfg, m) && !seen[m.x1][m.y1]) {
                    seen[m.x1][m.y1] = 1;
                    ++kinds;
                }
            }
            std::printf("    Easy 60 次出现 %d 种落点\n", kinds);
            CHECK(kinds >= 2, "Easy 有随机性");
        }

        // (e) Easy 能赢必走（20 次全中）
        b.clear();
        b.set(4, 3, 1); b.set(2, 0, -5); b.set(0, 1, -6);
        cfg.level = AiLevel::Easy;
        {
            int win = 0;
            for (int i = 0; i < 20; ++i) {
                Move m;
                if (AiChooseMove(b, Color::Red, 1, cfg, m) && m.x1 == 4 && m.y1 == 4) ++win;
            }
            CHECK(win == 20, "Easy 能赢必走（20/20）");
        }

        // (f) 不吃自己的棋子
        b.clear();
        b.set(2, 2, 2); b.set(3, 3, 5);      // 右下是自己 5 号
        b.set(2, 0, -5); b.set(4, 4, -6);
        cfg.level = AiLevel::Normal;
        CHECK(AiChooseMove(b, Color::Red, 2, cfg, mv) && !(mv.x1 == 3 && mv.y1 == 3),
              "Normal 不主动吃自己的棋子");

        // 红可向右吃掉蓝方最后一枚。另一个测试覆盖已结束的对局。
        b.clear();
        b.set(1, 2, 1);
        b.set(2, 2, -4);
        cfg.level = AiLevel::Hard;
        CHECK(AiChooseMove(b, Color::Red, 1, cfg, mv) && mv.x1==2 && mv.y1==2,
              "Hard 吃掉最后一枚");
        b.set(0, 0, -5);
        CHECK(!AiChooseMove(b, Color::Red, 1, cfg, mv), "终局不再出招");
    }


    // ---------- 14. isValidPosition ----------
    std::printf("\n[14] 棋盘合法性校验\n");
    {
        Board b;

        b = makeRandomBoard();
        CHECK(isValidPosition(b), "随机开局合法");

        b.clear();
        CHECK(isValidPosition(b), "空盘合法");

        b.clear();
        b.set(0, 0, 3);
        b.set(1, 0, 3);
        CHECK(!isValidPosition(b), "重复红 3 号不合法");

        b.clear();
        b.set(4, 4, -3);
        b.set(3, 4, -3);
        CHECK(!isValidPosition(b), "重复蓝 3 号不合法");

        // 红蓝各一枚 3 号：合法（seen 必须是 [2][7] 两维）
        b.clear();
        b.set(0, 0,  3);
        b.set(4, 4, -3);
        CHECK(isValidPosition(b), "红蓝各一枚 3 号合法");

        b.clear();
        b.set(0, 0, 7);
        CHECK(!isValidPosition(b), "值为 7 不合法");

        b.clear();
        b.set(0, 0, -7);
        CHECK(!isValidPosition(b), "值为 -7 不合法");
    }

    // ---------- 15. 存盘读盘 ----------
    std::printf("\n[15] 存盘读盘\n");
    {
        const std::string path = "/tmp/einstein_test_save.txt";
        std::string err;

        // 构造有代表性的状态
        GameState st;
        st.phase      = Phase::Playing;
        st.turn       = Color::Blue;
        st.humanColor = Color::Red;
        st.dice       = 4;
        st.winner     = -1;
        st.board.clear();
        st.board.set(0, 0,  1);
        st.board.set(1, 0,  2);
        st.board.set(4, 4, -1);
        st.board.set(3, 4, -2);

        // (1) 保存
        CHECK(saveGame(st, path, err), "saveGame 成功");

        // (2) 读回
        GameState ld;
        CHECK(loadGame(path, ld, err), "loadGame 成功");

        // (3) 逐字段比对
        CHECK(ld.phase      == st.phase,      "phase 一致");
        CHECK(ld.turn       == st.turn,       "turn 一致");
        CHECK(ld.humanColor == st.humanColor, "humanColor 一致");
        CHECK(ld.dice       == st.dice,       "dice 一致（4）");
        CHECK(ld.board.at(0, 0) ==  1, "棋盘 (0,0) 一致");
        CHECK(ld.board.at(1, 0) ==  2, "棋盘 (1,0) 一致");
        CHECK(ld.board.at(4, 4) == -1, "棋盘 (4,4) 一致");
        CHECK(ld.board.at(3, 4) == -2, "棋盘 (3,4) 一致");

        // (4) dice = 0（未掷骰）也能往返
        st.dice = 0;
        CHECK(saveGame(st, path, err), "dice=0 能保存");
        CHECK(loadGame(path, ld, err) && ld.dice == 0, "dice=0 能读回");

        // (5) 文件不存在：返回 false，且 out 不被改动
        GameState keep;
        keep.dice = 99;                       // 哨兵值
        CHECK(!loadGame("/tmp/einstein_no_such_file_xyz.txt", keep, err),
              "文件不存在返回 false");
        CHECK(keep.dice == 99, "失败时 out 未被改动");
        CHECK(!err.empty(),    "失败时 err 有内容");

        // (6) 版本号错误
        {
            std::ofstream f("/tmp/einstein_bad_ver.txt");
            f << "EINSTEIN 99\nphase PLAYING\nturn RED\nhuman RED\ndice 0\nboard\n";
            for (int i = 0; i < 25; ++i) { f << "0 "; if (i % 5 == 4) f << "\n"; }
            f << "END\n";
        }
        CHECK(!loadGame("/tmp/einstein_bad_ver.txt", keep, err), "版本号错误返回 false");

        // (7) 棋盘有重复编号
        {
            std::ofstream f("/tmp/einstein_dup.txt");
            f << "EINSTEIN 1\nphase PLAYING\nturn RED\nhuman RED\ndice 0\nboard\n";
            f << "3 3 0 0 0\n0 0 0 0 0\n0 0 0 0 0\n0 0 0 0 0\n0 0 0 0 0\n";
            f << "END\n";
        }
        CHECK(!loadGame("/tmp/einstein_dup.txt", keep, err), "重复编号返回 false");

        // (8) 文件被截断（缺 END）
        {
            std::ofstream f("/tmp/einstein_trunc.txt");
            f << "EINSTEIN 1\nphase PLAYING\nturn RED\nhuman RED\ndice 0\nboard\n";
            f << "1 0 0 0 0\n0 0 0 0 0\n0 0 0 0 0\n0 0 0 0 0\n0 0 0 0 0\n";
            // 故意不写 END
        }
        CHECK(!loadGame("/tmp/einstein_trunc.txt", keep, err), "缺少 END 返回 false");

        // (9) phase 值非法
        {
            std::ofstream f("/tmp/einstein_bad_phase.txt");
            f << "EINSTEIN 1\nphase ZZZZ\nturn RED\nhuman RED\ndice 0\nboard\n";
            for (int i = 0; i < 25; ++i) { f << "0 "; if (i % 5 == 4) f << "\n"; }
            f << "END\n";
        }
        CHECK(!loadGame("/tmp/einstein_bad_phase.txt", keep, err), "phase 非法返回 false");

        // (10) 棋子值越界
        {
            std::ofstream f("/tmp/einstein_bad_val.txt");
            f << "EINSTEIN 1\nphase PLAYING\nturn RED\nhuman RED\ndice 0\nboard\n";
            f << "9 0 0 0 0\n0 0 0 0 0\n0 0 0 0 0\n0 0 0 0 0\n0 0 0 0 0\n";
            f << "END\n";
        }
        CHECK(!loadGame("/tmp/einstein_bad_val.txt", keep, err), "值越界返回 false");

        // (11) 骰子越界
        {
            std::ofstream f("/tmp/einstein_bad_dice.txt");
            f << "EINSTEIN 1\nphase PLAYING\nturn RED\nhuman RED\ndice 9\nboard\n";
            for (int i = 0; i < 25; ++i) { f << "0 "; if (i % 5 == 4) f << "\n"; }
            f << "END\n";
        }
        CHECK(!loadGame("/tmp/einstein_bad_dice.txt", keep, err), "骰子越界返回 false");

        // 清理
        std::remove(path.c_str());
        std::remove("/tmp/einstein_bad_ver.txt");
        std::remove("/tmp/einstein_dup.txt");
        std::remove("/tmp/einstein_trunc.txt");
        std::remove("/tmp/einstein_bad_phase.txt");
        std::remove("/tmp/einstein_bad_val.txt");
        std::remove("/tmp/einstein_bad_dice.txt");

        std::printf("    存档文件格式示例见 /tmp（已清理）\n");
    }


    // ---------- 16. 猜先 / 开新局 ----------
    std::printf("\n[16] 猜先与开新局\n");
    {
        // 人执红：人先手
        GameState a = newGame(FirstMoveChoice::HumanRed);
        CHECK(a.humanColor == Color::Red,                 "人执红：humanColor = Red");
        CHECK(a.turn == Color::Red,                        "人执红：turn = Red（红方先行）");
        CHECK(a.phase == Phase::Layout,                    "人执红：phase = Layout");
        CHECK(a.dice == 0,                                 "人执红：dice = 0（未掷）");
        CHECK(a.winner == -1,                              "人执红：winner = -1");
        CHECK(countPieces(a.board, Color::Red)  == 0,      "人执红：空棋盘（红 0 枚）");
        CHECK(countPieces(a.board, Color::Blue) == 0,      "人执红：空棋盘（蓝 0 枚）");

        // 人执蓝：电脑先手。关键——turn 仍是 Red，不是 Blue
        GameState b = newGame(FirstMoveChoice::HumanBlue);
        CHECK(b.humanColor == Color::Blue,                 "人执蓝：humanColor = Blue");
        CHECK(b.turn == Color::Red,                        "人执蓝：turn = Red（红方先行，非 Blue）");
        CHECK(b.phase == Phase::Layout,                    "人执蓝：phase = Layout");

        // 随机：100 次里红蓝都要出现
        {
            int red = 0, blue = 0;
            for (int i = 0; i < 100; ++i) {
                GameState r = newGame(FirstMoveChoice::Random);
                if (r.humanColor == Color::Red) ++red; else ++blue;
            }
            std::printf("    随机 100 次：红 %d 次，蓝 %d 次\n", red, blue);
            CHECK(red > 0 && blue > 0, "随机猜先红蓝都出现过");
        }

        // 猜先结果能存能读
        {
            const std::string p2 = "/tmp/einstein_humanblue.txt";
            std::string e2;
            CHECK(saveGame(b, p2, e2), "人执蓝状态能保存");

            GameState ld2;
            CHECK(loadGame(p2, ld2, e2), "人执蓝状态能读取");
            CHECK(ld2.humanColor == Color::Blue, "读回来 humanColor 仍是 Blue");
            CHECK(ld2.turn == Color::Red,         "读回来 turn 仍是 Red");
            std::remove(p2.c_str());
        }
    }

    // ---------- 汇总 ----------
    std::printf("\n========== 通过 %d 项，失败 %d 项 ==========\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
