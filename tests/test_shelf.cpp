// The Shelf view of Home (ui/logic/Shelf.h): how many books stand on it, and which ones.
#include "hurbex/ui/Shelf.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using namespace hurbex;

TEST_CASE("Shelf: the V key goes round the views, an unknown one is the carousel") {
    CHECK(nextHomeView("carousel") == "grid");
    CHECK(nextHomeView("grid") == (kShelfView ? "shelf" : "carousel")); // switched off: skipped
    CHECK(homeViewFrom("grid") == "grid");
    CHECK(homeViewFrom("shelf") == (kShelfView ? "shelf" : "carousel")); // chosen before it was off
    CHECK(homeViewFrom("") == "carousel");
    CHECK(homeViewFrom("hologram") == "carousel");
}

TEST_CASE("Shelf: the selected game is in the middle, the shelf is always full") {
    CHECK(shelfRange(20, 50, 11) == ShelfRange{15, 11}); // five before it, five after it
    CHECK(shelfRange(0, 50, 11) == ShelfRange{0, 11});   // first game: the shelf starts with it
    CHECK(shelfRange(3, 50, 11) == ShelfRange{0, 11});
    CHECK(shelfRange(49, 50, 11) == ShelfRange{39, 11}); // last game: at the end of the shelf
    CHECK(shelfRange(2, 4, 11) == ShelfRange{0, 4});     // a small library: all of it
    CHECK(shelfRange(0, 0, 11) == ShelfRange{0, 0});
    // The selected game always stands on the shelf.
    for (int room = 1; room <= kMaxBooks; ++room) {
        for (int selected = 0; selected < 30; ++selected) {
            const auto range = shelfRange(selected, 30, room);
            CHECK((range.first >= 0 && range.first + range.count <= 30));
            CHECK((selected >= range.first && selected < range.first + range.count));
        }
    }
}

TEST_CASE("Shelf: as many books as the window holds, never past its edges") {
    CHECK(shelfWidth(1) == 240.0F);
    CHECK(shelfWidth(3) == Catch::Approx(344.0F));
    CHECK(shelfWidth(0) == 0.0F);
    for (const auto& [width, height] : {std::pair{780.0F, 560.0F}, {1520.0F, 860.0F}, {3000.0F, 1300.0F}, {400.0F, 500.0F}, {900.0F, 300.0F}}) {
        const ShelfFit fit = shelfFit(width, height);
        CHECK(shelfWidth(fit.room) * fit.scale <= width);
        CHECK(kShelfHeight * fit.scale <= height + 0.01F);
        CHECK((fit.room >= kMinBooks && fit.room <= kMaxBooks));
        // One more would not fit (or there is no place written for it).
        CHECK((fit.room == kMaxBooks || shelfWidth(fit.room + 1) * fit.scale > width - 24.0F));
    }
    CHECK(shelfFit(200.0F, 900.0F).room == kMinBooks); // a tiny window: smaller books, three of them
    CHECK(shelfFit(200.0F, 900.0F).scale < 1.0F);
    CHECK(shelfFit(780.0F, 560.0F).room >= kGoodBooks); // 1280 x 800, with the panel and the friends
    CHECK(shelfFit(0.0F, 0.0F).room == kMinBooks); // not laid out yet
}
