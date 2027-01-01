#pragma once
// Fake friends for hurbex.exe --demo: the ones of the mockup (screen Amis). They live in memory
// only: nothing is sent anywhere, and closing Hurbex brings them back as they were.

#include "hurbex/core/ports/IFriends.h"

#include <functional>
#include <string>
#include <vector>

namespace hurbex {

class DemoFriends final : public IFriends {
public:
    using Translate = std::function<std::string(const std::string& key)>;
    using Now = std::function<Clock::time_point()>;

    // `games`: names of the games of the demo library, so that the friends play games the player
    // has too (at least 7; a missing one gets an invented name).
    DemoFriends(const std::vector<std::string>& games, const Translate& tr, Now now = Clock::now);

    [[nodiscard]] const FriendsState& state() const override { return state_; }
    void onChanged(std::function<void()> listener) override { listeners_.push_back(std::move(listener)); }
    void onTold(std::function<void(const std::string&, const std::string&)> listener) override { told_ = std::move(listener); }
    void chooseName(const std::string&, bool) override {} // the demo has its player already
    void setSharing(bool on) override { state_.sharing = on; }
    void askLibrary(const FriendId&) override {} // they are all here from the start
    // Pretends that this friend writes (the demo then shows a notification).
    void receive(const FriendId& from, const std::string& text);

    // More friends, up to `total` (hurbex.exe --demo --friends=100): to see that the screens hold
    // with many of them, and with the longest names (20 characters).
    void fillUpTo(std::size_t total);

    void ask(const std::string& name) override;
    void accept(const FriendId& request) override;
    void decline(const FriendId& request) override;
    void cancel(const FriendId& sentRequest) override;
    void askSuggested(const FriendId& suggestion) override;
    void remove(const FriendId& who) override;
    void block(const FriendId& who) override;
    void makeInviteLink(std::function<void(const std::string& code)> then) override { then("0123456789abcdef"); }
    void stopInviteLink() override;
    void openInviteLink(const std::string& code) override; // always the same person
    void send(const FriendId& to, const std::string& text) override;
    void erase(const FriendId& with, std::int64_t message) override;
    void markRead(const FriendId& from) override;
    void invite(const FriendId& to, const std::string& game) override;
    void answerInvite(const FriendId& from, std::int64_t message, FriendMessage::Answer answer) override;
    void plan(const FriendId& with, const std::string& game, Clock::time_point at, Done done) override;

    void createGroup(const std::string& name, const std::vector<FriendId>& members, const std::string& game, Done done) override;
    void addToGroup(const std::string& group, const FriendId& who, Done done) override;
    void leaveGroup(const std::string& group) override;
    void sendToGroup(const std::string& group, const std::string& text) override;
    void eraseInGroup(const std::string& group, std::int64_t message) override;
    void markGroupRead(const std::string& group) override;
    void inviteGroup(const std::string& group, const std::string& game) override;
    void answerGroupInvite(const std::string& group, std::int64_t message, FriendMessage::Answer answer) override;
    void planWithGroup(const std::string& group, const std::string& game, Clock::time_point at, Done done) override;

private:
    [[nodiscard]] Friend* find(const FriendId& id);
    [[nodiscard]] FriendGroup* findGroup(const std::string& id);
    void add(FriendGroup& to, GroupMessage message);
    // Replaces the game already planned with this friend or group.
    void setPlan(PlannedGame plan);
    void add(Friend& to, FriendMessage message); // gives it its id
    void notify() const;
    static void tell(const Done& done, const std::string& problem);

    FriendsState state_;
    std::vector<std::function<void()>> listeners_;
    std::function<void(const std::string&, const std::string&)> told_;
    Now now_;
    std::string thanks_; // what a new friend writes
    std::int64_t nextMessage_ = 1;
    int nextRequest_ = 1;
};

} // namespace hurbex
