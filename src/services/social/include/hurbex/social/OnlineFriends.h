#pragma once
// The friends of the online service (v1.1): what the Friends screen shows comes from the server
// (Supabase), and what the player does goes there. See supabase/migrations/…_friends_sync.sql.
//
// How it works: one request, "sync_friends", brings everything the screen shows. It is asked again
// every few seconds (setPace), and the server answers "same" in a few bytes when nothing changed.
// Each action of the player is a small request of its own, followed by a sync.
// A message written by the player is shown at once, then replaced by the server's; when the network
// is down it waits on this PC (Outbox.h) and leaves with the next answer of the server.
//
// Threads: everything here runs on the UI thread. The answers come on the network thread and are
// brought back with `onUi`, so the screen never waits.

#include "hurbex/core/ports/IFriends.h"
#include "hurbex/core/ports/INetwork.h"
#include "hurbex/core/ports/IStorage.h"
#include "hurbex/social/AccountService.h"

#include <chrono>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace hurbex {

class Outbox;

struct OnlineFriendsConfig {
    std::string baseUrl; // https://<project>.supabase.co
    std::string anonKey; // public key of the project
    std::string serverUrl = {}; // the server of Hurbex (server/), which warns the friends at once; empty = none
    // Quietly: for the regular questions, which draw nothing when nothing changed.
    std::function<void(std::function<void()> work, bool quietly)> onUi; // runs this on the UI thread, soon (never at once)
    std::function<void(std::chrono::seconds)> wakeAfter; // calls sync() after this time (replaces the last one)
    std::function<Clock::time_point()> now = Clock::now;
    std::function<std::string()> newKey;                 // another text each time (empty: a random one)
    IStorage* storage = nullptr; // where the messages wait for the network; null: in memory only
};

class OnlineFriends final : public IFriends {
public:
    // `network` and `accounts` must live longer than this object.
    OnlineFriends(INetwork& network, AccountService& accounts, OnlineFriendsConfig config);
    ~OnlineFriends() override;

    // Asks the server now. Also to call after signing in or out, and when Hurbex is shown again.
    void sync();
    // How long to wait between two questions (asked each time: it depends on what is on screen).
    void setPace(std::function<std::chrono::seconds()> pace) { pace_ = std::move(pace); }
    // What the player plays now; empty = nothing, or a game not to be told (hidden ones never are).
    void setPlaying(const std::string& game, Clock::time_point since);

    // What this PC can show to the friends: asked only while the player shows it (F-AM-18).
    // `games`: the names of the installed games, without the hidden ones.
    void setMine(std::function<std::vector<std::string>()> games, std::function<FriendFigures()> figures);

    [[nodiscard]] const FriendsState& state() const override { return state_; }
    void onChanged(std::function<void()> listener) override { listeners_.push_back(std::move(listener)); }
    void onTold(std::function<void(const std::string&, const std::string&)> listener) override { told_ = std::move(listener); }

    void chooseName(const std::string& name, bool sharing) override;
    // The same, the answer for the caller only: "", "name_bad", "name_taken", "offline", "too_fast" or
    // "action_failed". The state already has the new name when `done` is called.
    void chooseName(const std::string& name, bool sharing, std::function<void(std::string)> done);
    // The player's photo: a small JPEG, empty = none. done: "", "offline", "too_fast" or "action_failed".
    void sendPhoto(const std::string& jpeg, std::function<void(std::string)> done);
    // The photos of these players, at most 20; nothing = the server could not be reached.
    void askPhotos(const std::vector<FriendId>& who, std::function<void(std::optional<std::vector<OnlinePhoto>>)> done);
    void setSharing(bool on) override;
    // Shows the library or the figures to the friends, or takes them back: the server then erases
    // them. done: "", "offline", "too_fast" or "action_failed" (nothing changed).
    void setShown(ShownToFriends shown, std::function<void(std::string)> done);
    // Turns the player's public page on or off (F-ST-08): state().page is up to date when `done` is
    // called, with "", "offline", "too_fast" or "action_failed" (nothing changed).
    void setPage(bool on, std::function<void(std::string)> done);
    void askLibrary(const FriendId& who) override;
    void ask(const std::string& name) override;
    void accept(const FriendId& request) override;
    void decline(const FriendId& request) override;
    void cancel(const FriendId& sentRequest) override;
    void askSuggested(const FriendId& suggestion) override;
    void remove(const FriendId& who) override;
    void block(const FriendId& who) override;
    // They can ask again; they do not become friends for all that. done: "", "offline", "too_fast" or "action_failed".
    void unblock(const FriendId& who, std::function<void(std::string)> done);
    // Deletes the online account and everything the server keeps about the player, for good, then
    // signs out. done: "", "offline", "too_fast" or "action_failed" (still signed in, to try again).
    void deleteAccount(std::function<void(std::string)> done);
    void makeInviteLink(std::function<void(const std::string& code)> then) override;
    void stopInviteLink() override;
    void openInviteLink(const std::string& code) override;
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
    // How far the player has read, told to the server: its next answer may still ignore it.
    struct Read {
        std::int64_t text = 0, invite = 0;
    };

