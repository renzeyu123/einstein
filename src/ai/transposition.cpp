#include "ai/transposition.hpp"
#include "ai/position.hpp"
#include <algorithm>

namespace einstein {
std::uint64_t boardKey(const Board& b,Color side,int dice) {
    return engine::Position(b).key | (std::uint64_t(side)<<60) | (std::uint64_t(dice)<<61);
}
static unsigned slot(std::uint64_t key,int depth) {
    key ^= std::uint64_t(depth)*0x9e3779b97f4a7c15ULL;
    return (key*0xbf58476d1ce4e5b9ULL)>>46;
}
TranspositionTable::TranspositionTable():entries(kSize) {}
void TranspositionTable::clear() {
    if (++generation==0) {
        std::fill(entries.begin(),entries.end(),Entry{});
        generation=1;
    }
    resetStats();
}
const TranspositionTable::Entry* TranspositionTable::find(std::uint64_t key,int depth) const {
    const Entry& entry=entries[slot(key,depth)];
    if (entry.generation!=generation || entry.key!=key || entry.depth!=depth) return nullptr;
    ++hits_;
    return &entry;
}
void TranspositionTable::store(std::uint64_t key,int depth,double value,std::uint32_t preferred,bool lower,bool solved) {
    entries[slot(key,depth)]={key,value,generation,depth,lower,solved,preferred};
    ++stores_;
}
bool TranspositionTable::probe(std::uint64_t key,int depth,int& value) const {
    const auto* entry=find(key,depth);
    if (!entry || entry->lower) return false;
    value=static_cast<int>(entry->value);
    return true;
}
TranspositionTable& globalTT() {
    static thread_local TranspositionTable table;
    return table;
}
}
