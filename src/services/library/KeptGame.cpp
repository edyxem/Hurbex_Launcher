#include "hurbex/library/KeptGame.h"

#include <charconv>
#include <string_view>

namespace hurbex {
namespace {

std::string key(const GameId& id, std::string_view what) { return "game." + id + "." + std::string(what); }

std::string read(IStorage& storage, const GameId& id, std::string_view what) {
    return storage.setting(key(id, what)).value_or("");
}

} // namespace

std::string chosenNameKey(const GameId& id) { return key(id, "name"); }

void keepHidden(IStorage& storage, const GameId& id, bool hidden) {
    storage.setSetting(key(id, "hidden"), hidden ? "1" : "");
}

bool keptHidden(IStorage& storage, const GameId& id) { return read(storage, id, "hidden") == "1"; }

void keepGame(IStorage& storage, const Game& game) {
    storage.setSetting(key(game.id, "favorite"), game.favorite ? "1" : "");
    keepHidden(storage, game.id, game.hidden);
    storage.setSetting(key(game.id, "order"), game.customOrder >= 0 ? std::to_string(game.customOrder) : "");
    storage.setSetting(key(game.id, "found_name"), game.name);
}

KeptGame keptGame(IStorage& storage, const GameId& id) {
    KeptGame kept;
    kept.favorite = read(storage, id, "favorite") == "1";
    kept.hidden = keptHidden(storage, id);
    kept.foundName = read(storage, id, "found_name");
    const std::string order = read(storage, id, "order");
    int place = -1;
    const auto [end, error] = std::from_chars(order.data(), order.data() + order.size(), place);
    if (error == std::errc() && end == order.data() + order.size() && place >= 0) {
        kept.customOrder = place;
    }
    return kept;
}

std::string keptName(IStorage& storage, const GameId& id) {
    std::string chosen = storage.setting(chosenNameKey(id)).value_or("");
    return chosen.empty() ? read(storage, id, "found_name") : chosen;
}

} // namespace hurbex
