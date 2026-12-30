#include "hurbex/ui/ProfileViewModel.h"

#include "hurbex/core/PlayNews.h"
#include "hurbex/sessions/RecentNews.h"
#include "hurbex/ui/Format.h"
#include "hurbex/ui/FriendsFormat.h" // capital
#include "hurbex/ui/GameColor.h"
#include "hurbex/ui/NewsText.h"

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/DataModelHandle.h>

#include <algorithm>
#include <cctype>
#include <ctime>
#include <format>
#include <map>
#include <set>

namespace hurbex {
namespace {

std::chrono::seconds localUtcOffset() {
    const std::time_t now = std::time(nullptr);
    std::tm local{};
    std::tm utc{};
#ifdef _WIN32
    localtime_s(&local, &now);
    gmtime_s(&utc, &now);
#else
    localtime_r(&now, &local);
    gmtime_r(&now, &utc);
#endif
    local.tm_isdst = 0;
    utc.tm_isdst = 0;
    return std::chrono::seconds(static_cast<long long>(std::difftime(std::mktime(&local), std::mktime(&utc))));
}

int titleTier(int level) { return std::min(level / 3, 6); }

} // namespace

ProfileViewModel::ProfileViewModel(IStorage& storage, LibraryService& library, INavigator& navigator,
                                   const Translator& tr)
    : storage_(storage), library_(library), navigator_(navigator), tr_(tr) {}

bool ProfileViewModel::bind(Rml::Context& context) {
    Rml::DataModelConstructor ctor = context.CreateDataModel("profile");
    if (!ctor) {
        return false;
    }
    if (auto b = ctor.RegisterStruct<BadgeVM>()) {
        b.RegisterMember("id", &BadgeVM::id);
        b.RegisterMember("name", &BadgeVM::name);
        b.RegisterMember("description", &BadgeVM::description);
        b.RegisterMember("progress", &BadgeVM::progress);
        b.RegisterMember("unlocked", &BadgeVM::unlocked);
        b.RegisterMember("xp", &BadgeVM::xp);
    }
    ctor.RegisterArray<std::vector<BadgeVM>>();
    if (auto s = ctor.RegisterStruct<ShowcaseVM>()) {
        s.RegisterMember("name", &ShowcaseVM::name);
        s.RegisterMember("caption", &ShowcaseVM::caption);
        s.RegisterMember("art", &ShowcaseVM::art);
        s.RegisterMember("has_cover", &ShowcaseVM::hasCover);
    }
    ctor.RegisterArray<std::vector<ShowcaseVM>>();
    if (auto a = ctor.RegisterStruct<ActivityVM>()) {
        a.RegisterMember("text", &ActivityVM::text);
        a.RegisterMember("when", &ActivityVM::when);
    }
    ctor.RegisterArray<std::vector<ActivityVM>>();
    ctor.Bind("name", &name_);
    ctor.Bind("initials_text", &initialsText_);
    ctor.Bind("title_text", &title_);
    ctor.Bind("level", &level_);
    ctor.Bind("xp_text", &xpText_);
    ctor.Bind("xp_width", &xpWidth_);
    ctor.Bind("next_title", &nextTitle_);
    ctor.Bind("hours", &hours_);
    ctor.Bind("sessions", &sessions_);
    ctor.Bind("games", &games_);
    ctor.Bind("badge_count", &badgeCount_);
    ctor.Bind("editing", &editing_);
    ctor.Bind("selected_badge", &selectedBadge_);
    ctor.Bind("selected_name", &selectedName_);
    ctor.Bind("selected_text", &selectedText_);
    ctor.Bind("selected_unlocked", &selectedUnlocked_);
    ctor.Bind("badges", &badges_);
    ctor.Bind("showcase", &showcase_);
    ctor.Bind("hero", &heroArt_);
    ctor.Bind("activity", &activity_);
    ctor.Bind("share_status", &shareStatus_);
    ctor.BindEventCallback("share_save", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
        if (!shareSave_) {
            return;
        }
        shareCard_.fontsFolder = fontsFolder_;
            shareCard_.photo = photoLookup_ ? photoLookup_() : std::filesystem::path();
        shareSave_(shareCard_, [this](bool picked, bool ok) {
            if (picked) {
                shareStatus_ = tr_.tr(ok ? "profile.share_saved" : "profile.share_failed");
                model_.DirtyVariable("share_status");
            }
        });
    });
    ctor.BindEventCallback("share_copy", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
        if (shareCopy_) {
            shareCard_.fontsFolder = fontsFolder_;
            shareCard_.photo = photoLookup_ ? photoLookup_() : std::filesystem::path();
            shareStatus_ = tr_.tr(shareCopy_(shareCard_) ? "profile.share_copied" : "profile.share_failed");
            model_.DirtyVariable("share_status");
        }
    });
    ctor.BindEventCallback("edit", &ProfileViewModel::onEdit, this);
    ctor.BindEventCallback("name_changed", &ProfileViewModel::onName, this);
    ctor.BindEventCallback("select_badge", &ProfileViewModel::onBadge, this);
    ctor.BindEventCallback("back", &ProfileViewModel::onBack, this);
    model_ = ctor.GetModelHandle();
    return true;
}

