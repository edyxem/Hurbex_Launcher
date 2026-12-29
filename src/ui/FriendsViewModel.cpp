#include "hurbex/ui/FriendsViewModel.h"

#include "hurbex/core/FriendsRules.h"
#include "hurbex/ui/Format.h"

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/Event.h>
#include <RmlUi/Core/Input.h>

#include <algorithm>
#include <format>
#include <iterator>
#include <sstream>

namespace hurbex {
namespace {

constexpr std::size_t kNewsShown = 6;       // as in the mockup
constexpr std::size_t kMaxName = 20;        // a Hurbex name (supabase: profiles.username)
constexpr std::size_t kMaxMessage = 2000;   // supabase: messages.body
constexpr float kToastSeconds = 2.6F;

std::string trimmed(const std::string& text) {
    const auto from = text.find_first_not_of(" \t\r\n");
    return from == std::string::npos ? std::string() : text.substr(from, text.find_last_not_of(" \t\r\n") - from + 1);
}

Rml::String argument(const Rml::VariantList& args, std::size_t i = 0) {
    return i < args.size() ? args[i].Get<Rml::String>() : Rml::String();
}

std::string plural(std::size_t count, const char* one, const char* many) { return count == 1 ? one : many; }

bool waitingInvite(const FriendMessage& m) {
    return !m.mine && !m.inviteGame.empty() && m.answer == FriendMessage::Answer::Waiting;
}

} // namespace

FriendsViewModel::FriendsViewModel(IFriends& friends, LibraryService& library, IStorage& storage, const Translator& tr)
    : friends_(friends), library_(library), storage_(storage), tr_(tr) {
    words_.french = isFrench(tr_.tr("app.locale"));
    words_.hour = tr_.tr("units.hour");
    words_.minute = tr_.tr("units.minute");
    words_.now = tr_.tr("friends.now");
    words_.today = tr_.tr("friends.today");
    words_.tonight = tr_.tr("friends.tonight");
    words_.tomorrow = tr_.tr("friends.tomorrow");
    words_.yesterday = tr_.tr("friends.yesterday");
    words_.minutesAgo = tr_.tr("friends.minutes_ago");
    words_.hoursAgo = tr_.tr("friends.hours_ago");
    words_.daysAgo = tr_.tr("friends.days_ago");
    for (std::size_t i = 0; i < words_.weekdays.size(); ++i) {
        words_.weekdays[i] = tr_.tr("stats.weekday_" + std::to_string(i));
    }
    for (std::size_t i = 0; i < words_.months.size(); ++i) {
        words_.months[i] = tr_.tr("friends.month_" + std::to_string(i + 1));
    }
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
        s.RegisterMember("status", &FriendVM::status);
        s.RegisterMember("playing", &FriendVM::playing);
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
        s.RegisterMember("id", &FriendLineVM::id);
    }
    ctor.RegisterArray<std::vector<FriendVM>>();
    ctor.RegisterArray<std::vector<FriendCardVM>>();
    ctor.RegisterArray<std::vector<FriendPlanVM>>();
    ctor.RegisterArray<std::vector<FriendNewsVM>>();
    ctor.RegisterArray<std::vector<FriendStoreVM>>();
    ctor.RegisterArray<std::vector<FriendGameVM>>();
    ctor.RegisterArray<std::vector<FriendSlotVM>>();
    ctor.RegisterArray<std::vector<FriendLineVM>>();

    ctor.Bind("subtitle", &subtitle_);
    ctor.Bind("live_label", &liveLabel_);
    ctor.Bind("all_label", &allLabel_);
    ctor.Bind("suggested_label", &suggestedLabel_);
    ctor.Bind("live_width", &liveWidth_);
    ctor.Bind("all_width", &allWidth_);
    ctor.Bind("toast", &toast_);
    ctor.Bind("new_name", &newName_);
    namePlaceholder_ = text("name_placeholder");
    ctor.Bind("name_placeholder", &namePlaceholder_);
    ctor.Bind("adding", &adding_);
    ctor.Bind("live", &live_);
    ctor.Bind("all", &all_);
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
    ctor.Bind("time_label", &timeLabel_);
    ctor.Bind("planned", &planned_);
    ctor.Bind("placeholder", &placeholder_);
    ctor.Bind("my_hours", &myHours_);
    ctor.Bind("their_hours", &theirHours_);
    ctor.Bind("my_width", &myWidth_);
    ctor.Bind("their_width", &theirWidth_);
    ctor.Bind("stores", &stores_);
    ctor.Bind("common", &common_);
    ctor.Bind("slots", &slots_);
    ctor.Bind("lines", &lines_);
    ctor.Bind("has_compare", &hasCompare_);
    ctor.Bind("can_plan", &canPlan_);

