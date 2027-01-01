#include "hurbex/metadata/GalleryService.h"

#include "hurbex/metadata/OnlineId.h"

#include "hurbex/metadata/MetadataService.h" // urlEncode

#include <yyjson.h>

#include <format>
#include <fstream>
#include <memory>
#include <system_error>
#include <utility>

namespace hurbex {
namespace {

const char* kindKey(VisualKind kind) { return kind == VisualKind::Cover ? "grids" : "heroes"; }

std::string text(yyjson_val* obj, const char* key) {
    const char* v = yyjson_get_str(yyjson_obj_get(obj, key));
    return v != nullptr ? std::string(v) : std::string();
}

int number(yyjson_val* obj, const char* key) {
    yyjson_val* v = yyjson_obj_get(obj, key);
    return yyjson_is_int(v) ? static_cast<int>(yyjson_get_int(v)) : 0;
}

// Writes a downloaded body to a file; false when the disk refuses it.
bool writeFile(const std::filesystem::path& file, const std::string& body) {
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    out.write(body.data(), static_cast<std::streamsize>(body.size()));
    return static_cast<bool>(out);
}

} // namespace

std::optional<GalleryPage> parseGallery(const std::string& json) {
    std::unique_ptr<yyjson_doc, decltype(&yyjson_doc_free)> doc(yyjson_read(json.c_str(), json.size(), 0),
                                                               &yyjson_doc_free);
    yyjson_val* root = doc ? yyjson_doc_get_root(doc.get()) : nullptr;
    if (!yyjson_is_obj(root) || !yyjson_is_arr(yyjson_obj_get(root, "pictures"))) {
        return std::nullopt;
    }
    GalleryPage page;
    page.page = number(root, "page");
    page.hasMore = yyjson_get_bool(yyjson_obj_get(root, "hasMore"));
    std::size_t i = 0;
    std::size_t count = 0;
    yyjson_val* item = nullptr;
    yyjson_arr_foreach(yyjson_obj_get(root, "pictures"), i, count, item) {
        GalleryPicture p{text(item, "thumb"), text(item, "url"), number(item, "width"), number(item, "height")};
        // Only web addresses over https: never a local path or another scheme.
        if (p.thumbUrl.starts_with("https://") && p.url.starts_with("https://")) {
            page.pictures.push_back(std::move(p));
        }
    }
    return page;
}

GalleryService::GalleryService(INetwork& network, GalleryLinks links, std::filesystem::path folder)
    : network_(network), links_(std::move(links)), folder_(std::move(folder)) {}

std::string GalleryService::pageUrl(const Game& game, const std::string& searchName, VisualKind kind, int page) const {
    return links_.endpoint + "?name=" + urlEncode(searchName) + "&platform=" + std::string(toKey(game.platform)) +
           "&id=" + urlEncode(onlineId(game)) + "&lang=" + urlEncode(links_.language) + "&kind=" + kindKey(kind) +
           "&page=" + std::to_string(page);
}

void GalleryService::page(const Game& game, const std::string& searchName, VisualKind kind, int page,
                          std::function<void(GalleryStatus, GalleryPage)> done) {
    if (links_.endpoint.empty() || searchName.empty()) {
        done(GalleryStatus::Offline, GalleryPage{});
        return;
    }
    const HttpHeaders headers = {{"Authorization", "Bearer " + links_.anonKey}, {"apikey", links_.anonKey}};
    network_.get(pageUrl(game, searchName, kind, page), headers, [done = std::move(done)](HttpResponse r) {
        if (r.status == 0) {
            done(GalleryStatus::Offline, GalleryPage{});
            return;
        }
        auto parsed = r.status == 200 ? parseGallery(r.body) : std::nullopt;
        if (!parsed) {
            done(GalleryStatus::Failed, GalleryPage{});
            return;
        }
        done(GalleryStatus::Ok, std::move(*parsed));
    });
}

std::filesystem::path GalleryService::newFile(const char* prefix, const char* extension) {
    std::error_code ec;
    std::filesystem::create_directories(folder_, ec);
    return folder_ / std::format("{}-{}{}", prefix, ++files_, extension);
}

void GalleryService::thumbnails(std::vector<GalleryPicture> pictures, VisualKind kind,
                                std::function<void(std::size_t, std::optional<std::filesystem::path>)> each) {
    nextThumbnail(thumbnailRun_.load(), std::make_shared<std::vector<GalleryPicture>>(std::move(pictures)), 0, kind,
                  std::move(each));
}

void GalleryService::nextThumbnail(std::uint64_t run, std::shared_ptr<std::vector<GalleryPicture>> pictures,
                                   std::size_t index, VisualKind kind,
                                   std::function<void(std::size_t, std::optional<std::filesystem::path>)> each) {
    if (index >= pictures->size() || run != thumbnailRun_.load()) {
        return; // all done, or stopped (window closed, another page)
    }
    const std::string url = (*pictures)[index].thumbUrl;
    network_.get(url, {}, [this, run, pictures, index, kind, each = std::move(each)](HttpResponse r) mutable {
        if (run != thumbnailRun_.load()) {
            return; // stopped while it was downloading: nothing more is made
        }
        std::optional<std::filesystem::path> made;
        if (r.status == 200 && !r.body.empty()) {
            const auto download = newFile("thumb", ".download");
            const auto target = newFile("thumb", ".tga");
            if (writeFile(download, r.body) && links_.makeThumbnail && links_.makeThumbnail(download, target, kind)) {
                made = target;
            }
            std::error_code ec;
            std::filesystem::remove(download, ec);
        }
        each(index, made);
        nextThumbnail(run, std::move(pictures), index + 1, kind, std::move(each)); // the next one, after this one
    });
}

void GalleryService::clearThumbnails() {
    std::error_code ec;
    for (const auto& entry : std::filesystem::directory_iterator(folder_, ec)) {
        const auto name = entry.path().filename().string();
        if (name.starts_with("thumb-") || name.starts_with("choice-")) {
            std::error_code ignored;
            std::filesystem::remove(entry.path(), ignored);
        }
    }
}

void GalleryService::choose(const GameId& id, VisualKind kind, const GalleryPicture& picture,
                            std::function<void(bool)> done) {
    if (!picture.url.starts_with("https://") || !links_.saveChoice) {
        done(false);
        return;
    }
    const std::string key = std::to_string(static_cast<int>(kind)) + "|" + id; // a banner and a background apart
    std::uint64_t mine = 0;
    {
        std::scoped_lock lock(choicesMutex_);
        mine = ++choices_;
        lastChoice_[key] = mine;
    }
    network_.get(picture.url, {}, [this, id, kind, key, mine, done = std::move(done)](HttpResponse r) {
        {
            std::scoped_lock lock(choicesMutex_);
            if (lastChoice_[key] != mine) {
                done(false); // the player clicked another picture meanwhile: that one wins
                return;
            }
        }
        bool kept = false;
        if (r.status == 200 && !r.body.empty()) {
            const auto download = newFile("choice", ".download");
            kept = writeFile(download, r.body) && links_.saveChoice(id, kind, download);
            std::error_code ec;
            std::filesystem::remove(download, ec);
        }
        done(kept); // false: the previous picture stays (CoverService keeps it)
    });
}

} // namespace hurbex
