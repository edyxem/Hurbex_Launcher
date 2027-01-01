#include "hurbex/notifications/FriendsNotifier.h"

#include "hurbex/core/FriendsRules.h"

#include <algorithm>
#include <array>
#include <map>
#include <ranges>
#include <sstream>
#include <utility>

namespace hurbex {
namespace {

constexpr const char* kToldKey = "friends.told"; // one key per line

// Everything to tell now, each with a key that says WHICH event it is: the same message never
// gives two notifications, a new message of the same friend gives another key.
using Wanted = std::map<std::string, Notification>;

std::string keyOf(const char* what, const std::string& source, std::int64_t number = 0) {
    return std::string(what) + "|" + source + "|" + std::to_string(number);
}

// The same reading for a friend (FriendMessage, `mine`) and a group (GroupMessage, `from`).
bool fromMe(const FriendMessage& m) { return m.mine; }
bool fromMe(const GroupMessage& m) { return m.from.empty(); }

template <typename Conversation>
void addConversation(Wanted& wanted, const Conversation& c, Clock::time_point now, NotificationKind messageKind, NotificationKind inviteKind) {
    // Invitations are told apart from messages: only the texts are counted among the unread ones.
    int left = c.unread;
    int texts = 0;
    std::int64_t lastText = 0;
    bool invited = false;
    for (const auto& m : c.messages | std::views::reverse) {
        if (fromMe(m)) {
            continue;
        }
        if (left > 0) {
            --left;
            if (m.inviteGame.empty()) {
                ++texts;
                lastText = std::max(lastText, m.id);
            }
        }
        if (!invited && waitsForAnswer(m, now)) {
            invited = true; // the newest one only
            wanted[keyOf("invite", c.id, m.id)] = {.kind = inviteKind, .game = m.inviteGame, .detail = c.name, .source = c.id};
        }
    }
    if (texts > 0) {
        wanted[keyOf("message", c.id, lastText)] = {.kind = messageKind, .detail = c.name, .count = texts, .source = c.id};
    }
}

Wanted wantedNow(const FriendsState& s, Clock::time_point now) {
    Wanted wanted;
    for (const auto& r : s.requests) {
        wanted[keyOf("request", r.id)] = {.kind = NotificationKind::FriendRequest, .detail = r.name, .source = r.id};
    }
    for (const auto& f : s.friends) {
        addConversation(wanted, f, now, NotificationKind::FriendMessage, NotificationKind::FriendInvite);
    }
    for (const auto& g : s.groups) {
        addConversation(wanted, g, now, NotificationKind::GroupMessage, NotificationKind::GroupInvite);
    }
    for (const auto& p : s.plans) {
        const auto left = p.at - now;
        if (left > Clock::duration::zero() && left <= FriendsNotifier::kReminder) {
            wanted[keyOf("plan", p.with, Clock::to_time_t(p.at))] = {
                .kind = NotificationKind::PlanSoon, .game = p.game, .detail = p.withName,
                .count = static_cast<int>(std::chrono::ceil<std::chrono::minutes>(left).count()), .source = p.with};
        }
    }
    return wanted;
}

// Is this only an older message of a conversation already told? (Its last message was taken back.)
bool toldFurther(const std::set<std::string>& told, const std::string& key) {
    const auto cut = key.rfind('|') + 1;
    return key.starts_with("message|") && std::ranges::any_of(told, [&](const std::string& other) {
        const bool same = other.compare(0, cut, key, 0, cut) == 0;
        return same && (other.size() != key.size() ? other.size() > key.size() : other > key); // the numbers that end them
    });
}

// When the next invitation that waits is over.
template <typename Conversations>
void addEnds(std::vector<Clock::time_point>& times, const Conversations& all, Clock::time_point now) {
    for (const auto& c : all) {
        for (const auto& m : c.messages) {
            if (waitsForAnswer(m, now)) {
                times.push_back(m.at + kInviteLasts);
            }
        }
    }
}

// A request the player sent, remembered until it is answered: by id, and by name because the
// friend may come back with another id.
std::pair<std::string, std::string> sentKeys(const std::string& id, const std::string& name) {
    return {keyOf("sent", id), keyOf("sent-name", name)};
}

// The kinds that go away once dealt with. What a friend accepted is only good news: it stays.
bool goesAway(NotificationKind kind) {
    switch (kind) {
    case NotificationKind::FriendRequest:
    case NotificationKind::FriendMessage:
    case NotificationKind::GroupMessage:
    case NotificationKind::FriendInvite:
    case NotificationKind::GroupInvite:
    case NotificationKind::PlanSoon: return true;
    default: return false;
    }
}

} // namespace

FriendsNotifier::FriendsNotifier(IFriends& friends, NotificationService& notifications, IStorage& storage, Now now)
    : friends_(friends), notifications_(notifications), storage_(storage), now_(std::move(now)) {
    std::istringstream lines(storage_.setting(kToldKey).value_or(""));
    for (std::string line; std::getline(lines, line);) {
        told_.insert(line);
    }
}

void FriendsNotifier::signedOut() {
    for (const auto& n : notifications_.latest(200)) {
        if (goesAway(n.kind)) {
            notifications_.remove(n.id);
        }
    }
    // Forgotten too: what still waits is told again after the next sign-in. Good news is told once.
    const auto forgotten = std::erase_if(told_, [](const std::string& key) {
        return std::ranges::any_of(std::array{"request|", "message|", "invite|", "plan|"},
                                   [&key](const char* what) { return key.starts_with(what); });
    });
    if (forgotten > 0) {
        saveTold();
    }
    if (wakeAt_) {
        wakeAt_(std::nullopt);
    }
}

void FriendsNotifier::saveTold() {
    std::string lines;
    for (const auto& key : told_) {
        lines += key + "\n";
    }
    storage_.setSetting(kToldKey, lines);
}

void FriendsNotifier::check() {
    const auto now = now_();
    const FriendsState& s = friends_.state();
    if (s.link == FriendsLink::SignedOut) {
        signedOut();
        return;
    }
    if (!friendsKnown(s)) {
        return; // nothing received yet: what was told before stays told
    }
    const Wanted wanted = wantedNow(s, now);

    std::set<std::string> keys;
    std::vector<Notification> news;
    for (const auto& [key, notification] : wanted) {
        keys.insert(key);
        if (!told_.contains(key) && !toldFurther(told_, key)) {
            news.push_back(notification);
        }
    }
    for (const auto& r : s.sent) {
        const auto [byId, byName] = sentKeys(r.id, r.name);
        keys.insert({byId, byName});
    }
    for (const auto& f : s.friends) {
        const auto [byId, byName] = sentKeys(f.id, f.name);
        const bool asked = told_.contains(byId) || told_.contains(byName);
        if (asked && !keys.contains(byId) && !keys.contains(byName)) {
            news.push_back({.kind = NotificationKind::FriendAccepted, .detail = f.name, .source = f.id});
        }
        // Came through the player's invitation link: told once.
        if (const std::string key = keyOf("by-link", f.id); f.byLink) {
            keys.insert(key);
            if (!asked && !told_.contains(key)) {
                news.push_back({.kind = NotificationKind::FriendAccepted, .detail = f.name, .source = f.id});
            }
        }
        // The player's own invitations: remembered while they wait, told when the friend says yes.
        for (const auto& m : f.messages) {
            if (!m.mine || m.inviteGame.empty()) {
                continue;
            }
            const std::string key = keyOf("my-invite", f.id, m.id);
            if (m.answer == FriendMessage::Answer::Waiting || m.answer == FriendMessage::Answer::Later) {
                keys.insert(key);
            } else if (m.answer == FriendMessage::Answer::Accepted && told_.contains(key)) {
                news.push_back({.kind = NotificationKind::InviteAccepted, .game = m.inviteGame, .detail = f.name, .source = f.id});
            }
        }
    }

    if (keys != told_) {
        told_ = std::move(keys);
        saveTold();
        // Dealt with since: the notification has nothing to say any more.
        for (const auto& n : notifications_.latest(200)) {
            const bool stillThere = std::ranges::any_of(wanted, [&](const auto& w) {
                return w.second.kind == n.kind && w.second.source == n.source;
            });
            if (goesAway(n.kind) && !stillThere) {
                notifications_.remove(n.id);
            }
        }
        for (const auto& n : news) {
            notifications_.add(n);
        }
    }

    if (wakeAt_) { // the next reminder, the start of a game already reminded, the end of an invitation
        std::vector<Clock::time_point> times;
        for (const auto& p : s.plans) {
            times.insert(times.end(), {p.at - kReminder, p.at});
        }
        addEnds(times, s.friends, now);
        addEnds(times, s.groups, now);
        std::erase_if(times, [now](Clock::time_point at) { return at <= now; });
        wakeAt_(times.empty() ? std::nullopt : std::optional(std::ranges::min(times)));
    }
    if (onNews_ && !news.empty()) {
        onNews_(news);
    }
}

} // namespace hurbex
