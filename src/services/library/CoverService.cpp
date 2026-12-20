#include "hurbex/library/CoverService.h"

#include "hurbex/core/Utf8Path.h"
#include "hurbex/library/CoverReflection.h"
#include "hurbex/library/SoftBackdrop.h"

#include <algorithm>
#include <chrono>
#include <format>

namespace hurbex {
namespace {

std::string chosenKey(const GameId& id) { return "game." + id + ".cover"; }
std::string onlineKey(const GameId& id) { return "game." + id + ".cover_online"; }
std::string tintKey(const GameId& id) { return "game." + id + ".tint"; }
std::string bannerKey(const GameId& id) { return "game." + id + ".banner"; }
std::string chosenBannerKey(const GameId& id) { return "game." + id + ".banner_chosen"; }
std::string sourceKey(const GameId& id) { return "game." + id + ".backdrop"; }
std::string backdropPictureKey(const GameId& id) { return "game." + id + ".backdrop_picture"; }
std::string softKey(const GameId& id) { return "game." + id + ".backdrop_soft"; }
std::string bannerBackdropKey(const GameId& id) { return "game." + id + ".banner_backdrop"; }
std::string chosenBannerBackdropKey(const GameId& id) { return "game." + id + ".banner_chosen_backdrop"; }
std::string looksKey(const GameId& id) { return "game." + id + ".looks"; }
std::string reflectionKey(const GameId& id) { return "game." + id + ".reflection"; }

} // namespace

std::string backdropSourceText(BackdropSource source) {
    switch (source) {
    case BackdropSource::Banner: return "banner";
    case BackdropSource::Cover: return "cover";
    case BackdropSource::Picture: return "picture";
    case BackdropSource::None: return "none";
    }
    return "banner";
}

BackdropSource backdropSourceFrom(std::string_view text) {
    if (text == "cover") {
        return BackdropSource::Cover;
    }
    if (text == "picture") {
        return BackdropSource::Picture;
    }
    if (text == "none") {
        return BackdropSource::None;
    }
    return BackdropSource::Banner;
}

CoverService::CoverService(IStorage& storage, ICoverImages& images, std::filesystem::path folder)
    : storage_(storage), images_(images), folder_(std::move(folder)) {}

std::string CoverService::fileName(const GameId& id, std::uint64_t number) {
    std::string name;
    for (const char c : id) {
        const bool safe = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
        name += safe ? c : '-';
    }
    return std::format("{}-{}.tga", name, number);
}

std::uint64_t CoverService::nextNumber() {
    std::scoped_lock lock(mutex_);
    // Time + counter: a new name every time, even for two imports in the same millisecond.
    return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
                                          std::chrono::system_clock::now().time_since_epoch())
                                          .count()) *
               10 +
           (counter_++ % 10);
}

std::optional<std::filesystem::path> CoverService::file(const std::string& key, Cache& cache, const GameId& id) {
    std::scoped_lock lock(mutex_);
    auto it = cache.find(id);
    if (it == cache.end()) {
        const std::string text = storage_.setting(key).value_or("");
        it = cache.emplace(id, text.empty() ? std::nullopt : std::optional(pathFromUtf8(text))).first;
    }
    std::error_code ec;
    if (it->second && !std::filesystem::exists(*it->second, ec)) {
        return std::nullopt; // deleted by hand: as if there were none
    }
    return it->second;
}

std::optional<std::filesystem::path> CoverService::cover(const GameId& id) {
    if (auto chosen = file(chosenKey(id), chosen_, id)) {
        return chosen;
    }
    return file(onlineKey(id), online_, id);
}

bool CoverService::hasChosenCover(const GameId& id) { return file(chosenKey(id), chosen_, id).has_value(); }

bool CoverService::hasOnlineCover(const GameId& id) { return file(onlineKey(id), online_, id).has_value(); }

