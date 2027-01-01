#pragma once
// Sessions : enregistre chaque partie terminée et calcule le temps de jeu.
// Il écoute PartieTerminee ; il ne connaît pas le service de lancement.

#include "hurbex/core/EventBus.h"
#include "hurbex/core/Session.h"
#include "hurbex/core/ports/IStorage.h"

#include <chrono>
#include <optional>

namespace hurbex {

class SessionService {
public:
    SessionService(IStorage& storage, EventBus& bus);
    ~SessionService();
    SessionService(const SessionService&) = delete;
    SessionService& operator=(const SessionService&) = delete;

    [[nodiscard]] std::chrono::seconds totalPlaytime(const GameId& id) const;
    [[nodiscard]] std::optional<Session> lastSession(const GameId& id) const;

private:
    IStorage& storage_;
    EventBus& bus_;
    EventBus::SubscriptionId subscription_ = 0;
    EventBus::SubscriptionId foundSubscription_ = 0; // PartieRetrouvee: ended while Hurbex was closed
};

} // namespace hurbex
