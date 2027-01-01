#include "hurbex/launch/GameProcessTracker.h"

#include "hurbex/core/Utf8Path.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <string>
#include <string_view>

namespace hurbex {
namespace {

std::string lower(std::string text) {
    std::ranges::transform(text, text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

// Windows paths ignore case and accept both slashes: compare them in one form.
std::string normalised(const std::filesystem::path& path) {
    auto text = lower(pathToUtf8(path.lexically_normal().generic_u8string()));
    while (text.size() > 1 && text.back() == '/') {
        text.pop_back();
    }
    return text;
}

bool isInside(const std::filesystem::path& file, const std::filesystem::path& folder) {
    const auto f = normalised(file);
    const auto d = normalised(folder);
    return !d.empty() && f.size() > d.size() && f.starts_with(d) && f[d.size()] == '/';
}

// Programs found in game folders that are NOT the game.
bool isHelper(const std::filesystem::path& exe) {
    static constexpr std::array<std::string_view, 8> kWords = {
        "crash", "unins", "redist", "setup", "reporter", "easyanticheat_setup", "be_service", "updater"};
    const auto name = lower(pathToUtf8(exe.filename()));
    return std::ranges::any_of(kWords, [&](std::string_view w) { return name.find(w) != std::string::npos; });
}

} // namespace

std::optional<ProcessInfo> GameProcessTracker::findGameProcess(const std::vector<ProcessInfo>& processes,
                                                               const Game& game,
                                                               const std::vector<std::uint32_t>& exclude) {
    std::optional<ProcessInfo> best;
    const auto wanted = lower(pathToUtf8(game.executable.filename()));
    for (const auto& p : processes) {
        if (std::ranges::find(exclude, p.pid) != exclude.end() || !isInside(p.exe, game.installDir) ||
            isHelper(p.exe)) {
            continue;
        }
        if (!wanted.empty() && lower(pathToUtf8(p.exe.filename())) == wanted) {
            return p; // the game's own executable: the best possible match
        }
        if (!best || p.started < best->started) {
            best = p; // otherwise the oldest program of the folder (started by the store first)
        }
    }
    return best;
}

const Game* GameProcessTracker::gameOf(const ProcessInfo& process, const std::vector<Game>& games) {
    if (isHelper(process.exe)) {
        return nullptr;
    }
    const Game* best = nullptr;
    std::size_t depth = 0;
    for (const auto& game : games) {
        // A whole drive given as the folder of a game would claim every program of it.
        if (!game.installDir.has_relative_path() || !isInside(process.exe, game.installDir)) {
            continue;
        }
        if (const auto length = normalised(game.installDir).size(); length > depth) {
            best = &game;
            depth = length;
        }
    }
    return best;
}

bool GameProcessTracker::track(const Game& game, Clock::time_point launchedAt) {
    if (game.installDir.empty()) {
        return false;
    }
    std::scoped_lock lock(mutex_);
    tracked_[game.id] = Tracked{.game = game, .state = State::Searching, .launchedAt = launchedAt};
    return true;
}

bool GameProcessTracker::follow(const Game& game, Clock::time_point seenAt) {
    if (game.installDir.empty()) {
        return false;
    }
    std::scoped_lock lock(mutex_);
    tracked_[game.id] = Tracked{.game = game, .state = State::Relaunching, .lastExit = seenAt};
    return true;
}

void GameProcessTracker::processExited(const GameId& id, std::uint32_t pid, Clock::time_point at) {
    std::scoped_lock lock(mutex_);
    const auto it = tracked_.find(id);
    if (it == tracked_.end() || it->second.state != State::Running || it->second.pid != pid) {
        return;
    }
    it->second.state = State::Relaunching;
    it->second.lastExit = at;
    it->second.ended.push_back(pid);
}

std::vector<GameProcessTracker::Update> GameProcessTracker::tick(const std::vector<ProcessInfo>& processes,
                                                                 Clock::time_point now) {
    std::vector<Update> updates;
    std::scoped_lock lock(mutex_);
    for (auto it = tracked_.begin(); it != tracked_.end();) {
        Tracked& t = it->second;
        bool remove = false;
        if (t.state == State::Searching) {
            if (const auto found = findGameProcess(processes, t.game, t.ended)) {
                t.state = State::Running;
                t.pid = found->pid;
                // The session starts when the game really started, never before the click.
                updates.push_back({Update::Kind::Started, t.game.id, found->pid, std::max(found->started, t.launchedAt)});
            } else if (now - t.launchedAt > options_.searchFor) {
                updates.push_back({Update::Kind::GaveUp, t.game.id, 0, now});
                remove = true;
            }
        } else if (t.state == State::Relaunching) {
            if (const auto found = findGameProcess(processes, t.game, t.ended)) {
                t.state = State::Running;
                t.pid = found->pid;
                updates.push_back({Update::Kind::Relaunched, t.game.id, found->pid, found->started});
            } else if (now - t.lastExit > options_.relaunchGrace) {
                updates.push_back({Update::Kind::Ended, t.game.id, 0, t.lastExit});
                remove = true;
            }
        }
        it = remove ? tracked_.erase(it) : std::next(it);
    }
    return updates;
}

bool GameProcessTracker::needsPolling() const {
    std::scoped_lock lock(mutex_);
    return std::ranges::any_of(tracked_, [](const auto& entry) { return entry.second.state != State::Running; });
}

bool GameProcessTracker::isTracking(const GameId& id) const {
    std::scoped_lock lock(mutex_);
    return tracked_.contains(id);
}

} // namespace hurbex
