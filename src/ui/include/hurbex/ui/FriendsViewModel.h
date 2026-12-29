#pragma once
// View-model of the Friends screen (mockup screen Amis, data model "friends"). Two documents
// share it: ui/screens/friends.rml (the page) and ui/screens/friend.rml (the panel of one
// friend, on the right: Profile and Messages). The data comes from the IFriends port.

#include "hurbex/core/ports/IFriends.h"
#include "hurbex/core/ports/IStorage.h"
#include "hurbex/library/LibraryService.h"
#include "hurbex/ui/FriendsFormat.h"
#include "hurbex/ui/Translator.h"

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
    Rml::String id, name, ini, tone;
    Rml::String status;       // "Joue à Ember Rift", "Hors ligne · hier"
    Rml::String playing;      // "Ember Rift · depuis 42 min"
    Rml::String art, back;    // decorators: the game's cover, the background of the card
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
struct FriendPlanVM {
    Rml::String day, hour, game, with, art;
};
struct FriendNewsVM {
    Rml::String ini, tone, who, what, when;
};
struct FriendStoreVM {
    Rml::String store, name;
};
struct FriendGameVM {
    Rml::String name, sub, art;
    bool together = true; // false: a solo game, no "Invite"
};
struct FriendSlotVM {
    Rml::String label;
    bool active = false;
};
struct FriendLineVM {
    Rml::String kind; // "time", "text", "invite"
    Rml::String text, game, art, result;
    bool mine = false, waiting = false;
    int id = 0;
};

// The few things of the page that data bindings cannot do (FriendsView).
class IFriendsView {
public:
    virtual ~IFriendsView() = default;
    virtual void focusNewName() = 0; // the text box of "Add a friend"
    virtual void showLastMessage(bool focusBox) = 0;
};

class FriendsViewModel {
public:
    FriendsViewModel(IFriends& friends, LibraryService& library, IStorage& storage, const Translator& tr);

    bool bind(Rml::Context& context);
    void setView(IFriendsView* view) { view_ = view; }
    void setPanelVisibility(std::function<void(bool)> show) { showPanel_ = std::move(show); }
    void setCoverLookup(std::function<std::string(const GameId&)> lookup) { coverOf_ = std::move(lookup); }
    void setTintLookup(std::function<std::optional<Rgb>(const GameId&)> lookup) { tintOf_ = std::move(lookup); }
    // Starts a game; returns what to tell the player (empty: nothing).
    void setPlay(std::function<std::string(const GameId&)> play) { play_ = std::move(play); }
    // Runs `work` on the UI thread after this many seconds.
    void setTimer(std::function<void(float, std::function<void()>)> later) { later_ = std::move(later); }

    void show();    // the page is on screen: fresh data, then every minute ("depuis 43 min")
    void hide();
    void refresh(); // reads IFriends again
    void closePanel();
    [[nodiscard]] bool panelOpen() const { return !openId_.empty(); }

    // A card dropped on another one ("live" or "all"): kept in the settings.
    void moveCard(const std::string& list, const std::string& id, const std::string& over);
    void setCardWidths(float live, float all);

private:
    void open(const FriendId& id, const Rml::String& tab);
    void openTab(const Rml::String& tab);
    void ask();
    void sendDraft();
    void join(const FriendId& id);
    void answer(int message, bool accept);
    void invite(int index);
    void planWith(int slot);
    void playGame(const std::string& name);
    void toast(const Rml::String& text);
    void everyMinute(int ticket);

    void refreshPage(TimePoint now);
    void refreshPanel(TimePoint now);
    [[nodiscard]] FriendVM row(const Friend& f, TimePoint now) const;
    [[nodiscard]] const Friend* find(const FriendId& id) const;
    [[nodiscard]] std::optional<Game> myGame(std::string_view name) const;
    [[nodiscard]] std::string artOf(const std::string& game) const;
    [[nodiscard]] std::string mainGame(const Friend& f) const; // the one to plan and to compare
    [[nodiscard]] std::string text(const char* key, const std::vector<std::pair<std::string, std::string>>& values = {}) const;
    [[nodiscard]] std::vector<std::string> savedOrder(const std::string& list) const;

    IFriends& friends_;
    LibraryService& library_;
    IStorage& storage_;
    const Translator& tr_;
    IFriendsView* view_ = nullptr;
    std::function<void(bool)> showPanel_;
    std::function<std::string(const GameId&)> coverOf_;
    std::function<std::optional<Rgb>(const GameId&)> tintOf_;
    std::function<std::string(const GameId&)> play_;
    std::function<void(float, std::function<void()>)> later_;
    Rml::DataModelHandle model_;
    FriendWords words_;
    std::vector<Game> myGames_; // the visible games of the library, read at each refresh
    int toastTicket_ = 0, minuteTicket_ = 0;
    bool shown_ = false;

    // The page.
    Rml::String subtitle_, liveLabel_, allLabel_, suggestedLabel_, toast_, newName_, namePlaceholder_;
    Rml::String liveWidth_ = "100%", allWidth_ = "100%";
    bool adding_ = false;
    std::vector<FriendVM> live_, all_;
    std::vector<FriendCardVM> requests_, sent_, suggested_;
    std::vector<FriendPlanVM> plans_;
    std::vector<FriendNewsVM> news_;

    // The panel of one friend.
    FriendId openId_;
    Rml::String tab_ = "profile", draft_;
    FriendVM current_;
    Rml::String joinLabel_, commonLabel_, timeLabel_, planned_, placeholder_, first_;
    Rml::String myHours_, theirHours_, myWidth_, theirWidth_;
    std::vector<FriendStoreVM> stores_;
    std::vector<FriendGameVM> common_;
    std::vector<FriendSlotVM> slots_;
    std::vector<TimePoint> slotTimes_;
    std::vector<FriendLineVM> lines_;
    bool hasCompare_ = false, canPlan_ = false;
};

} // namespace hurbex
