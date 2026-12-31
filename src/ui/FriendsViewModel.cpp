#include "hurbex/ui/FriendsViewModel.h"

#include "hurbex/core/FriendsRules.h"
#include "hurbex/ui/Format.h"

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Core.h>
#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/Event.h>
#include <RmlUi/Core/Input.h>
#include <RmlUi/Core/SystemInterface.h>

#include <algorithm>
#include <format>
#include <iterator>
#include <set>
#include <sstream>

namespace hurbex {
namespace {

constexpr std::size_t kLiveFirst = 6, kLiveStep = 12; // rows shown at first, then added by "Show more"
constexpr std::size_t kOthersFirst = 24, kOthersStep = 48;
constexpr std::size_t kSearchFrom = 12; // friends
constexpr std::size_t kGamesListed = 5;     // games to invite to: the search finds the others
constexpr std::size_t kCommonShown = 5;     // on the Profile tab: the Library tab has them all
constexpr std::size_t kLibraryFirst = 30, kLibraryStep = 60, kLibrarySearchFrom = 8;
constexpr std::size_t kNewsShown = 6;       // as in the mockup
constexpr std::size_t kMaxName = 20;        // a Hurbex name (supabase: profiles.username)
constexpr float kToastSeconds = 2.6F;

Rml::String argument(const Rml::VariantList& args, std::size_t i = 0) {
    return i < args.size() ? args[i].Get<Rml::String>() : Rml::String();
}

std::string plural(std::size_t count, const char* one, const char* many) { return count == 1 ? one : many; }

bool waitingInvite(const FriendMessage& m) {
    return !m.mine && !m.inviteGame.empty() && m.answer == FriendMessage::Answer::Waiting;
}

} // namespace

FriendsViewModel::FriendsViewModel(IFriends& friends, FriendsKit& kit, IStorage& storage, GroupsViewModel& groups)
    : friends_(friends), kit_(kit), storage_(storage), groups_(groups) {
    groups_.setPlay([this](const std::string& game) { playGame(game); });
    groups_.setSay([this](const std::string& message) { toast(message); });
}

bool FriendsViewModel::bind(Rml::Context& context) {
    Rml::DataModelConstructor ctor = context.CreateDataModel("friends");
    if (!ctor) {
        return false;
    }
    if (auto s = ctor.RegisterStruct<FriendVM>()) {
        s.RegisterMember("id", &FriendVM::id);
        s.RegisterMember("name", &FriendVM::name);
        s.RegisterMember("ini", &FriendVM::ini);
        s.RegisterMember("tone", &FriendVM::tone);
        s.RegisterMember("photo", &FriendVM::photo);
        s.RegisterMember("status", &FriendVM::status);
        s.RegisterMember("line", &FriendVM::line);
        s.RegisterMember("group", &FriendVM::group);
        s.RegisterMember("art", &FriendVM::art);
        s.RegisterMember("back", &FriendVM::back);
        s.RegisterMember("online", &FriendVM::online);
        s.RegisterMember("live", &FriendVM::live);
        s.RegisterMember("joinable", &FriendVM::joinable);
        s.RegisterMember("invited", &FriendVM::invited);
        s.RegisterMember("unread", &FriendVM::unread);
    }
    if (auto s = ctor.RegisterStruct<FriendCardVM>()) {
        s.RegisterMember("id", &FriendCardVM::id);
        s.RegisterMember("name", &FriendCardVM::name);
        s.RegisterMember("ini", &FriendCardVM::ini);
        s.RegisterMember("tone", &FriendCardVM::tone);
        s.RegisterMember("sub", &FriendCardVM::sub);
        s.RegisterMember("label", &FriendCardVM::label);
        s.RegisterMember("done", &FriendCardVM::done);
    }
    if (auto s = ctor.RegisterStruct<FriendPlanVM>()) {
        s.RegisterMember("day", &FriendPlanVM::day);
        s.RegisterMember("hour", &FriendPlanVM::hour);
        s.RegisterMember("game", &FriendPlanVM::game);
        s.RegisterMember("with", &FriendPlanVM::with);
        s.RegisterMember("art", &FriendPlanVM::art);
    }
    if (auto s = ctor.RegisterStruct<FriendNewsVM>()) {
        s.RegisterMember("ini", &FriendNewsVM::ini);
        s.RegisterMember("tone", &FriendNewsVM::tone);
        s.RegisterMember("photo", &FriendNewsVM::photo);
        s.RegisterMember("who", &FriendNewsVM::who);
        s.RegisterMember("what", &FriendNewsVM::what);
        s.RegisterMember("when", &FriendNewsVM::when);
    }
    if (auto s = ctor.RegisterStruct<FriendStoreVM>()) {
        s.RegisterMember("store", &FriendStoreVM::store);
        s.RegisterMember("name", &FriendStoreVM::name);
    }
    if (auto s = ctor.RegisterStruct<FriendGameVM>()) {
        s.RegisterMember("name", &FriendGameVM::name);
        s.RegisterMember("sub", &FriendGameVM::sub);
        s.RegisterMember("art", &FriendGameVM::art);
        s.RegisterMember("together", &FriendGameVM::together);
    }
    if (auto s = ctor.RegisterStruct<FriendSlotVM>()) {
        s.RegisterMember("label", &FriendSlotVM::label);
        s.RegisterMember("active", &FriendSlotVM::active);
    }
    if (auto s = ctor.RegisterStruct<FriendLineVM>()) {
        s.RegisterMember("kind", &FriendLineVM::kind);
        s.RegisterMember("text", &FriendLineVM::text);
        s.RegisterMember("game", &FriendLineVM::game);
        s.RegisterMember("art", &FriendLineVM::art);
        s.RegisterMember("result", &FriendLineVM::result);
        s.RegisterMember("mine", &FriendLineVM::mine);
        s.RegisterMember("waiting", &FriendLineVM::waiting);
        s.RegisterMember("missing", &FriendLineVM::missing);
        s.RegisterMember("id", &FriendLineVM::id);
    }
    if (auto s = ctor.RegisterStruct<FriendGroupVM>()) {
        s.RegisterMember("id", &FriendGroupVM::id);
        s.RegisterMember("name", &FriendGroupVM::name);
        s.RegisterMember("ini", &FriendGroupVM::ini);
        s.RegisterMember("tone", &FriendGroupVM::tone);
        s.RegisterMember("sub", &FriendGroupVM::sub);
        s.RegisterMember("news", &FriendGroupVM::news);
    }
    ctor.RegisterArray<std::vector<FriendGroupVM>>();
    ctor.RegisterArray<std::vector<FriendVM>>();
    ctor.RegisterArray<std::vector<FriendCardVM>>();
    ctor.RegisterArray<std::vector<FriendPlanVM>>();
    ctor.RegisterArray<std::vector<FriendNewsVM>>();
    ctor.RegisterArray<std::vector<FriendStoreVM>>();
    ctor.RegisterArray<std::vector<FriendGameVM>>();
    ctor.RegisterArray<std::vector<FriendSlotVM>>();
    ctor.RegisterArray<std::vector<FriendLineVM>>();

    ctor.Bind("subtitle", &subtitle_);
    ctor.Bind("all_width", &allWidth_);
    ctor.Bind("toast", &toast_);
    ctor.Bind("new_name", &newName_);
    namePlaceholder_ = kit_.text("name_placeholder");
    ctor.Bind("name_placeholder", &namePlaceholder_);
    ctor.Bind("adding", &adding_);
    ctor.Bind("known", &known_);
    ctor.Bind("link", &link_);
    ctor.Bind("link_title", &linkTitle_);
    ctor.Bind("link_text", &linkText_);
    ctor.Bind("my_name", &myName_);
    ctor.Bind("wanted_name", &wantedName_);
    ctor.Bind("wanted_sharing", &wantedSharing_);
    wantedPlaceholder_ = kit_.text("link_name_placeholder");
    ctor.Bind("link_name_placeholder", &wantedPlaceholder_);
    ctor.Bind("groups", &groupCards_);
    ctor.Bind("live", &liveShown_);
    ctor.Bind("others", &othersShown_);
    ctor.Bind("friend_search", &search_);
    searchPlaceholder_ = kit_.text("group_search");
    ctor.Bind("friend_search_placeholder", &searchPlaceholder_);
    ctor.Bind("can_search_friend", &canSearch_);
    ctor.Bind("list_note", &listNote_);
    ctor.Bind("all_count", &allCount_);
    ctor.Bind("live_more", &liveMore_);
    ctor.Bind("others_more", &othersMore_);
    ctor.BindEventCallback("more_live", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
        liveMax_ += kLiveStep;
        showLists();
    });
    ctor.BindEventCallback("more_others", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
        othersMax_ += kOthersStep;
        showLists();
    });
    ctor.BindEventCallback("find_friend", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) { showLists(); });
    ctor.Bind("requests", &requests_);
    ctor.Bind("sent", &sent_);
    ctor.Bind("suggested", &suggested_);
    ctor.Bind("plans", &plans_);
    ctor.Bind("news", &news_);
    ctor.Bind("tab", &tab_);
    ctor.Bind("draft", &draft_);
    ctor.Bind("cur", &current_);
    ctor.Bind("first", &first_);
    ctor.Bind("join_label", &joinLabel_);
    ctor.Bind("common_label", &commonLabel_);
    ctor.Bind("no_common", &noCommon_);
    ctor.Bind("time_label", &timeLabel_);
    ctor.Bind("planned", &planned_);
    ctor.Bind("placeholder", &placeholder_);
    ctor.Bind("my_hours", &myHours_);
    ctor.Bind("their_hours", &theirHours_);
    ctor.Bind("my_width", &myWidth_);
    ctor.Bind("their_width", &theirWidth_);
    ctor.Bind("stores", &stores_);
    ctor.Bind("common", &commonShown_);
    ctor.Bind("all_common", &allCommon_);
    ctor.Bind("has_figures", &hasFigures_);
    ctor.Bind("fig_level", &level_);
    ctor.Bind("fig_hours", &hours_);
    ctor.Bind("fig_badges", &badges_);
    ctor.Bind("lib_common", &libraryCommon_);
    ctor.Bind("lib_others", &libraryOthers_);
    ctor.Bind("lib_common_label", &libraryCommonLabel_);
    ctor.Bind("lib_others_label", &libraryOthersLabel_);
    ctor.Bind("lib_note", &libraryNote_);
    ctor.Bind("lib_more", &libraryMore_);
    ctor.Bind("menu", &menu_);
    ctor.Bind("menu_title", &menuTitle_);
    ctor.Bind("menu_text", &menuText_);
    ctor.Bind("menu_yes", &menuYes_);
    ctor.Bind("lib_search", &librarySearch_);
    librarySearchPlaceholder_ = kit_.text("library_search");
    ctor.Bind("lib_search_placeholder", &librarySearchPlaceholder_);
    ctor.Bind("can_search_lib", &canSearchLibrary_);
    ctor.Bind("my_games", &myGames_);
    ctor.Bind("game_search", &gameSearch_);
    gameSearchPlaceholder_ = kit_.text("game_search");
    ctor.Bind("game_search_placeholder", &gameSearchPlaceholder_);
    ctor.Bind("games_note", &gamesNote_);
    ctor.Bind("can_search_game", &canSearchGame_);
    ctor.Bind("slots", &slots_);
    ctor.Bind("lines", &lines_);
    ctor.Bind("has_compare", &hasCompare_);
    ctor.Bind("can_plan", &canPlan_);

    const auto on = [&ctor](const char* name, std::function<void(const Rml::VariantList&)> work) {
        ctor.BindEventCallback(name, [work = std::move(work)](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
            work(args);
        });
    };
    on("toggle_add", [this](const Rml::VariantList&) { setAdding(!adding_); });
    on("ask", [this](const Rml::VariantList&) { ask(); });
    on("copy_link", [this](const Rml::VariantList&) { copyInviteLink(); });
    on("stop_link", [this](const Rml::VariantList&) { friends_.stopInviteLink(); });
    // In a text box: Enter sends ("linebreak" of RmlUi's change event). A moment later: right after
    // this event RmlUi copies the text of the box into draft_ again, so a box emptied here would
    // be full again and the next message would start with this one.
    on("name_typed", [this](const Rml::VariantList& args) {
        if (!args.empty() && args[0].Get<bool>() && later_) {
            later_(0.0F, [this] { ask(); });
        }
    });
    on("message_typed", [this](const Rml::VariantList& args) {
        if (!args.empty() && args[0].Get<bool>() && later_) {
            later_(0.0F, [this] { sendDraft(); });
        }
    });
    on("sign_in", [this](const Rml::VariantList&) {
        if (signIn_) {
            signIn_();
        }
    });
    on("choose_name", [this](const Rml::VariantList&) { chooseName(); });
    on("wanted_typed", [this](const Rml::VariantList& args) {
        if (!args.empty() && args[0].Get<bool>() && later_) {
            later_(0.0F, [this] { chooseName(); });
        }
    });
    on("toggle_wanted_sharing", [this](const Rml::VariantList&) {
        wantedSharing_ = !wantedSharing_;
        model_.DirtyVariable("wanted_sharing");
    });
    on("send", [this](const Rml::VariantList&) { sendDraft(); });
    on("accept", [this](const Rml::VariantList& args) {
        const FriendId id = argument(args);
        for (const auto& r : friends_.state().requests) {
            if (r.id == id) {
                const std::string done = kit_.text("accepted", {{"name", r.name}});
                friends_.accept(id); // `r` is gone after this
                toast(done);
                return;
            }
        }
    });
    on("decline", [this](const Rml::VariantList& args) { friends_.decline(argument(args)); });
    on("cancel", [this](const Rml::VariantList& args) { friends_.cancel(argument(args)); });
    on("suggested_ask", [this](const Rml::VariantList& args) {
        const FriendId id = argument(args);
        for (const auto& s : friends_.state().suggestions) {
            if (s.id == id && !s.asked) {
                const std::string done = kit_.text(s.onHurbex ? "asked_toast" : "invited_toast", {{"name", s.name}});
                friends_.askSuggested(id);
                toast(done);
                return;
            }
        }
    });
    on("open", [this](const Rml::VariantList& args) { open(argument(args), argument(args, 1)); });
    on("set_tab", [this](const Rml::VariantList& args) { openTab(argument(args)); });
    on("close", [this](const Rml::VariantList&) { closePanel(); });
    on("key", [this](const Rml::VariantList& args) {
        if (!args.empty() && args[0].Get<int>(0) == Rml::Input::KI_ESCAPE) {
            if (!closeMenu()) {
                closePanel();
            }
        }
    });
    on("show_menu", [this](const Rml::VariantList& args) { showMenu(menu_.empty() || args.size() > 1 ? argument(args) : Rml::String()); });
    on("menu_do", [this](const Rml::VariantList&) { endWith(); });
    on("block", [this](const Rml::VariantList& args) { friends_.block(argument(args)); }); // somebody who asks
    on("open_group", [this](const Rml::VariantList& args) { groups_.open(argument(args)); });
    on("new_group", [this](const Rml::VariantList&) { groups_.startNew(); });
    on("join", [this](const Rml::VariantList& args) { join(argument(args)); });
    on("answer", [this](const Rml::VariantList& args) {
        if (args.size() > 1) {
            answer(openId_, args[0].Get<int>(0), args[1].Get<bool>());
        }
    });
    const auto onGame = [this, &on](const char* name, std::vector<FriendGameVM>& games) {
        on(name, [this, &games](const Rml::VariantList& args) {
            const int i = args.empty() ? -1 : args[0].Get<int>(-1);
            if (i >= 0 && i < static_cast<int>(games.size())) {
                invite(FriendGameVM(games[static_cast<std::size_t>(i)])); // a copy: the list changes under it
            }
        });
    };
    onGame("invite", commonShown_);
    onGame("invite_library", libraryCommon_);
    on("more_library", [this](const Rml::VariantList&) {
        libraryMax_ += kLibraryStep;
        refresh();
    });
    on("library_typed", [this](const Rml::VariantList&) {
        libraryMax_ = kLibraryFirst;
        refresh();
    });
    onGame("invite_mine", myGames_);
    on("game_typed", [this](const Rml::VariantList&) { refresh(); });
    on("plan", [this](const Rml::VariantList& args) { planWith(args.empty() ? -1 : args[0].Get<int>(-1)); });

    model_ = ctor.GetModelHandle();
    friends_.onChanged([this] { refresh(); });
    friends_.onTold([this](const std::string& key, const std::string& name) { toast(kit_.text(key.c_str(), {{"name", name}})); });
    refresh();
    return true;
}

