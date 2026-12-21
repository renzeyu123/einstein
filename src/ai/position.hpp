#pragma once
#include "core/board.hpp"
#include <algorithm>
#include <array>
#include <cstdint>

namespace einstein::engine {

// 棋子 ID 0..5 为红，6..11 为蓝。每枚用五位保存格号 + 1，零表示出局。
struct Step {
    int from, to;
    Move move() const { return {from%5, from/5, to%5, to/5}; }
};

struct Destinations {
    int squares[3]{};
    int count = 0;
};

struct Group {
    unsigned choices = 0;
    int weight = 0;
};

struct Dice {
    unsigned allowed[7]{};
    Group groups[6]{};
    int count = 0;

    explicit Dice(unsigned alive = 0) {
        if (!alive) return;
        for (int d = 1; d <= 6; ++d) {
            unsigned bit = 1u << (d-1);
            unsigned choices = alive & bit;
            if (!choices) {
                for (unsigned lower = bit >> 1; lower; lower >>= 1)
                    if (alive & lower) { choices |= lower; break; }
                for (unsigned upper = bit << 1; upper < 64; upper <<= 1)
                    if (alive & upper) { choices |= upper; break; }
            }
            allowed[d] = choices;
            int i = 0;
            while (i < count && groups[i].choices != choices) ++i;
            if (i == count) groups[count++].choices = choices;
            ++groups[i].weight;
        }
        std::sort(groups, groups+count, [](Group a, Group b) { return a.weight > b.weight; });
    }
};

inline constexpr int power[] = {1,5,25,125,625,3125};
inline int distance(int side, int square) {
    int relative = side ? square : 24-square;
    return std::max(relative/5, relative%5);
}

struct Geometry {
    Dice dice[64];
    Destinations targets[2][25]{};
    unsigned sources[2][25]{};

    Geometry() {
        for (int mask=1; mask<64; ++mask) dice[mask] = Dice(mask);
        for (int side=0; side<2; ++side) {
            for (int square=0; square<25; ++square) {
                auto& list = targets[side][square];
                for (Pos delta : Dir[side]) {
                    int x = square%5 + delta.x, y = square/5 + delta.y;
                    if (!inBoard(x,y)) continue;
                    int next = 5*y+x;
                    list.squares[list.count++] = next;
                    sources[side][next] |= 1u << square;
                }
            }
        }
    }
};
inline const Geometry geometry;

// 仅搜索使用，外部 Board 和存档格式不变。
struct Position {
    std::int8_t cell[25]; // -1 表示空格
    std::uint8_t square[12]{};
    unsigned alive[2]{}, occupied[2]{};
    int code[2]{};
    std::uint64_t key = 0;

    explicit Position(const Board& board) {
        std::fill_n(cell,25,-1);
        for (int i=0; i<25; ++i) {
            int piece = board.at(i%5,i/5);
            if (piece) place(i, (piece<0 ? 6 : 0) + numberOf(piece)-1);
        }
    }

    void place(int at, int id) {
        int side=id/6, n=id%6;
        cell[at]=id;
        square[id]=at;
        alive[side] |= 1u<<n;
        occupied[side] |= 1u<<at;
        code[side] += distance(side,at)*power[n];
        key |= std::uint64_t(at+1) << (5*id);
    }

    void remove(int at) {
        int id=cell[at], side=id/6, n=id%6;
        cell[at]=-1;
        alive[side] &= ~(1u<<n);
        occupied[side] &= ~(1u<<at);
        code[side] -= distance(side,at)*power[n];
        key &= ~(std::uint64_t(31) << (5*id));
    }

    Position play(Step step) const {
        Position next=*this;
        int id=cell[step.from];
        if (cell[step.to]>=0) next.remove(step.to);
        next.remove(step.from);
        next.place(step.to,id);
        return next;
    }

    bool won(int side) const {
        return !alive[1-side] || (occupied[side] & (1u << (side ? 0 : 24)));
    }

    bool threat(int side) const {
        unsigned origins=geometry.sources[side][side ? 0 : 24];
        unsigned enemy=occupied[1-side];
        if (enemy && !(enemy & (enemy-1)))
            origins |= geometry.sources[side][__builtin_ctz(enemy)];
        return occupied[side] & origins;
    }
};

} // namespace einstein::engine
