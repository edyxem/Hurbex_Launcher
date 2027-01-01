#include "hurbex/social/DemoFriends.h"

#include "hurbex/core/FriendsRules.h"

#include <algorithm>
#include <array>
#include <ctime>
#include <utility>

namespace hurbex {
namespace {

using std::chrono::hours;
using std::chrono::minutes;

constexpr hours kDay{24};
constexpr PlayMode kTogether = PlayMode::Multiplayer;
constexpr PlayMode kAlone = PlayMode::Solo;

// Next Saturday at 15:00, local time (the planned game of the mockup).
Clock::time_point nextSaturday(Clock::time_point now) {
    const std::time_t t = Clock::to_time_t(now);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &t);
#else
    localtime_r(&t, &local);
#endif
    int days = (6 - local.tm_wday + 7) % 7;
    if (days == 0 && local.tm_hour >= 15) {
        days = 7;
    }
    local.tm_mday += days; // mktime puts a day past the end of the month in the next one
    local.tm_hour = 15;
    local.tm_min = 0;
    local.tm_sec = 0;
    local.tm_isdst = -1;
    return Clock::from_time_t(std::mktime(&local));
}

} // namespace

DemoFriends::DemoFriends(const std::vector<std::string>& games, const Translate& tr, Now now) : now_(std::move(now)) {
    const auto t = now_();
    const auto game = [&games](std::size_t i) { return i < games.size() ? games[i] : std::string("Iron Vale"); };
    const std::string rift = game(0), harbor = game(1), vale = game(2), signal = game(3), crown = game(4),
                      tide = game(5), orchard = game(6);
    const auto text = [&tr](const char* key) { return tr(std::string("friends.demo_") + key); };
    thanks_ = text("thanks");

    Friend aya{.id = "aya", .name = "Aya K.", .online = true, .playing = rift, .since = t - minutes(42)};
    aya.stores = {{"STEAM", "aya_k"}, {"BATTLE.NET", "Aya#7731"}};
    aya.games = {{rift, hours(162), kTogether}, {tide, hours(48), kTogether}, {vale, hours(20), kTogether}};
    add(aya, {.text = text("aya_1"), .at = t - minutes(34)});
    add(aya, {.mine = true, .text = text("aya_2"), .at = t - minutes(32)});
    add(aya, {.inviteGame = rift, .at = t - minutes(7)});

    Friend moussa{.id = "moussa", .name = "Moussa D.", .online = true, .playing = harbor, .since = t - minutes(70)};
    moussa.stores = {{"STEAM", "moussa.d"}};
    moussa.games = {{harbor, hours(61), kAlone}, {signal, hours(12), kTogether}};
    add(moussa, {.text = text("moussa_1"), .at = t - kDay});
    add(moussa, {.mine = true, .text = text("moussa_2"), .at = t - kDay + minutes(1)});
    add(moussa, {.text = text("moussa_3"), .at = t - kDay + minutes(2)});
    moussa.unread = 1;

    Friend yann{.id = "yann", .name = "Yann T.", .online = true, .playing = vale, .since = t - minutes(12)};
    yann.stores = {{"EPIC", "YannT"}, {"STEAM", "yann_t"}};
    yann.games = {{vale, hours(112), kTogether}, {orchard, hours(9), kAlone}};
    add(yann, {.mine = true, .text = text("yann_1"), .at = t - 3 * kDay});
    add(yann, {.text = text("yann_2"), .at = t - 3 * kDay + minutes(1)});

    Friend sarah{.id = "sarah", .name = "Sarah B.", .lastSeen = t - 4 * kDay, .lastGame = vale};
    sarah.stores = {{"STEAM", "sarahb"}};
    sarah.games = {{vale, hours(23), kTogether}};

    Friend lea{.id = "lea", .name = "Léa N.", .lastSeen = t - kDay, .lastGame = crown};
    lea.stores = {{"GOG", "lea.n"}};
    lea.games = {{crown, hours(31), kAlone}, {orchard, hours(14), kAlone}};
    add(lea, {.text = text("lea_1"), .at = t - 40 * kDay});

    // All of them show their games, except one: to see both cases.
    for (Friend* f : {&aya, &moussa, &yann, &lea}) {
        f->library = "demo";
        f->gamesKnown = true;
        std::chrono::seconds played{0};
        for (const auto& g : f->games) {
            played += g.playtime;
        }
        const int total = static_cast<int>(std::chrono::duration_cast<hours>(played).count());
        f->figures = FriendFigures{.level = 3 + total / 12, .hours = total, .badges = 2 + total / 30};
    }
    // Games the player does not have.
    for (const char* name : {"Abyss Relay", "Cinder Oath", "Glass Meridian", "Hollow Circuit", "Pale Horizon"}) {
        yann.games.push_back({.name = name});
    }
    sarah.games.clear();

    state_.friends = {std::move(aya), std::move(moussa), std::move(yann), std::move(sarah), std::move(lea)};

    FriendGroup night{.id = "group-night", .name = text("group_night"), .members = {{"aya", "Aya K."}, {"moussa", "Moussa D."}, {"yann", "Yann T."}}};
    add(night, {.from = "moussa", .fromName = "Moussa D.", .text = text("night_1"), .at = t - hours(2)});
    add(night, {.text = text("night_2"), .at = t - hours(2) + minutes(1)});
    add(night, {.from = "aya", .fromName = "Aya K.", .text = text("night_3"), .at = t - minutes(18)});
    add(night, {.from = "yann", .fromName = "Yann T.", .text = text("night_4"), .at = t - minutes(16)});
    night.unread = 2;
    FriendGroup squad{.id = "group-squad", .name = text("group_squad"), .game = vale, .members = {{"yann", "Yann T."}, {"sarah", "Sarah B."}}};
    add(squad, {.from = "yann", .fromName = "Yann T.", .inviteGame = vale, .at = t - minutes(10)});
    state_.groups = {std::move(night), std::move(squad)};

    state_.requests = {{.id = "noah", .name = "Noah P.", .mutualFriends = 2},
                       {.id = "ines", .name = "Inès R.", .playing = tide}};
    state_.suggestions = {{.id = "lucas", .name = "Lucas_FR", .onHurbex = true},
                          {.id = "mira", .name = "mira.gg", .onHurbex = true},
                          {.id = "tom", .name = "Tom B."}};
    state_.plans = {{.with = "yann", .withName = "Yann T.", .game = vale, .at = nextSaturday(t)}};
    // Only what Hurbex can know about a game: when it was played, and what the player says.
    state_.activity = {
        {"aya", "Aya K.", NewsKind::Record, rift, {}, hours(4) + minutes(12), t - hours(1)},
        {"moussa", "Moussa D.", NewsKind::Finished, harbor, {}, {}, t - hours(3)},
        {"lea", "Léa N.", NewsKind::Badge, {}, "night_owl", {}, t - kDay},
        {"yann", "Yann T.", NewsKind::Hours, vale, {}, hours(100), t - 3 * kDay},
        {"sarah", "Sarah B.", NewsKind::Played, vale, {}, hours(2) + minutes(10), t - 4 * kDay},
        {"lea", "Léa N.", NewsKind::Started, crown, {}, {}, t - 40 * kDay},
    };
}

