#include "hurbex/metadata/MetadataService.h"

#include "hurbex/core/ReadFile.h"
#include "hurbex/metadata/OnlineId.h"

#include <yyjson.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <fstream>
#include <utility>

namespace hurbex {

std::string urlEncode(const std::string& text) {
    std::string out;
    for (const unsigned char c : text) {
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_' ||
            c == '.' || c == '~') {
            out += static_cast<char>(c);
        } else {
            char buf[4];
            std::snprintf(buf, sizeof(buf), "%%%02X", c);
            out += buf;
        }
    }
    return out;
}

OnlineConfig readOnlineConfig(const std::filesystem::path& file) {
    OnlineConfig config;
    const std::string text = readFile(file).value_or("");
    yyjson_doc* doc = yyjson_read(text.c_str(), text.size(), 0);
    if (doc == nullptr) {
        return config;
    }
    yyjson_val* root = yyjson_doc_get_root(doc);
    const char* url = yyjson_get_str(yyjson_obj_get(root, "supabaseUrl"));
    const char* key = yyjson_get_str(yyjson_obj_get(root, "anonKey"));
    const auto address = [](const char* text) {
        std::string out = text != nullptr ? text : "";
        while (!out.empty() && out.back() == '/') {
            out.pop_back();
        }
        return out;
    };
    const std::string base = address(url);
    if (base.starts_with("https://") && key != nullptr && *key != '\0') {
        config.metadataEndpoint = base + "/functions/v1/metadata";
        config.visualsEndpoint = base + "/functions/v1/visuals";
        config.anonKey = key;
        config.baseUrl = base;
        if (const std::string server = address(yyjson_get_str(yyjson_obj_get(root, "serverUrl"))); server.starts_with("https://")) {
            config.serverUrl = server;
        }
        config.discord = yyjson_get_bool(yyjson_obj_get(root, "discord"));
    }
    yyjson_doc_free(doc);
    return config;
}

std::optional<GameMetadata> parseMetadata(const std::string& json) {
    yyjson_doc* doc = yyjson_read(json.c_str(), json.size(), 0);
    if (doc == nullptr) {
        return std::nullopt;
    }
    yyjson_val* root = yyjson_doc_get_root(doc);
    std::optional<GameMetadata> result;
    if (yyjson_is_obj(root)) {
        GameMetadata m;
        if (const char* cover = yyjson_get_str(yyjson_obj_get(root, "cover"))) {
            // Only a web address: never a local path or another scheme.
            const std::string url = cover;
            if (url.starts_with("https://")) {
                m.coverUrl = url;
            }
        }
        if (const char* banner = yyjson_get_str(yyjson_obj_get(root, "banner"))) {
            const std::string url = banner;
            if (url.starts_with("https://")) {
                m.bannerUrl = url;
            }
        }
        // The translations (MyMemory) may carry HTML codes: "l&#39;aventure" -> "l'aventure".
        if (const char* text = yyjson_get_str(yyjson_obj_get(root, "description"))) {
            m.description = decodeHtmlEntities(text);
        }
        if (const char* name = yyjson_get_str(yyjson_obj_get(root, "name"))) {
            m.name = decodeHtmlEntities(name);
        }
        if (const char* lang = yyjson_get_str(yyjson_obj_get(root, "descriptionLang"))) {
            m.descriptionLang = lang;
        }
        if (const char* from = yyjson_get_str(yyjson_obj_get(root, "translatedFrom"))) {
            m.translatedFrom = from;
        }
        m.translationPending = yyjson_get_bool(yyjson_obj_get(root, "translationPending"));
        if (m.translatedFrom.empty() && m.descriptionLang == "fr" && looksEnglish(m.description)) {
            m.descriptionLang = "en";
        }
        yyjson_val* genres = yyjson_obj_get(root, "genres");
        std::size_t i = 0;
        std::size_t count = 0;
        yyjson_val* g = nullptr;
        yyjson_arr_foreach(genres, i, count, g) {
            if (const char* name = yyjson_get_str(g)) {
                m.genres.emplace_back(name);
            }
        }
        if (const char* mode = yyjson_get_str(yyjson_obj_get(root, "mode"))) {
            const std::string_view said = mode;
            m.modeTold = true;
            m.mode = said == "solo" ? PlayMode::Solo : said == "multiplayer" ? PlayMode::Multiplayer : PlayMode::Unknown;
        }
        result = std::move(m);
    }
    yyjson_doc_free(doc);
    return result;
}