// ---------- Removing or blocking a friend ----------

void FriendsViewModel::showMenu(const Rml::String& step) {
    const Friend* f = find(openId_);
    menu_ = f != nullptr ? step : Rml::String();
    if (menu_ == "remove" || menu_ == "block") {
        const std::string what = menu_;
        menuTitle_ = kit_.text((what + "_title").c_str(), {{"name", f->name}});
        menuText_ = kit_.text((what + "_text").c_str(), {{"name", f->name}});
        menuYes_ = kit_.text((what + "_yes").c_str());
    }
    for (const char* name : {"menu", "menu_title", "menu_text", "menu_yes"}) {
        model_.DirtyVariable(name);
    }
}

bool FriendsViewModel::closeMenu() {
    if (openId_.empty() || menu_.empty()) {
        return false;
    }
    showMenu("");
    return true;
}

void FriendsViewModel::endWith() {
    const FriendId who = openId_;
    const bool blocking = menu_ == "block";
    if (who.empty() || (!blocking && menu_ != "remove")) {
        return;
    }
    closePanel(); // what became of it is told on the page
    blocking ? friends_.block(who) : friends_.remove(who);
}

void FriendsViewModel::setAdding(bool on) {
    adding_ = on;
    newName_.clear();
    model_.DirtyVariable("adding");
    model_.DirtyVariable("new_name");
    if (adding_ && view_ != nullptr) {
        view_->focusNewName();
    }
}