std::optional<std::filesystem::path> CoverService::keep(const std::string& key, Cache& cache, const GameId& id,
                                                        const std::filesystem::path& picture, Made made) {
    std::error_code ec;
    std::filesystem::create_directories(folder_, ec);
    auto target = folder_ / ((made == Made::Banner ? "banner-" : made == Made::Backdrop ? "backdrop-" : "") +
                             fileName(id, nextNumber()));
    if (made == Made::Backdrop) {
        target.replace_extension(".jpg"); // a photo the size of a screen: JPEG (ICoverImages.h)
    }
    const bool ok = made == Made::Cover    ? images_.makeCover(picture, target)
                    : made == Made::Banner ? images_.makeBanner(picture, target)
                                           : images_.makeBackdrop(picture, target);
    if (!ok) {
        return std::nullopt;
    }
    const auto previous = file(key, cache, id);
    {
        std::scoped_lock lock(mutex_);
        storage_.setSetting(key, pathToUtf8(target));
        cache[id] = target;
    }
    if (previous) {
        removeOwnFile(*previous);
    }
    return target;
}

bool CoverService::importCover(const GameId& id, const std::filesystem::path& picture) {
    const std::string before = shownKey(id);
    rememberLook(id);
    const auto made = keep(chosenKey(id), chosen_, id, picture, Made::Cover);
    if (made) {
        coverShown(id); // the chosen cover is the one shown
        if (shownKey(id) != before) {
            recallLook(id);
        }
    }
    return made.has_value();
}

bool CoverService::importOnlineCover(const GameId& id, const std::filesystem::path& picture) {
    const auto made = keep(onlineKey(id), online_, id, picture, Made::Cover);
    if (made && !hasChosenCover(id)) {
        coverShown(id); // shown only when the player has not chosen another one
    }
    return made.has_value();
}

void CoverService::resetCover(const GameId& id) {
    const std::string before = shownKey(id);
    rememberLook(id);
    const auto previous = file(chosenKey(id), chosen_, id);
    {
        std::scoped_lock lock(mutex_);
        storage_.setSetting(chosenKey(id), "");
        chosen_[id] = std::nullopt;
    }
    if (previous) {
        removeOwnFile(*previous);
    }
    coverShown(id); // the online cover's tint, or none
    if (shownKey(id) != before) {
        recallLook(id);
    }
}

void CoverService::coverShown(const GameId& id) {
    keepTint(id, cover(id));
    (void)makeReflection(id);
    followCover(id);
}

std::optional<std::filesystem::path> CoverService::reflection(const GameId& id) {
    if (!cover(id)) {
        return std::nullopt;
    }
    return file(reflectionKey(id), reflections_, id);
}

bool CoverService::computeMissingReflection(const GameId& id) {
    if (!cover(id) || file(reflectionKey(id), reflections_, id)) {
        return false;
    }
    return makeReflection(id);
}

bool CoverService::makeReflection(const GameId& id) {
    const auto shown = cover(id);
    std::optional<std::filesystem::path> made;
    if (shown) {
        std::error_code ec;
        std::filesystem::create_directories(folder_, ec);
        const auto target = folder_ / ("reflection-" + fileName(id, nextNumber()));
        if (makeCoverReflection(*shown, target)) {
            made = target;
        }
    }
    replace(reflectionKey(id), reflections_, id, made);
    return made.has_value();
}

std::optional<std::filesystem::path> CoverService::banner(const GameId& id) {
    if (auto chosen = file(chosenBannerKey(id), chosenBanners_, id)) {
        return chosen;
    }
    return file(bannerKey(id), banners_, id);
}

bool CoverService::hasChosenBanner(const GameId& id) { return file(chosenBannerKey(id), chosenBanners_, id).has_value(); }

bool CoverService::hasOnlineBanner(const GameId& id) { return file(bannerKey(id), banners_, id).has_value(); }

bool CoverService::hasOnlineBannerBackdrop(const GameId& id) {
    return file(bannerBackdropKey(id), bannerBackdrops_, id).has_value();
}

bool CoverService::importBanner(const GameId& id, const std::filesystem::path& picture) {
    return keepBanner(bannerKey(id), banners_, bannerBackdropKey(id), bannerBackdrops_, id, picture);
}

