#include "game/slots.hpp"
#include "game/save.hpp"
#include "core/rules.hpp"
#include <chrono>
#include <ctime>

namespace einstein {
namespace fs = std::filesystem;

Slot readSlot(const fs::path& file) {
    Slot result;
    std::error_code ec;
    if (!fs::exists(file, ec) && !ec) return result;
    result.status = SlotStatus::Invalid;
    if (!fs::is_regular_file(file, ec)) return result;

    std::string error;
    if (!loadGame(file.string(), result.game, error) ||
        result.game.phase != Phase::Playing || winner(result.game.board) != -1)
        return result;

    result.status = SlotStatus::Valid;
    const auto stamp = fs::last_write_time(file, ec);
    if (!ec) {
        using namespace std::chrono;
        const auto time = system_clock::to_time_t(time_point_cast<system_clock::duration>(
            stamp - fs::file_time_type::clock::now() + system_clock::now()));
        char buf[32]{};
        if (auto tm = std::localtime(&time)) {
            std::strftime(buf, sizeof(buf), "%Y-%m-%d  %H:%M", tm);
            result.date = buf;
        }
    }
    return result;
}

bool loadCheckpoint(const fs::path& file, GameState& game) {
    GameState tmp;
    std::string error;
    if (!loadGame(file.string(),tmp,error)) return false;
    if (tmp.phase==Phase::Layout) {
        if (tmp.dice || !tmp.history.empty() || tmp.turn!=Color::Red) return false;
        for(int side:{kRed,kBlue}) for(auto p:preRegion[side])
            if(colorOf(tmp.board.at(p.x,p.y))!=Color(side)) return false;
    } else if (tmp.phase==Phase::Over) {
        if(tmp.winner<0 || tmp.winner!=int(tmp.turn) || tmp.history.empty()
           || tmp.history.back().dice!=tmp.dice) return false;
    } else if (winner(tmp.board)!=-1) return false;
    game=std::move(tmp);
    return true;
}

bool writeSlot(const fs::path& file, const GameState& game) {
    return game.phase==Phase::Playing && winner(game.board)==-1 && writeCheckpoint(file,game);
}

bool writeCheckpoint(const fs::path& file,const GameState& game) {
    std::error_code ec;
    fs::create_directories(file.parent_path(), ec);
    if (ec) return false;
    // 同目录写入并校验，全部成功后再替换旧档。
    auto temp = file;
    temp += ".tmp";
    std::string error;
    GameState verify;
    if (saveGame(game, temp.string(), error) && loadCheckpoint(temp,verify)) {
        fs::rename(temp, file, ec);
        if (!ec) return true;
    }
    fs::remove(temp, ec);
    return false;
}
}