Friend* DemoFriends::find(const FriendId& id) {
    const auto it = std::ranges::find(state_.friends, id, &Friend::id);
    return it == state_.friends.end() ? nullptr : &*it;
}

void DemoFriends::add(Friend& to, FriendMessage message) {
    message.id = nextMessage_++;
    to.messages.push_back(std::move(message));
}

void DemoFriends::fillUpTo(std::size_t total) {
    static constexpr std::array kNames{"Nora", "Maximilien-Alexandre", "Karim L.", "WWWWWWWWWWWWWWWWWWWW", "Jo", "Élodie V."};
    const std::vector<FriendGame> games = state_.friends.front().games;
    for (std::size_t i = state_.friends.size(); i < total; ++i) {
        const auto& game = games[i % games.size()].name;
        Friend f{.id = "more-" + std::to_string(i), .name = kNames[i % kNames.size()], .online = i % 3 != 0,
                 .lastSeen = now_() - hours(i), .lastGame = i % 5 == 0 ? std::string() : game}; // some never played
        if (i % 6 == 1) {
            f.playing = game;
            f.since = now_() - minutes(i);
        }
        f.games = games;
        f.library = "demo";
        f.gamesKnown = true;
        state_.friends.push_back(std::move(f));
    }
    notify();
}

void DemoFriends::notify() const {
    for (const auto& listener : listeners_) {
        listener();
    }
}

