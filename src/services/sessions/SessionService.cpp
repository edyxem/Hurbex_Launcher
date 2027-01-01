#include "hurbex/sessions/SessionService.h"

#include "hurbex/core/Events.h"

namespace hurbex {

SessionService::SessionService(IStorage& storage, EventBus& bus) : storage_(storage), bus_(bus) {
    subscription_ = bus_.subscribe<events::PartieTerminee>(
        [this](const events::PartieTerminee& e) { storage_.addSession(e.session); });
    foundSubscription_ = bus_.subscribe<events::PartieRetrouvee>(
        [this](const events::PartieRetrouvee& e) { storage_.addSession(e.session); });
}

SessionService::~SessionService() {
    bus_.unsubscribe(subscription_);
    bus_.unsubscribe(foundSubscription_);
}

std::chrono::seconds SessionService::totalPlaytime(const GameId& id) const {
    std::chrono::seconds total{0};
    for (const auto& s : storage_.sessionsFor(id)) {
        total += s.duration();
    }
    return total;
}

std::optional<Session> SessionService::lastSession(const GameId& id) const {
    std::optional<Session> last;
    for (auto& s : storage_.sessionsFor(id)) {
        if (!last || s.end > last->end) {
            last = std::move(s);
        }
    }
    return last;
}

} // namespace hurbex
