#pragma once
#include "game/state.hpp"
#include <string>

namespace einstein {

    //保存，成功返回true，失败返回err写原因
    bool saveGame(const GameState& st, const std::string& path, std::string& err);

    //读取成功返回true并写入out，失败时保持原样，err写原因
    bool loadGame(const std::string& path, GameState& out, std::string& err);
}