void FriendsViewModel::startAdding() { setAdding(true); }

void FriendsViewModel::openInvitation(const std::string& code) { friends_.openInviteLink(code); }

void FriendsViewModel::copyInviteLink() {
    friends_.makeInviteLink([this](const std::string& code) {
        Rml::GetSystemInterface()->SetClipboardText(inviteLink(code));
        toast(kit_.text("invite_copied"));
    });
}

void FriendsViewModel::setOnFriends(std::function<void(const std::vector<FriendVM>&)> told) {
    friendsTold_ = std::move(told);
    tellFriends();
}

void FriendsViewModel::tellFriends() const {
    if (!friendsTold_) {
        return;
    }
    auto friends = all_;
    std::ranges::stable_sort(friends, {}, [](const FriendVM& f) { return friendRank(f.online, f.live); });
    friendsTold_(friends);
}

// ---------- What the page shows ----------

void FriendsViewModel::show() {
    shown_ = true;
    refresh();
    everyMinute(++minuteTicket_);
}

void FriendsViewModel::hide() {
    shown_ = false;
    liveMax_ = kLiveFirst;
    othersMax_ = kOthersFirst;
    search_.clear();
    showLists();
    ++minuteTicket_;
    adding_ = false;
    newName_.clear();
    closePanel();
    groups_.close();
}

