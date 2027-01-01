#pragma once
// View-model of the Friends screen (mockup screen Amis, data model "friends"). Two documents
// share it: ui/screens/friends.rml (the page) and ui/screens/friend.rml (the panel of one
// friend, on the right: Profile, Library and Messages). The data comes from the IFriends port.

#include "hurbex/core/ports/IFriends.h"
#include "hurbex/core/ports/IStorage.h"
#include "hurbex/ui/ChatPane.h"
#include "hurbex/ui/FriendsKit.h"
#include "hurbex/ui/GroupsViewModel.h"
#include "hurbex/ui/PlayTogether.h"
#include "hurbex/ui/Toast.h"

#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/Types.h>

#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace Rml {
class Context;
}

namespace hurbex {

struct FriendVM {
    Rml::String id, name, ini, tone, photo; // the round picture: FriendsKit::roundOf
    Rml::String status;       // "Joue à Ember Rift", "Hors ligne · hier"
    Rml::String line;         // on the page: "Ember Rift · depuis 42 min", "Ember Rift · hier", "T'invite sur Ember Rift"
    Rml::String art, back;    // decorators, while playing: the cover of the game, the background of the row
    Rml::String group;        // friends move among their own group: "playing", "news" (something to read), "online", "offline"
    bool online = false, live = false;
    bool joinable = false;    // the player has the game, and it is not a solo game
    bool invited = false;     // an invitation waits for an answer
    int unread = 0;
};
// A request received or sent, or a suggestion.
struct FriendCardVM {
    Rml::String id, name, ini, tone, sub, label;
    bool done = false;
};
struct FriendGroupVM {
    Rml::String id, name, ini, tone, sub;
    bool news = false; // a message to read, or an invitation without an answer
};
struct FriendPlanVM {
    Rml::String day, hour, game, with, art;
};
struct FriendNewsVM {
    Rml::String ini, tone, photo, who, what, when;
};
struct FriendStoreVM {
    Rml::String store, name;
};
struct FriendLineVM {
    Rml::String kind; // "time", "text", "invite"
    Rml::String text, game, art, result;
    Rml::String note;         // under a message of the player: "Waiting to be sent"
    bool mine = false;
    bool waiting = false;     // an invitation that can be accepted…
    bool later = false;       // …and was not put off yet
    bool picked = false;      // one of the player's messages, clicked: "Delete" under it
    bool missing = false; // an invitation to a game that is not on this PC: no "Join"
    int id = 0;
};

// The few things of the page that data bindings cannot do (FriendsView).
class IFriendsView {
public:
    virtual ~IFriendsView() = default;
    virtual void focusNewName() = 0; // the text box of "Add a friend"
    virtual void showLastMessage(bool focusBox) = 0;
    [[nodiscard]] virtual bool atLastMessage() const = 0; // the chat shows it
};

class FriendsViewModel {
public:
    // The panel of a group is opened from here, and refreshed with the page.
    FriendsViewModel(IFriends& friends, FriendsKit& kit, IStorage& storage, GroupsViewModel& groups);

    bool bind(Rml::Context& context);
    void setView(IFriendsView* view);
    void setPanelVisibility(std::function<void(bool)> show) { showPanel_ = std::move(show); }
    void setTintLookup(std::function<std::optional<Rgb>(const GameId&)> lookup) { tintOf_ = std::move(lookup); }
    // Starts a game; returns what to tell the player (empty: nothing).
    void setPlay(std::function<std::string(const GameId&)> play) { play_ = std::move(play); }
    // Leads to Settings > Account (the page of a player who is signed out).
    void setSignIn(std::function<void()> signIn) { signIn_ = std::move(signIn); }
    // Runs `work` on the UI thread after this many seconds.
    void setTimer(std::function<void(float, std::function<void()>)> later) { later_ = std::move(later); }

    // The friends' column of Home: called each time they change, the ones playing first.
    void setOnFriends(std::function<void(const std::vector<FriendVM>&)> told);
    void openInvitation(const std::string& code); // somebody's invitation link was opened. The page is already shown.
    void startAdding(); // "+" of that column: the box "Add a friend" open. The page is already shown.

    void show();    // the page is on screen: fresh data, then every minute ("depuis 43 min")
    void hide();
    void refresh(); // reads IFriends again
    void closePanel();
    [[nodiscard]] bool closeMenu(); // Esc: the "…" menu first, if it is open (true), then the panel
    // From a notification; `source` = a friend or a group. The Friends screen is already shown.
    void openFrom(const std::string& source, bool chat);
    void answerInviteOf(const std::string& source, bool accept); // the newest invitation waiting; false = later
    void chatReachedEnd(bool group) { group ? groups_.chatReachedEnd() : chat_.reachedEnd(); } // told by the view
    // Is Hurbex on screen? A message arriving in an open chat is not read while it is minimised.
    void setLooking(std::function<bool()> looking);
    [[nodiscard]] bool panelOpen() const { return !openId_.empty(); }

