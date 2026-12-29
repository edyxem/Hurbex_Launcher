#pragma once
// Port "friends": what the Friends screen reads, and what the player can do there.
// Implemented by social/DemoFriends (fake friends, --demo); the online version comes with the
// next steps of v1.1. Everything is called from the UI thread and never waits: an action that
// needs the network answers later, through the change listener.

#include "hurbex/core/Friends.h"

#include <functional>

namespace hurbex {

class IFriends {
public:
    virtual ~IFriends() = default;

    [[nodiscard]] virtual const FriendsState& state() const = 0;
    // Adds a listener, called on the UI thread each time state() changed, also after the player's
    // own actions. The listeners are called in the order they came.
    virtual void onChanged(std::function<void()> listener) = 0;

    // Friend requests.
    virtual void ask(const std::string& name) = 0;
    virtual void accept(const FriendId& request) = 0;
    virtual void decline(const FriendId& request) = 0;
    virtual void cancel(const FriendId& sentRequest) = 0;
    // A suggestion: asks this player, or invites them to try Hurbex.
    virtual void askSuggested(const FriendId& suggestion) = 0;

    // Conversation.
    virtual void send(const FriendId& to, const std::string& text) = 0;
    virtual void markRead(const FriendId& from) = 0;
    virtual void invite(const FriendId& to, const std::string& game) = 0;
    virtual void answerInvite(const FriendId& from, std::int64_t message, bool accept) = 0;
    // Plans a game with a friend; it replaces the one already planned with them.
    virtual void plan(const FriendId& with, const std::string& game, Clock::time_point at) = 0;

    // Groups. A new one needs what groupProblem() (FriendsRules.h) accepts; `game` may be empty.
    virtual void createGroup(const std::string& name, const std::vector<FriendId>& members, const std::string& game) = 0;
    virtual void addToGroup(const std::string& group, const FriendId& who) = 0;
    virtual void leaveGroup(const std::string& group) = 0;
    virtual void sendToGroup(const std::string& group, const std::string& text) = 0;
    virtual void markGroupRead(const std::string& group) = 0;
    virtual void inviteGroup(const std::string& group, const std::string& game) = 0;
    virtual void answerGroupInvite(const std::string& group, std::int64_t message, bool accept) = 0;
    virtual void planWithGroup(const std::string& group, const std::string& game, Clock::time_point at) = 0;
};

} // namespace hurbex
