#include "GamePart.h"

#include "CoversPart.h"
#include "hurbex/core/Events.h"

#include <cstdint>
#include <utility>

namespace hurbex {
namespace {

// Total size of the files of a folder (run on the worker thread, never on the UI thread).
std::uint64_t folderSize(const std::filesystem::path& folder) {
    std::uint64_t total = 0;
    std::error_code ec;
    for (auto it = std::filesystem::recursive_directory_iterator(
             folder, std::filesystem::directory_options::skip_permission_denied, ec);
         it != std::filesystem::recursive_directory_iterator(); it.increment(ec)) {
        if (ec) {
            break;
        }
        if (it->is_regular_file(ec)) {
            total += it->file_size(ec);
        }
    }
    return total;
}

} // namespace

GamePart::GamePart(const Shell& shell, CoversPart& covers)
    : shell_(shell), page(*shell.app.library, *shell.app.launch, *shell.app.sessions, *shell.app.storage,
                          shell.gameSettings, shell.screens, shell.translator, gameActions(covers)),
      visuals_(*shell.app.library, covers.gallery, shell.translator, visualsActions(covers)) {
    App& app = shell.app;
    page.bind(shell.context);
    page.setSound([&sounds = shell.sounds](const char* name) { sounds.play(name); });
    shell.screens.add(Screen::Game, shell.load("game.rml"));
    shell.screens.setGameOpener([this](const GameId& id) { page.open(id); });
    app.bus.subscribe<events::PartieTerminee>([this](const events::PartieTerminee&) { page.gameEnded(); });
    // After each session, the saves are copied on the background queue (AutoSaveCopy.h). Never in
    // demo and showcase modes. The job uses `app` only: it outlives the queue.
    if (shell.options.mode == LibraryMode::Real) {
        autoSaveCopy_.emplace(
            *app.storage, app.bus, *app.saves,
            [&app](const GameId& id) { return GameSettings(*app.storage).load(id).saveFolder; },
            [&background = shell.background](std::function<void()> job) { background.run(std::move(job)); });
    }
    app.bus.subscribe<events::SauvegardeCopiee>([this](const events::SauvegardeCopiee& e) {
        if (e.copy.automatic) { // published on the queue's thread; "Copy now" refreshes the page itself
            shell_.dispatcher.post([this, id = e.copy.game] { page.savesCopied(id); });
        }
    });

    visuals_.bind(shell.context);
    visuals_.setVisibility(shell.screens.dialog(shell.load("visuals.rml"), Motion::Entrance::Pop));
    // Small pictures left by a Hurbex closed with the window open: deleted at start.
    shell.background.run([&gallery = covers.gallery] { gallery.clearThumbnails(); }, [] {});
}

// Disk work (folder size, save copies) runs on the background queue.
GameActions GamePart::gameActions(CoversPart& part) {
    GameActions actions;
    actions.openFolder = [this](const std::filesystem::path& folder) {
        shell_.app.system.openFolder(folder);
    };
    actions.folderSize = [this](const std::filesystem::path& folder,
                                std::function<void(std::uint64_t)> done) {
        shell_.background.ask<std::uint64_t>([folder] { return folderSize(folder); }, std::move(done));
    };
    actions.backup = [this](const GameId& id, const std::filesystem::path& folder,
                            std::function<void(bool)> done) {
        shell_.background.ask<bool>(
            [this, id, folder] { return shell_.app.saves->backup(id, folder, false).has_value(); },
            std::move(done));
    };
    actions.restore = [this](const SaveCopy& copy, const std::filesystem::path& folder,
                             std::function<void(bool)> done) {
        // The game's own folder is never a saves folder (a restore would replace the game).
        const auto game = shell_.app.library->find(copy.game);
        const auto gameFolder = game ? game->installDir : std::filesystem::path();
        shell_.background.ask<bool>(
            [this, copy, folder, gameFolder] {
                const bool ok = shell_.app.saves->restore(copy, folder, gameFolder);
                shell_.journal.write(ok ? "saves.restored" : "saves.restore_failed");
                return ok;
            },
            std::move(done));
    };
    actions.saveFolderAllowed = [this](const std::filesystem::path& folder,
                                       const std::filesystem::path& gameFolder) {
        return shell_.app.saves->check(folder, gameFolder) == SaveFolderProblem::None;
    };
    actions.pathExists = [this](const std::filesystem::path& path, std::function<void(bool)> done) {
        shell_.background.ask<bool>(
            [path] {
                std::error_code error;
                // An access error is not "missing": no false alarm.
                return std::filesystem::exists(path, error) || static_cast<bool>(error);
            },
            std::move(done), true);
    };
    actions.rescan = [this](std::function<void()> done) { shell_.rescan(std::move(done)); };
    actions.cover = part.coverOf;
    actions.info = part.infoOf;
    using ChosenPath = std::function<void(std::optional<std::filesystem::path>)>;
    actions.pickProgram = [this](const std::filesystem::path& folder, ChosenPath done) {
        shell_.afterClick(
            [folder, done](FilePicker& picker) { done(picker.pickFile(FileKind::Program, folder)); });
    };
    actions.pickFolder = [this](const std::filesystem::path& folder, ChosenPath done) {
        shell_.afterClick([folder, done](FilePicker& picker) {
            const auto chosen = picker.pickFolders(folder, false);
            done(chosen.empty() ? std::nullopt : std::optional<std::filesystem::path>(chosen.front()));
        });
    };
    actions.editVisuals = [this](const GameId& id) { visuals_.open(id); };
    actions.banner = [&covers = part.covers](const GameId& id) { return pathText(covers.banner(id)); };
    actions.tint = part.tintOf;
    return actions;
}

// Every change refreshes the cards and the page.
VisualsActions GamePart::visualsActions(CoversPart& part) {
    CoverService& covers = part.covers;
    return VisualsActions{
        .post = [this](std::function<void()> work) { shell_.dispatcher.post(std::move(work)); },
        .background =
            [this](std::function<void()> work, std::function<void()> done) {
                shell_.background.run(std::move(work), std::move(done));
            },
        .cover = [&covers](const GameId& id) { return pathText(covers.cover(id)); },
        .banner = [&covers](const GameId& id) { return pathText(covers.banner(id)); },
        .hasChosen =
            [&covers](const GameId& id, VisualKind kind) {
                return kind == VisualKind::Cover    ? covers.hasChosenCover(id)
                       : kind == VisualKind::Banner ? covers.hasChosenBanner(id)
                                                    : covers.hasBackdropPicture(id);
            },
        .pickPicture =
            [this](std::function<void(std::optional<std::filesystem::path>)> done) {
                shell_.afterClick(
                    [done](FilePicker& picker) { done(picker.pickFile(FileKind::Picture, {})); });
            },
        .importPicture =
            [&part](const GameId& id, VisualKind kind, const std::filesystem::path& picture) {
                return part.importPicture(id, kind, picture);
            },
        .reset =
            [&covers](const GameId& id, VisualKind kind) {
                if (kind == VisualKind::Cover) {
                    covers.resetCover(id);
                } else if (kind == VisualKind::Banner) {
                    covers.resetBanner(id);
                }
            },
        .backdrop = [&covers](const GameId& id) { return pathText(covers.backdrop(id)); },
        .backdropSource =
            [&covers](const GameId& id) { return backdropSourceText(covers.backdropSource(id)); },
        .setBackdropSource =
            [&covers](const GameId& id, const std::string& source) {
                (void)covers.setBackdropSource(id, backdropSourceFrom(source));
            },
        .changed =
            [this](const GameId&) {
                shell_.home.refresh();
                page.refresh();
            }};
}

} // namespace hurbex