    // A friend dropped on another one of the same group: kept in the settings.
    void moveCard(const std::string& id, const std::string& over);
    void setCardWidth(float all);

private:
    void open(const FriendId& id, const Rml::String& tab);
    void openTab(const Rml::String& tab);
    void ask();
    void copyInviteLink();
    void chooseName();
    void refreshLink();
    void sendDraft();
    void join(const FriendId& id);
    void answer(const FriendId& id, std::int64_t message, bool accept); // false = later
    void invite(const PlayGameVM& game);
    void planWith(int slot);
    void showMenu(const Rml::String& step);
    void endWith(); // the confirmation was clicked
    void playGame(const std::string& name);
    void toast(const Rml::String& text);
    void everyMinute(int ticket);

    void refreshPage(TimePoint now);
    void tellFriends() const;
    void setAdding(bool on);
    void refreshPanel(TimePoint now);
    void refreshLibrary(const Friend& f);
    void refreshLines(const Friend& f, TimePoint now);
    [[nodiscard]] FriendVM row(const Friend& f, TimePoint now) const;
    [[nodiscard]] const Friend* find(const FriendId& id) const;
    [[nodiscard]] std::string mainGame(const Friend& f) const; // the one to plan and to compare
    [[nodiscard]] std::vector<std::string> savedOrder() const;

    IFriends& friends_;
    FriendsKit& kit_;
    IStorage& storage_;
    GroupsViewModel& groups_;
    IFriendsView* view_ = nullptr;
    std::function<void(bool)> showPanel_;
    std::function<bool()> looking_;
    std::function<void(const std::vector<FriendVM>&)> friendsTold_;
    std::function<std::optional<Rgb>(const GameId&)> tintOf_;
    std::function<std::string(const GameId&)> play_;
    std::function<void(float, std::function<void()>)> later_;
    std::function<void()> signIn_;
    Rml::DataModelHandle model_;
    int minuteTicket_ = 0;
    bool shown_ = false;

    // The page.
    Toast toast_;
    Rml::String subtitle_, newName_, namePlaceholder_;
    // Can the friends be shown, and what to do if not (FriendsLink).
    Rml::String link_, linkTitle_, linkText_, myName_, wantedName_, wantedPlaceholder_;
    bool known_ = true, wantedSharing_ = true;
    Rml::String allWidth_ = "100%";
    bool adding_ = false;
    std::vector<FriendVM> all_;
    // The page draws the first ones only, "Show more" adds some: a card for each of 1000 friends
    // would freeze Hurbex, and push the groups far below.
    void showLists();
    // Who plays has a wide row, the others a small card.
    std::vector<FriendVM> liveShown_, othersShown_;
    std::size_t liveMax_ = 0, othersMax_ = 0; // set by hide() and at the start
    int allCount_ = 0;
    Rml::String search_, searchPlaceholder_, listNote_;
    bool canSearch_ = false; // enough friends for a search to help
    Rml::String liveMore_, othersMore_; // "Show more friends (76)", empty = all of them are shown
    std::vector<FriendCardVM> requests_, sent_, suggested_;
    std::vector<FriendGroupVM> groupCards_;
    std::vector<FriendPlanVM> plans_;
    std::vector<FriendNewsVM> news_;

    // The panel of one friend.
    FriendId openId_;
    Rml::String tab_ = "profile", draft_;
    FriendVM current_;
    Rml::String joinLabel_, commonLabel_, noCommon_, timeLabel_, placeholder_, first_;
    Rml::String myHours_, theirHours_, myWidth_, theirWidth_;
    std::vector<FriendStoreVM> stores_;
    std::vector<PlayGameVM> common_;      // all of them…
    std::vector<PlayGameVM> commonShown_; // …and the first ones, on the Profile tab
    Rml::String allCommon_;                 // "See all of them", empty = they are all shown
    bool hasFigures_ = false;
    Rml::String level_, hours_, badges_;
    InviteList inviteList_{kit_}; // the player's other multiplayer games
    PlanPicker planPicker_{kit_};
    ChatPane chat_;
    std::vector<FriendLineVM> lines_;
    bool planning_ = false; // a game was suggested, the server did not answer yet
    bool hasCompare_ = false;

    // "…" of the panel: "" (closed), "menu", then "remove" or "block", which ask to be confirmed.
    Rml::String menu_, menuTitle_, menuText_, menuYes_;

    // The Library tab: the games in common first, then the friend's other ones.
    std::vector<std::string> theirGames_; // the ones the player does not have
    std::vector<PlayGameVM> libraryCommon_, libraryOthers_;
    Rml::String librarySearch_, librarySearchPlaceholder_, libraryNote_, libraryMore_, libraryCommonLabel_, libraryOthersLabel_;
    bool canSearchLibrary_ = false;
    std::size_t libraryMax_ = 0; // rows of each list; "Show more" adds some
};

} // namespace hurbex
