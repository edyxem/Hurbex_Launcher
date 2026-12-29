#include "hurbex/social/DemoFriends.h"

#include "hurbex/core/FriendsRules.h"

#include <algorithm>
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

    state_.friends = {std::move(aya), std::move(moussa), std::move(yann), std::move(sarah), std::move(lea)};
    state_.requests = {{.id = "noah", .name = "Noah P.", .mutualFriends = 2},
                       {.id = "ines", .name = "Inès R.", .playing = tide}};
    state_.suggestions = {{.id = "lucas", .name = "Lucas_FR", .onHurbex = true},
                          {.id = "mira", .name = "mira.gg", .onHurbex = true},
                          {.id = "tom", .name = "Tom B."}};
    state_.plans = {{.with = "yann", .withName = "Yann T.", .game = vale, .at = nextSaturday(t)}};
    using Kind = FriendActivity::Kind;
    state_.activity = {
        {"aya", "Aya K.", Kind::Milestone, text("boss"), rift, t - hours(1)},
        {"moussa", "Moussa D.", Kind::Finished, {}, harbor, t - hours(3)},
        {"yann", "Yann T.", Kind::Milestone, text("season"), vale, t - hours(5)},
        {"aya", "Aya K.", Kind::Record, {}, tide, t - kDay},
        {"sarah", "Sarah B.", Kind::Started, {}, vale, t - 4 * kDay},
        {"lea", "Léa N.", Kind::Milestone, text("chapter"), crown, t - 40 * kDay},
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

void DemoFriends::notify() const {
    if (changed_) {
        changed_();
    }
}

void DemoFriends::ask(const std::string& name) {
    state_.sent.push_back({"sent-" + std::to_string(nextRequest_++), name});
    notify();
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

void DemoFriends::send(const FriendId& to, const std::string& text) {
    if (Friend* f = find(to)) {
        add(*f, {.mine = true, .text = text, .at = now_()});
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

void DemoFriends::answerInvite(const FriendId& from, std::int64_t message, bool accept) {
    Friend* f = find(from);
    if (f == nullptr) {
        return;
    }
    const auto it = std::ranges::find(f->messages, message, &FriendMessage::id);
    if (it != f->messages.end() && !it->mine && !it->inviteGame.empty()) {
        it->answer = accept ? FriendMessage::Answer::Accepted : FriendMessage::Answer::Declined;
        notify();
    }
}

void DemoFriends::plan(const FriendId& with, const std::string& game, Clock::time_point at) {
    const Friend* f = find(with);
    if (f == nullptr || !canPlayTogether(*f, game)) {
        return;
    }
    std::erase_if(state_.plans, [&](const PlannedGame& p) { return p.with == with; });
    state_.plans.push_back({with, f->name, game, at});
    std::ranges::sort(state_.plans, {}, &PlannedGame::at);
    notify();
}

} // namespace hurbex
