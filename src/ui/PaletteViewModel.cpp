#include "hurbex/ui/PaletteViewModel.h"

#include "hurbex/ui/GameColor.h"

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/Event.h>
#include <RmlUi/Core/Input.h>

#include <algorithm>
#include <format>

namespace hurbex {

PaletteViewModel::PaletteViewModel(LibraryService& library, LaunchService& launch, SessionService& sessions,
                                   const GameSettings& settings, INavigator& navigator, const Translator& tr)
    : library_(library), launch_(launch), sessions_(sessions), settings_(settings), navigator_(navigator), tr_(tr) {}

bool PaletteViewModel::bind(Rml::Context& context) {
    Rml::DataModelConstructor ctor = context.CreateDataModel("palette");
    if (!ctor) {
        return false;
    }
    if (auto row = ctor.RegisterStruct<PaletteRowVM>()) {
        row.RegisterMember("title", &PaletteRowVM::title);
        row.RegisterMember("hint", &PaletteRowVM::hint);
        row.RegisterMember("art", &PaletteRowVM::art);
        row.RegisterMember("verb", &PaletteRowVM::verb);
        row.RegisterMember("game", &PaletteRowVM::game);
        row.RegisterMember("first_of_group", &PaletteRowVM::firstOfGroup);
        row.RegisterMember("group", &PaletteRowVM::group);
        row.RegisterMember("icon", &PaletteRowVM::icon);
    }
    ctor.RegisterArray<std::vector<PaletteRowVM>>();
    ctor.Bind("rows", &rows_);
    ctor.Bind("query", &query_);
    ctor.Bind("selected", &selected_);
    ctor.BindEventCallback("changed", &PaletteViewModel::onChanged, this);
    ctor.BindEventCallback("key", &PaletteViewModel::onKey, this);
    ctor.BindEventCallback("run", &PaletteViewModel::onRun, this);
    ctor.BindEventCallback("close", &PaletteViewModel::onClose, this);
    model_ = ctor.GetModelHandle();
    return true;
}

void PaletteViewModel::open() {
    // Most recently played first: the game you want is usually the last one.
    std::unordered_map<GameId, GameStats> stats;
    games_ = library_.games({.showHidden = false});
    for (const auto& g : games_) {
        GameStats s;
        s.playtime = sessions_.totalPlaytime(g.id);
        if (const auto last = sessions_.lastSession(g.id)) {
            s.lastPlayed = last->end;
        }
        stats.emplace(g.id, s);
    }
    sortGames(games_, LibrarySort::LastPlayed, stats);
    query_.clear();
    selected_ = 0;
    open_ = true;
    rebuild();
    if (setVisible_) {
        setVisible_(true);
    }
}

void PaletteViewModel::close() {
    if (!open_) {
        return;
    }
    open_ = false;
    if (setVisible_) {
        setVisible_(false);
    }
}

void PaletteViewModel::rebuild() {
    std::vector<PaletteAction> actions;
    if (!games_.empty() && sessions_.lastSession(games_.front().id)) {
        actions.push_back({"resume", std::format("{} {}", tr_.tr("palette.resume"), games_.front().name),
                           tr_.tr("palette.resume_hint")});
    }
    actions.push_back({"stats", tr_.tr("palette.stats"), tr_.tr("palette.stats_hint")});
    if (friendsOffered_) {
        actions.push_back({"friends", tr_.tr("palette.friends"), tr_.tr("palette.friends_hint")});
    }
    actions.push_back({"profile", tr_.tr("palette.profile"), tr_.tr("palette.profile_hint")});
    actions.push_back({"settings", tr_.tr("palette.settings"), tr_.tr("palette.settings_hint")});
    actions.push_back({"platforms", tr_.tr("palette.platforms"), tr_.tr("palette.platforms_hint")});

    entries_ = paletteResults(games_, actions, query_);
    rows_.clear();
    for (std::size_t i = 0; i < entries_.size(); ++i) {
        const auto& e = entries_[i];
        PaletteRowVM row;
        row.title = e.title;
        row.game = e.kind == PaletteEntry::Kind::Game;
        row.firstOfGroup = i == 0 || entries_[i - 1].kind != e.kind;
        row.group = tr_.tr(row.game ? "palette.group_games" : "palette.group_actions");
        if (row.game) {
            row.art = cardDecorator(e.id, coverLookup_ ? coverLookup_(e.id) : std::string());
            if (const auto g = library_.find(e.id)) {
                const auto hours = std::chrono::duration_cast<std::chrono::hours>(sessions_.totalPlaytime(e.id));
                row.hint = std::format("{} · {} {}", tr_.tr("platform." + std::string(toKey(g->platform))),
                                       hours.count(), tr_.tr("units.hour"));
            }
            row.verb = tr_.tr("home.play");
        } else {
            row.hint = e.hint;
            row.verb = tr_.tr("palette.open");
            // Icon file per action (assets/icons); path relative to ui/screens/palette.rml.
            const char* icon = e.id == "resume"     ? "play"
                               : e.id == "stats"    ? "stats"
                               : e.id == "friends"  ? "friends"
                               : e.id == "profile"  ? "trophy"
                               : e.id == "settings" ? "settings"
                                                    : "gamepad";
            row.icon = std::format("image(../../assets/icons/{}.tga fill)", icon);
        }
        rows_.push_back(std::move(row));
    }
    selected_ = std::clamp(selected_, 0, std::max(0, static_cast<int>(rows_.size()) - 1));
    if (model_) {
        model_.DirtyAllVariables();
    }
}

void PaletteViewModel::run(std::size_t index) {
    if (index >= entries_.size()) {
        return;
    }
    const PaletteEntry entry = entries_[index];
    close();
    if (entry.kind == PaletteEntry::Kind::Game) {
        if (const auto g = library_.find(entry.id)) {
            launch_.play(*g, settings_.launchOptions(g->id));
        }
        return;
    }
    if (entry.id == "resume" && !games_.empty()) {
        launch_.play(games_.front(), settings_.launchOptions(games_.front().id));
    } else if (const auto screen = screenFromKey(entry.id)) {
        navigator_.show(*screen);
    }
}

void PaletteViewModel::onChanged(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    const auto text = args.empty() ? Rml::String() : args[0].Get<Rml::String>();
    if (text == query_) {
        return;
    }
    query_ = text;
    selected_ = 0;
    rebuild();
}

void PaletteViewModel::onKey(Rml::DataModelHandle, Rml::Event& event, const Rml::VariantList& args) {
    const int count = static_cast<int>(rows_.size());
    switch (args.empty() ? Rml::Input::KI_UNKNOWN : args[0].Get<int>(Rml::Input::KI_UNKNOWN)) {
    case Rml::Input::KI_ESCAPE: close(); break;
    case Rml::Input::KI_DOWN: selected_ = count == 0 ? 0 : (selected_ + 1) % count; break;
    case Rml::Input::KI_UP: selected_ = count == 0 ? 0 : (selected_ + count - 1) % count; break;
    case Rml::Input::KI_TAB: selected_ = static_cast<int>(nextGroup(entries_, static_cast<std::size_t>(selected_))); break;
    case Rml::Input::KI_RETURN:
    case Rml::Input::KI_NUMPADENTER: run(static_cast<std::size_t>(selected_)); break;
    default: return; // other keys belong to the text box
    }
    event.StopPropagation();
    model_.DirtyVariable("selected");
}

void PaletteViewModel::onRun(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    run(static_cast<std::size_t>(args.empty() ? 0 : args[0].Get<int>(0)));
}

void PaletteViewModel::onClose(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) { close(); }

} // namespace hurbex