bool CoverService::importChosenBanner(const GameId& id, const std::filesystem::path& picture) {
    return keepBanner(chosenBannerKey(id), chosenBanners_, chosenBannerBackdropKey(id), chosenBannerBackdrops_, id,
                      picture);
}

bool CoverService::keepBanner(const std::string& key, Cache& cache, const std::string& backdropKey, Cache& backdrops,
                              const GameId& id, const std::filesystem::path& picture) {
    if (!keep(key, cache, id, picture, Made::Banner)) {
        return false;
    }
    if (!keep(backdropKey, backdrops, id, picture, Made::Backdrop)) {
        replace(backdropKey, backdrops, id, std::nullopt); // never the sharp copy of an older banner
        return false;
    }
    return true;
}

void CoverService::resetBanner(const GameId& id) {
    replace(chosenBannerKey(id), chosenBanners_, id, std::nullopt);
    replace(chosenBannerBackdropKey(id), chosenBannerBackdrops_, id, std::nullopt);
}

std::optional<std::filesystem::path> CoverService::backdrop(const GameId& id) {
    switch (backdropSource(id)) {
    case BackdropSource::Banner: return bannerBackdrop(id);
    case BackdropSource::Cover: return file(softKey(id), softs_, id);
    case BackdropSource::Picture:
        if (auto own = file(backdropPictureKey(id), backdropPictures_, id)) {
            return own;
        }
        return bannerBackdrop(id); // its file was deleted by hand
    case BackdropSource::None: return std::nullopt;
    }
    return std::nullopt;
}

std::optional<std::filesystem::path> CoverService::bannerBackdrop(const GameId& id) {
    // The banner shown (the chosen one, else the online one), as its sharp copy when there is one.
    if (hasChosenBanner(id)) {
        if (auto sharp = file(chosenBannerBackdropKey(id), chosenBannerBackdrops_, id)) {
            return sharp;
        }
        return banner(id);
    }
    if (auto sharp = file(bannerBackdropKey(id), bannerBackdrops_, id)) {
        return sharp;
    }
    return banner(id);
}

BackdropSource CoverService::backdropSource(const GameId& id) {
    std::scoped_lock lock(mutex_);
    auto it = sources_.find(id);
    if (it == sources_.end()) {
        it = sources_.emplace(id, backdropSourceFrom(storage_.setting(sourceKey(id)).value_or(""))).first;
    }
    return it->second;
}

bool CoverService::setBackdropSource(const GameId& id, BackdropSource source) {
    {
        std::scoped_lock lock(mutex_);
        storage_.setSetting(sourceKey(id), backdropSourceText(source));
        sources_[id] = source;
    }
    return source != BackdropSource::Cover || makeSoft(id);
}

bool CoverService::importBackdrop(const GameId& id, const std::filesystem::path& picture) {
    if (!keep(backdropPictureKey(id), backdropPictures_, id, picture, Made::Backdrop)) {
        return false;
    }
    (void)setBackdropSource(id, BackdropSource::Picture);
    return true;
}

bool CoverService::hasBackdropPicture(const GameId& id) {
    return file(backdropPictureKey(id), backdropPictures_, id).has_value();
}

std::string CoverService::shownKey(const GameId& id) {
    const auto shown = cover(id);
    return shown ? coverKeyOf(*shown) : std::string();
}

std::optional<std::filesystem::path> CoverService::copyOf(const std::filesystem::path& file, const char* prefix,
                                                          const GameId& id) {
    std::error_code ec;
    std::filesystem::create_directories(folder_, ec);
    auto target = folder_ / (prefix + fileName(id, nextNumber()));
    target.replace_extension(file.extension());
    if (!std::filesystem::copy_file(file, target, ec) || ec) {
        return std::nullopt;
    }
    return target;
}

void CoverService::removeLookFiles(const std::vector<CoverLook>& looks) const {
    for (const auto& look : looks) {
        for (const auto& name : {look.coverFile, look.backdropFile}) {
            if (!name.empty()) {
                removeOwnFile(folder_ / pathFromUtf8(name));
            }
        }
    }
}

