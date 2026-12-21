#pragma once
#include "core/board.hpp"
#include <cstdint>
#include <vector>

namespace einstein {
class TranspositionTable {
public:
    static constexpr int kSize=1<<18;
    struct Entry {
        std::uint64_t key=0;
        double value=0;
        unsigned generation=0;
        int depth=0;
        bool lower=false; // 剪枝下界，只能在仍足以截断时复用
        bool solved=false; // 此值或下界未依赖静态估值
        std::uint32_t preferred=0; // 每枚棋子的最优落点，占五位
    };
    TranspositionTable();
    void clear();
    const Entry* find(std::uint64_t key,int depth) const;
    void store(std::uint64_t key,int depth,double value,std::uint32_t preferred=0,
               bool lower=false,bool solved=false);
    bool probe(std::uint64_t key,int depth,int& value) const;
    int hits() const { return hits_; }
    int stores() const { return stores_; }
    void resetStats() { hits_=stores_=0; }
private:
    std::vector<Entry> entries;
    unsigned generation=1;
    mutable int hits_=0;
    int stores_=0;
};
std::uint64_t boardKey(const Board& b,Color toMove,int dice);
TranspositionTable& globalTT();
}
