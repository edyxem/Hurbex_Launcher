#include "hurbex/journal/JournalEvents.h"

#include "hurbex/core/Events.h"
#include "hurbex/journal/Journal.h"

#include <chrono>
#include <format>
#include <string>

namespace hurbex {
namespace {

// "steam:570" -> "platform=steam". Only the store: which game it is stays out of the journal.
std::string storeOf(const GameId& id) { return "platform=" + id.substr(0, id.find(':')); }

} // namespace

JournalEvents::JournalEvents(Journal& journal, EventBus& bus) : bus_(bus) {
    subscriptions_ = {
        bus.subscribe<events::PartieCommencee>([&journal](const events::PartieCommencee& e) {
            journal.write("game.started", storeOf(e.game) + (e.outside ? " outside=yes" : ""));
        }),
        bus.subscribe<events::PartieTerminee>([&journal](const events::PartieTerminee& e) {
            const auto time = std::chrono::duration_cast<std::chrono::minutes>(e.session.end - e.session.start);
            journal.write("game.ended", std::format("{} minutes={}", storeOf(e.session.game), time.count()));
        }),
        bus.subscribe<events::PartieAbandonnee>(
            [&journal](const events::PartieAbandonnee& e) { journal.write("game.never_came", storeOf(e.game)); }),
        bus.subscribe<events::LauncherFerme>([&journal](const events::LauncherFerme& e) {
            journal.write("launcher.closed", "platform=" + std::string(toKey(e.platform)));
        }),
        bus.subscribe<events::SauvegardeCopiee>([&journal](const events::SauvegardeCopiee& e) {
            journal.write("saves.copied", std::format("bytes={} automatic={}", e.copy.sizeBytes, e.copy.automatic ? "yes" : "no"));
        }),
        bus.subscribe<events::SauvegardeRatee>(
            [&journal](const events::SauvegardeRatee& e) { journal.write("saves.copy_failed", storeOf(e.game)); }),
    };
}

JournalEvents::~JournalEvents() {
    for (const auto id : subscriptions_) {
        bus_.unsubscribe(id);
    }
}

} // namespace hurbex
