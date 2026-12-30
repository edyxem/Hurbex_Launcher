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

constexpr std::string_view kInvitePage = "hurbex.games/invitation#";
constexpr std::string_view kInviteApp = "hurbex://invite/";
constexpr std::size_t kInviteCode = 16; // letters (supabase: invite_links.code)

} // namespace

std::string inviteLink(std::string_view code) { return "https://" + std::string(kInvitePage) + std::string(code); }

std::string inviteCodeIn(std::string_view text) {
    for (const auto before : {kInvitePage, kInviteApp}) {
        const auto start = text.find(before);
        if (start == std::string_view::npos) {
            continue;
        }
        const auto rest = text.substr(start + before.size());
        const auto length = std::min(rest.find_first_not_of("0123456789abcdef"), rest.size());
        const bool goesOn = length < rest.size() && ((rest[length] >= 'g' && rest[length] <= 'z') || (rest[length] >= 'A' && rest[length] <= 'Z'));
        if (length == kInviteCode && !goesOn) {
            return std::string(rest.substr(0, length));
        }
    }
    return {};
}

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

bool canPlayTogether(const Friend& with, std::string_view game, PlayMode known) {
    if (known != PlayMode::Unknown) {
        return known == PlayMode::Multiplayer;
    }
    const auto it = std::ranges::find_if(with.games, [&](const FriendGame& g) { return sameGame(g.name, game); });
    return it == with.games.end() || it->mode != PlayMode::Solo;
}

bool canPlayInGroup(const FriendsState& state, std::string_view game, PlayMode known) {
    if (known != PlayMode::Unknown) {
        return known == PlayMode::Multiplayer;
    }
    return std::ranges::all_of(state.friends, [&](const Friend& f) { return canPlayTogether(f, game); });
}

std::size_t letterCount(std::string_view utf8) {
    // The bytes 10xxxxxx continue a letter that has already been counted.
    return static_cast<std::size_t>(std::ranges::count_if(utf8, [](char c) { return (static_cast<unsigned char>(c) & 0xC0U) != 0x80U; }));
}

std::string groupProblem(const FriendsState& state, std::string_view name, const std::vector<FriendId>& members,
                         std::string_view game) {
    if (name.find_first_not_of(" \t\r\n") == std::string_view::npos) {
        return "group_name_missing";
    }
    if (letterCount(name) > kGroupNameMax) {
        return "group_name_too_long";
    }
    const auto chosen = static_cast<std::size_t>(std::ranges::count_if(
        state.friends, [&](const Friend& f) { return std::ranges::find(members, f.id) != members.end(); }));
    if (chosen < kGroupMin) {
        return "group_too_small";
    }
    if (chosen > kGroupMax) {
        return "group_too_big";
    }
    if (!game.empty() && !canPlayInGroup(state, game)) {
        return "group_solo_game";
    }
    return {};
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

bool validPlayerName(std::string_view name) {
    return name.size() >= 3 && name.size() <= 20 && std::ranges::all_of(name, [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '.';
    });
}

} // namespace hurbex
