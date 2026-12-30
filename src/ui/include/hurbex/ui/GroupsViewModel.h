#pragma once
// View-model of the panel of a group (ui/screens/group.rml, data model "groups"): the members,
// the common chat, inviting everyone to a game, planning one, and the form of a new group.
// The cards of the groups on the Friends screen are in FriendsViewModel, which opens this panel.

#include "hurbex/core/ports/IFriends.h"
#include "hurbex/ui/FriendsKit.h"

#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/Types.h>

#include <functional>
#include <string>
#include <vector>

namespace Rml {
class Context;
}

namespace hurbex {

// A member, a friend to add, or a friend or a game to choose for a new group (`on`: chosen).
struct GroupPersonVM {
    Rml::String id, name, ini, tone, sub, art, photo = "none";
    bool online = false, on = false;
    Rml::String block; // a member who is not a friend: "Block", then "Click again…"; empty = no button
};
struct GroupGameVM {
    Rml::String name, sub, art;
    bool together = true; // false: a solo game, no "Invite"
};
struct GroupSlotVM {
    Rml::String label;
    bool active = false;
};
struct GroupLineVM {
    Rml::String kind; // "time", "text", "invite"
    Rml::String who;  // the author, above their first message in a row
    Rml::String ini, tone, photo = "none"; // and their round picture
    Rml::String text, game, art, result;
    bool mine = false, waiting = false;
    bool missing = false; // an invitation to a game that is not on this PC: no "Join"
    int id = 0;
};

// What data bindings cannot do in the panel (FriendsView).
class IGroupsView {
public:
    virtual ~IGroupsView() = default;
    virtual void showLastGroupMessage(bool focusBox) = 0;
    virtual void focusGroupName() = 0;
};

class GroupsViewModel {
public:
    GroupsViewModel(IFriends& friends, FriendsKit& kit);

    bool bind(Rml::Context& context);
    void setView(IGroupsView* view) { view_ = view; }
    void setPanelVisibility(std::function<void(bool)> show) { showPanel_ = std::move(show); }
    void setTimer(std::function<void(float, std::function<void()>)> later) { later_ = std::move(later); }
    // Closes the panel and starts this game of the library.
    void setPlay(std::function<void(const std::string&)> play) { play_ = std::move(play); }
    // Says something on the Friends screen, once the panel is closed.
    void setSay(std::function<void(const std::string&)> say) { say_ = std::move(say); }

    void open(const std::string& id); // straight to the chat when there is something to read
    void startNew();
    void answerNewest(const std::string& group, bool accept); // the newest invitation waiting
    void setLooking(std::function<bool()> looking) { looking_ = std::move(looking); } // see FriendsViewModel
    void close();
    void refresh(); // after a change of IFriends; the library of the kit is already up to date
    [[nodiscard]] bool panelOpen() const { return creating_ || !openId_.empty(); }

private:
    void openTab(const Rml::String& tab);
    void create();
    void sendDraft();
    void invite(const GroupGameVM& game);
    void refreshMyGames(std::size_t max, const std::function<bool(const std::string&)>& except);
    void answer(const std::string& group, std::int64_t message, bool accept);
    void planWith(int slot);
    void leave();
    void blockMember(const FriendId& id); // asked twice, like leave()
    void toast(const std::string& text);

    void refreshForm();
    void pick(const FriendId& id); // chosen, or not any more
    void addMember(const FriendId& id);
    void refreshGroup(const FriendGroup& g, TimePoint now);
    void refreshLines(const FriendGroup& g, TimePoint now);
    [[nodiscard]] const FriendGroup* current() const { return find(openId_); }
    [[nodiscard]] const FriendGroup* find(const std::string& id) const;
    [[nodiscard]] const Friend* friendOf(const FriendId& id) const;

    IFriends& friends_;
    FriendsKit& kit_;
    IGroupsView* view_ = nullptr;
    std::function<void(bool)> showPanel_;
    std::function<bool()> looking_;
    std::function<void(float, std::function<void()>)> later_;
    std::function<void(const std::string&)> play_, say_;
    Rml::DataModelHandle model_;
    int toastTicket_ = 0;

    std::string openId_;
    FriendId blocking_; // the member whose "Block" was clicked once
    bool creating_ = false, leaving_ = false, canPlan_ = false, canAdd_ = false;
    int unread_ = 0;
    Rml::String tab_ = "group", title_, ini_, tone_, sub_, planned_, draft_, placeholder_, toast_, membersLabel_, gamesLabel_, noCommon_;
    std::vector<GroupPersonVM> members_, others_;
    std::vector<GroupGameVM> games_;
    std::vector<GroupGameVM> myGames_; // the player's other multiplayer games, to invite to
    Rml::String gameSearch_, gameSearchPlaceholder_, gamesNote_; // also in the form of a new group
    bool canSearchGame_ = false; // more games than the list shows
    std::vector<GroupSlotVM> slots_;
    std::vector<TimePoint> slotTimes_;
    std::vector<GroupLineVM> lines_;

    // The form of a new group.
    Rml::String newName_, newGame_, namePlaceholder_;
    std::vector<std::string> chosen_;
    std::vector<GroupPersonVM> picks_, gamePicks_, chosenChips_;
    Rml::String whoLabel_;
    // "Search a friend": in this form, and to add somebody to a group.
    Rml::String search_, searchPlaceholder_, searchNote_;
    bool canSearch_ = false; // enough friends to add for a search box
};

} // namespace hurbex
