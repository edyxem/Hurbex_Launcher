// The words of the command line (src/app/StartOptions.h).

#include "StartOptions.h"

#include <catch2/catch_test_macros.hpp>

using namespace hurbex;

TEST_CASE("Start options: nothing asked is the player's own library, full screen") {
    const auto options = readStartOptions("");
    CHECK(options.mode == LibraryMode::Real);
    CHECK_FALSE(options.bench);
    CHECK_FALSE(options.windowed);
    CHECK_FALSE(options.previewUpdate);
    CHECK_FALSE(options.demoFriends);
    CHECK(options.openedLink.empty());
}

TEST_CASE("Start options: the benchmark never touches the player's library") {
    CHECK(readStartOptions("--bench").mode == LibraryMode::Demo);
    CHECK(readStartOptions("--showcase --bench").mode == LibraryMode::Showcase);
    CHECK(readStartOptions("--showcase").mode == LibraryMode::Showcase);
    CHECK(readStartOptions("--demo").mode == LibraryMode::Demo);
    CHECK(readStartOptions("--demo --showcase").mode == LibraryMode::Demo);
    CHECK(readStartOptions("--demonstration").mode == LibraryMode::Real); // whole words only

    const auto options = readStartOptions("--bench --bench-out=\"C:/out\" --bench-short --bench-asleep=90 --view=grid");
    CHECK(options.benchOut == "C:/out");
    CHECK(options.benchShort);
    CHECK(options.benchAsleep == 90);
    CHECK(options.benchView == "grid");
}

TEST_CASE("Start options: what a web page puts in a link is a text, never an option") {
    const auto options = readStartOptions("--windowed --link \"hurbex://x\" --demo --bench");
    CHECK(options.windowed);
    CHECK(options.mode == LibraryMode::Real);
    CHECK_FALSE(options.bench);
    CHECK(options.openedLink == "\"hurbex://x\" --demo --bench");
    CHECK(readStartOptions("--link " + std::string(2000, 'a')).openedLink.size() == 500);
}

TEST_CASE("Start options: the demo's own choices") {
    CHECK(readStartOptions("--demo --preview-update").previewUpdate);
    CHECK_FALSE(readStartOptions("--preview-update").previewUpdate);
    CHECK(readStartOptions("--demo --friends=200").demoFriends == 200);
    CHECK(readStartOptions("--demo --friends=99999").demoFriends == 1000);
    CHECK(readStartOptions("--demo --friends=many").demoFriends == 0);
}