Rml::String ProfileViewModel::initials() const {
    const auto name = storage_.setting(kNameSetting).value_or(tr_.tr("profile.default_name"));
    Rml::String out;
    bool start = true;
    for (const char c : name) {
        if (c == ' ') {
            start = true;
        } else if (start && out.size() < 2 && static_cast<unsigned char>(c) < 0x80) {
            out += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
            start = false;
        } else {
            start = false;
        }
    }
    if (out.size() == 1 && name.size() > 1 && static_cast<unsigned char>(name[1]) < 0x80) {
        out += static_cast<char>(std::toupper(static_cast<unsigned char>(name[1])));
    }
    return out.empty() ? Rml::String("?") : out;
}

FriendFigures ProfileViewModel::figures() const {
    const auto sessions = storage_.allSessions();
    const auto progress = computeProgress(sessions, static_cast<int>(library_.games({.showHidden = false}).size()), localUtcOffset());
    std::chrono::seconds total{0};
    for (const auto& s : sessions) {
        total += s.duration();
    }
    return {.level = progress.level, .hours = static_cast<int>(std::chrono::duration_cast<std::chrono::hours>(total).count()),
            .badges = progress.unlockedBadges};
}

void ProfileViewModel::refresh() {
    const bool french = isFrench(tr_.tr("app.locale"));
    const Units units{tr_.tr("units.hour"), tr_.tr("units.minute"), tr_.tr("units.gigabyte"), tr_.tr("units.megabyte")};
    const auto sessions = storage_.allSessions();
    const auto games = library_.games({.showHidden = false});
    const auto progress = computeProgress(sessions, static_cast<int>(games.size()), localUtcOffset());

    name_ = storage_.setting(kNameSetting).value_or(tr_.tr("profile.default_name"));
    initialsText_ = initials();
    title_ = tr_.tr("profile.title_" + std::to_string(titleTier(progress.level)));
    level_ = std::to_string(progress.level);
    xpText_ = std::format("{} / {} XP", grouped(progress.xpInLevel, french), grouped(progress.xpForNextLevel, french));
    xpWidth_ = std::format("{:.0f}%", 100.0 * static_cast<double>(progress.xpInLevel) /
                                          static_cast<double>(progress.xpForNextLevel));
    const int nextTier = titleTier(progress.level + 1);
    nextTitle_ = std::format("{} {} · {}", tr_.tr("profile.level"), progress.level,
                             nextTier != titleTier(progress.level)
                                 ? std::format("{} {}{}{}{}", tr_.tr("profile.next_title_at"), progress.level + 1,
                                               tr_.tr("profile.quote_open"),
                                               tr_.tr("profile.title_" + std::to_string(nextTier)),
                                               tr_.tr("profile.quote_close"))
                                 : tr_.tr("profile.keep_playing"));

    std::chrono::seconds total{0};
    std::map<GameId, std::chrono::seconds> perGame;
    for (const auto& s : sessions) {
        total += s.duration();
        perGame[s.game] += s.duration();
    }
    hours_ = std::format("{} {}", formatHours(total), units.hour);
    sessions_ = std::to_string(sessions.size());
    games_ = std::to_string(games.size());
    badgeCount_ = std::to_string(progress.unlockedBadges);

    badges_.clear();
    for (const auto& b : progress.badges) {
        badges_.push_back({b.id, tr_.tr("profile.badge_" + b.id), tr_.tr("profile.badge_" + b.id + "_text"),
                           std::format("{:.0f}%", b.progress * 100.0), std::format("+{}", b.xp), b.unlocked});
    }

    // Showcase: the three most played games. A hidden game counts in the totals above, but its name
    // and its cover are shown nowhere: this page and the share card are made to be seen by others.
    std::set<GameId> hiddenGames;
    for (const auto& [id, time] : perGame) {
        if (library_.isHidden(id)) {
            hiddenGames.insert(id);
        }
    }
    std::vector<std::pair<GameId, std::chrono::seconds>> ranked(perGame.begin(), perGame.end());
    std::erase_if(ranked, [&](const auto& g) { return hiddenGames.contains(g.first); });
    std::ranges::sort(ranked, [](const auto& a, const auto& b) { return a.second > b.second; });
    showcase_.clear();
    for (std::size_t i = 0; i < ranked.size() && i < 3; ++i) {
        const auto game = library_.find(ranked[i].first);
        // The game's cover when it has one, otherwise its colour gradient (as on the home screen).
        const std::string cover = coverLookup_ ? coverLookup_(ranked[i].first) : std::string();
        showcase_.push_back({game ? game->name : ranked[i].first,
                             std::format("{} {} · {}", formatHours(ranked[i].second), units.hour,
                                         tr_.tr("profile.showcase_" + std::to_string(i))),
                             cardDecorator(ranked[i].first, cover), !cover.empty()});
    }

    // The band at the top: the banner of the most played game, else a gradient of its colour
    // (the colour of its cover when it has one), else the default blue when nothing was played.
    heroArt_ = "vertical-gradient(#1d2c55 #000000)";
    if (!ranked.empty()) {
        const GameId& top = ranked.front().first;
        const std::string bannerFile = bannerLookup_ ? bannerLookup_(top) : std::string();
        if (!bannerFile.empty()) {
            heroArt_ = cardDecorator(top, bannerFile);
        } else {
            const auto colours = colorsFor(top, tintLookup_ ? tintLookup_(top) : std::nullopt);
            heroArt_ = std::format("vertical-gradient({} #000000)", toHex(colours.accent));
        }
    }

    // Share card: the same facts, already translated (the adapter only draws).
    shareCard_ = ShareCard{};
    shareCard_.initials = initialsText_;
    shareCard_.name = name_;
    shareCard_.levelLine = std::format("{} {} · {}", tr_.tr("profile.level"), progress.level, title_);
    shareCard_.figures = {{hours_, tr_.tr("profile.hours_total")},
                          {sessions_, tr_.tr("profile.sessions")},
                          {games_, tr_.tr("profile.games")},
                          {badgeCount_, tr_.tr("profile.badges_unlocked")}};
    shareCard_.gamesTitle = upperTag(tr_.tr("profile.share_most_played"));
    for (std::size_t i = 0; i < ranked.size() && i < 3; ++i) {
        const auto c = colorsFor(ranked[i].first, tintLookup_ ? tintLookup_(ranked[i].first) : std::nullopt);
        const auto pack = [](Rgb rgb) { return (std::uint32_t{rgb.r} << 16) | (std::uint32_t{rgb.g} << 8) | rgb.b; };
        shareCard_.games.push_back({showcase_[i].name, std::format("{} {}", formatHours(ranked[i].second), units.hour),
                                    pack(c.accent), pack(c.deep),
                                    coverFileLookup_ ? coverFileLookup_(ranked[i].first) : std::filesystem::path()});
    }
    shareCard_.footer = std::format("{} · {}", tr_.tr("profile.share_footer"),
                                    formatDateTime(Clock::now(), tr_.tr("app.locale")).substr(0, 10));
    shareCard_.fontsFolder = fontsFolder_;
            shareCard_.photo = photoLookup_ ? photoLookup_() : std::filesystem::path();
    shareStatus_.clear();

    // Recent activity: the four newest lines, the same ones that friends will read (RecentNews.h).
    std::map<GameId, Clock::time_point> finished; // also games never played with Hurbex
    const auto readFinished = [&](const GameId& id) {
        if (const auto when = finishedAt(storage_, id)) {
            finished[id] = *when;
        }
    };
    for (const auto& g : games) {
        readFinished(g.id);
    }
    for (const auto& [id, time] : perGame) {
        readFinished(id);
    }
    activity_.clear();
    const auto now = Clock::now();
    for (const auto& n : recentNews(sessions, finished, 4, localUtcOffset(),
                                    [&](const GameId& id) { return hiddenGames.contains(id); })) {
        const auto game = library_.find(n.game);
        const int days = daysBetween(n.at, now);
        activity_.push_back({capital(newsText(n.kind, game ? game->name : n.game, n.badge, n.time,
                                              [this](const std::string& key) { return tr_.tr(key); })),
                             days == 0   ? tr_.tr("game.today")
                             : days == 1 ? tr_.tr("profile.yesterday")
                                         : formatDateTime(n.at, tr_.tr("app.locale")).substr(0, 10)});
    }

    if (selectedBadge_ >= static_cast<int>(badges_.size())) {
        selectedBadge_ = -1;
    }
    if (selectedBadge_ >= 0) {
        const auto& b = badges_[static_cast<std::size_t>(selectedBadge_)];
        selectedName_ = b.name;
        selectedText_ = b.description;
        selectedUnlocked_ = b.unlocked;
    }
    if (model_) {
        model_.DirtyAllVariables();
    }
}

