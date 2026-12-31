#pragma once
// Metadata: the cover (SteamGridDB) and, later, the page (IGDB) of a game, through the
// Supabase function "metadata" that KEEPS THE API KEYS (supabase/functions/metadata). Hurbex
// only sends the public "anon" key of the project.
//
// For each game: asked once (the answer is kept in the database as "metadata.v6.<id>", even
// when nothing was found): description and genres (IGDB), a cover and a banner (SteamGridDB).
// The cover is downloaded and handed to `saveCover` (CoverService::importOnlineCover, wired by
// src/app) only when the game has no online cover yet; a cover chosen by the player is kept
// apart and always wins on screen. The banner (the wide picture of the profile) likewise with
// `saveBanner`. Network errors are not kept:
// the next scan asks again. When the page arrived but the picture did not (the connection
// dropped, the image server was down), the picture alone is asked again at the next scan.
// Older answers (versions 5 and 4) stay readable until the game is asked again.
// A description not in the player's language is translated by the function (MyMemory); when the
// translation failed (its daily quota), the page is kept but asked again at the next scan.
// A page kept before the function said "solo" or "multiplayer" is asked again, once each time
// Hurbex runs, until the function says it.
// The language of each kept page is noted ("metadata.lang.<id>"): after the player changes the
// language of Hurbex, every page is asked again once, in the new language.
// Everything kept (page in the database, cover file on disk) stays usable offline.
//
// Threads: the callbacks of INetwork run on the network thread; so do `saveCover` and `done`.

#include "hurbex/core/Game.h"
#include "hurbex/core/ports/INetwork.h"
#include "hurbex/core/ports/IStorage.h"

#include <array>
#include <filesystem>
#include <functional>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace hurbex {

struct GameMetadata {
    std::string name;                   // proper name (Steam store or IGDB), empty when unknown
    std::string descriptionLang;        // "fr" or "en"
    std::string translatedFrom;         // "en" or "fr": translated automatically by the function
    bool translationPending = false;    // a translation was needed but failed: the page is asked again
    std::string coverUrl;               // empty: no cover found
    std::string bannerUrl;              // empty: no banner found (or an older function)
    std::string description;            // IGDB, when configured
    std::vector<std::string> genres;
    PlayMode mode = PlayMode::Unknown;  // played alone or with others (Steam's categories, IGDB)
    bool modeTold = false;              // false: a page from before the function knew the modes
};

// Reads the function's answer ({"cover": …, "description": …, "genres": […]}).
// A description announced in French but written in English (the Steam store gives the English
// text when a game has no French one) is marked "en".
[[nodiscard]] std::optional<GameMetadata> parseMetadata(const std::string& json);

// Is this text English rather than French? Counts the small common words of each language
// ("the", "and", "you"… against "le", "et", "vous"…). Enough for a game description.
[[nodiscard]] bool looksEnglish(std::string_view text);

// The HTML codes some services leave in their texts ("l&#39;aventure", "&quot;", "&amp;") put
// back as the characters they stand for. Unknown codes stay as they are.
[[nodiscard]] std::string decodeHtmlEntities(std::string_view text);

std::string urlEncode(const std::string& text);

// Reads assets/online.json ({"supabaseUrl": …, "anonKey": …}): the function's address
// (<supabaseUrl>/functions/v1/metadata) and the anon key. Empty strings when not configured.
struct OnlineConfig {
    std::string metadataEndpoint;
    std::string visualsEndpoint; // the gallery of the "Edit the visuals" window (GalleryService.h)
    std::string anonKey;
    std::string baseUrl; // https://<project>.supabase.co, for the account (social/AccountService.h)
    std::string serverUrl; // the server of Hurbex (server/); empty = no live connection
    bool discord = false; // the login with Discord is turned on in that project
};
[[nodiscard]] OnlineConfig readOnlineConfig(const std::filesystem::path& file);

struct MetadataLinks {
    std::string endpoint; // https://<project>.supabase.co/functions/v1/metadata; empty = offline only
    std::string anonKey;  // public key of the project (may ship in the app)
    std::function<bool(const GameId&)> hasCover;
    std::function<bool(const GameId&, const std::filesystem::path& picture)> saveCover;
    std::function<bool(const GameId&)> hasBanner;
    std::function<bool(const GameId&, const std::filesystem::path& picture)> saveBanner;
    std::string language = "en"; // "fr": the Steam store's French texts when they exist
};

class MetadataService {
public:
    // `tempFolder`: where a downloaded picture waits to become a cover (then removed).
    MetadataService(INetwork& network, IStorage& storage, MetadataLinks links, std::filesystem::path tempFolder);

    // Asks for this game's page and cover if it was never asked. done(changed) is always called
    // once (on the network thread, or at once when there is nothing to do); changed = a new
    // answer was kept (description, genres or cover).
    void fetch(const Game& game, std::function<void(bool)> done);

    // What was kept for this game (description, genres), if it was asked already. Reads the
    // database: call it when the screen needs it, not in a loop.
    [[nodiscard]] std::optional<GameMetadata> cached(const GameId& id);

    // Version 6: version 5 could give the cover of another game to a folder with a short name
    // ("GTA VI" -> the mod "GTA: Underground"): asked again once, and an online picture that is no
    // longer the right one is replaced (see fetch). Version 4 could match another game with the
    // same start of name, a bundle, or version notes. cached() still reads the older answers
    // meanwhile, newest first.
    [[nodiscard]] static std::string cacheKey(const GameId& id) { return "metadata.v6." + id; }
    [[nodiscard]] static std::array<std::string, 2> previousCacheKeys(const GameId& id) {
        return {"metadata.v5." + id, "metadata.v4." + id};
    }
    // The language ("en", "fr") the kept page was asked in. Missing (pages kept before this
    // note existed): taken as the current language, nothing is asked again.
    [[nodiscard]] static std::string languageKey(const GameId& id) { return "metadata.lang." + id; }
    // The address of a cover whose download failed for lack of network (empty: nothing to retry).
    [[nodiscard]] static std::string coverRetryKey(const GameId& id) { return "metadata.cover_retry." + id; }
    // The same for the banner.
    [[nodiscard]] static std::string bannerRetryKey(const GameId& id) { return "metadata.banner_retry." + id; }
    // Set once the online cover of a game was checked: a page kept with a cover address but no
    // online cover on the PC (lost by an older "original cover", or deleted) gets it again once.
    [[nodiscard]] static std::string coverCheckedKey(const GameId& id) { return "metadata.cover_checked." + id; }
    // The same, once, for a banner the PC lost or one without its sharp copy for Home's background
    // (banners downloaded before it existed: MetadataLinks::hasBanner says no).
    [[nodiscard]] static std::string bannerCheckedKey(const GameId& id) { return "metadata.banner_checked." + id; }

private:
    enum class Picture { Cover, Banner };
    // Downloads one picture and hands it to saveCover / saveBanner. then(changed) is called once:
    // changed = `changedBefore` or the picture was saved. `replace`: also when the game has one.
    void download(const Game& game, Picture kind, const std::string& url, bool replace, bool changedBefore,
                  std::function<void(bool)> then);
    // Is this picture still wanted (an address, and the game has none yet or a wrong one to replace)?
    [[nodiscard]] bool wanted(const Game& game, Picture kind, const std::string& url, bool replace) const;

    INetwork& network_;
    IStorage& storage_;
    MetadataLinks links_;
    std::filesystem::path tempFolder_;
    std::set<GameId> askedNow_; // the pages asked since Hurbex started (UI thread, like fetch)
};

} // namespace hurbex
