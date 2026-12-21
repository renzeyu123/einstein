#pragma once
#include "game/state.hpp"
#include <filesystem>
#include <string>

namespace einstein {
enum class SlotStatus { Empty, Valid, Invalid };
struct Slot {
    SlotStatus status = SlotStatus::Empty;
    GameState game;
    std::string date;
};

bool loadCheckpoint(const std::filesystem::path&, GameState&);
bool writeCheckpoint(const std::filesystem::path&, const GameState&);
Slot readSlot(const std::filesystem::path& file);
bool writeSlot(const std::filesystem::path& file, const GameState& game);
}
