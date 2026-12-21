#include "game/save.hpp"
#include <string>
#include <fstream>
#include <iomanip>
#include <cmath>
#include "core/rules.hpp"
namespace einstein {

    // ===== 枚举 → 字符串 =====

    static const char* phaseName(Phase p) {
        if(p==Phase::Layout) return "LAYOUT";
        if(p==Phase::Playing) return "PLAYING";
        return "OVER";
    }

    static const char* colorName(Color c) {
        return c==Color::Red ? "RED" : "BLUE";
    }

    static const char* levelName(AiLevel l) {
        if(l==AiLevel::Easy)   return "EASY";
        if(l==AiLevel::Normal) return "NORMAL";
        return "HARD";
    }

    static bool parseLevel(const std::string& s,AiLevel& out) {
        if(s=="EASY")   {out=AiLevel::Easy;   return true;}
        if(s=="NORMAL") {out=AiLevel::Normal; return true;}
        if(s=="HARD")   {out=AiLevel::Hard;   return true;}
        return false;
    }

    static bool parsePhase(const std::string& s,Phase& out) {
        if(s=="LAYOUT") {out=Phase::Layout;return true;}
        if(s=="PLAYING") {out=Phase::Playing;return true;}
        if(s=="OVER") {out=Phase::Over;return true;}
        return false;
    }

    static bool parseColor(const std::string& s,Color& out) {
        if(s=="RED") {out=Color::Red;return true;}
        if(s=="BLUE") {out=Color::Blue;return true;}
        return false;
    }

    // ===== 保存 =====
    // 格式：每个 key 后面带一个空格
    //   EINSTEIN 3
    //   phase PLAYING
    //   turn BLUE
    //   human RED
    //   dice 4
    //   level NORMAL
    //   board
    //   1 2 0 0 0
    //   ...
    //   history N + N 条走棋和分析记录
    //   END
    bool saveGame(const GameState& st,const std::string& path,std::string& err) {
        std::ofstream f(path);
        if(!f.is_open()) {
            err="无法创建存档文件："+path;
            return false;
        }

        f<<"EINSTEIN 3\n";
        f<<"phase "<<phaseName(st.phase)<<"\n";
        f<<"turn "<<colorName(st.turn)<<"\n";
        f<<"human "<<colorName(st.humanColor)<<"\n";
        f<<"dice "<<st.dice<<"\n";
        f<<"level "<<levelName(st.level)<<"\n";
        f<<"board\n";

        // 外层 y（行），内层 x（列）。读的时候必须同一顺序，否则棋盘转置
        for(int y=0;y<kSize;y++) {
            for(int x=0;x<kSize;x++) {
                if(x>0) f<<' ';
                f<<st.board.at(x,y);
            }
            f<<'\n';
        }

        f<<"history "<<st.history.size()<<'\n'<<std::setprecision(17);
        for (const auto& step:st.history) {
            auto m=step.move;
            const auto& a=step.analysis;
            f<<m.x0<<' '<<m.y0<<' '<<m.x1<<' '<<m.y1<<' '<<step.piece<<' '<<step.captured
             <<' '<<step.dice<<' '<<a.reachedDepth<<' '<<a.nodes<<' '<<a.elapsedMs
             <<' '<<a.hasScore<<' '<<a.score<<' '<<a.solved<<'\n';
        }
        f<<"END\n";

        f.close();
        if(f.fail()) {
            err="写入失败（磁盘空间不足或权限不足）："+path;
            return false;
        }
        return true;
    }

