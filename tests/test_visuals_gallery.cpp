// Tests of the rules of one gallery of the "Edit the visuals" window
// (src/ui/logic/VisualsGallery.cpp).
#include "hurbex/ui/VisualsGallery.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <utility>
#include <vector>

using namespace hurbex;

namespace {

std::vector<std::pair<std::string, std::string>> pictures(int from, int count) {
    std::vector<std::pair<std::string, std::string>> out;
    for (int i = from; i < from + count; ++i) {
        out.emplace_back("thumb" + std::to_string(i), "full" + std::to_string(i));
    }
    return out;
}

} // namespace

TEST_CASE("Visuals gallery: the first page, then more, one request at a time") {
    VisualsGallery g;
    g.reset();
    CHECK(g.view() == GalleryView::Loading);
    const auto first = g.nextPage();
    REQUIRE(first.has_value());
    CHECK(first->page == 0);
    CHECK_FALSE(g.nextPage().has_value()); // already on its way: never twice
    CHECK(g.view() == GalleryView::Loading);

    REQUIRE(g.pageArrived(first->token, PageResult::Ok, pictures(0, 24), true));
    CHECK(g.view() == GalleryView::Pictures);
    CHECK(g.tiles().size() == 24);
    CHECK(g.firstIndex() == 0);
    CHECK(g.canLoadMore());

    const auto second = g.nextPage();
    REQUIRE(second.has_value());
    CHECK(second->page == 1);
    CHECK_FALSE(g.canLoadMore()); // "More" is not offered while it loads
    REQUIRE(g.pageArrived(second->token, PageResult::Ok, pictures(24, 5), false));
    CHECK(g.tiles().size() == 29); // added after the first ones
    CHECK(g.firstIndex() == 24);
    CHECK(g.tiles()[24].url == "full24");
    CHECK_FALSE(g.canLoadMore()); // the last page
    CHECK_FALSE(g.nextPage().has_value());
}

TEST_CASE("Visuals gallery: nothing found, offline, server error") {
    VisualsGallery g;
    g.reset();
    auto ask = g.nextPage();
    g.pageArrived(ask->token, PageResult::Ok, {}, false);
    CHECK(g.view() == GalleryView::Empty);
    CHECK_FALSE(g.canLoadMore());

    g.reset();
    ask = g.nextPage();
    g.pageArrived(ask->token, PageResult::Offline, {}, false);
    CHECK(g.view() == GalleryView::Offline);
    CHECK(g.canLoadMore()); // may be asked again (the window offers "Try again")

    g.reset();
    ask = g.nextPage();
    g.pageArrived(ask->token, PageResult::Failed, {}, false);
    CHECK(g.view() == GalleryView::Failed);
    ask = g.nextPage(); // try again: the first page again
    REQUIRE(ask.has_value());
    CHECK(ask->page == 0);
    g.pageArrived(ask->token, PageResult::Ok, pictures(0, 3), false);
    CHECK(g.view() == GalleryView::Pictures);
}

TEST_CASE("Visuals gallery: a later page that fails keeps the pictures already shown") {
    VisualsGallery g;
    g.reset();
    auto ask = g.nextPage();
    g.pageArrived(ask->token, PageResult::Ok, pictures(0, 24), true);
    ask = g.nextPage();
    g.pageArrived(ask->token, PageResult::Offline, {}, false);
    CHECK(g.view() == GalleryView::Pictures);
    CHECK(g.tiles().size() == 24);
    CHECK(g.moreFailed());
    ask = g.nextPage(); // "More" again: the same page
    REQUIRE(ask.has_value());
    CHECK(ask->page == 1);
    g.pageArrived(ask->token, PageResult::Ok, pictures(24, 2), false);
    CHECK_FALSE(g.moreFailed());
    CHECK(g.tiles().size() == 26);
}

