#include "hurbex/ui/VisualsGallery.h"

namespace hurbex {

void VisualsGallery::reset() {
    tiles_.clear();
    ++session_; // every small picture and choice still on its way is now old
    ++token_;   // and every page
    nextPage_ = 0;
    loading_ = false;
    hasMore_ = true;
    moreFailed_ = false;
    firstResult_.reset();
    firstNew_ = 0;
    pending_.reset();
    chosen_.reset();
}

std::optional<PageAsk> VisualsGallery::nextPage() {
    if (loading_ || !hasMore_) {
        return std::nullopt;
    }
    loading_ = true;
    return PageAsk{++token_, nextPage_};
}

bool VisualsGallery::pageArrived(std::uint64_t token, PageResult result,
                                 const std::vector<std::pair<std::string, std::string>>& pictures, bool hasMore) {
    if (token != token_ || !loading_) {
        return false;
    }
    loading_ = false;
    const bool first = nextPage_ == 0;
    if (first) {
        firstResult_ = result;
    }
    if (result != PageResult::Ok) {
        // The first page: the list says why it is empty. A later one: the pictures shown stay,
        // and "More" may be tried again.
        moreFailed_ = !first;
        return true;
    }
    moreFailed_ = false;
    firstNew_ = tiles_.size();
    for (const auto& [thumb, url] : pictures) {
        tiles_.push_back(GalleryTile{thumb, url, {}, false});
    }
    hasMore_ = hasMore && !pictures.empty();
    ++nextPage_;
    return true;
}

bool VisualsGallery::thumbnailArrived(std::uint64_t session, std::size_t index, const std::string& file) {
    if (session != session_ || index >= tiles_.size()) {
        return false;
    }
    tiles_[index].file = file;
    tiles_[index].broken = file.empty();
    return true;
}

std::optional<std::string> VisualsGallery::choose(std::size_t index) {
    if (index >= tiles_.size() || tiles_[index].url.empty()) {
        return std::nullopt;
    }
    pending_ = index;
    return tiles_[index].url;
}

void VisualsGallery::choiceDone(std::uint64_t session, std::size_t index, bool ok) {
    if (session != session_ || pending_ != index) {
        return; // a later click is on its way: this one no longer matters
    }
    pending_.reset();
    if (ok) {
        chosen_ = index;
    }
}

GalleryView VisualsGallery::view() const {
    if (!tiles_.empty()) {
        return GalleryView::Pictures;
    }
    if (loading_ || !firstResult_) {
        return GalleryView::Loading;
    }
    switch (*firstResult_) {
    case PageResult::Offline: return GalleryView::Offline;
    case PageResult::Failed: return GalleryView::Failed;
    case PageResult::Ok: break;
    }
    return GalleryView::Empty;
}

} // namespace hurbex