void FriendsViewModel::everyMinute(int ticket) {
    if (!later_) {
        return;
    }
    later_(60.0F, [this, ticket] {
        if (shown_ && ticket == minuteTicket_) {
            refresh();
            everyMinute(ticket);
        }
    });
}

void FriendsViewModel::refresh() {
    const auto now = Clock::now();
    kit_.readLibrary();
    if (panelOpen() && find(openId_) == nullptr) {
        closePanel(); // this friend is gone
    }
    if (panelOpen() && tab_ == "messages" && (!looking_ || looking_())) {
        if (const Friend* f = find(openId_); f != nullptr && f->unread > 0) {
            friends_.markRead(openId_); // the player is reading them
        }
    }
    if (panelOpen()) {
        friends_.askLibrary(openId_); // refresh() comes again with the games
    }
    refreshPage(now);
    refreshPanel(now);
    tellFriends();
    if (model_) {
        model_.DirtyAllVariables();
    }
    groups_.refresh();
}

void FriendsViewModel::showLists() {
    liveMax_ = std::max(liveMax_, kLiveFirst);
    othersMax_ = std::max(othersMax_, kOthersFirst);
    allCount_ = static_cast<int>(all_.size());
    canSearch_ = all_.size() > kSearchFrom;
    const std::string_view typed = canSearch_ ? std::string_view(search_) : std::string_view();
    const auto show = [&](bool live, std::size_t max, std::vector<FriendVM>& shown, Rml::String& more) {
        std::vector<const FriendVM*> group;
        std::vector<std::string> names;
        for (const auto& f : all_) {
            if (f.live == live) {
                group.push_back(&f);
                names.push_back(f.name);
            }
        }
        const FoundFriends found = findFriends(names, typed, max);
        shown.clear();
        for (const std::size_t place : found.shown) {
            shown.push_back(*group[place]);
        }
        more = found.more > 0 ? kit_.text("show_more", {{"n", std::to_string(found.more)}}) : std::string();
    };
    show(true, liveMax_, liveShown_, liveMore_);
    show(false, othersMax_, othersShown_, othersMore_);
    listNote_ = !liveShown_.empty() || !othersShown_.empty() ? std::string() : kit_.text(all_.empty() ? "none" : "group_search_none");
    if (model_) {
        for (const char* name : {"live", "others", "all_count", "live_more", "others_more", "can_search_friend", "list_note"}) {
            model_.DirtyVariable(name);
        }
    }
}

void FriendsViewModel::refreshLink() {
    const FriendsState& s = friends_.state();
    known_ = friendsKnown(s);
    const auto show = [this](const char* id, const char* title, const char* text) {
        link_ = id;
        linkTitle_ = kit_.text(title);
        linkText_ = *text != '\0' ? kit_.text(text) : std::string();
    };
    switch (s.link) {
    case FriendsLink::Ready: link_.clear(); break;
    case FriendsLink::SignedOut: show("signed_out", s.linkWaiting ? "link_invited_title" : "link_out_title", s.linkWaiting ? "link_invited" : "link_out"); break;
    case FriendsLink::NameNeeded: show("name_needed", "link_name_title", "link_name"); break;
    case FriendsLink::Connecting: show("connecting", "link_connecting", ""); break;
    case FriendsLink::Offline: show("offline", "link_offline_title", "link_offline"); break;
    case FriendsLink::Unavailable: show("unavailable", "link_unavailable_title", "link_unavailable"); break;
    }
    myName_ = s.me.empty() ? std::string() : kit_.text("my_name", {{"name", s.me}});
}

