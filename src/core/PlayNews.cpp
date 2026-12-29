#include "hurbex/core/PlayNews.h"

#include "hurbex/core/ports/IStorage.h"

#include <charconv>

namespace hurbex {
namespace {

std::string finishedKey(const GameId& id) { return "game." + id + ".finished"; }

} // namespace

std::optional<Clock::time_point> finishedAt(IStorage& storage, const GameId& id) {
    const auto text = storage.setting(finishedKey(id)).value_or("");
    std::int64_t seconds = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), seconds);
    if (error != std::errc{} || end != text.data() + text.size() || seconds <= 0) {
        return std::nullopt; // empty, or damaged: not finished
    }
    return Clock::time_point(std::chrono::seconds(seconds));
}

void setFinished(IStorage& storage, const GameId& id, std::optional<Clock::time_point> when) {
    storage.setSetting(finishedKey(id),
                       when ? std::to_string(std::chrono::duration_cast<std::chrono::seconds>(when->time_since_epoch()).count())
                            : std::string());
}

} // namespace hurbex
