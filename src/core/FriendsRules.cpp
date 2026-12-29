#include "hurbex/core/FriendsRules.h"

#include <algorithm>
#include <string>

namespace hurbex {
namespace {

// Small letters and digits only; the signs beyond ASCII that names carry (’ ™ ®) are dropped,
// the other letters (é, ж, 龍) are kept as they are.
std::string plainName(std::string_view name) {
    std::string plain;
    for (std::size_t i = 0; i < name.size(); ++i) {
        const auto c = static_cast<unsigned char>(name[i]);
        if (c >= 'A' && c <= 'Z') {
            plain += static_cast<char>(c + 0x20U);
        } else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
            plain += static_cast<char>(c);
        } else if (name.substr(i).starts_with("\xC2\xAE")) { // ®
            i += 1;
        } else if (c == 0xE2U) { // punctuation and signs: three bytes
            i += 2;
        } else if (c >= 0x80U) {
            plain += static_cast<char>(c);
        }
    }
    return plain;
}

} // namespace

bool sameGame(std::string_view a, std::string_view b) {
    if (a.empty() || b.empty()) {
        return false;
    }
    if (a == b) {
        return true;
    }
    const std::string plain = plainName(a);
    return !plain.empty() && plain == plainName(b);
}

bool canPlayTogether(const Friend& with, std::string_view game) {
    const auto it = std::ranges::find_if(with.games, [&](const FriendGame& g) { return sameGame(g.name, game); });
    return it == with.games.end() || it->mode != PlayMode::Solo;
}

void hideGame(FriendsState& state, const FriendId& who, std::string_view game) {
    for (Friend& f : state.friends) {
        if (f.id != who) {
            continue;
        }
        if (sameGame(f.playing, game)) {
            f.playing.clear(); // still online: only the game is hidden
        }
        if (sameGame(f.lastGame, game)) {
            f.lastGame.clear();
        }
        std::erase_if(f.games, [&](const FriendGame& g) { return sameGame(g.name, game); });
    }
    for (FriendRequest& r : state.requests) {
        if (r.id == who && sameGame(r.playing, game)) {
            r.playing.clear();
        }
    }
    std::erase_if(state.plans, [&](const PlannedGame& p) { return p.with == who && sameGame(p.game, game); });
    std::erase_if(state.activity, [&](const FriendActivity& a) { return a.who == who && sameGame(a.game, game); });
}

} // namespace hurbex