void FriendsViewModel::refreshPage(TimePoint now) {
    const FriendsState& s = friends_.state();
    refreshLink();
    std::vector<std::string> ids;
    for (const Friend& f : s.friends) {
        ids.push_back(f.id);
    }
    // First who plays, then those with something to read, who is online, and the others. In each
    // group, the order the player chose by moving the friends.
    all_.clear();
    for (const auto& id : orderedIds(ids, savedOrder())) {
        all_.push_back(row(*find(id), now));
    }
    std::ranges::stable_sort(all_, {}, [](const FriendVM& f) { return f.live ? 0 : f.group == "news" ? 1 : f.online ? 2 : 3; });
    const auto playing = static_cast<std::size_t>(std::ranges::count_if(all_, &FriendVM::live));
    showLists();

    const auto count = [](std::size_t n) { return std::to_string(n); };
    subtitle_ = kit_.text(plural(all_.size(), "subtitle_one", "subtitle").c_str(), {{"live", count(playing)}, {"n", count(all_.size())}});
    if (!s.requests.empty()) {
        subtitle_ += " · " + kit_.text(plural(s.requests.size(), "requests_one", "requests_many").c_str(), {{"n", count(s.requests.size())}});
    }

    const auto card = [](const std::string& id, const std::string& name, std::string sub) {
        return FriendCardVM{id, name, friendInitials(name), toHex(friendTone(name, false)), std::move(sub), {}, false};
    };
    requests_.clear();
    for (const auto& r : s.requests) {
        requests_.push_back(card(r.id, r.name,
                                 r.byLink               ? kit_.text("invites_by_link")
                                 : !r.playing.empty()   ? kit_.text("plays", {{"game", r.playing}})
                                 : r.mutualFriends == 0 ? kit_.text("wants_to_be_friend")
                                                        : kit_.text(plural(static_cast<std::size_t>(r.mutualFriends), "mutual_one", "mutual_many").c_str(),
                                                               {{"n", std::to_string(r.mutualFriends)}})));
    }
    sent_.clear();
    for (const auto& r : s.sent) {
        sent_.push_back(card(r.id, r.name, kit_.text("sent")));
    }
    suggested_.clear();
    for (const auto& f : s.suggestions) {
        FriendCardVM c = card(f.id, f.name, kit_.text(f.onHurbex ? "on_hurbex" : "not_on_hurbex"));
        c.done = f.asked;
        c.label = kit_.text(f.asked ? (f.onHurbex ? "asked" : "invited") : (f.onHurbex ? "add" : "invite_hurbex"));
        suggested_.push_back(std::move(c));
    }

    groupCards_.clear();
    for (const auto& g : s.groups) {
        const bool invited = std::ranges::any_of(g.messages, [](const GroupMessage& m) {
            return !m.from.empty() && !m.inviteGame.empty() && m.answer == GroupMessage::Answer::Waiting;
        });
        std::string names;
        for (const auto& m : g.members) {
            names += (names.empty() ? "" : ", ") + firstName(m.name);
        }
        groupCards_.push_back({g.id, g.name, friendInitials(g.name), toHex(friendTone(g.name, true)), g.game.empty() ? names : g.game + " · " + names,
                               invited || g.unread > 0});
    }

    plans_.clear();
    for (const auto& p : s.plans) {
        if (p.at < now) {
            continue; // already played
        }
        const auto [day, hour] = planText(p.at, now, kit_.words());
        plans_.push_back({capital(day), hour, p.game, kit_.text("plan_with", {{"name", p.withName}}), kit_.artOf(p.game)});
    }
    news_.clear();
    for (const auto& a : s.activity) {
        if (news_.size() == kNewsShown) {
            break;
        }
        const auto round = kit_.roundOf(a.who, a.name, true);
        news_.push_back({round.ini, round.tone, round.photo, firstName(a.name),
                         kit_.newsText(a.kind, a.game, a.badge, a.time),
                         capital(agoText(a.at, now, kit_.words()))});
    }
}

FriendVM FriendsViewModel::row(const Friend& f, TimePoint now) const {
    FriendVM vm;
    vm.id = f.id;
    vm.name = f.name;
    const auto round = kit_.roundOf(f.id, f.name, f.online);
    vm.ini = round.ini;
    vm.tone = round.tone;
    vm.photo = round.photo;
    vm.online = f.online;
    vm.live = f.online && !f.playing.empty();
    vm.unread = f.unread;
    vm.invited = std::ranges::any_of(f.messages, waitingInvite);
    vm.group = vm.live ? "playing" : vm.unread > 0 || vm.invited ? "news" : vm.online ? "online" : "offline";
    if (vm.live) {
        vm.status = kit_.text("plays", {{"game", f.playing}});
        vm.line = f.playing + " · " + kit_.text("since", {{"time", elapsedText(std::chrono::duration_cast<std::chrono::seconds>(now - f.since), kit_.words())}});
        vm.joinable = kit_.myGame(f.playing).has_value() && canPlayTogether(f, f.playing, kit_.myMode(f.playing));
        // Behind the row: the game being played.
        const auto mine = kit_.myGame(f.playing);
        vm.art = kit_.artOf(f.playing);
        vm.back = friendRowDecorator(colorsFor(mine ? mine->id : f.playing, mine && tintOf_ ? tintOf_(mine->id) : std::nullopt),
                                     mine ? kit_.softCoverOf(mine->id) : std::string());
    } else if (f.online) {
        vm.status = vm.line = kit_.text("online");
    } else {
        const std::string ago = f.lastSeen != TimePoint{} ? " · " + agoText(f.lastSeen, now, kit_.words()) : std::string();
        vm.status = kit_.text("offline") + ago + (f.lastGame.empty() ? std::string() : " · " + f.lastGame);
        // A small card has little room: the last game says enough, else that they are offline.
        vm.line = (f.lastGame.empty() ? kit_.text("offline") : f.lastGame) + ago;
    }
    const auto invitation = std::find_if(f.messages.rbegin(), f.messages.rend(), waitingInvite);
    if (invitation != f.messages.rend()) {
        vm.line = kit_.text("row_invites", {{"game", invitation->inviteGame}});
    }
    return vm;
}

// ---------- The panel of one friend ----------

