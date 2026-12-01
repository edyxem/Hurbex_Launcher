#include "hurbex/library/CoverService.h"

#include "hurbex/core/Utf8Path.h"

#include <chrono>
#include <format>

namespace hurbex {
namespace {

std::string chosenKey(const GameId& id) { return "game." + id + ".cover"; }
std::string onlineKey(const GameId& id) { return "game." + id + ".cover_online"; }
std::string tintKey(const GameId& id) { return "game." + id + ".tint"; }
std::string bannerKey(const GameId& id) { return "game." + id + ".banner"; }
std::string chosenBannerKey(const GameId& id) { return "game." + id + ".banner_chosen"; }

} // namespace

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
                                                        const std::filesystem::path& picture, bool banner) {
    std::error_code ec;
    std::filesystem::create_directories(folder_, ec);
    const auto target = folder_ / ((banner ? "banner-" : "") + fileName(id, nextNumber()));
    if (!(banner ? images_.makeBanner(picture, target) : images_.makeCover(picture, target))) {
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
    const auto made = keep(chosenKey(id), chosen_, id, picture, false);
    if (made) {
        keepTint(id, made); // the chosen cover is the one shown
    }
    return made.has_value();
}

bool CoverService::importOnlineCover(const GameId& id, const std::filesystem::path& picture) {
    const auto made = keep(onlineKey(id), online_, id, picture, false);
    if (made && !hasChosenCover(id)) {
        keepTint(id, made); // shown only when the player has not chosen another one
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
    keepTint(id, cover(id)); // the online cover's tint, or none
}

std::optional<std::filesystem::path> CoverService::banner(const GameId& id) {
    if (auto chosen = file(chosenBannerKey(id), chosenBanners_, id)) {
        return chosen;
    }
    return file(bannerKey(id), banners_, id);
}

bool CoverService::hasChosenBanner(const GameId& id) { return file(chosenBannerKey(id), chosenBanners_, id).has_value(); }

bool CoverService::hasOnlineBanner(const GameId& id) { return file(bannerKey(id), banners_, id).has_value(); }

bool CoverService::importBanner(const GameId& id, const std::filesystem::path& picture) {
    return keep(bannerKey(id), banners_, id, picture, true).has_value();
}

bool CoverService::importChosenBanner(const GameId& id, const std::filesystem::path& picture) {
    return keep(chosenBannerKey(id), chosenBanners_, id, picture, true).has_value();
}

void CoverService::resetBanner(const GameId& id) {
    const auto previous = file(chosenBannerKey(id), chosenBanners_, id);
    {
        std::scoped_lock lock(mutex_);
        storage_.setSetting(chosenBannerKey(id), "");
        chosenBanners_[id] = std::nullopt;
    }
    if (previous) {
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
    if (std::filesystem::equivalent(path.parent_path(), folder_, ec) && path.extension() == ".tga") {
        std::filesystem::remove(path, ec);
    }
}

} // namespace hurbex
