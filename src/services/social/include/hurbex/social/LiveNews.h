#pragma once
// Keeps the live connection with the server of Hurbex (server/) while the player is signed in, and
// says "ask now" each time something changed for them: a friend arrives, plays, leaves.
// The connection never carries what changed: OnlineFriends asks its usual question (sync()).
// Without it (no address, server down, network cut) nothing is lost: Hurbex asks every few seconds,
// as before. It tries again less and less often, never at the same second as everybody else.
//
// Threads: like OnlineFriends, everything here runs on the UI thread.

#include "hurbex/core/Session.h" // Clock
#include "hurbex/core/ports/ILiveConnection.h"
#include "hurbex/social/AccountService.h"

#include <chrono>
#include <functional>
#include <memory>
#include <string>

namespace hurbex {

struct LiveNewsConfig {
    std::string serverUrl; // https://…; empty = no live connection
    std::function<void(std::function<void()>)> onUi;     // runs this on the UI thread, soon
    std::function<void(std::chrono::seconds)> wakeAfter; // calls retry() after this time (replaces the last one)
    std::function<void()> changed;                       // something changed: ask the server now
    std::function<Clock::time_point()> now = Clock::now;
    std::function<double()> chance;                      // from 0 to 1 (empty: random)
};

class LiveNews {
public:
    // `connection` and `accounts` must live longer than this object.
    LiveNews(ILiveConnection& connection, AccountService& accounts, LiveNewsConfig config);
    ~LiveNews();
    LiveNews(const LiveNews&) = delete;
    LiveNews& operator=(const LiveNews&) = delete;

    // wanted: the player is signed in and has a name. To call at each change; costs nothing when
    // there is nothing to do.
    void follow(bool wanted);
    void retry(); // the time given to wakeAfter has passed
    [[nodiscard]] bool connected() const { return state_ == State::Open; }

private:
    enum class State { Off, Waiting, Opening, Open };
    void open();
    void heard(const std::string& text);
    void ended(int why);
    void stop();
    // Brings back to the UI thread what the connection says, unless it is about an older one.
    [[nodiscard]] std::function<void(std::function<void()>)> back() const;

    ILiveConnection& connection_;
    AccountService& accounts_;
    LiveNewsConfig config_;
    State state_ = State::Off;
    std::string account_; // whose connection it is
    int failures_ = 0;
    Clock::time_point openedAt_{};
    std::shared_ptr<int> current_; // another one for each connection: late news of the old ones are dropped
};

} // namespace hurbex