    // The link the player opened: first its code, then who is behind it, once the server said it.
    struct Invitation {
        std::string code;
        FriendId id;
        std::string name;
        bool looking = false; // the question is on its way
    };

    // The games a friend shows, received once and kept until they change.
    struct Library {
        std::string hash; // the fingerprint of these games; empty = not received yet
        std::vector<std::string> games;
        bool asking = false;
    };

    using Then = std::function<void(HttpResponse)>;
    void call(const std::string& function, std::string body, Then then, bool quietly = false);
    // The same to the server of Hurbex: PUT or POST /v1/<route>.
    using Verb = decltype(&INetwork::put);
    void toServer(Verb verb, const std::string& route, std::string body, Then then);
    // What the others must see at once: through the server of Hurbex, which warns them. Without it
    // (none, down), the function of the database does the same; they see it at their next question.
    void through(const std::string& route, const std::string& function, std::string body, Then then);
    // With a valid token, or status 0 or 401; the answer comes back on the UI thread.
    void withAnswer(Then then, bool quietly, std::function<void(const std::string& token, std::function<void(HttpResponse)> back)> ask);
    // An action: then a sync; or why it was not done, told to the player.
    void act(const std::string& function, std::string body);
    // through(); `done` takes the place of the message to the player. `refused`: what it gets when a
    // rule of the database says no.
    void actLive(const std::string& route, const std::string& function, std::string body, Done done = {}, const char* refused = "action_failed");
    Then thenSync(Done done = {}, const char* refused = "action_failed");
    void answered(const HttpResponse& response, const std::string& account);
    // An action about one person: `told` says it is done, with their name.
    void actOn(const std::string& function, const FriendId& who, const char* told);
    void setLink(FriendsLink link);
    void forget(); // signed out, or another account
    void flush();  // sends the messages that wait
    void write(std::string with, bool group, const std::string& text);
    void takeBack(std::int64_t id, bool group); // `id` of the server
    void forgetTexts(const std::set<std::int64_t>& ids, bool group); // erased by who wrote them
    void rebuild(); // state_ = what the server said + the messages that wait; then the listeners
    void tellPlaying();
    void writePlaying(const std::string& game); // straight in the database, without warning anybody
    void tellMine();
    void lookInvitation();
    void acceptInvitation();
    void tell(const std::string& key, const std::string& name = {}) const;

    INetwork& network_;
    AccountService& accounts_;
    OnlineFriendsConfig config_;
    std::function<std::chrono::seconds()> pace_;
    std::vector<std::function<void()>> listeners_;
    std::function<void(const std::string&, const std::string&)> told_;

    FriendsState state_;  // what is shown
    FriendsState server_; // the last answer of the server, without the texts of the messages…
    std::map<std::string, std::vector<FriendMessage>> texts_;     // …all those received, by friend
    std::map<std::string, std::vector<GroupMessage>> groupTexts_; // …and by group
    std::unique_ptr<Outbox> outbox_; // the player's messages that the server does not have yet
    Clock::time_point holdUntil_{}; // the server said "too fast": no message leaves before
    Clock::time_point withoutServerUntil_{}; // the server of Hurbex could not be reached
    bool toldTooFast_ = false;      // the player knows it already
    std::map<std::string, Read> read_; // by friend or group
    std::map<FriendId, Library> libraries_;
    std::function<std::vector<std::string>()> myGames_;
    std::function<FriendFigures()> myFigures_;
    std::optional<std::string> sentGames_; // what the server has of this PC; nothing = to send
    std::optional<FriendFigures> sentFigures_;
    std::string account_;              // whose friends these are
    std::string mark_;                 // of the last answer
    std::int64_t lastMessage_ = 0, lastGroupMessage_ = 0;
    Invitation invitation_;
    std::string playing_;
    std::optional<std::string> serverPlaying_; // what the server believes; nothing = not known
    Clock::time_point playingSince_{};
    bool asking_ = false, askAgain_ = false;
    int failures_ = 0;
    int sendingFails_ = 0; // in a row, while the rest was answered
    std::shared_ptr<int> alive_ = std::make_shared<int>(0); // gone with this object: late answers are dropped
};

} // namespace hurbex
