// Tests of "one Hurbex at a time" (src/adapters/windows/SingleInstance.cpp): two of them in this
// program, under a name of their own (a real Hurbex may be open on this PC).
#include "hurbex/adapters/SingleInstance.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

using hurbex::SingleInstance;

TEST_CASE("Single instance: the second hands its link to the first, even before it is ready") {
    SingleInstance first(L"-test");
    const SingleInstance second(L"-test"), other(L"-test-other");
    REQUIRE(first.isFirst());
    CHECK_FALSE(second.isFirst());
    CHECK(other.isFirst());

    CHECK(second.callFirst("early"));
    std::vector<std::string> received;
    first.onCalled([&](const std::string& text) { received.push_back(text); });
    CHECK(second.callFirst("hurbex://invite/0a1b2c3d4e5f6789"));
    CHECK(second.callFirst("")); // started again, without a link
    CHECK_FALSE(second.callFirst(std::string(5000, 'x')));
    CHECK(received == std::vector<std::string>{"early", "hurbex://invite/0a1b2c3d4e5f6789", ""});
}