bool looksEnglish(std::string_view text) {
    static constexpr std::array<std::string_view, 20> kEnglish = {
        "the", "and", "of", "to", "you", "your", "with", "is", "in", "for",
        "this", "that", "are", "it", "from", "into", "its", "their", "can", "be"};
    static constexpr std::array<std::string_view, 24> kFrench = {
        "le", "la", "les", "et", "de", "des", "du", "un", "une", "vous", "votre", "est",
        "dans", "pour", "avec", "sur", "au", "aux", "qui", "que", "ce", "cette", "son", "ses"};
    int english = 0;
    int french = 0;
    std::string word;
    const auto count = [&] {
        if (std::ranges::find(kEnglish, word) != kEnglish.end()) {
            ++english;
        } else if (std::ranges::find(kFrench, word) != kFrench.end()) {
            ++french;
        }
        word.clear();
    };
    for (const char ch : text) {
        if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z')) {
            word += static_cast<char>(ch >= 'A' && ch <= 'Z' ? ch - 'A' + 'a' : ch);
        } else {
            count(); // any other character (space, accent, apostrophe…) ends the word
        }
    }
    count();
    return english >= 2 && english > french;
}

std::string decodeHtmlEntities(std::string_view text) {
    static constexpr std::pair<std::string_view, std::string_view> kNamed[] = {
        {"&amp;", "&"}, {"&quot;", "\""}, {"&apos;", "'"}, {"&lt;", "<"}, {"&gt;", ">"}, {"&nbsp;", " "}};
    std::string out;
    out.reserve(text.size());
    std::size_t i = 0;
    while (i < text.size()) {
        if (text[i] != '&') {
            out += text[i++];
            continue;
        }
        bool done = false;
        for (const auto& [code, character] : kNamed) {
            if (text.substr(i).starts_with(code)) {
                out += character;
                i += code.size();
                done = true;
                break;
            }
        }
        // "&#39;" or "&#x27;": a character by its number, written back in UTF-8.
        const std::size_t end = text.find(';', i);
        if (!done && end != std::string_view::npos && end - i <= 9 && text.substr(i).starts_with("&#")) {
            const bool hex = end > i + 2 && (text[i + 2] == 'x' || text[i + 2] == 'X');
            const auto digits = text.substr(i + (hex ? 3 : 2), end - i - (hex ? 3 : 2));
            unsigned long code = 0;
            bool valid = !digits.empty();
            for (const char c : digits) {
                const int value = c >= '0' && c <= '9'             ? c - '0'
                                  : hex && c >= 'a' && c <= 'f' ? c - 'a' + 10
                                  : hex && c >= 'A' && c <= 'F' ? c - 'A' + 10
                                                                : -1;
                if (value < 0) {
                    valid = false;
                    break;
                }
                code = code * (hex ? 16 : 10) + static_cast<unsigned long>(value);
            }
            if (valid && code > 0 && code <= 0x10FFFF && !(code >= 0xD800 && code <= 0xDFFF)) {
                if (code < 0x80) {
                    out += static_cast<char>(code);
                } else if (code < 0x800) {
                    out += static_cast<char>(0xC0 | (code >> 6));
                    out += static_cast<char>(0x80 | (code & 0x3F));
                } else if (code < 0x10000) {
                    out += static_cast<char>(0xE0 | (code >> 12));
                    out += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
                    out += static_cast<char>(0x80 | (code & 0x3F));
                } else {
                    out += static_cast<char>(0xF0 | (code >> 18));
                    out += static_cast<char>(0x80 | ((code >> 12) & 0x3F));
                    out += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
                    out += static_cast<char>(0x80 | (code & 0x3F));
                }
                i = end + 1;
                done = true;
            }
        }
        if (!done) {
            out += text[i++]; // a lone "&": kept as it is
        }
    }
    return out;
}

