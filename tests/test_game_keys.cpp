// Tests of the keys of the game page (src/ui/logic/GameKeys.cpp).
#include "hurbex/ui/GameKeys.h"

#include <catch2/catch_test_macros.hpp>

using namespace hurbex;

TEST_CASE("Game page: Escape goes back, also after a click on a button") {
    for (const auto* tag : {"body", "button", "span", "div"}) {
        CHECK(gameKeyAction(tag, PageKey::Escape) == GameKeyAction::Back);
    }
    for (const auto* tag : {"input", "textarea", "select"}) { // typed in a box: the box keeps it
        CHECK(gameKeyAction(tag, PageKey::Escape) == GameKeyAction::None);
        CHECK(gameKeyAction(tag, PageKey::Enter) == GameKeyAction::None);
    }
}

TEST_CASE("Game page: Enter plays, unless a button has the focus") {
    CHECK(gameKeyAction("body", PageKey::Enter) == GameKeyAction::Play);
    CHECK(gameKeyAction("button", PageKey::Enter) == GameKeyAction::None);
    CHECK(gameKeyAction("body", PageKey::Other) == GameKeyAction::None);
}