void FriendsViewModel::refreshPanel(TimePoint now) {
    const Friend* f = find(openId_);
    if (f == nullptr) {
        return; // closed: what it showed stays while it goes away
    }
    current_ = row(*f, now);
    first_ = firstName(f->name);
    joinLabel_ = kit_.text("join_on", {{"game", f->playing}});
    placeholder_ = kit_.text("write_to", {{"name", first_}});

    stores_.clear();
    for (const auto& s : f->stores) {
        stores_.push_back({s.store, s.name});
    }
    common_.clear();
    theirGames_.clear();
    std::set<std::string> inBoth; // their keys: a library is long
    for (const auto& g : f->games) {
        if (!kit_.myGame(g.name)) {
            theirGames_.push_back(g.name);
            continue;
        }
        inBoth.insert(gameKey(g.name));
        const bool together = canPlayTogether(*f, g.name, kit_.myMode(g.name));
        const std::string sub = f->online && sameGame(f->playing, g.name) ? kit_.text("plays_now", {{"name", first_}})
                                                                          : kit_.text("both_installed");
        common_.push_back({g.name, together ? sub : sub + " · " + kit_.text("solo"), kit_.artOf(g.name), together});
    }
    // Played now, then the ones to play together.
    std::ranges::stable_sort(common_, {}, [&](const FriendGameVM& g) {
        return f->online && sameGame(f->playing, g.name) ? 0 : g.together ? 1 : 2;
    });
    commonShown_.assign(common_.begin(), common_.begin() + static_cast<std::ptrdiff_t>(std::min(common_.size(), kCommonShown)));
    allCommon_ = common_.size() > kCommonShown ? kit_.text("see_all") : std::string();
    // Their library is private: only the game they play is known, so nothing is said of the others.
    noCommon_ = f->gamesKnown ? kit_.text("no_common") : std::string();
    refreshLibrary(*f);
    hasFigures_ = f->figures.has_value();
    if (hasFigures_) {
        level_ = std::to_string(f->figures->level);
        hours_ = grouped(f->figures->hours, kit_.words().french) + " " + kit_.words().hour;
        badges_ = std::to_string(f->figures->badges);
    }
    commonLabel_ = kit_.text("common") + " · " + std::to_string(common_.size());

    // Any other multiplayer game of the player: the friend sees whether they have it.
    const auto inCommon = [&](const std::string& name) {
        return inBoth.contains(gameKey(name)) || !canPlayTogether(*f, name, kit_.myMode(name));
    };
    const auto games = kit_.gamesToPlay(gameSearch_, kGamesListed, inCommon);
    canSearchGame_ = games.more || !trimmed(gameSearch_).empty();
    myGames_.clear();
    for (const auto& name : games.names) {
        myGames_.push_back({name, kit_.text("on_my_pc"), kit_.artOf(name), true});
    }
    gamesNote_ = games.more ? kit_.text("game_search_more")
                 : games.names.empty() ? kit_.text(canSearchGame_ ? "game_search_none" : "no_game_to_play")
                                       : std::string();

    // Plan: the slots, for the first game in common that is not a solo one.
    const auto planned = std::ranges::find_if(friends_.state().plans, [&](const PlannedGame& p) { return p.with == f->id && p.at >= now; });
    const bool hasPlan = planned != friends_.state().plans.end();
    canPlan_ = hasPlan || std::ranges::any_of(common_, &FriendGameVM::together);
    slotTimes_ = planSlots(now);
    slots_.clear();
    for (const auto at : slotTimes_) {
        const auto [day, hour] = planText(at, now, kit_.words());
        slots_.push_back({capital(day) + " " + hour, hasPlan && planned->at == at});
    }
    planned_.clear();
    if (hasPlan) {
        const auto [day, hour] = planText(planned->at, now, kit_.words());
        planned_ = kit_.text("planned", {{"when", day + " " + hour}, {"game", planned->game}});
    }

    // Time on the same game: the player's (every session) and the friend's.
    const std::string game = mainGame(*f);
    const auto mine = kit_.myGame(game);
    hasCompare_ = mine.has_value();
    if (hasCompare_) {
        std::chrono::seconds mySeconds{0};
        for (const auto& session : storage_.sessionsFor(mine->id)) {
            mySeconds += session.duration();
        }
        const auto theirs = std::ranges::find_if(f->games, [&](const FriendGame& g) { return sameGame(g.name, game); });
        hasCompare_ = theirs != f->games.end() && theirs->playtime.count() > 0; // not told: nothing to compare
        const std::chrono::seconds theirSeconds = theirs != f->games.end() ? theirs->playtime : std::chrono::seconds{0};
        const double most = static_cast<double>(std::max<long long>({mySeconds.count(), theirSeconds.count(), 1}));
        const auto width = [most](std::chrono::seconds s) { return std::format("{:.0f}%", 100.0 * static_cast<double>(s.count()) / most); };
        timeLabel_ = kit_.text("time_on") + " " + upperTag(game);
        myHours_ = formatHours(mySeconds) + " " + kit_.words().hour;
        theirHours_ = formatHours(theirSeconds) + " " + kit_.words().hour;
        myWidth_ = width(mySeconds);
        theirWidth_ = width(theirSeconds);
    }

    lines_.clear();
    const FriendMessage* before = nullptr;
    for (const auto& m : f->messages) {
        if (before == nullptr || chatTimeShown(before->at, m.at)) {
            FriendLineVM time;
            time.kind = "time";
            time.text = chatTimeText(m.at, now, kit_.words());
            lines_.push_back(std::move(time));
        }
        before = &m;
        FriendLineVM line;
        line.kind = m.inviteGame.empty() ? "text" : "invite";
        line.mine = m.mine;
        line.id = static_cast<int>(m.id);
        line.text = m.text;
        if (!m.inviteGame.empty()) {
            using Answer = FriendMessage::Answer;
            line.text = kit_.text(m.mine ? "you_invited" : "invites_you", {{"name", first_}});
            line.game = m.inviteGame;
            line.art = kit_.artOf(m.inviteGame);
            line.waiting = waitingInvite(m);
            line.missing = line.waiting && !kit_.myGame(m.inviteGame);
            line.result = kit_.text(m.answer == Answer::Accepted ? (m.mine ? "invite_accepted" : "you_joined")
                               : m.answer == Answer::Declined ? "invite_declined"
                                                              : "invite_waiting", {{"name", first_}});
        }
        lines_.push_back(std::move(line));
    }
}