MetadataService::MetadataService(INetwork& network, IStorage& storage, MetadataLinks links,
                                 std::filesystem::path tempFolder)
    : network_(network), storage_(storage), links_(std::move(links)), tempFolder_(std::move(tempFolder)) {}

std::optional<GameMetadata> MetadataService::cached(const GameId& id) {
    auto text = storage_.setting(cacheKey(id));
    for (const auto& older : previousCacheKeys(id)) {
        if (!text) {
            text = storage_.setting(older); // asked before: still shown until asked again
        }
    }
    return text ? parseMetadata(*text) : std::nullopt;
}

bool MetadataService::wanted(const Game& game, Picture kind, const std::string& url, bool replace) const {
    if (url.empty()) {
        return false;
    }
    const auto& has = kind == Picture::Cover ? links_.hasCover : links_.hasBanner;
    const auto& save = kind == Picture::Cover ? links_.saveCover : links_.saveBanner;
    return save && (replace || !(has && has(game.id)));
}

void MetadataService::fetch(const Game& game, std::function<void(bool)> done) {
    if (links_.endpoint.empty()) {
        done(false);
        return;
    }
    const auto kept = storage_.setting(cacheKey(game.id));
    const auto keptPage = kept ? parseMetadata(*kept) : std::nullopt;
    // Asked in another language (the player changed the language of Hurbex): asked again.
    const bool otherLanguage =
        kept.has_value() && storage_.setting(languageKey(game.id)).value_or(links_.language) != links_.language;
    const bool modeMissing = keptPage && !keptPage->modeTold && !askedNow_.contains(game.id);
    if (kept.has_value() && !otherLanguage && !modeMissing && !(keptPage && keptPage->translationPending)) {
        // Already asked. Only a picture that could not be downloaded last time is asked again,
        // and, once, a cover the PC lost (kept page with a cover address, no online cover).
        // An address noted for a retry was wanted: it also replaces the wrong picture still there.
        std::string coverRetry = storage_.setting(coverRetryKey(game.id)).value_or("");
        const bool replaceCover = !coverRetry.empty();
        if (coverRetry.empty() && keptPage && !storage_.setting(coverCheckedKey(game.id)).has_value()) {
            coverRetry = keptPage->coverUrl;
        }
        storage_.setSetting(coverCheckedKey(game.id), "1");
        std::string bannerRetry = storage_.setting(bannerRetryKey(game.id)).value_or("");
        const bool replaceBanner = !bannerRetry.empty();
        if (bannerRetry.empty() && keptPage && !storage_.setting(bannerCheckedKey(game.id)).has_value()) {
            bannerRetry = keptPage->bannerUrl;
        }
        storage_.setSetting(bannerCheckedKey(game.id), "1");
        const bool banner = wanted(game, Picture::Banner, bannerRetry, replaceBanner);
        auto afterCover = [this, game, banner, bannerRetry, replaceBanner, done = std::move(done)](bool changed) mutable {
            if (banner) {
                download(game, Picture::Banner, bannerRetry, replaceBanner, changed, std::move(done));
            } else {
                done(changed);
            }
        };
        if (wanted(game, Picture::Cover, coverRetry, replaceCover)) {
            download(game, Picture::Cover, coverRetry, replaceCover, false, std::move(afterCover));
        } else {
            afterCover(false);
        }
        return;
    }
    askedNow_.insert(game.id);
    const std::string url = links_.endpoint + "?name=" + urlEncode(game.name) +
                            "&platform=" + std::string(toKey(game.platform)) + "&id=" + urlEncode(onlineId(game)) +
                            "&lang=" + urlEncode(links_.language);
    const HttpHeaders headers = {{"Authorization", "Bearer " + links_.anonKey}, {"apikey", links_.anonKey}};
    network_.get(url, headers, [this, game, done = std::move(done)](HttpResponse r) mutable {
        if (r.status != 200) {
            done(false); // no network or a server problem: asked again next time
            return;
        }
        const auto meta = parseMetadata(r.body);
        // Asked again because the matching rules changed (cacheKey): another address now means that
        // the picture kept was another game's. Not for Steam games, found by their number: there,
        // only the order of the pictures may have changed. No address: the old picture stays (the
        // picture service may only be down).
        const bool newRules = game.platform != PlatformId::Steam && !storage_.setting(cacheKey(game.id)).has_value();
        const auto older = newRules ? cached(game.id) : std::nullopt;
        const bool replaceCover = older && meta && older->coverUrl != meta->coverUrl;
        const bool replaceBanner = older && meta && older->bannerUrl != meta->bannerUrl;
        storage_.setSetting(cacheKey(game.id), r.body); // asked: not again, even when nothing was found
        storage_.setSetting(languageKey(game.id), links_.language);
        storage_.setSetting(coverCheckedKey(game.id), "1");
        storage_.setSetting(bannerCheckedKey(game.id), "1");
        if (!meta) {
            done(false);
            return;
        }
        // The page (description, genres) is new; then the cover, then the banner, one after the other.
        const std::string bannerUrl = meta->bannerUrl;
        auto afterCover = [this, game, bannerUrl, replaceBanner, done = std::move(done)](bool changed) mutable {
            if (wanted(game, Picture::Banner, bannerUrl, replaceBanner)) {
                download(game, Picture::Banner, bannerUrl, replaceBanner, changed, std::move(done));
            } else {
                done(changed);
            }
        };
        if (wanted(game, Picture::Cover, meta->coverUrl, replaceCover)) {
            download(game, Picture::Cover, meta->coverUrl, replaceCover, true, std::move(afterCover));
        } else {
            afterCover(true);
        }
    });
}