Rml::String ProfileViewModel::lastSessionXpText() {
    auto sessions = storage_.allSessions();
    if (sessions.empty()) {
        return {};
    }
    const int games = static_cast<int>(library_.games({.showHidden = false}).size());
    const auto after = computeProgress(sessions, games, localUtcOffset());
    sessions.pop_back(); // allSessions is sorted by start: the last one is the session that just ended
    const auto before = computeProgress(sessions, games, localUtcOffset());
    const long long won = after.xp - before.xp;
    std::string text = std::format("+{} XP · {} {}", won, tr_.tr("profile.level"), after.level);
    if (after.level > before.level) {
        text += " · " + tr_.tr("profile.level_up");
    }
    if (after.unlockedBadges > before.unlockedBadges) {
        text += " · " + tr_.tr("profile.new_badge");
    }
    return text;
}

std::vector<std::string> ProfileViewModel::lastSessionNewBadges() {
    auto sessions = storage_.allSessions();
    std::vector<std::string> ids;
    if (sessions.empty()) {
        return ids;
    }
    const int games = static_cast<int>(library_.games({.showHidden = false}).size());
    const auto after = computeProgress(sessions, games, localUtcOffset());
    sessions.pop_back();
    const auto before = computeProgress(sessions, games, localUtcOffset());
    for (std::size_t i = 0; i < after.badges.size(); ++i) {
        if (after.badges[i].unlocked && !before.badges[i].unlocked) {
            ids.push_back(after.badges[i].id);
        }
    }
    return ids;
}