void DemoFriends::ask(const std::string& name) {
    state_.sent.push_back({"sent-" + std::to_string(nextRequest_++), name});
    notify();
    if (told_) {
        told_("asked_toast", name);
    }
}

void DemoFriends::accept(const FriendId& request) {
    const auto it = std::ranges::find(state_.requests, request, &FriendRequest::id);
    if (it == state_.requests.end()) {
        return;
    }
    Friend added{.id = it->id, .name = it->name, .online = !it->playing.empty(), .playing = it->playing, .since = now_(), .lastSeen = now_()};
    add(added, {.text = thanks_, .at = now_()});
    added.unread = 1;
    state_.requests.erase(it);
    state_.friends.push_back(std::move(added));
    notify();
}

void DemoFriends::decline(const FriendId& request) {
    std::erase_if(state_.requests, [&](const FriendRequest& r) { return r.id == request; });
    notify();
}

void DemoFriends::cancel(const FriendId& sentRequest) {
    std::erase_if(state_.sent, [&](const SentRequest& r) { return r.id == sentRequest; });
    notify();
}

void DemoFriends::askSuggested(const FriendId& suggestion) {
    if (const auto it = std::ranges::find(state_.suggestions, suggestion, &FriendSuggestion::id);
        it != state_.suggestions.end()) {
        it->asked = true;
        notify();
    }
}

void DemoFriends::remove(const FriendId& who) {
    const std::string name = nameOf(state_, who);
    std::erase_if(state_.friends, [&who](const Friend& f) { return f.id == who; });
    std::erase_if(state_.plans, [&who](const PlannedGame& p) { return p.with == who; });
    std::erase_if(state_.activity, [&who](const FriendActivity& a) { return a.who == who; });
    notify();
    if (told_) {
        told_("removed_toast", name);
    }
}

void DemoFriends::block(const FriendId& who) {
    const std::string name = nameOf(state_, who);
    std::erase_if(state_.friends, [&who](const Friend& f) { return f.id == who; });
    std::erase_if(state_.requests, [&who](const FriendRequest& r) { return r.id == who; });
    std::erase_if(state_.plans, [&who](const PlannedGame& p) { return p.with == who; });
    std::erase_if(state_.activity, [&who](const FriendActivity& a) { return a.who == who; });
    for (FriendGroup& g : state_.groups) {
        std::erase_if(g.messages, [&who](const GroupMessage& m) { return m.from == who; });
    }
    state_.blocked.push_back({.id = who, .name = name});
    notify();
    if (told_) {
        told_("blocked_toast", name);
    }
}

void DemoFriends::stopInviteLink() {
    if (told_) {
        told_("invite_stopped", {});
    }
}

void DemoFriends::openInviteLink(const std::string&) {
    const FriendRequest nora{.id = "nora", .name = "Nora P.", .byLink = true};
    if (find(nora.id) == nullptr && std::ranges::find(state_.requests, nora.id, &FriendRequest::id) == state_.requests.end()) {
        state_.requests.insert(state_.requests.begin(), nora);
        notify();
    }
}

void DemoFriends::send(const FriendId& to, const std::string& text) {
    if (Friend* f = find(to)) {
        add(*f, {.mine = true, .text = text, .at = now_()});
        notify();
    }
}

void DemoFriends::erase(const FriendId& with, std::int64_t message) {
    if (Friend* f = find(with)) {
        std::erase_if(f->messages, [message](const FriendMessage& m) { return m.mine && m.id == message; });
        notify();
    }
}

void DemoFriends::receive(const FriendId& from, const std::string& text) {
    if (Friend* f = find(from)) {
        add(*f, {.text = text, .at = now_()});
        ++f->unread;
        notify();
    }
}

void DemoFriends::markRead(const FriendId& from) {
    if (Friend* f = find(from); f != nullptr && f->unread > 0) {
        f->unread = 0;
        notify();
    }
}

void DemoFriends::invite(const FriendId& to, const std::string& game) {
    if (Friend* f = find(to); f != nullptr && canPlayTogether(*f, game)) {
        add(*f, {.mine = true, .inviteGame = game, .at = now_()});
        notify();
    }
}

void DemoFriends::answerInvite(const FriendId& from, std::int64_t message, FriendMessage::Answer answer) {
    Friend* f = find(from);
    if (f == nullptr) {
        return;
    }
    const auto it = std::ranges::find(f->messages, message, &FriendMessage::id);
    if (it != f->messages.end() && !it->mine && !it->inviteGame.empty()) {
        it->answer = answer;
        notify();
    }
}

