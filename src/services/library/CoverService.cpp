#include "hurbex/library/CoverService.h"

#include "hurbex/core/Utf8Path.h"
#include "hurbex/library/CoverReflection.h"
#include "hurbex/library/SoftBackdrop.h"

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
    const auto made = keep(chosenKey(id), chosen_, id, picture, Made::Cover);
    if (made) {
        coverShown(id); // the chosen cover is the one shown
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

void CoverService::followCover(const GameId& id) {
    if (backdropSource(id) == BackdropSource::Cover || file(softKey(id), softs_, id)) {
        (void)makeSoft(id);
    }
}

std::optional<std::filesystem::path> CoverService::soft(const GameId& id) {
    if (!cover(id)) {
        return std::nullopt;
    }
    return file(softKey(id), softs_, id);
}

bool CoverService::computeMissingSoft(const GameId& id) {
    const auto shown = cover(id);
    if (!shown) {
        return false;
    }
    if (const auto made = soft(id)) {
        // Older than the cover: made by a version of Hurbex that did not follow every change.
        std::error_code ec;
        if (std::filesystem::last_write_time(*made, ec) >= std::filesystem::last_write_time(*shown, ec)) {
            return false;
        }
    }
    return makeSoft(id);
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