    const auto on = [&ctor](const char* name, std::function<void(const Rml::VariantList&)> work) {
        ctor.BindEventCallback(name, [work = std::move(work)](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
            work(args);
        });
    };
    on("toggle_add", [this](const Rml::VariantList&) {
        adding_ = !adding_;
        newName_.clear();
        model_.DirtyVariable("adding");
        model_.DirtyVariable("new_name");
        if (adding_ && view_ != nullptr) {
            view_->focusNewName();
        }
    });
    on("ask", [this](const Rml::VariantList&) { ask(); });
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
    on("send", [this](const Rml::VariantList&) { sendDraft(); });
    on("accept", [this](const Rml::VariantList& args) {
        const FriendId id = argument(args);
        for (const auto& r : friends_.state().requests) {
            if (r.id == id) {
                const std::string done = text("accepted", {{"name", r.name}});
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
                const std::string done = text(s.onHurbex ? "asked_toast" : "invited_toast", {{"name", s.name}});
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
            closePanel();
        }
    });
    on("join", [this](const Rml::VariantList& args) { join(argument(args)); });
    on("answer", [this](const Rml::VariantList& args) {
        if (args.size() > 1) {
            answer(args[0].Get<int>(0), args[1].Get<bool>());
        }
    });
    on("invite", [this](const Rml::VariantList& args) { invite(args.empty() ? -1 : args[0].Get<int>(-1)); });
    on("plan", [this](const Rml::VariantList& args) { planWith(args.empty() ? -1 : args[0].Get<int>(-1)); });

    model_ = ctor.GetModelHandle();
    friends_.setOnChanged([this] { refresh(); });
    refresh();
    return true;
}

// ---------- What the page shows ----------

void FriendsViewModel::show() {
    shown_ = true;
    refresh();
    everyMinute(++minuteTicket_);
}

void FriendsViewModel::hide() {
    shown_ = false;
    ++minuteTicket_;
    adding_ = false;
    newName_.clear();
    closePanel();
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
    myGames_ = library_.games({.allPlatforms = true}); // the hidden ones stay out
    if (panelOpen() && find(openId_) == nullptr) {
        closePanel(); // this friend is gone
    }
    if (panelOpen() && tab_ == "messages") {
        if (const Friend* f = find(openId_); f != nullptr && f->unread > 0) {
            friends_.markRead(openId_); // the player is reading them
        }
    }
    refreshPage(now);
    refreshPanel(now);
    if (model_) {
        model_.DirtyAllVariables();
    }
}

void FriendsViewModel::refreshPage(TimePoint now) {
    const FriendsState& s = friends_.state();
    std::vector<std::string> liveIds, allIds;
    for (const Friend& f : s.friends) {
        allIds.push_back(f.id);
        if (f.online && !f.playing.empty()) {
            liveIds.push_back(f.id);
        }
    }
    const auto rows = [&](const char* list, const std::vector<std::string>& ids) {
        std::vector<FriendVM> result;
        for (const auto& id : orderedIds(ids, savedOrder(list))) {
            result.push_back(row(*find(id), now));
        }
        return result;
    };
    live_ = rows("live", liveIds);
    all_ = rows("all", allIds);

    const auto count = [](std::size_t n) { return std::to_string(n); };
    subtitle_ = text(plural(all_.size(), "subtitle_one", "subtitle").c_str(), {{"live", count(live_.size())}, {"n", count(all_.size())}});
    if (!s.requests.empty()) {
        subtitle_ += " · " + text(plural(s.requests.size(), "requests_one", "requests_many").c_str(), {{"n", count(s.requests.size())}});
    }
    liveLabel_ = text("live") + " · " + count(live_.size());
    allLabel_ = text("all") + " · " + count(all_.size());
    suggestedLabel_ = text("suggested") + " · " + count(s.suggestions.size());

    const auto card = [](const std::string& id, const std::string& name, std::string sub) {
        return FriendCardVM{id, name, friendInitials(name), toHex(friendTone(name, false)), std::move(sub), {}, false};
    };
    requests_.clear();
    for (const auto& r : s.requests) {
        requests_.push_back(card(r.id, r.name,
                                 !r.playing.empty()      ? text("plays", {{"game", r.playing}})
                                 : r.mutualFriends == 0 ? text("wants_to_be_friend")
                                                        : text(plural(static_cast<std::size_t>(r.mutualFriends), "mutual_one", "mutual_many").c_str(),
                                                               {{"n", std::to_string(r.mutualFriends)}})));
    }
    sent_.clear();
    for (const auto& r : s.sent) {
        sent_.push_back(card(r.id, r.name, text("sent")));
    }
    suggested_.clear();
    for (const auto& f : s.suggestions) {
        FriendCardVM c = card(f.id, f.name, text(f.onHurbex ? "on_hurbex" : "not_on_hurbex"));
        c.done = f.asked;
        c.label = text(f.asked ? (f.onHurbex ? "asked" : "invited") : (f.onHurbex ? "add" : "invite_hurbex"));
        suggested_.push_back(std::move(c));
    }

    plans_.clear();
    for (const auto& p : s.plans) {
        if (p.at < now) {
            continue; // already played
        }
        const auto [day, hour] = planText(p.at, now, words_);
        plans_.push_back({capital(day), hour, p.game, text("plan_with", {{"name", p.withName}}), artOf(p.game)});
    }
    news_.clear();
    for (const auto& a : s.activity) {
        if (news_.size() == kNewsShown) {
            break;
        }
        using Kind = FriendActivity::Kind;
        const std::string what = a.kind == Kind::Milestone  ? a.detail
                                 : a.kind == Kind::Finished ? text("news_finished")
                                 : a.kind == Kind::Record   ? text("news_record")
                                                            : text("news_started");
        news_.push_back({friendInitials(a.name), toHex(friendTone(a.name, true)), firstName(a.name), what + " " + a.game,
                         capital(agoText(a.at, now, words_))});
    }
}

FriendVM FriendsViewModel::row(const Friend& f, TimePoint now) const {
    FriendVM vm;
    vm.id = f.id;
    vm.name = f.name;
    vm.ini = friendInitials(f.name);
    vm.tone = toHex(friendTone(f.name, f.online));
    vm.online = f.online;
    vm.live = f.online && !f.playing.empty();
    vm.unread = f.unread;
    vm.invited = std::ranges::any_of(f.messages, waitingInvite);
    if (vm.live) {
        const auto mine = myGame(f.playing);
        vm.status = text("plays", {{"game", f.playing}});
        vm.playing = f.playing + " · " + text("since", {{"time", elapsedText(std::chrono::duration_cast<std::chrono::seconds>(now - f.since), words_)}});
        vm.art = artOf(f.playing);
        vm.back = liveCardDecorator(colorsFor(mine ? mine->id : f.playing, mine && tintOf_ ? tintOf_(mine->id) : std::nullopt));
        vm.joinable = mine.has_value() && canPlayTogether(f, f.playing);
    } else if (f.online) {
        vm.status = text("online");
    } else {
        vm.status = text("offline");
        if (f.lastSeen != TimePoint{}) {
            vm.status += " · " + agoText(f.lastSeen, now, words_);
        }
        if (!f.lastGame.empty()) {
            vm.status += " · " + f.lastGame;
        }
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
    joinLabel_ = text("join_on", {{"game", f->playing}});
    placeholder_ = text("write_to", {{"name", first_}});

    stores_.clear();
    for (const auto& s : f->stores) {
        stores_.push_back({s.store, s.name});
    }
    common_.clear();
    for (const auto& g : f->games) {
        if (!myGame(g.name)) {
            continue;
        }
        const bool together = canPlayTogether(*f, g.name);
        const std::string sub = f->online && sameGame(f->playing, g.name) ? text("plays_now", {{"name", first_}})
                                                                          : text("both_installed");
        common_.push_back({g.name, together ? sub : sub + " · " + text("solo"), artOf(g.name), together});
    }
    commonLabel_ = text("common") + " · " + std::to_string(common_.size());

    // Plan: the slots, for the first game in common that is not a solo one.
    const auto planned = std::ranges::find_if(friends_.state().plans, [&](const PlannedGame& p) { return p.with == f->id && p.at >= now; });
    const bool hasPlan = planned != friends_.state().plans.end();
    canPlan_ = hasPlan || std::ranges::any_of(common_, &FriendGameVM::together);
    slotTimes_ = planSlots(now);
    slots_.clear();
    for (const auto at : slotTimes_) {
        const auto [day, hour] = planText(at, now, words_);
        slots_.push_back({capital(day) + " " + hour, hasPlan && planned->at == at});
    }
    planned_.clear();
    if (hasPlan) {
        const auto [day, hour] = planText(planned->at, now, words_);
        planned_ = text("planned", {{"when", day + " " + hour}, {"game", planned->game}});
    }

    // Time on the same game: the player's (every session) and the friend's.
    const std::string game = mainGame(*f);
    const auto mine = myGame(game);
    hasCompare_ = mine.has_value();
    if (hasCompare_) {
        std::chrono::seconds mySeconds{0};
        for (const auto& session : storage_.sessionsFor(mine->id)) {
            mySeconds += session.duration();
        }
        const auto theirs = std::ranges::find_if(f->games, [&](const FriendGame& g) { return sameGame(g.name, game); });
        const std::chrono::seconds theirSeconds = theirs != f->games.end() ? theirs->playtime : std::chrono::seconds{0};
        const double most = static_cast<double>(std::max<long long>({mySeconds.count(), theirSeconds.count(), 1}));
        const auto width = [most](std::chrono::seconds s) { return std::format("{:.0f}%", 100.0 * static_cast<double>(s.count()) / most); };
        timeLabel_ = text("time_on") + " " + upperTag(game);
        myHours_ = formatHours(mySeconds) + " " + words_.hour;
        theirHours_ = formatHours(theirSeconds) + " " + words_.hour;
        myWidth_ = width(mySeconds);
        theirWidth_ = width(theirSeconds);
    }

    lines_.clear();
    const FriendMessage* before = nullptr;
    for (const auto& m : f->messages) {
        if (before == nullptr || chatTimeShown(before->at, m.at)) {
            FriendLineVM time;
            time.kind = "time";
            time.text = chatTimeText(m.at, now, words_);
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
            line.text = text(m.mine ? "you_invited" : "invites_you", {{"name", first_}});
            line.game = m.inviteGame;
            line.art = artOf(m.inviteGame);
            line.waiting = waitingInvite(m);
            line.result = text(m.answer == Answer::Accepted ? (m.mine ? "invite_accepted" : "you_joined")
                               : m.answer == Answer::Declined ? "invite_declined"
                                                              : "invite_waiting");
        }
        lines_.push_back(std::move(line));
    }
}

void FriendsViewModel::open(const FriendId& id, const Rml::String& tab) {
    if (find(id) == nullptr) {
        return;
    }
    openId_ = id;
    draft_.clear();
    if (showPanel_) {
        showPanel_(true);
    }
    openTab(tab == "messages" ? "messages" : "profile");
}

void FriendsViewModel::openTab(const Rml::String& tab) {
    tab_ = tab;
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
    if (name.size() > kMaxName) {
        toast(text("name_too_long"));
        return;
    }
    const FriendsState& s = friends_.state();
    const auto same = [&name](const auto& other) { return upperTag(other.name) == upperTag(name); };
    if (const auto known = std::ranges::find_if(s.friends, same); known != s.friends.end()) {
        toast(text("already_friend", {{"name", known->name}})); // written as the friend writes it
        return;
    }
    if (std::ranges::any_of(s.sent, same)) {
        toast(text("already_asked", {{"name", name}}));
        return;
    }
    adding_ = false;
    newName_.clear();
    // This player has already asked: the answer is simply yes.
    if (const auto request = std::ranges::find_if(s.requests, same); request != s.requests.end()) {
        const std::string done = text("accepted", {{"name", request->name}});
        friends_.accept(FriendId(request->id));
        toast(done);
        return;
    }
    friends_.ask(name);
    toast(text("asked_toast", {{"name", name}}));
}

void FriendsViewModel::sendDraft() {
    const std::string message = trimmed(draft_);
    if (message.empty() || !panelOpen()) {
        return;
    }
    if (message.size() > kMaxMessage) {
        toast(text("message_too_long"));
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
    if (f == nullptr || f->playing.empty() || !canPlayTogether(*f, f->playing)) {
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

void FriendsViewModel::answer(int message, bool accept) {
    const Friend* f = find(openId_);
    if (f == nullptr) {
        return;
    }
    const auto it = std::ranges::find(f->messages, static_cast<std::int64_t>(message), &FriendMessage::id);
    if (it == f->messages.end() || !waitingInvite(*it)) {
        return;
    }
    const std::string game = it->inviteGame;
    if (accept && !myGame(game)) {
        toast(text("not_installed", {{"game", game}})); // the invitation keeps waiting
        return;
    }
    friends_.answerInvite(openId_, message, accept);
    if (accept) {
        playGame(game);
    }
}

void FriendsViewModel::invite(int index) {
    if (index < 0 || index >= static_cast<int>(common_.size()) || !panelOpen()) {
        return;
    }
    const FriendGameVM game = common_[static_cast<std::size_t>(index)];
    if (!game.together) {
        toast(text("solo_toast", {{"game", game.name}}));
        return;
    }
    const Friend* f = find(openId_);
    if (f != nullptr && std::ranges::any_of(f->messages, [&](const FriendMessage& m) {
            return m.mine && m.answer == FriendMessage::Answer::Waiting && sameGame(m.inviteGame, game.name);
        })) {
        toast(text("already_invited", {{"name", first_}, {"game", game.name}}));
        return;
    }
    friends_.invite(openId_, game.name);
    toast(text("invite_sent", {{"name", first_}, {"game", game.name}}));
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
        game = canPlayTogether(*f, main) ? main : together != common_.end() ? std::string(together->name) : std::string();
    }
    if (game.empty()) {
        return;
    }
    const auto [day, hour] = planText(at, Clock::now(), words_);
    const std::string when = day + " " + hour;
    const FriendId id = openId_;
    friends_.plan(id, game, at);
    friends_.send(id, text("plan_message", {{"when", when}, {"game", game}}));
    toast(text("plan_sent", {{"name", first_}, {"when", when}}));
}

void FriendsViewModel::playGame(const std::string& name) {
    const auto game = myGame(name);
    if (!game) {
        toast(text("not_installed", {{"game", name}}));
        return;
    }
    closePanel();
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

void FriendsViewModel::moveCard(const std::string& list, const std::string& id, const std::string& over) {
    std::vector<std::string> ids;
    for (const auto& f : list == "live" ? live_ : all_) {
        ids.push_back(f.id);
    }
    const std::vector<std::string> moved = movedTo(ids, id, over);
    if (moved == ids) {
        return;
    }
    // The friends not shown now (offline, in the "playing now" list) keep their place after.
    std::vector<std::string> everyone = moved;
    std::ranges::copy(savedOrder(list), std::back_inserter(everyone));
    std::string saved;
    for (const auto& one : orderedIds(everyone, moved)) { // each of them once
        saved += one + '\n';
    }
    storage_.setSetting("friends.order." + list, saved);
    refresh();
}

void FriendsViewModel::setCardWidths(float live, float all) {
    const auto width = [](float dp) { return dp > 0 ? std::format("{:.0f}dp", dp) : std::string("100%"); };
    if (liveWidth_ != width(live)) {
        liveWidth_ = width(live);
        model_.DirtyVariable("live_width");
    }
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

std::optional<Game> FriendsViewModel::myGame(std::string_view name) const {
    const auto it = std::ranges::find_if(myGames_, [&](const Game& g) { return sameGame(g.name, name); });
    return it == myGames_.end() ? std::nullopt : std::optional(*it);
}

std::string FriendsViewModel::artOf(const std::string& game) const {
    const auto mine = myGame(game);
    return cardDecorator(mine ? mine->id : game, mine && coverOf_ ? coverOf_(mine->id) : std::string());
}

std::string FriendsViewModel::mainGame(const Friend& f) const {
    if (f.online && myGame(f.playing)) {
        return f.playing;
    }
    const auto it = std::ranges::find_if(f.games, [this](const FriendGame& g) { return myGame(g.name).has_value(); });
    return it == f.games.end() ? std::string() : it->name;
}

std::string FriendsViewModel::text(const char* key, const std::vector<std::pair<std::string, std::string>>& values) const {
    return fillIn(tr_.tr(std::string("friends.") + key), values);
}

std::vector<std::string> FriendsViewModel::savedOrder(const std::string& list) const {
    std::vector<std::string> ids;
    std::istringstream saved(storage_.setting("friends.order." + list).value_or(""));
    for (std::string id; std::getline(saved, id);) {
        if (!id.empty()) {
            ids.push_back(id);
        }
    }
    return ids;
}

} // namespace hurbex