void DemoFriends::plan(const FriendId& with, const std::string& game, Clock::time_point at, Done done) {
    const Friend* f = find(with);
    const bool fine = f != nullptr && canPlayTogether(*f, game);
    if (fine) {
        setPlan({with, f->name, game, at});
    }
    tell(done, fine ? "" : "action_failed");
}

void DemoFriends::tell(const Done& done, const std::string& problem) {
    if (done) {
        done(problem);
    }
}

void DemoFriends::setPlan(PlannedGame plan) {
    std::erase_if(state_.plans, [&](const PlannedGame& p) { return p.with == plan.with; });
    state_.plans.push_back(std::move(plan));
    std::ranges::sort(state_.plans, {}, &PlannedGame::at);
    notify();
}

// ---------- Groups ----------

FriendGroup* DemoFriends::findGroup(const std::string& id) {
    const auto it = std::ranges::find(state_.groups, id, &FriendGroup::id);
    return it == state_.groups.end() ? nullptr : &*it;
}

void DemoFriends::add(FriendGroup& to, GroupMessage message) {
    message.id = nextMessage_++;
    to.messages.push_back(std::move(message));
}

void DemoFriends::createGroup(const std::string& name, const std::vector<FriendId>& members, const std::string& game, Done done) {
    if (const std::string problem = groupProblem(state_, name, members, game); !problem.empty()) {
        tell(done, problem);
        return;
    }
    FriendGroup group{.id = "group-" + std::to_string(nextRequest_++), .name = name, .game = game};
    for (const Friend& f : state_.friends) { // each friend once, whatever the list says
        if (std::ranges::find(members, f.id) != members.end()) {
            group.members.push_back({f.id, f.name});
        }
    }
    state_.groups.push_back(std::move(group));
    notify();
    tell(done, "");
}

void DemoFriends::addToGroup(const std::string& group, const FriendId& who, Done done) {
    FriendGroup* g = findGroup(group);
    const Friend* f = find(who);
    if (g == nullptr || f == nullptr || g->members.size() >= kGroupMax ||
        std::ranges::find(g->members, who, &GroupMember::id) != g->members.end()) {
        tell(done, "action_failed");
        return;
    }
    g->members.push_back({f->id, f->name});
    notify();
    tell(done, "");
}

void DemoFriends::leaveGroup(const std::string& group) {
    std::erase_if(state_.groups, [&](const FriendGroup& g) { return g.id == group; });
    std::erase_if(state_.plans, [&](const PlannedGame& p) { return p.with == group; });
    notify();
}

void DemoFriends::sendToGroup(const std::string& group, const std::string& text) {
    if (FriendGroup* g = findGroup(group)) {
        add(*g, {.text = text, .at = now_()});
        notify();
    }
}

void DemoFriends::eraseInGroup(const std::string& group, std::int64_t message) {
    if (FriendGroup* g = findGroup(group)) {
        std::erase_if(g->messages, [message](const GroupMessage& m) { return m.from.empty() && m.id == message; });
        notify();
    }
}

void DemoFriends::markGroupRead(const std::string& group) {
    if (FriendGroup* g = findGroup(group); g != nullptr && g->unread > 0) {
        g->unread = 0;
        notify();
    }
}

void DemoFriends::inviteGroup(const std::string& group, const std::string& game) {
    if (FriendGroup* g = findGroup(group); g != nullptr && canPlayInGroup(state_, game)) {
        add(*g, {.inviteGame = game, .at = now_()});
        notify();
    }
}

void DemoFriends::answerGroupInvite(const std::string& group, std::int64_t message, FriendMessage::Answer answer) {
    FriendGroup* g = findGroup(group);
    if (g == nullptr) {
        return;
    }
    const auto it = std::ranges::find(g->messages, message, &GroupMessage::id);
    if (it != g->messages.end() && !it->from.empty() && !it->inviteGame.empty()) {
        it->answer = answer;
        notify();
    }
}

void DemoFriends::planWithGroup(const std::string& group, const std::string& game, Clock::time_point at, Done done) {
    const FriendGroup* g = findGroup(group);
    const bool fine = g != nullptr && canPlayInGroup(state_, game);
    if (fine) {
        setPlan({group, g->name, game, at});
    }
    tell(done, fine ? "" : "action_failed");
}

} // namespace hurbex
