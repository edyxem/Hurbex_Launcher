#include "CoversPart.h"

#include "hurbex/adapters/AppPaths.h"
#include "hurbex/core/Utf8Path.h"
#include "hurbex/ui/SettingValues.h"
#include "hurbex/ui/TranslatingSystemInterface.h"

#include <RmlUi_Backend.h>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <utility>
#include <vector>

namespace hurbex {

std::string pathText(const std::optional<std::filesystem::path>& file) {
    return file ? pathToUtf8(*file) : std::string();
}

bool CoversPart::importPicture(const GameId& id, VisualKind kind, const std::filesystem::path& picture) {
    return kind == VisualKind::Cover    ? covers.importCover(id, picture)
           : kind == VisualKind::Banner ? covers.importChosenBanner(id, picture)
                                        : covers.importBackdrop(id, picture);
}

CoversPart::CoversPart(const Shell& shell, const OnlineConfig& online)
    : shell_(shell),
      // Covers chosen by the player: made in Hurbex's own folder ("covers"), drawn instead of the
      // colour gradient on the cards and the game page.
      covers(*shell.app.storage, images_, paths::dataDir() / "covers"),
      // Covers from SteamGridDB, through the Supabase function that keeps the API key
      // (assets/online.json; empty = offline). Only for games without a cover, asked once each,
      // when "Get covers and information online" is on.
      metadata(network, *shell.app.storage,
               MetadataLinks{
                   .endpoint = online.metadataEndpoint,
                   .anonKey = online.anonKey,
                   .hasCover = [this](const GameId& id) { return covers.hasOnlineCover(id); },
                   .saveCover =
                       [this](const GameId& id, const std::filesystem::path& picture) {
                           return covers.importOnlineCover(id, picture);
                       },
                   // Online banner only: a banner chosen by the player never stops the automatic one
                   // from being downloaded ("Original banner" then works without the network).
                   // A banner downloaded before the sharp copy behind Home existed is downloaded again once.
                   .hasBanner =
                       [this](const GameId& id) {
                           return covers.hasOnlineBanner(id) && covers.hasOnlineBannerBackdrop(id);
                       },
                   .saveBanner =
                       [this](const GameId& id, const std::filesystem::path& picture) {
                           return covers.importBanner(id, picture);
                       },
                   .language = shell.inFrench() ? "fr" : "en"},
               paths::dataDir() / "covers" / "downloads"),
      // The other covers and banners of the "Edit the visuals" window (GalleryService.h), through the
      // server function "visuals" (the SteamGridDB key stays there). Its small pictures live in
      // covers/gallery, only while the window is open; a choice becomes the player's picture.
      gallery(
          network,
          GalleryLinks{.endpoint = online.visualsEndpoint,
                       .anonKey = online.anonKey,
                       .language = shell.inFrench() ? "fr" : "en",
                       .makeThumbnail =
                           [](const std::filesystem::path& picture, const std::filesystem::path& target,
                              VisualKind kind) {
                               return kind == VisualKind::Cover
                                          ? WicCoverImages::makeThumbnail(picture, target, 150, 210)  // 5:7
                                          : WicCoverImages::makeThumbnail(picture, target, 310, 100); // 31:10
                           },
                       .saveChoice =
                           [this](const GameId& id, VisualKind kind, const std::filesystem::path& picture) {
                               return importPicture(id, kind, picture);
                           }},
          paths::dataDir() / "covers" / "gallery") {
    coverOf = [this](const GameId& id) {
        const auto file = covers.cover(id);
        return file ? retry_.pathFor(pathToUtf8(*file)) : std::string();
    };
    tintOf = [this](const GameId& id) -> std::optional<Rgb> {
        const auto tint = covers.tint(id);
        return tint ? std::optional<Rgb>(Rgb{tint->r, tint->g, tint->b}) : std::nullopt;
    };
    infoOf = [this](const GameId& id) {
        if (const auto it = infos_.find(id); it != infos_.end()) {
            return it->second;
        }
        return infos_.emplace(id, readInfo(id)).first->second;
    };

    shell.homeView.setPicturesFolder(pathToUtf8(paths::dataDir() / "covers"));
    shell.homeView.setOnPicturesFreed([] { Backend::TrimGraphicsMemory(); });
    shell.home.setCoverLookup(coverOf);
    shell.home.setReflectionLookup([this](const GameId& id) { return pathText(covers.reflection(id)); });
    shell.home.setTintLookup(tintOf);
    // The picture behind Home, as chosen for each game in "Edit the visuals" (the banner by
    // default), unless the player turned it off for every game (Settings > Look).
    shell.home.setBannerLookup([this](const GameId& id) { return pathText(covers.backdrop(id)); });
    shell.home.setInfoLookup(infoOf);
}

std::string CoversPart::softCoverOf(const GameId& id, std::function<void()> made) {
    if (covers.cover(id) && softAsked_.insert(id).second) {
        shell_.background.ask<bool>([this, id] { return covers.computeMissingSoft(id); },
                                    [made = std::move(made)](bool done) {
                                        if (done) {
                                            made();
                                        }
                                    });
    }
    return pathText(covers.soft(id));
}

GameInfo CoversPart::readInfo(const GameId& id) {
    GameInfo info;
    if (const auto page = metadata.cached(id)) {
        info.name = page->name;
        info.description = page->description;
        info.english = shell_.inFrench() && page->descriptionLang != "fr" && !page->description.empty();
        info.mode = page->mode;
        info.translated = !page->translatedFrom.empty() && !page->description.empty();
        // IGDB gives its genres in English: shown in the player's language ("genre" in the
        // translation files). Steam's genres are already translated: shown as they are.
        for (const auto& genre : page->genres) {
            const std::string key = "genre." + genre;
            info.genres.push_back(shell_.translator.has(key) ? shell_.translator.tr(key) : genre);
        }
    }
    return info;
}

// The toolbar of Home says how many games are still waiting for their cover and details.
void CoversPart::showLeft(int left) {
    const Translator& tr = shell_.translator;
    shell_.home.setActivity(left > 0 ? tr.tr("home.fetching_before") + std::to_string(left) +
                                           tr.tr("home.fetching_after")
                                     : std::string());
}

void CoversPart::fetch() {
    if (!shell_.isOn(settings::kMetadataOnline, true)) {
        shell_.home.setActivity({});
        return;
    }
    for (const auto& game : shell_.app.library->games({})) {
        if (game.platform == PlatformId::Demo) {
            continue; // invented names: nothing to find
        }
        ++fetchesLeft_;
        metadata.fetch(game, [this](bool changed) {
            const int left = --fetchesLeft_;
            if (!changed && left > 0) {
                return; // already known: nothing to show
            }
            // Network thread: one refresh of the screen for a burst of new covers and pages.
            const bool refresh = changed && !refreshPending_.exchange(true);
            shell_.dispatcher.post([this, left, refresh] {
                showLeft(left);
                if (refresh) {
                    refreshPending_.store(false);
                    infos_.clear();
                    shell_.home.refresh();
                }
            });
        });
    }
    if (fetchesLeft_.load() == 0) {
        shell_.home.setActivity({});
    }
}

void CoversPart::start() {
    shell_.app.beforeEveryScan = [this] { shell_.home.setActivity(shell_.translator.tr("home.scanning")); };
    shell_.app.afterEveryScan = [this] { fetch(); };
    fetch();
    updateOldCovers();
}

void CoversPart::updateOldCovers() {
    // Covers made before their corners were rounded: rounded once, on a worker thread.
    if (shell_.setting("covers.rounded").value_or("") != "1") {
        shell_.background.run(
            [] {
                std::error_code ec;
                for (const auto& entry :
                     std::filesystem::directory_iterator(paths::dataDir() / "covers", ec)) {
                    if (entry.path().extension() == ".tga") {
                        roundTgaCorners(entry.path(), WicCoverImages::kCornerRadius);
                    }
                }
            },
            [this] {
                shell_.app.storage->setSetting("covers.rounded", "1");
                shell_.home.refresh();
            });
    }
    // Covers made before tints and reflections existed: both are made once, on the worker thread.
    std::vector<GameId> ids;
    for (const auto& game : shell_.app.library->games()) {
        ids.push_back(game.id);
    }
    shell_.background.ask<bool>(
        [this, ids = std::move(ids)] {
            bool computed = false;
            for (const auto& id : ids) {
                computed = covers.computeMissingTint(id) || computed;
                computed = covers.computeMissingReflection(id) || computed;
            }
            return computed;
        },
        [this](bool computed) {
            if (computed) {
                shell_.home.refresh();
            }
        });
}

void CoversPart::retryUnreadable(TranslatingSystemInterface& system, std::function<void()> showAgain) {
    system.setOnTextureFailed([this, showAgain = std::move(showAgain)](const std::string& file) {
        if (!retry_.failed(file) || retryPending_) {
            return;
        }
        retryPending_ = true;
        const auto wait = std::chrono::milliseconds(retry_.waitMilliseconds(file));
        retryTimer_ = std::jthread([this, showAgain, wait](std::stop_token stop) {
            std::mutex mutex;
            std::condition_variable_any wake;
            std::unique_lock lock(mutex);
            wake.wait_for(lock, stop, wait, [] { return false; }); // returns early only when stopped
            if (stop.stop_requested()) {
                return;
            }
            shell_.dispatcher.post([this, showAgain] {
                retryPending_ = false;
                showAgain();
            });
        });
    });
}

} // namespace hurbex
