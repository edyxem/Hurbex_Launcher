#pragma once
// The messages of the player that the server does not have yet, in the order they were written.
// Hurbex shows each one at once, and keeps it on this PC until the server has it: closing Hurbex
// without a network loses nothing.
//
// Two rules keep the order: one message at a time leaves for each conversation, and one that could
// not leave holds back those written after it. Each has a key of its own: the server keeps a message
// sent twice (its answer got lost) only once.
//
// For OnlineFriends.cpp, on the UI thread. Tested with it in tests/test_online_friends.cpp.

#include "hurbex/core/Session.h" // Clock
#include "hurbex/core/ports/IStorage.h"

#include <cstdint>
#include <string>
#include <vector>

namespace hurbex {

class Outbox {
public:
    struct Message {
        enum class Step { Waiting, Leaving, Sent }; // Sent: the server has it, but did not show it yet

        std::int64_t id = 0; // negative: never the number of a message of the server
        std::string key;
        std::string with; // a friend or a group
        bool group = false;
        std::string text;
        Clock::time_point at{};
        Step step = Step::Waiting;
        bool late = false; // it could not leave at once: the player is told that it waits
    };

    // `storage` may be null: nothing is then kept.
    explicit Outbox(IStorage* storage) : storage_(storage) {}

    void open(const std::string& account); // brings back what waited for this account
    void close();                          // signed out: kept on the PC for the next sign-in
    void forget();                         // the account is deleted: nothing stays on the PC

    void add(std::string key, std::string with, bool group, std::string text, Clock::time_point at, bool late);
    // The messages that may leave now, marked as leaving.
    [[nodiscard]] std::vector<Message> next();
    // What became of one of them; false: it is no longer here (arrived meanwhile, or taken back).
    bool sent(const std::string& key);
    bool waits(const std::string& key); // no network, or too fast: it leaves later
    bool drop(const std::string& key);  // refused
    // The server shows this message. False: the player took it back while it was leaving, so it has
    // to be erased there too.
    bool arrived(const std::string& key);
    void takeBack(std::int64_t id);

    [[nodiscard]] const std::vector<Message>& messages() const { return messages_; }
    [[nodiscard]] bool late(const Message& message) const; // it, or one before it in the conversation

private:
    Message* find(const std::string& key);
    void save();

    IStorage* storage_;
    std::string account_;
    std::vector<Message> messages_;
    std::vector<std::string> takenBack_; // their keys, the last ones: kept on the PC too, without the texts
    std::int64_t lastId_ = 0;
    std::string saved_; // what the PC has
};

} // namespace hurbex