void MetadataService::download(const Game& game, Picture kind, const std::string& url, bool replace, bool changedBefore,
                               std::function<void(bool)> then) {
    network_.get(url, {}, [this, game, kind, url, replace, changedBefore, then = std::move(then)](HttpResponse r) {
        const std::string retryKey = kind == Picture::Cover ? coverRetryKey(game.id) : bannerRetryKey(game.id);
        if (r.status != 200 || r.body.empty()) {
            // No network (status 0) or the image server is down (5xx): asked again next time.
            // Any other answer (404...): the picture is gone, not asked again.
            const bool tryAgain = r.status == 0 || r.status >= 500;
            storage_.setSetting(retryKey, tryAgain ? url : std::string());
            then(changedBefore); // no picture, but what came before stays
            return;
        }
        storage_.setSetting(retryKey, std::string());
        std::error_code ec;
        std::filesystem::create_directories(tempFolder_, ec);
        std::string safe;
        for (const char c : game.id) {
            safe += ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) ? c : '-';
        }
        const auto file = tempFolder_ / (safe + (kind == Picture::Cover ? ".download" : ".banner.download"));
        {
            std::ofstream out(file, std::ios::binary | std::ios::trunc);
            out.write(r.body.data(), static_cast<std::streamsize>(r.body.size()));
        }
        // Another download may have brought one meanwhile. (A picture chosen by the player is kept apart.)
        bool saved = false;
        if (wanted(game, kind, url, replace)) {
            saved = kind == Picture::Cover ? links_.saveCover(game.id, file) : links_.saveBanner(game.id, file);
        }
        std::filesystem::remove(file, ec);
        then(changedBefore || saved);
    });
}

} // namespace hurbex