void ProfileViewModel::onEdit(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
    editing_ = !editing_;
    model_.DirtyVariable("editing");
}

void ProfileViewModel::onName(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    const auto name = args.empty() ? Rml::String() : args[0].Get<Rml::String>();
    if (name.empty() || name == name_) {
        return;
    }
    name_ = name;
    storage_.setSetting(kNameSetting, name_);
    initialsText_ = initials();
    if (onInitials_) {
        onInitials_(initialsText_);
    }
    model_.DirtyVariable("name");
    model_.DirtyVariable("initials_text");
}

void ProfileViewModel::nameFromAccount(const std::string& name) {
    constexpr const char* kTakenSetting = "profile.name_from_account"; // the last name taken here
    const auto here = storage_.setting(kNameSetting);
    if (name.empty() || here == name || (here && here != storage_.setting(kTakenSetting))) {
        return;
    }
    storage_.setSetting(kNameSetting, name);
    storage_.setSetting(kTakenSetting, name);
    name_ = name;
    initialsText_ = initials();
    if (onInitials_) {
        onInitials_(initialsText_);
    }
    model_.DirtyVariable("name");
    model_.DirtyVariable("initials_text");
}

void ProfileViewModel::onBadge(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    selectedBadge_ = args.empty() ? -1 : args[0].Get<int>(-1);
    refresh();
}

void ProfileViewModel::onBack(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
    navigator_.show(parentScreen(Screen::Profile));
}

} // namespace hurbex