void CoverService::rememberLook(const GameId& id) {
    const auto shown = cover(id);
    const std::string key = shownKey(id);
    if (!shown || key.empty()) {
        return;
    }
    const BackdropSource source = backdropSource(id);
    const bool hasFile = source == BackdropSource::Banner || source == BackdropSource::Picture;
    const auto behind = hasFile ? backdrop(id) : std::nullopt;
    const std::string behindKey = behind ? coverKeyOf(*behind) : std::string();

    std::scoped_lock lock(looksMutex_);
    auto looks = looksFromText(storage_.setting(looksKey(id)).value_or(""));
    CoverLook look{key, backdropSourceText(source), {}, {}};
    const auto known = std::ranges::find(looks, key, &CoverLook::key);
    const auto keptKey = [this](const CoverLook& kept) {
        return kept.backdropFile.empty() ? std::string() : coverKeyOf(folder_ / pathFromUtf8(kept.backdropFile));
    };
    if (known != looks.end() && known->source == look.source && behindKey == keptKey(*known)) {
        look = *known; // nothing new: its copies stay
    } else {
        const auto coverCopy = copyOf(*shown, "look-", id);
        if (!coverCopy) {
            return;
        }
        look.coverFile = pathToUtf8(coverCopy->filename());
        if (behind) {
            if (const auto copy = copyOf(*behind, "look-back-", id)) {
                look.backdropFile = pathToUtf8(copy->filename());
            }
        }
    }
    const auto left = putLookFirst(looks, std::move(look));
    storage_.setSetting(looksKey(id), looksToText(looks));
    removeLookFiles(left);
}

void CoverService::recallLook(const GameId& id) {
    const std::string key = shownKey(id);
    std::optional<std::filesystem::path> copy;
    BackdropSource source = BackdropSource::Banner;
    {
        std::scoped_lock lock(looksMutex_);
        const auto looks = looksFromText(storage_.setting(looksKey(id)).value_or(""));
        const auto look = std::ranges::find(looks, key, &CoverLook::key);
        if (look == looks.end()) {
            return; // a cover seen for the first time: the background stays
        }
        source = backdropSourceFrom(look->source);
        if (!look->backdropFile.empty()) {
            const auto kept = folder_ / pathFromUtf8(look->backdropFile);
            const std::string wanted = coverKeyOf(kept);
            const auto current = source == BackdropSource::Banner ? bannerBackdrop(id)
                                                                  : file(backdropPictureKey(id), backdropPictures_, id);
            if (!wanted.empty() && (!current || coverKeyOf(*current) != wanted)) {
                copy = copyOf(kept, "backdrop-", id); // another picture took its place since
            }
        }
    }
    if (copy) {
        // Also for a banner the game no longer has: it comes back as a picture of its own.
        replace(backdropPictureKey(id), backdropPictures_, id, copy);
        source = BackdropSource::Picture;
    }
    (void)setBackdropSource(id, source);
}

std::vector<CoverService::Look> CoverService::otherLooks(const GameId& id) {
    const std::string shown = shownKey(id);
    std::vector<Look> others;
    std::scoped_lock lock(looksMutex_);
    for (const auto& look : looksFromText(storage_.setting(looksKey(id)).value_or(""))) {
        std::error_code ec;
        const auto coverFile = folder_ / pathFromUtf8(look.coverFile);
        if (look.key == shown || !std::filesystem::exists(coverFile, ec)) {
            continue;
        }
        Look other{look.key, coverFile, backdropSourceFrom(look.source), std::nullopt};
        if (!look.backdropFile.empty() && std::filesystem::exists(folder_ / pathFromUtf8(look.backdropFile), ec)) {
            other.backdrop = folder_ / pathFromUtf8(look.backdropFile);
        }
        others.push_back(std::move(other));
    }
    return others;
}

