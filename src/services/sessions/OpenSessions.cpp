#include "hurbex/sessions/OpenSessions.h"

#include "hurbex/core/Events.h"

#include <algorithm>
#include <sstream>
#include <string>
#include <utility>

namespace hurbex {
namespace {

std::int64_t toMs(Clock::time_point t) {
    return std::chrono::duration_cast<std::chrono::milliseconds>(t.time_since_epoch()).count();
}
Clock::time_point fromMs(std::int64_t ms) { return Clock::time_point(std::chrono::milliseconds(ms)); }

// One line per game: "<start> <last seen> <id>". The id is last: a path may hold spaces.
std::vector<OpenSession> parse(const std::string& text) {
    std::vector<OpenSession> out;
    std::istringstream lines(text);
    for (std::string line; std::getline(lines, line);) {
        std::istringstream fields(line);
        std::int64_t start = 0;
        std::int64_t seen = 0;
        std::string id;
        if (fields >> start >> seen && fields.get() == ' ' && std::getline(fields, id) && !id.empty()) {
            out.push_back({id, fromMs(start), fromMs(seen)});
        }
    }
    return out;
}

} // namespace

OpenSessions::OpenSessions(IStorage& storage, EventBus& bus, Now now)
    : storage_(storage), bus_(bus), now_(std::move(now)),
      open_(parse(storage.setting(std::string(kSettingKey)).value_or(""))) {
    subscription_ = bus_.subscribe<events::PartieTerminee>(
        [this](const events::PartieTerminee& e) { forget(e.session.game); });
}

OpenSessions::~OpenSessions() { bus_.unsubscribe(subscription_); }

void OpenSessions::writeLocked() {
    std::string text;
    for (const auto& s : open_) {
        text += std::to_string(toMs(s.start)) + ' ' + std::to_string(toMs(s.lastSeen)) + ' ' + s.game + '\n';
    }
    storage_.setSetting(std::string(kSettingKey), text);
    written_ = now_();
}

void OpenSessions::add(const GameId& id, Clock::time_point start) {
    std::scoped_lock lock(mutex_);
    std::erase_if(open_, [&](const OpenSession& s) { return s.game == id; });
    open_.push_back({id, start, now_()});
    writeLocked();
}

void OpenSessions::setActualStart(const GameId& id, Clock::time_point start) {
    std::scoped_lock lock(mutex_);
    const auto it = std::ranges::find(open_, id, &OpenSession::game);
    if (it != open_.end()) {
        it->start = start;
        it->lastSeen = now_();
        writeLocked();
    }
}

void OpenSessions::forget(const GameId& id) {
    std::scoped_lock lock(mutex_);
    if (std::erase_if(open_, [&](const OpenSession& s) { return s.game == id; }) > 0) {
        writeLocked();
    }
}

void OpenSessions::tick() {
    std::scoped_lock lock(mutex_);
    const auto now = now_();
    // A clock put back by the player counts as due too: the record follows the clock of the PC.
    if (open_.empty() || (now >= written_ && now - written_ < kEvery)) {
        return;
    }
    for (auto& s : open_) {
        s.lastSeen = now;
    }
    writeLocked();
}

void OpenSessions::saveNow() {
    std::scoped_lock lock(mutex_);
    if (open_.empty()) {
        return;
    }
    for (auto& s : open_) {
        s.lastSeen = now_();
    }
    writeLocked();
}

bool OpenSessions::any() const {
    std::scoped_lock lock(mutex_);
    return !open_.empty();
}

std::vector<OpenSession> OpenSessions::leftOpen() const {
    std::scoped_lock lock(mutex_);
    return open_;
}

void OpenSessions::recover(const OpenSession& open) {
    const auto recorded = storage_.sessionsFor(open.game);
    const bool already = std::ranges::any_of(
        recorded, [&](const Session& s) { return toMs(s.start) == toMs(open.start); });
    if (open.lastSeen > open.start && !already) {
        bus_.publish(events::PartieRetrouvee{{.game = open.game, .start = open.start, .end = open.lastSeen}});
    }
    forget(open.game); // last: cut before this line, the next start finds the session recorded
}

} // namespace hurbex