// The Library tab: at most `libraryMax_` rows of each kind, whatever the size of the library.
void FriendsViewModel::refreshLibrary(const Friend& f) {
    libraryMax_ = std::max(libraryMax_, kLibraryFirst);
    libraryCommon_.clear();
    libraryOthers_.clear();
    libraryMore_.clear();
    libraryNote_.clear();
    canSearchLibrary_ = f.gamesKnown && f.games.size() > kLibrarySearchFrom;
    if (!f.gamesKnown) {
        libraryNote_ = kit_.text(f.library.empty() ? "library_private"
                                 : friends_.state().link == FriendsLink::Offline ? "library_offline" : "library_loading", {{"name", first_}});
        return;
    }
    const std::string_view typed = canSearchLibrary_ ? std::string_view(librarySearch_) : std::string_view();
    std::vector<std::string> names;
    for (const auto& g : common_) {
        names.push_back(g.name);
    }
    const FoundFriends both = findFriends(names, typed, libraryMax_);
    for (const std::size_t i : both.shown) {
        libraryCommon_.push_back(common_[i]);
    }
    const FoundFriends others = findFriends(theirGames_, typed, libraryMax_);
    for (const std::size_t i : others.shown) {
        libraryOthers_.push_back({theirGames_[i], {}, kit_.artOf(theirGames_[i]), false});
    }
    libraryCommonLabel_ = kit_.text("common") + " · " + std::to_string(both.shown.size() + both.more);
    libraryOthersLabel_ = kit_.text("library_others") + " · " + std::to_string(others.shown.size() + others.more);
    if (const std::size_t more = both.more + others.more; more > 0) {
        libraryMore_ = kit_.text("library_more", {{"n", std::to_string(more)}});
    }
    if (f.games.empty()) {
        libraryNote_ = kit_.text("library_empty", {{"name", first_}});
    } else if (libraryCommon_.empty() && libraryOthers_.empty()) {
        libraryNote_ = kit_.text("library_none");
    }
}

void FriendsViewModel::open(const FriendId& id, const Rml::String& tab) {
    if (find(id) == nullptr) {
        return;
    }
    openId_ = id;
    menu_.clear();
    draft_.clear();
    gameSearch_.clear();
    librarySearch_.clear();
    libraryMax_ = kLibraryFirst;
    if (showPanel_) {
        showPanel_(true);
    }
    openTab(tab == "messages" || tab == "library" ? tab : Rml::String("profile"));
}

void FriendsViewModel::openFrom(const std::string& source, bool chat) {
    if (find(source) != nullptr) {
        groups_.close();
        open(source, chat ? "messages" : "profile");
    } else {
        closePanel();
        groups_.open(source); // it opens its chat by itself when there is something to read
    }
}

void FriendsViewModel::answerInviteOf(const std::string& source, bool accept) {
    const Friend* f = find(source);
    if (f == nullptr) {
        groups_.answerNewest(source, accept);
        return;
    }
    const auto newest = std::find_if(f->messages.rbegin(), f->messages.rend(), [](const FriendMessage& m) { return waitingInvite(m); });
    if (newest != f->messages.rend()) {
        answer(source, newest->id, accept);
    }
}

void FriendsViewModel::setLooking(std::function<bool()> looking) {
    looking_ = looking;
    groups_.setLooking(std::move(looking));
}

void FriendsViewModel::openTab(const Rml::String& tab) {
    tab_ = tab;
    menu_.clear();
    refresh(); // also marks the messages as read
    if (tab_ == "messages" && view_ != nullptr) {
        view_->showLastMessage(true);
    }
}

void FriendsViewModel::closePanel() {
    if (openId_.empty()) {
        return;
    }
    openId_.clear();
    draft_.clear();
    if (showPanel_) {
        showPanel_(false);
    }
}

// ---------- What the player does ----------

void FriendsViewModel::ask() {
    const std::string name = trimmed(newName_);
    if (name.empty()) {
        return;
    }
    if (const std::string code = inviteCodeIn(name); !code.empty()) { // an invitation link, pasted here
        setAdding(false);
        openInvitation(code);
        return;
    }
    if (letterCount(name) > kMaxName) {
        toast(kit_.text("name_too_long"));
        return;
    }
    const FriendsState& s = friends_.state();
    const auto same = [&name](const auto& other) { return upperTag(other.name) == upperTag(name); };
    if (const auto known = std::ranges::find_if(s.friends, same); known != s.friends.end()) {
        toast(kit_.text("already_friend", {{"name", known->name}})); // written as the friend writes it
        return;
    }
    if (std::ranges::any_of(s.sent, same)) {
        toast(kit_.text("already_asked", {{"name", name}}));
        return;
    }
    setAdding(false);
    // This player has already asked: the answer is simply yes.
    if (const auto request = std::ranges::find_if(s.requests, same); request != s.requests.end()) {
        const std::string done = kit_.text("accepted", {{"name", request->name}});
        friends_.accept(FriendId(request->id));
        toast(done);
        return;
    }
    friends_.ask(name); // its answer comes through onTold
}

void FriendsViewModel::chooseName() {
    std::string name = trimmed(wantedName_);
    std::ranges::transform(name, name.begin(), [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + ('a' - 'A')) : c; });
    if (!validPlayerName(name)) {
        toast(kit_.text("name_bad"));
        return;
    }
    friends_.chooseName(name, wantedSharing_);
}

void FriendsViewModel::sendDraft() {
    const std::string message = trimmed(draft_);
    if (message.empty() || !panelOpen()) {
        return;
    }
    if (letterCount(message) > kMessageMax) {
        toast(kit_.text("message_too_long"));
        return;
    }
    draft_.clear();
    friends_.send(openId_, message);
    if (view_ != nullptr) {
        view_->showLastMessage(true);
    }
}