bool CoverService::applyLook(const GameId& id, const std::string& key) {
    std::optional<std::filesystem::path> made; // none: the online cover itself is shown again
    {
        std::scoped_lock lock(looksMutex_);
        auto looks = looksFromText(storage_.setting(looksKey(id)).value_or(""));
        const auto look = std::ranges::find(looks, key, &CoverLook::key);
        if (look == looks.end()) {
            return false;
        }
        const auto online = file(onlineKey(id), online_, id);
        if (!online || coverKeyOf(*online) != key) {
            made = copyOf(folder_ / pathFromUtf8(look->coverFile), "", id);
            if (!made) {
                return false;
            }
        }
        // First in the list: it cannot be the one that goes when the current look is kept.
        (void)putLookFirst(looks, CoverLook(*look));
        storage_.setSetting(looksKey(id), looksToText(looks));
    }
    rememberLook(id);
    replace(chosenKey(id), chosen_, id, made);
    coverShown(id);
    recallLook(id);
    return true;
}

void CoverService::forgetLook(const GameId& id, const std::string& key) {
    std::scoped_lock lock(looksMutex_);
    auto looks = looksFromText(storage_.setting(looksKey(id)).value_or(""));
    const auto look = std::ranges::find(looks, key, &CoverLook::key);
    if (look == looks.end()) {
        return;
    }
    const std::vector<CoverLook> gone{*look};
    looks.erase(look);
    storage_.setSetting(looksKey(id), looksToText(looks));
    removeLookFiles(gone);
}

void CoverService::followCover(const GameId& id) {
    if (backdropSource(id) == BackdropSource::Cover) {
        (void)makeSoft(id);
    }
}

bool CoverService::makeSoft(const GameId& id) {
    const auto shown = cover(id);
    std::optional<std::filesystem::path> made;
    if (shown) {
        std::error_code ec;
        std::filesystem::create_directories(folder_, ec);
        const auto target = folder_ / ("soft-" + fileName(id, nextNumber()));
        if (makeSoftBackdrop(*shown, target)) {
            made = target;
        }
    }
    replace(softKey(id), softs_, id, made); // no cover: no soft picture, the colour alone
    return made.has_value();
}

void CoverService::replace(const std::string& key, Cache& cache, const GameId& id,
                           const std::optional<std::filesystem::path>& made) {
    const auto previous = file(key, cache, id);
    {
        std::scoped_lock lock(mutex_);
        storage_.setSetting(key, made ? pathToUtf8(*made) : std::string());
        cache[id] = made;
    }
    if (previous && previous != made) {
        removeOwnFile(*previous);
    }
}

void CoverService::keepTint(const GameId& id, const std::optional<std::filesystem::path>& shown) {
    const auto tint = shown ? tintOfTgaFile(*shown) : std::nullopt;
    std::scoped_lock lock(mutex_);
    storage_.setSetting(tintKey(id), tint ? tintToText(*tint) : std::string());
    tints_[id] = tint;
}

std::optional<Tint> CoverService::tint(const GameId& id) {
    if (!cover(id)) {
        return std::nullopt; // no cover (or its file was deleted): the game's own colour
    }
    std::scoped_lock lock(mutex_);
    auto it = tints_.find(id);
    if (it == tints_.end()) {
        it = tints_.emplace(id, tintFromText(storage_.setting(tintKey(id)).value_or(""))).first;
    }
    return it->second;
}

bool CoverService::computeMissingTint(const GameId& id) {
    const auto shown = cover(id);
    if (!shown) {
        return false;
    }
    {
        std::scoped_lock lock(mutex_);
        if (storage_.setting(tintKey(id)).has_value()) {
            return false; // already computed (an empty value means: no colour found)
        }
    }
    keepTint(id, shown);
    return true;
}

void CoverService::removeOwnFile(const std::filesystem::path& path) const {
    // Only a file Hurbex made itself, in its covers folder (never the player's picture).
    std::error_code ec;
    if (std::filesystem::equivalent(path.parent_path(), folder_, ec) &&
        (path.extension() == ".tga" || path.extension() == ".jpg")) {
        std::filesystem::remove(path, ec);
    }
}

} // namespace hurbex
