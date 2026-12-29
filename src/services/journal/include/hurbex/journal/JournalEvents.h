#pragma once
// Writes in the journal the events that matter: games started and ended, launchers closed, copies
// of saves made or failed. Listens as long as the object lives.

#include "hurbex/core/EventBus.h"

#include <vector>

namespace hurbex {

class Journal;

class JournalEvents {
public:
    JournalEvents(Journal& journal, EventBus& bus); // both must live longer than this object
    ~JournalEvents();
    JournalEvents(const JournalEvents&) = delete;
    JournalEvents& operator=(const JournalEvents&) = delete;

private:
    EventBus& bus_;
    std::vector<EventBus::SubscriptionId> subscriptions_;
};

} // namespace hurbex
