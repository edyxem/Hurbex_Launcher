#include "hurbex/ui/GroupsViewModel.h"

#include "hurbex/core/FriendsRules.h"
#include "hurbex/ui/Format.h"

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/Event.h>
#include <RmlUi/Core/Input.h>

#include <algorithm>
#include <map>
#include <utility>

namespace hurbex {
namespace {

template <typename VM> void setRound(VM& p, FriendsKit::Round round) {
    p.ini = std::move(round.ini);
    p.tone = std::move(round.tone);
    p.photo = std::move(round.photo);
}

constexpr std::size_t kFriendsListed = 20; // friends drawn at once: the search finds the others
constexpr std::size_t kCommonListed = 8;   // games in common: the ones most members have
constexpr std::size_t kGamesListed = 5;    // the same for the games to invite to
constexpr std::size_t kSearchFrom = 6;     // a search box to add somebody, from 7 friends

constexpr float kToastSeconds = 2.6F;

std::string firstNames(const std::vector<std::string>& names) {
    std::string all;
    for (const auto& name : names) {
        all += (all.empty() ? "" : ", ") + firstName(name);
    }
    return all;
}

bool waitingInvite(const GroupMessage& m) {
    return !m.from.empty() && !m.inviteGame.empty() && m.answer == GroupMessage::Answer::Waiting;
}

Rml::String argument(const Rml::VariantList& args) { return args.empty() ? Rml::String() : args[0].Get<Rml::String>(); }
int number(const Rml::VariantList& args) { return args.empty() ? -1 : args[0].Get<int>(-1); }

} // namespace

GroupsViewModel::GroupsViewModel(IFriends& friends, FriendsKit& kit) : friends_(friends), kit_(kit) {}

bool GroupsViewModel::bind(Rml::Context& context) {
    Rml::DataModelConstructor ctor = context.CreateDataModel("groups");
    if (!ctor) {
        return false;
    }
    if (auto s = ctor.RegisterStruct<GroupPersonVM>()) {
        s.RegisterMember("id", &GroupPersonVM::id);
        s.RegisterMember("name", &GroupPersonVM::name);
        s.RegisterMember("ini", &GroupPersonVM::ini);
        s.RegisterMember("tone", &GroupPersonVM::tone);
        s.RegisterMember("photo", &GroupPersonVM::photo);
        s.RegisterMember("sub", &GroupPersonVM::sub);
        s.RegisterMember("art", &GroupPersonVM::art);
        s.RegisterMember("online", &GroupPersonVM::online);
        s.RegisterMember("on", &GroupPersonVM::on);
        s.RegisterMember("block", &GroupPersonVM::block);
    }
    if (auto s = ctor.RegisterStruct<GroupGameVM>()) {
        s.RegisterMember("name", &GroupGameVM::name);
        s.RegisterMember("sub", &GroupGameVM::sub);
        s.RegisterMember("art", &GroupGameVM::art);
        s.RegisterMember("together", &GroupGameVM::together);
    }
    if (auto s = ctor.RegisterStruct<GroupSlotVM>()) {
        s.RegisterMember("label", &GroupSlotVM::label);
        s.RegisterMember("active", &GroupSlotVM::active);
    }
    if (auto s = ctor.RegisterStruct<GroupLineVM>()) {
        s.RegisterMember("kind", &GroupLineVM::kind);
        s.RegisterMember("who", &GroupLineVM::who);
        s.RegisterMember("ini", &GroupLineVM::ini);
        s.RegisterMember("tone", &GroupLineVM::tone);
        s.RegisterMember("photo", &GroupLineVM::photo);
        s.RegisterMember("text", &GroupLineVM::text);
        s.RegisterMember("game", &GroupLineVM::game);
        s.RegisterMember("art", &GroupLineVM::art);
        s.RegisterMember("result", &GroupLineVM::result);
        s.RegisterMember("mine", &GroupLineVM::mine);
        s.RegisterMember("waiting", &GroupLineVM::waiting);
        s.RegisterMember("missing", &GroupLineVM::missing);
        s.RegisterMember("id", &GroupLineVM::id);
    }
    ctor.RegisterArray<std::vector<GroupPersonVM>>();
    ctor.RegisterArray<std::vector<GroupGameVM>>();
    ctor.RegisterArray<std::vector<GroupSlotVM>>();
    ctor.RegisterArray<std::vector<GroupLineVM>>();

    namePlaceholder_ = kit_.text("group_name_placeholder");
    ctor.Bind("creating", &creating_);
    ctor.Bind("leaving", &leaving_);
    ctor.Bind("can_plan", &canPlan_);
    ctor.Bind("can_add", &canAdd_);
    ctor.Bind("unread", &unread_);
    ctor.Bind("tab", &tab_);
    ctor.Bind("title", &title_);
    ctor.Bind("ini", &ini_);
    ctor.Bind("tone", &tone_);
    ctor.Bind("sub", &sub_);
    ctor.Bind("planned", &planned_);
    ctor.Bind("draft", &draft_);
    ctor.Bind("placeholder", &placeholder_);
    ctor.Bind("toast", &toast_);
    ctor.Bind("members_label", &membersLabel_);
    ctor.Bind("games_label", &gamesLabel_);
    ctor.Bind("no_common", &noCommon_);
    ctor.Bind("members", &members_);
    ctor.Bind("others", &others_);
    ctor.Bind("games", &games_);
    ctor.Bind("my_games", &myGames_);
    ctor.Bind("game_search", &gameSearch_);
    gameSearchPlaceholder_ = kit_.text("game_search");
    ctor.Bind("game_search_placeholder", &gameSearchPlaceholder_);
    ctor.Bind("games_note", &gamesNote_);
    ctor.Bind("can_search_game", &canSearchGame_);
    ctor.Bind("slots", &slots_);
    ctor.Bind("lines", &lines_);
    ctor.Bind("new_name", &newName_);
    ctor.Bind("name_placeholder", &namePlaceholder_);
    ctor.Bind("picks", &picks_);
    ctor.Bind("chosen", &chosenChips_);
    ctor.Bind("who_label", &whoLabel_);
    searchPlaceholder_ = kit_.text("group_search");
    ctor.Bind("search", &search_);
    ctor.Bind("search_placeholder", &searchPlaceholder_);
    ctor.Bind("search_note", &searchNote_);
    ctor.Bind("can_search", &canSearch_);
    ctor.Bind("game_picks", &gamePicks_);

    const auto on = [&ctor](const char* name, std::function<void(const Rml::VariantList&)> work) {
        ctor.BindEventCallback(name, [work = std::move(work)](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
            work(args);
        });
    };
    on("set_tab", [this](const Rml::VariantList& args) { openTab(argument(args)); });
    on("close", [this](const Rml::VariantList&) { close(); });
    on("key", [this](const Rml::VariantList& args) {
        if (number(args) == Rml::Input::KI_ESCAPE) {
            close();
        }
    });
    // Enter in a text box: a moment later, see FriendsViewModel::bind.
    on("name_typed", [this](const Rml::VariantList& args) {
        if (!args.empty() && args[0].Get<bool>() && later_) {
            later_(0.0F, [this] { create(); });
        }
    });
    on("message_typed", [this](const Rml::VariantList& args) {
        if (!args.empty() && args[0].Get<bool>() && later_) {
            later_(0.0F, [this] { sendDraft(); });
        }
    });
    on("pick", [this](const Rml::VariantList& args) {
        pick(argument(args));
    });
    on("search_typed", [this](const Rml::VariantList& args) {
        if (!args.empty() && args[0].Get<bool>() && later_) { // Enter: the first friend found
            later_(0.0F, [this] {
                if (trimmed(search_).empty()) {
                    return;
                }
                if (creating_ && !picks_.empty()) {
                    pick(picks_.front().id);
                } else if (!creating_ && !others_.empty()) {
                    addMember(others_.front().id);
                }
            });
        } else {
            refresh();
        }
    });
    on("pick_game", [this](const Rml::VariantList& args) {
        const Rml::String game = argument(args);
        newGame_ = newGame_ == game ? Rml::String() : game; // a second click takes it back
        refresh();
    });
    on("create", [this](const Rml::VariantList&) { create(); });
    on("send", [this](const Rml::VariantList&) { sendDraft(); });
    const auto onGame = [this, &on](const char* name, std::vector<GroupGameVM>& games) {
        on(name, [this, &games](const Rml::VariantList& args) {
            const int i = number(args);
            if (i >= 0 && i < static_cast<int>(games.size())) {
                invite(GroupGameVM(games[static_cast<std::size_t>(i)])); // a copy: the list changes under it
            }
        });
    };
    onGame("invite", games_);
    onGame("invite_mine", myGames_);
    on("game_typed", [this](const Rml::VariantList&) { refresh(); });
    on("answer", [this](const Rml::VariantList& args) {
        if (args.size() > 1) {
            answer(openId_, number(args), args[1].Get<bool>());
        }
    });
    on("plan", [this](const Rml::VariantList& args) { planWith(number(args)); });
    on("add", [this](const Rml::VariantList& args) {
        addMember(argument(args));
    });
    on("leave", [this](const Rml::VariantList&) { leave(); });
    on("block", [this](const Rml::VariantList& args) { blockMember(argument(args)); });

    model_ = ctor.GetModelHandle();
    return true;
}

const FriendGroup* GroupsViewModel::find(const std::string& id) const {
    const auto& all = friends_.state().groups;
    const auto it = std::ranges::find(all, id, &FriendGroup::id);
    return id.empty() || it == all.end() ? nullptr : &*it;
}

const Friend* GroupsViewModel::friendOf(const FriendId& id) const {
    const auto& all = friends_.state().friends;
    const auto it = std::ranges::find(all, id, &Friend::id);
    return it == all.end() ? nullptr : &*it;
}

void GroupsViewModel::pick(const FriendId& id) {
    if (std::erase(chosen_, id) == 0) {
        chosen_.push_back(id);
    }
    search_.clear(); // ready for the next name
    refresh();
}

void GroupsViewModel::addMember(const FriendId& id) {
    if (const Friend* f = friendOf(id); f != nullptr && current() != nullptr) {
        const std::string done = kit_.text("group_added", {{"name", firstName(f->name)}});
        search_.clear();
        friends_.addToGroup(openId_, id);
        toast(done);
    }
}

// ---------- Opening and closing ----------

void GroupsViewModel::open(const std::string& id) {
    creating_ = false;
    leaving_ = false;
    blocking_.clear();
    openId_ = id;
    draft_.clear();
    search_.clear();
    gameSearch_.clear();
    const FriendGroup* g = current();
    if (g == nullptr) {
        openId_.clear();
        return;
    }
    const bool toRead = g->unread > 0 || std::ranges::any_of(g->messages, waitingInvite);
    if (showPanel_) {
        showPanel_(true);
    }
    openTab(toRead ? "messages" : "group");
}

void GroupsViewModel::startNew() {
    openId_.clear();
    creating_ = true;
    newName_.clear();
    newGame_.clear();
    chosen_.clear();
    search_.clear();
    gameSearch_.clear();
    refresh();
    if (showPanel_) {
        showPanel_(true);
    }
    if (view_ != nullptr) {
        view_->focusGroupName();
    }
}

void GroupsViewModel::answerNewest(const std::string& group, bool accept) {
    const FriendGroup* g = find(group);
    if (g == nullptr) {
        return;
    }
    const auto newest = std::find_if(g->messages.rbegin(), g->messages.rend(), [](const GroupMessage& m) { return waitingInvite(m); });
    if (newest != g->messages.rend()) {
        answer(group, newest->id, accept);
    }
}

void GroupsViewModel::close() {
    if (!panelOpen()) {
        return;
    }
    openId_.clear();
    creating_ = false;
    leaving_ = false;
    draft_.clear();
    if (showPanel_) {
        showPanel_(false);
    }
}

void GroupsViewModel::openTab(const Rml::String& tab) {
    tab_ = tab == "messages" ? "messages" : "group";
    leaving_ = false;
    blocking_.clear();
    refresh(); // also marks the messages as read
    if (tab_ == "messages" && view_ != nullptr) {
        view_->showLastGroupMessage(true);
    }
}

// ---------- What the panel shows ----------

void GroupsViewModel::refresh() {
    if (!openId_.empty() && current() == nullptr) {
        close(); // the group is gone
    }
    if (const FriendGroup* g = current(); g != nullptr && tab_ == "messages" && g->unread > 0 && (!looking_ || looking_())) {
        friends_.markGroupRead(openId_); // the player is reading them
    }
    if (creating_) {
        refreshForm();
    } else if (const FriendGroup* g = current()) {
        for (const GroupMember& m : g->members) {
            friends_.askLibrary(m.id); // refresh() comes again with their games
        }
        const auto now = Clock::now();
        refreshGroup(*g, now);
        refreshLines(*g, now);
    }
    if (model_) {
        model_.DirtyAllVariables();
    }
}

void GroupsViewModel::refreshForm() {
    const auto& friends = friends_.state().friends;
    std::vector<std::string> names;
    for (const Friend& f : friends) {
        names.push_back(f.name);
    }
    const FoundFriends found = findFriends(names, search_, kFriendsListed);
    searchNote_ = found.more > 0      ? kit_.text("group_search_more", {{"n", std::to_string(found.more)}})
                  : found.shown.empty() && !friends.empty() ? kit_.text("group_search_none")
                                                            : std::string();
    whoLabel_ = kit_.text("group_who") + (chosen_.empty() ? std::string() : " · " + std::to_string(chosen_.size()));
    chosenChips_.clear(); // always in sight, whatever is typed
    for (const auto& id : chosen_) {
        if (const Friend* f = friendOf(id)) {
            GroupPersonVM p;
            p.id = id;
            p.name = f->name;
            chosenChips_.push_back(std::move(p));
        }
    }
    picks_.clear();
    for (const std::size_t place : found.shown) {
        const Friend& f = friends[place];
        GroupPersonVM p;
        p.id = f.id;
        p.name = f.name;
        setRound(p, kit_.roundOf(f.id, f.name, f.online));
        p.on = std::ranges::find(chosen_, f.id) != chosen_.end();
        picks_.push_back(std::move(p));
    }
    // The games to choose from, never solo: the ones a chosen friend has too, then the player's.
    gamePicks_.clear();
    const auto addGamePick = [this](const std::string& name) {
        GroupPersonVM p;
        p.name = name;
        p.art = kit_.artOf(name);
        p.on = sameGame(newGame_, name);
        gamePicks_.push_back(std::move(p));
    };
    for (const Friend& f : friends_.state().friends) {
        if (std::ranges::find(chosen_, f.id) == chosen_.end()) {
            continue;
        }
        for (const FriendGame& game : f.games) {
            if (gamePicks_.size() >= kCommonListed) {
                break; // the search finds the others
            }
            const bool shown = std::ranges::any_of(gamePicks_, [&](const GroupPersonVM& p) { return sameGame(p.name, game.name); });
            if (!shown && trimmed(gameSearch_).empty() && kit_.myGame(game.name) &&
                canPlayInGroup(friends_.state(), game.name, kit_.myMode(game.name))) {
                addGamePick(game.name);
            }
        }
    }
    const auto shown = [&](const std::string& name) {
        return std::ranges::any_of(gamePicks_, [&](const GroupPersonVM& p) { return sameGame(p.name, name); });
    };
    refreshMyGames(kGamesListed, shown);
    for (const auto& g : myGames_) {
        addGamePick(g.name);
    }
    // The chosen one stays in sight whatever is searched (gone only if it left the PC).
    if (!newGame_.empty() && !shown(newGame_)) {
        if (kit_.myGame(newGame_)) {
            addGamePick(std::string(newGame_));
        } else {
            newGame_.clear();
        }
    }
}

void GroupsViewModel::refreshMyGames(std::size_t max, const std::function<bool(const std::string&)>& except) {
    const auto games = kit_.gamesToPlay(gameSearch_, max, [&](const std::string& name) {
        return except(name) || !canPlayInGroup(friends_.state(), name, kit_.myMode(name));
    });
    canSearchGame_ = games.more || !trimmed(gameSearch_).empty();
    myGames_.clear();
    for (const auto& name : games.names) {
        myGames_.push_back({name, kit_.text("on_my_pc"), kit_.artOf(name), true});
    }
    gamesNote_ = games.more ? kit_.text("game_search_more")
                 : games.names.empty() ? kit_.text(canSearchGame_ ? "game_search_none" : "no_game_to_play")
                                       : std::string();
}

void GroupsViewModel::refreshGroup(const FriendGroup& g, TimePoint now) {
    title_ = g.name;
    ini_ = friendInitials(g.name);
    tone_ = toHex(friendTone(g.name, true));
    unread_ = g.unread;
    placeholder_ = kit_.text("write_to", {{"name", g.name}});

    members_.clear();
    int live = 0;
    for (const GroupMember& m : g.members) {
        const Friend* f = friendOf(m.id);
        GroupPersonVM p;
        p.id = m.id;
        p.name = m.name;
        p.online = f != nullptr && f->online;
        setRound(p, kit_.roundOf(m.id, m.name, p.online));
        // Someone who is not a friend: only their name, never what they are doing.
        const bool blocked = isBlocked(friends_.state(), m.id);
        if (f == nullptr && !blocked) {
            p.block = kit_.text(blocking_ == m.id ? "block_sure" : "block");
        }
        p.sub = blocked               ? kit_.text("group_blocked")
                : f == nullptr        ? kit_.text("group_not_friend")
                : !f->online          ? kit_.text("offline")
                : f->playing.empty()  ? kit_.text("online")
                                      : kit_.text("plays", {{"game", f->playing}});
        live += p.online && !f->playing.empty() ? 1 : 0;
        members_.push_back(std::move(p));
    }
    membersLabel_ = kit_.text("group_members") + " · " + std::to_string(g.members.size() + 1);
    sub_ = kit_.text("group_count", {{"n", std::to_string(g.members.size() + 1)}});
    if (live > 0) {
        sub_ += " · " + kit_.text("group_live", {{"n", std::to_string(live)}});
    }
    std::vector<const Friend*> outside;
    std::vector<std::string> names;
    for (const Friend& f : friends_.state().friends) {
        if (std::ranges::find(g.members, f.id, &GroupMember::id) == g.members.end()) {
            outside.push_back(&f);
            names.push_back(f.name);
        }
    }
    canAdd_ = !outside.empty() && g.members.size() < kGroupMax;
    canSearch_ = outside.size() > kSearchFrom;
    const FoundFriends found = findFriends(names, canSearch_ ? std::string_view(search_) : std::string_view(), kFriendsListed);
    searchNote_ = found.more > 0 ? kit_.text("group_search_more", {{"n", std::to_string(found.more)}})
                  : found.shown.empty() && canAdd_ ? kit_.text("group_search_none")
                                                   : std::string();
    others_.clear();
    for (const std::size_t place : found.shown) {
        GroupPersonVM p;
        p.id = outside[place]->id;
        p.name = canSearch_ ? outside[place]->name : firstName(outside[place]->name);
        others_.push_back(std::move(p));
    }

    // The games the player shares with members; the game of the group first.
    struct Shared {
        std::string name;
        std::vector<std::string> owners;
    };
    std::vector<Shared> shared;
    std::map<std::string, std::size_t> places; // gameKey -> place in `shared`
    if (!g.game.empty() && kit_.myGame(g.game)) { // not on this PC, or hidden by the player: left out
        shared.push_back({g.game, {}});
        places.emplace(gameKey(g.game), 0);
    }
    for (const GroupMember& m : g.members) {
        const Friend* f = friendOf(m.id);
        if (f == nullptr) {
            continue;
        }
        for (const FriendGame& game : f->games) {
            if (!kit_.myGame(game.name)) {
                continue;
            }
            const auto [it, added] = places.try_emplace(gameKey(game.name), shared.size());
            if (added) {
                shared.push_back({game.name, {}});
            }
            shared[it->second].owners.push_back(f->name);
        }
    }
    const std::size_t inCommon = shared.size();
    std::stable_sort(shared.begin() + (g.game.empty() || shared.empty() || !sameGame(shared[0].name, g.game) ? 0 : 1), shared.end(),
                     [](const Shared& a, const Shared& b) { return a.owners.size() > b.owners.size(); });
    shared.resize(std::min(shared.size(), kCommonListed));
    games_.clear();
    for (const Shared& s : shared) {
        const bool together = canPlayInGroup(friends_.state(), s.name, kit_.myMode(s.name));
        std::string sub = s.owners.empty()                    ? kit_.text("group_only_you")
                          : s.owners.size() == g.members.size() ? kit_.text("group_everyone")
                                                                : kit_.text("group_owners", {{"names", firstNames(s.owners)}});
        if (!together) {
            sub += " · " + kit_.text("solo");
        }
        games_.push_back({s.name, sub, kit_.artOf(s.name), together});
    }
    const bool gamesKnown = std::ranges::any_of(friends_.state().friends, [&g](const Friend& f) {
        return f.gamesKnown && std::ranges::find(g.members, f.id, &GroupMember::id) != g.members.end();
    });
    noCommon_ = gamesKnown ? kit_.text("no_common") : std::string(); // nothing known: say nothing
    gamesLabel_ = kit_.text("common") + " · " + std::to_string(inCommon);
    refreshMyGames(kGamesListed, [&](const std::string& name) {
        return std::ranges::any_of(games_, [&](const GroupGameVM& game) { return sameGame(game.name, name); });
    });

    const auto& plans = friends_.state().plans;
    const auto plan = std::ranges::find_if(plans, [&](const PlannedGame& p) { return p.with == g.id && p.at >= now; });
    const bool hasPlan = plan != plans.end();
    canPlan_ = hasPlan || std::ranges::any_of(games_, &GroupGameVM::together);
    slotTimes_ = planSlots(now);
    slots_.clear();
    for (const auto at : slotTimes_) {
        const auto [day, hour] = planText(at, now, kit_.words());
        slots_.push_back({capital(day) + " " + hour, hasPlan && plan->at == at});
    }
    planned_.clear();
    if (hasPlan) {
        const auto [day, hour] = planText(plan->at, now, kit_.words());
        planned_ = kit_.text("group_planned", {{"when", day + " " + hour}, {"game", plan->game}});
    }
}

void GroupsViewModel::refreshLines(const FriendGroup& g, TimePoint now) {
    lines_.clear();
    const GroupMessage* before = nullptr;
    for (const GroupMessage& m : g.messages) {
        const bool time = before == nullptr || chatTimeShown(before->at, m.at);
        if (time) {
            GroupLineVM line;
            line.kind = "time";
            line.text = chatTimeText(m.at, now, kit_.words());
            lines_.push_back(std::move(line));
        }
        GroupLineVM line;
        line.kind = m.inviteGame.empty() ? "text" : "invite";
        line.mine = m.from.empty();
        line.id = static_cast<int>(m.id);
        line.text = m.text;
        if (!m.inviteGame.empty()) {
            using Answer = GroupMessage::Answer;
            line.text = line.mine ? kit_.text("group_you_invited") : kit_.text("group_invites", {{"name", firstName(m.fromName)}});
            line.game = m.inviteGame;
            line.art = kit_.artOf(m.inviteGame);
            line.waiting = waitingInvite(m);
            line.missing = line.waiting && !kit_.myGame(m.inviteGame);
            line.result = line.mine ? (m.accepted == 0 ? kit_.text("invite_waiting")
                                                       : kit_.text("group_accepted", {{"n", std::to_string(m.accepted)}, {"all", std::to_string(g.members.size())}}))
                                    : kit_.text(m.answer == Answer::Accepted ? "you_joined" : "invite_declined",
                                                {{"name", firstName(m.fromName)}});
        } else if (!line.mine && (time || before->from != m.from || !before->inviteGame.empty())) {
            line.who = firstName(m.fromName);
            setRound(line, kit_.roundOf(m.from, m.fromName, true));
        }
        lines_.push_back(std::move(line));
        before = &m;
    }
}

// ---------- What the player does ----------

void GroupsViewModel::create() {
    if (!creating_) {
        return;
    }
    const std::string name = trimmed(newName_);
    if (const std::string problem = groupProblem(friends_.state(), name, chosen_, newGame_); !problem.empty()) {
        toast(kit_.text(problem.c_str()));
        return;
    }
    std::vector<std::string> before;
    for (const auto& g : friends_.state().groups) {
        before.push_back(g.id);
    }
    friends_.createGroup(name, chosen_, newGame_);
    // Made at once: its panel opens. Made later by the server: its card will appear.
    for (const auto& g : friends_.state().groups) {
        if (std::ranges::find(before, g.id) == before.end()) {
            open(std::string(g.id));
            toast(kit_.text("group_created", {{"name", name}}));
            return;
        }
    }
    close();
}

void GroupsViewModel::sendDraft() {
    const std::string message = trimmed(draft_);
    if (message.empty() || current() == nullptr) {
        return;
    }
    if (letterCount(message) > kMessageMax) {
        toast(kit_.text("message_too_long"));
        return;
    }
    draft_.clear();
    friends_.sendToGroup(openId_, message);
    if (view_ != nullptr) {
        view_->showLastGroupMessage(true);
    }
}

void GroupsViewModel::invite(const GroupGameVM& game) {
    const FriendGroup* g = current();
    if (g == nullptr) {
        return;
    }
    if (!game.together) {
        toast(kit_.text("solo_toast", {{"game", game.name}}));
        return;
    }
    // One invitation at a time for the same game: the last word of the chat is not a new one.
    if (!g->messages.empty() && g->messages.back().from.empty() && sameGame(g->messages.back().inviteGame, game.name)) {
        toast(kit_.text("group_already_invited", {{"game", game.name}}));
        return;
    }
    friends_.inviteGroup(openId_, game.name);
    toast(kit_.text("group_invite_sent", {{"game", game.name}}));
}

void GroupsViewModel::answer(const std::string& group, std::int64_t message, bool accept) {
    const FriendGroup* g = find(group);
    if (g == nullptr) {
        return;
    }
    const auto it = std::ranges::find(g->messages, message, &GroupMessage::id);
    if (it == g->messages.end() || !waitingInvite(*it)) {
        return;
    }
    const std::string game = it->inviteGame;
    if (accept && !kit_.myGame(game)) {
        toast(kit_.text("not_installed", {{"game", game}})); // the invitation keeps waiting
        return;
    }
    friends_.answerGroupInvite(group, message, accept);
    if (accept && play_) {
        play_(game);
    }
}

void GroupsViewModel::planWith(int slot) {
    const FriendGroup* g = current();
    if (g == nullptr || slot < 0 || slot >= static_cast<int>(slotTimes_.size()) || slots_[static_cast<std::size_t>(slot)].active) {
        return;
    }
    const TimePoint at = slotTimes_[static_cast<std::size_t>(slot)];
    if (at <= Clock::now()) {
        refresh(); // the panel stayed open past that hour
        return;
    }
    // The game already planned keeps its place; else the first one to play together (the game of
    // the group comes first in the list).
    std::string game;
    for (const auto& p : friends_.state().plans) {
        if (p.with == openId_) {
            game = p.game;
        }
    }
    if (game.empty()) {
        const auto together = std::ranges::find_if(games_, &GroupGameVM::together);
        game = together != games_.end() ? std::string(together->name) : std::string();
    }
    if (game.empty()) {
        return;
    }
    const auto [day, hour] = planText(at, Clock::now(), kit_.words());
    const std::string when = day + " " + hour;
    const std::string id = openId_, name = g->name;
    friends_.planWithGroup(id, game, at);
    friends_.sendToGroup(id, kit_.text("plan_message", {{"when", when}, {"game", game}}));
    toast(kit_.text("plan_sent", {{"name", name}, {"when", when}}));
}

void GroupsViewModel::leave() {
    const FriendGroup* g = current();
    if (g == nullptr) {
        return;
    }
    if (!leaving_) {
        leaving_ = true; // the button now asks "Leave for good?"
        model_.DirtyVariable("leaving");
        return;
    }
    const std::string id = openId_, done = kit_.text("group_left", {{"name", g->name}});
    close();
    friends_.leaveGroup(id);
    if (say_) {
        say_(done);
    }
}

void GroupsViewModel::blockMember(const FriendId& id) {
    if (blocking_ != id) {
        blocking_ = id;
    } else {
        blocking_.clear();
        friends_.block(id);
    }
    refresh();
}

void GroupsViewModel::toast(const std::string& message) {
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

} // namespace hurbex
