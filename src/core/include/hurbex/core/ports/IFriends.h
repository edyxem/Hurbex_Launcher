#pragma once
// Port "friends": what the Friends screen reads, and what the player can do there.
// Implemented by social/DemoFriends (fake friends, --demo) and social/OnlineFriends (the online
// service). Everything is called from the UI thread and never waits: an action that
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

    // What became of an action, when state() does not say it: the key of a text ("friends.<key>")
    // and the name it is about. On the UI thread.
    virtual void onTold(std::function<void(const std::string& key, const std::string& name)> listener) = 0;

    // The player's own Hurbex name (validPlayerName, FriendsRules.h), and if friends see their games.
    virtual void chooseName(const std::string& name, bool sharing) = 0;
    virtual void setSharing(bool on) = 0;

    // Friend requests. The answer of ask() comes through onTold ("asked_toast", "unknown_player"…).
    virtual void ask(const std::string& name) = 0;
    virtual void accept(const FriendId& request) = 0;
    virtual void decline(const FriendId& request) = 0;
    virtual void cancel(const FriendId& sentRequest) = 0;
    // A suggestion: asks this player, or invites them to try Hurbex.
    virtual void askSuggested(const FriendId& suggestion) = 0;

    // Ends a friendship: the friend is not told (F-AM-09). onTold says it is done.
    virtual void remove(const FriendId& who) = 0;
    // Blocks a friend, somebody who asks, or a member of a group (F-AM-10): no longer friends, and
    // they can no longer find, write to or invite the player. They are not told either.
    virtual void block(const FriendId& who) = 0;

    // The invitation link (F-AM-17). makeInviteLink() gives the code of the player's own link
    // (inviteLink(), FriendsRules.h), good for 30 more days; when it cannot, onTold says why.
    virtual void makeInviteLink(std::function<void(const std::string& code)> then) = 0;
    virtual void stopInviteLink() = 0; // the link already sent no longer works
    // The player opened somebody's link: that person appears among the requests (byLink), to be
    // accepted or declined like the others.
    virtual void openInviteLink(const std::string& code) = 0;

    // Brings the games this friend shows into state(), when they are not there yet or changed.
    // To call each time they are about to be shown: it does nothing most of the time.
    virtual void askLibrary(const FriendId& who) = 0;

    // What became of an action, for the screen that asked: "" = done, else the key of the text that
    // says why not ("friends.<key>"). On the UI thread, perhaps later. It may be empty.
    using Done = std::function<void(const std::string& problem)>;

    // Conversation. A message written without a network is kept, and leaves when it is back.
    virtual void send(const FriendId& to, const std::string& text) = 0;
    // Takes back a message the player wrote: it disappears at the friend's too.
    virtual void erase(const FriendId& with, std::int64_t message) = 0;
    virtual void markRead(const FriendId& from) = 0;
    virtual void invite(const FriendId& to, const std::string& game) = 0;
    virtual void answerInvite(const FriendId& from, std::int64_t message, FriendMessage::Answer answer) = 0;
    // Plans a game with a friend; it replaces the one already planned with them.
    virtual void plan(const FriendId& with, const std::string& game, Clock::time_point at, Done done) = 0;

    // Groups. A new one needs what groupProblem() (FriendsRules.h) accepts; `game` may be empty.
    virtual void createGroup(const std::string& name, const std::vector<FriendId>& members, const std::string& game, Done done) = 0;
    virtual void addToGroup(const std::string& group, const FriendId& who, Done done) = 0;
    virtual void leaveGroup(const std::string& group) = 0;
    virtual void sendToGroup(const std::string& group, const std::string& text) = 0;
    virtual void eraseInGroup(const std::string& group, std::int64_t message) = 0;
    virtual void markGroupRead(const std::string& group) = 0;
    virtual void inviteGroup(const std::string& group, const std::string& game) = 0;
    virtual void answerGroupInvite(const std::string& group, std::int64_t message, FriendMessage::Answer answer) = 0;
    virtual void planWithGroup(const std::string& group, const std::string& game, Clock::time_point at, Done done) = 0;
};

} // namespace hurbex