TEST_CASE("Visuals gallery: answers for a window closed or another game are ignored") {
    VisualsGallery g;
    g.reset();
    const auto old = g.nextPage();
    const auto oldSession = g.session();
    g.reset(); // the window was closed, or another game opened
    CHECK_FALSE(g.pageArrived(old->token, PageResult::Ok, pictures(0, 24), true));
    CHECK(g.tiles().empty());

    const auto ask = g.nextPage();
    g.pageArrived(ask->token, PageResult::Ok, pictures(0, 2), false);
    CHECK_FALSE(g.thumbnailArrived(oldSession, 0, "old.tga")); // a small picture of the old list
    CHECK(g.tiles()[0].file.empty());
    CHECK(g.thumbnailArrived(g.session(), 0, "t0.tga"));
    CHECK(g.tiles()[0].file == "t0.tga");
    CHECK_FALSE(g.thumbnailArrived(g.session(), 7, "x.tga")); // no such tile
}

TEST_CASE("Visuals gallery: the small pictures of the first page still arrive after \"More\"") {
    VisualsGallery g;
    g.reset();
    auto ask = g.nextPage();
    g.pageArrived(ask->token, PageResult::Ok, pictures(0, 24), true);
    const auto session = g.session();
    ask = g.nextPage(); // "More" while the first small pictures still download
    CHECK(g.thumbnailArrived(session, 23, "t23.tga"));
    CHECK(g.tiles()[23].file == "t23.tga");
    CHECK(g.thumbnailArrived(session, 3, ""));
    CHECK(g.tiles()[3].broken); // could not be made: shown as missing, the others stay
}

TEST_CASE("Visuals gallery: two quick clicks, the last one wins; a failure marks nothing") {
    VisualsGallery g;
    g.reset();
    const auto ask = g.nextPage();
    g.pageArrived(ask->token, PageResult::Ok, pictures(0, 4), false);
    const auto session = g.session();

    CHECK(g.choose(1) == std::optional<std::string>("full1"));
    CHECK(g.choose(2) == std::optional<std::string>("full2"));
    CHECK(g.pending() == std::optional<std::size_t>(2));
    g.choiceDone(session, 1, false); // the first click, dropped by the service
    CHECK(g.pending() == std::optional<std::size_t>(2));
    g.choiceDone(session, 2, true);
    CHECK_FALSE(g.pending().has_value());
    CHECK(g.chosen() == std::optional<std::size_t>(2));

    CHECK(g.choose(3).has_value());
    g.choiceDone(session, 3, false); // could not be downloaded: the picture before stays chosen
    CHECK_FALSE(g.pending().has_value());
    CHECK(g.chosen() == std::optional<std::size_t>(2));

    CHECK_FALSE(g.choose(9).has_value()); // no such tile
}

TEST_CASE("Visuals gallery: a choice ending after the window was closed changes nothing shown") {
    VisualsGallery g;
    g.reset();
    const auto ask = g.nextPage();
    g.pageArrived(ask->token, PageResult::Ok, pictures(0, 4), false);
    const auto session = g.session();
    CHECK(g.choose(1).has_value());
    g.reset(); // closed, then opened for another game
    const auto again = g.nextPage();
    g.pageArrived(again->token, PageResult::Ok, pictures(0, 4), false);
    CHECK(g.choose(1).has_value());
    g.choiceDone(session, 1, true); // the old window's choice: the service applied it, the new list ignores it
    CHECK(g.pending() == std::optional<std::size_t>(1));
    CHECK_FALSE(g.chosen().has_value());
}

TEST_CASE("Visuals gallery: back to the original, no tile is marked any more") {
    VisualsGallery g;
    g.reset();
    const auto ask = g.nextPage();
    g.pageArrived(ask->token, PageResult::Ok, pictures(0, 2), false);
    CHECK(g.choose(0).has_value());
    g.choiceDone(g.session(), 0, true);
    REQUIRE(g.chosen().has_value());
    g.forgetChosen();
    CHECK_FALSE(g.chosen().has_value());
    CHECK(g.tiles().size() == 2); // the list stays
}