    // ===== 读取 =====
    // 关键：所有数据先读到 tmp，全部校验通过才赋值给 out。
    // 任何一步失败时 out 完全没被碰过 → 满足"读档失败不破坏当前对局"
    bool loadGame(const std::string& path,GameState& out,std::string& err) {
        std::ifstream f(path);
        if(!f.is_open()) {
            err="文件不存在或无法打开："+path;
            return false;
        }

        GameState tmp;
        std::string key,val;

        // 首行：EINSTEIN <版本>
        std::string magic;
        int ver=0;
        if(!(f>>magic>>ver)) {
            err="文件为空或格式错误（首行应为 EINSTEIN 1）";
            return false;
        }
        if(magic!="EINSTEIN") {
            err="不是 EinStein 存档文件（首行为 "+magic+"）";
            return false;
        }
        if(ver<1 || ver>3) {
            err="不支持的存档版本："+std::to_string(ver);
            return false;
        }

        // phase
        if(!(f>>key>>val)) {err="缺少 phase 行";return false;}
        if(key!="phase") {err="第 2 行应为 phase，实际是 "+key;return false;}
        if(!parsePhase(val,tmp.phase)) {err="phase 值非法："+val;return false;}

        // turn
        if(!(f>>key>>val)) {err="缺少 turn 行";return false;}
        if(key!="turn") {err="应为 turn，实际是 "+key;return false;}
        if(!parseColor(val,tmp.turn)) {err="turn 值非法："+val;return false;}

        // human
        if(!(f>>key>>val)) {err="缺少 human 行";return false;}
        if(key!="human") {err="应为 human，实际是 "+key;return false;}
        if(!parseColor(val,tmp.humanColor)) {err="human 值非法："+val;return false;}

        // dice（0 表示本回合未掷）
        int d=0;
        if(!(f>>key>>d)) {err="缺少 dice 行";return false;}
        if(key!="dice") {err="应为 dice，实际是 "+key;return false;}
        if(d<0||d>6) {err="骰子点数必须在 0..6，实际是 "+std::to_string(d);return false;}
        tmp.dice=d;

        // v2 新增：AI 难度。v1 旧档没有这一行，按 NORMAL 处理。
        tmp.level=AiLevel::Normal;
        if(ver>=2) {
            if(!(f>>key>>val)) {err="缺少 level 行";return false;}
            if(key!="level") {err="应为 level，实际是 "+key;return false;}
            if(!parseLevel(val,tmp.level)) {err="level 值非法："+val;return false;}
        }

        // board 标记
        if(!(f>>key)) {err="缺少 board 标记";return false;}
        if(key!="board") {err="应为 board 标记，实际是 "+key;return false;}

        // 棋盘 5x5
        tmp.board.clear();
        for(int y=0;y<kSize;y++) {
            for(int x=0;x<kSize;x++) {
                int v=0;
                if(!(f>>v)) {
                    err="棋盘数据不完整（第 "+std::to_string(y+1)+" 行第 "+std::to_string(x+1)+" 列缺失）";
                    return false;
                }
                if(v<-6||v>6) {
                    err="棋子值越界："+std::to_string(v);
                    return false;
                }
                tmp.board.set(x,y,v);
            }
        }

        // 整体合法性：每色每号最多一枚
        if(!isValidPosition(tmp.board)) {
            err="棋盘非法：存在重复编号或越界棋子";
            return false;
        }

        if (tmp.phase==Phase::Over) tmp.winner=winner(tmp.board);
        if (ver==3) {
            int count;
            // 双方共 12 枚棋，每步至少消耗一格到目标的曼哈顿距离。
            err="走棋记录损坏";
            if (!(f>>key>>count) || key!="history" || count<0 || count>96) return false;
            tmp.history.resize(count);
            for (auto& step:tmp.history) {
                auto& m=step.move;
                auto& a=step.analysis;
                if (!(f>>m.x0>>m.y0>>m.x1>>m.y1>>step.piece>>step.captured>>step.dice
                      >>a.reachedDepth>>a.nodes>>a.elapsedMs>>a.hasScore>>a.score>>a.solved)
                    || !inBoard(m.x0,m.y0) || !inBoard(m.x1,m.y1)
                    || !step.piece || step.piece< -6 || step.piece>6
                    || step.captured< -6 || step.captured>6 || step.dice<1 || step.dice>6
                    || a.nodes<0 || a.elapsedMs<0 || a.reachedDepth<0 || a.reachedDepth>96
                    || !std::isfinite(a.score) || std::abs(a.score)>1.000001) return false;
            }
            auto board=tmp.board;
            auto side=tmp.turn;
            if (tmp.phase==Phase::Over) side=side==Color::Red?Color::Blue:Color::Red;
            for (auto i=tmp.history.rbegin();i!=tmp.history.rend();++i) {
                side=side==Color::Red?Color::Blue:Color::Red;
                const auto m=i->move;
                if (colorOf(i->piece)!=side || board.at(m.x0,m.y0) || board.at(m.x1,m.y1)!=i->piece) return false;
                board.set(m.x0,m.y0,i->piece);
                board.set(m.x1,m.y1,i->captured);
                if (!isValidPosition(board) || winner(board)!=-1 || !isLegalMove(board,side,i->dice,m)) return false;
            }
            err.clear();
        }

        // END（防文件被截断）
        if(!(f>>key)) {err="文件不完整（缺少 END 标记）";return false;}
        if(key!="END") {err="文件结尾应为 END，实际是 "+key;return false;}

        // 全部通过，才写回 out
        out=tmp;
        return true;
    }
}
