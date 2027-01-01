#include "hurbex/core/FriendsRules.h"

#include <algorithm>
#include <map>
#include <string>
#include <utility>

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

using Answer = FriendMessage::Answer;
bool open(const std::string& game, Answer answer, Clock::time_point at, Clock::time_point now) {
    return !game.empty() && (answer == Answer::Waiting || answer == Answer::Later) && !inviteOver(at, now);
}

constexpr std::string_view kInvitePage = "hurbex.games/invitation#";
constexpr std::string_view kInviteApp = "hurbex://invite/";
constexpr std::size_t kInviteCode = 16; // letters (supabase: invite_links.code)
constexpr std::size_t kGameNameBytes = 200, kLibraryBytes = 131072; // supabase: shared_profiles.games
constexpr std::size_t kLibraryGames = 5000; // more is not a library: the rest is not read

} // namespace

std::string inviteLink(std::string_view code) { return "https://" + std::string(kInvitePage) + std::string(code); }

std::string pageLink(std::string_view code) { return "https://hurbex.games/profil#" + std::string(code); }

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
    return !a.empty() && !b.empty() && (a == b || gameKey(a) == gameKey(b));
}

std::string gameKey(std::string_view name) {
    std::string plain = plainName(name);
    return plain.empty() ? std::string(name) : plain; // nothing but signs: the name as it is
}

std::string libraryText(const std::vector<std::string>& names) {
    std::map<std::string, std::string> games; // by key: each one once, sorted
    for (std::string name : names) {
        std::ranges::replace_if(name, [](char c) { return static_cast<unsigned char>(c) < 0x20U; }, ' ');
        if (name.size() > kGameNameBytes) {
            std::size_t end = kGameNameBytes;
            while (end > 0 && (static_cast<unsigned char>(name[end]) & 0xC0U) == 0x80U) {
                --end; // never in the middle of a letter
            }
            name.resize(end);
        }
        if (name.find_first_not_of(' ') != std::string::npos) {
            games.try_emplace(gameKey(name), std::move(name));
        }
    }
    std::string text;
    for (const auto& [key, name] : games) {
        if (text.size() + name.size() + 1 > kLibraryBytes) {
            break;
        }
        text += (text.empty() ? "" : "\n") + name;
    }
    return text;
}

std::vector<std::string> libraryNames(std::string_view text) {
    std::vector<std::string> names;
    while (!text.empty() && names.size() < kLibraryGames) {
        const auto end = std::min(text.find('\n'), text.size());
        if (end > 0) {
            names.emplace_back(text.substr(0, end));
        }
        text.remove_prefix(std::min(end + 1, text.size()));
    }
    return names;
}

bool canPlayTogether(const Friend& with, std::string_view game, PlayMode known) {
    if (known != PlayMode::Unknown) {
        return known == PlayMode::Multiplayer;
    }
    return std::ranges::none_of(with.games, [&](const FriendGame& g) { return g.mode == PlayMode::Solo && sameGame(g.name, game); });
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

bool inviteOver(Clock::time_point sent, Clock::time_point now) { return now - sent >= kInviteLasts; }

bool canAccept(const FriendMessage& m, Clock::time_point now) { return !m.mine && open(m.inviteGame, m.answer, m.at, now); }
bool canAccept(const GroupMessage& m, Clock::time_point now) { return !m.from.empty() && open(m.inviteGame, m.answer, m.at, now); }
bool waitsForAnswer(const FriendMessage& m, Clock::time_point now) { return canAccept(m, now) && m.answer == Answer::Waiting; }
bool waitsForAnswer(const GroupMessage& m, Clock::time_point now) { return canAccept(m, now) && m.answer == Answer::Waiting; }

bool validPlayerName(std::string_view name) {
    return name.size() >= 3 && name.size() <= 20 && std::ranges::all_of(name, [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '.';
    });
}

std::string cleanPlayerName(std::string_view typed) {
    std::string name;
    if (const auto first = typed.find_first_not_of(" \t\r\n"); first != std::string_view::npos) {
        name = typed.substr(first, typed.find_last_not_of(" \t\r\n") - first + 1);
    }
    std::ranges::transform(name, name.begin(), [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + ('a' - 'A')) : c; });
    return name;
}

std::string suggestedPlayerName(std::string_view name, std::string_view fallback, unsigned digits) {
    // The letters U+00C0 to U+00FF without their accent ("-": left out). In UTF-8 they are the byte
    // C3, then 80 to BF: the place in this list.
    static constexpr std::string_view kPlain = "aaaaaaaceeeeiiiidnooooo-ouuuuy-saaaaaaaceeeeiiiidnooooo-ouuuuy-y";
    std::string out;
    const std::string small = cleanPlayerName(name);
    for (std::size_t i = 0; i < small.size(); ++i) {
        const auto c = static_cast<unsigned char>(small[i]);
        const char next = c == 0xC3 && i + 1 < small.size() ? kPlain[static_cast<unsigned char>(small[++i]) & 0x3FU] : small[i];
        if (validPlayerName(std::string(3, next))) { // an allowed character
            out += next;
        } else if (next == ' ' && !out.empty() && out.back() != '_') {
            out += '_';
        }
    }
    const std::string end = digits == 0 ? std::string() : std::to_string(digits % 10000);
    out = out.substr(0, 20 - end.size());
    if (out.size() < 3) {
        out = fallback;
    }
    return out + end;
}

std::string nameOf(const FriendsState& state, const FriendId& who) {
    const auto in = [&who](const auto& people) {
        const auto it = std::ranges::find_if(people, [&who](const auto& p) { return p.id == who; });
        return it != people.end() ? it->name : std::string();
    };
    std::string name = in(state.friends);
    if (name.empty()) {
        name = in(state.requests);
    }
    for (const auto& group : state.groups) {
        if (name.empty()) {
            name = in(group.members);
        }
    }
    return name;
}

bool isBlocked(const FriendsState& state, const FriendId& who) {
    return std::ranges::any_of(state.blocked, [&who](const BlockedPlayer& p) { return p.id == who; });
}

} // namespace hurbex