void FriendsViewModel::join(const FriendId& id) {
    const Friend* f = find(id);
    if (f == nullptr || f->playing.empty() || !canPlayTogether(*f, f->playing, kit_.myMode(f->playing))) {
        return;
    }
    const std::string game = f->playing;
    // Joining also says yes to the invitation to this game, if there is one.
    std::vector<std::int64_t> waiting;
    for (const auto& m : f->messages) {
        if (waitingInvite(m) && sameGame(m.inviteGame, game)) {
            waiting.push_back(m.id);
        }
    }
    for (const auto message : waiting) {
        friends_.answerInvite(id, message, true);
    }
    playGame(game);
}

void FriendsViewModel::answer(const FriendId& id, std::int64_t message, bool accept) {
    const Friend* f = find(id);
    if (f == nullptr) {
        return;
    }
    const auto it = std::ranges::find(f->messages, message, &FriendMessage::id);
    if (it == f->messages.end() || !waitingInvite(*it)) {
        return;
    }
    const std::string game = it->inviteGame;
    if (accept && !kit_.myGame(game)) {
        toast(kit_.text("not_installed", {{"game", game}})); // the invitation keeps waiting
        return;
    }
    friends_.answerInvite(id, message, accept);
    if (accept) {
        playGame(game);
    }
}

void FriendsViewModel::invite(const FriendGameVM& game) {
    if (!panelOpen()) {
        return;
    }
    if (!game.together) {
        toast(kit_.text("solo_toast", {{"game", game.name}}));
        return;
    }
    const Friend* f = find(openId_);
    if (f != nullptr && std::ranges::any_of(f->messages, [&](const FriendMessage& m) {
            return m.mine && m.answer == FriendMessage::Answer::Waiting && sameGame(m.inviteGame, game.name);
        })) {
        toast(kit_.text("already_invited", {{"name", first_}, {"game", game.name}}));
        return;
    }
    friends_.invite(openId_, game.name);
    toast(kit_.text("invite_sent", {{"name", first_}, {"game", game.name}}));
}

void FriendsViewModel::planWith(int slot) {
    const Friend* f = find(openId_);
    if (f == nullptr || slot < 0 || slot >= static_cast<int>(slotTimes_.size()) || slots_[static_cast<std::size_t>(slot)].active) {
        return;
    }
    const TimePoint at = slotTimes_[static_cast<std::size_t>(slot)];
    if (at <= Clock::now()) {
        refresh(); // the panel stayed open past that hour
        return;
    }
    // The game already planned with this friend keeps its place; else the first one in common.
    std::string game;
    for (const auto& p : friends_.state().plans) {
        if (p.with == openId_) {
            game = p.game;
        }
    }
    if (game.empty()) {
        const std::string main = mainGame(*f);
        const auto together = std::ranges::find_if(common_, &FriendGameVM::together);
        game = canPlayTogether(*f, main, kit_.myMode(main)) ? main : together != common_.end() ? std::string(together->name) : std::string();
    }
    if (game.empty()) {
        return;
    }
    const auto [day, hour] = planText(at, Clock::now(), kit_.words());
    const std::string when = day + " " + hour;
    const FriendId id = openId_;
    friends_.plan(id, game, at);
    friends_.send(id, kit_.text("plan_message", {{"when", when}, {"game", game}}));
    toast(kit_.text("plan_sent", {{"name", first_}, {"when", when}}));
}

void FriendsViewModel::playGame(const std::string& name) {
    const auto game = kit_.myGame(name);
    if (!game) {
        toast(kit_.text("not_installed", {{"game", name}}));
        return;
    }
    closePanel();
    groups_.close();
    if (const std::string said = play_ ? play_(game->id) : std::string(); !said.empty()) {
        toast(said);
    }
}

void FriendsViewModel::toast(const Rml::String& message) {
    toast_ = message;
    model_.DirtyVariable("toast");
    const int ticket = ++toastTicket_;
    if (later_) {
        later_(kToastSeconds, [this, ticket] {
            if (ticket == toastTicket_) {
                toast_.clear();
                model_.DirtyVariable("toast");
            }
        });
    }
}

void FriendsViewModel::moveCard(const std::string& id, const std::string& over) {
    std::vector<std::string> ids;
    for (const auto& f : all_) {
        ids.push_back(f.id);
    }
    const std::vector<std::string> moved = movedTo(ids, id, over);
    if (moved == ids) {
        return;
    }
    std::vector<std::string> everyone = moved;
    std::ranges::copy(savedOrder(), std::back_inserter(everyone));
    std::string saved;
    for (const auto& one : orderedIds(everyone, moved)) { // each of them once
        saved += one + '\n';
    }
    storage_.setSetting("friends.order.all", saved);
    refresh();
}

void FriendsViewModel::setCardWidth(float all) {
    const auto width = [](float dp) { return dp > 0 ? std::format("{:.0f}dp", dp) : std::string("100%"); };
    if (allWidth_ != width(all)) {
        allWidth_ = width(all);
        model_.DirtyVariable("all_width");
    }
}

// ---------- Small helpers ----------

const Friend* FriendsViewModel::find(const FriendId& id) const {
    const auto& all = friends_.state().friends;
    const auto it = std::ranges::find(all, id, &Friend::id);
    return id.empty() || it == all.end() ? nullptr : &*it;
}

std::string FriendsViewModel::mainGame(const Friend& f) const {
    if (f.online && kit_.myGame(f.playing)) {
        return f.playing;
    }
    const auto it = std::ranges::find_if(f.games, [this](const FriendGame& g) { return kit_.myGame(g.name).has_value(); });
    return it == f.games.end() ? std::string() : it->name;
}

std::vector<std::string> FriendsViewModel::savedOrder() const {
    std::vector<std::string> ids;
    std::istringstream saved(storage_.setting("friends.order.all").value_or(""));
    for (std::string id; std::getline(saved, id);) {
        if (!id.empty()) {
            ids.push_back(id);
        }
    }
    return ids;
}

} // namespace hurbex
