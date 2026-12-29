// Tests of the offer of an account after an update (src/ui/logic/AccountOffer.cpp).
#include "hurbex/ui/AccountOffer.h"

#include <catch2/catch_test_macros.hpp>

using namespace hurbex;

TEST_CASE("Account offer: a player who already uses Hurbex, once") {
    CHECK(accountOffer({.available = true, .knownPlayer = true}) == AccountOffer::Show);
    CHECK(accountOffer({.available = true, .alreadyOffered = true, .knownPlayer = true}) == AccountOffer::NotNow);
}

TEST_CASE("Account offer: not for a new player nor a signed-in one, and it does not come later") {
    CHECK(accountOffer({.available = true}) == AccountOffer::NotNeeded);
    CHECK(accountOffer({.available = true, .knownPlayer = true, .signedIn = true}) == AccountOffer::NotNeeded);
}

TEST_CASE("Account offer: without accounts nothing is shown nor remembered") {
    CHECK(accountOffer({.knownPlayer = true}) == AccountOffer::NotNow);
    CHECK(accountOffer({}) == AccountOffer::NotNow);
}
