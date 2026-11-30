#include "hurbex/ui/StoreLinks.h"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <string>

using namespace hurbex;

TEST_CASE("Store links: names are trimmed and bounded by UTF-8 character count") {
    CHECK(normalizeStoreLinkName("  Ma boutique  ") == "Ma boutique");
    CHECK(normalizeStoreLinkName(std::string(80, 'a')).has_value());
    CHECK_FALSE(normalizeStoreLinkName(std::string(81, 'a')).has_value());
    std::string accented;
    for (int i = 0; i < 80; ++i) {
        accented += "\xC3\xA9";
    }
    CHECK(normalizeStoreLinkName(accented).has_value());
    CHECK_FALSE(normalizeStoreLinkName(" \t ").has_value());
    CHECK_FALSE(normalizeStoreLinkName("Bad\nName").has_value());
}

TEST_CASE("Store links: only safe HTTPS addresses are accepted") {
    CHECK(normalizeHttpsUrl(" HTTPS://games.example/store?q=one two ") == std::nullopt);
    CHECK(normalizeHttpsUrl(" HTTPS://games.example/store?q=one ") == "https://games.example/store?q=one");
    CHECK_FALSE(normalizeHttpsUrl("http://games.example").has_value());
    CHECK_FALSE(normalizeHttpsUrl("javascript:alert(1)").has_value());
    CHECK_FALSE(normalizeHttpsUrl("https://").has_value());
    CHECK_FALSE(normalizeHttpsUrl("https://:443/path").has_value());
    CHECK_FALSE(normalizeHttpsUrl("https://user@host.example").has_value());
    CHECK_FALSE(normalizeHttpsUrl("https://host.example\\@evil.example").has_value());
    CHECK_FALSE(normalizeHttpsUrl("https://host.example/path with spaces").has_value());
    CHECK_FALSE(normalizeHttpsUrl("https://host.example/" + std::string(2048, 'a')).has_value());
}

TEST_CASE("Store links: custom links round-trip as JSON and reject corrupted entries") {
    const std::array links = {
        StoreLink{"Ma boutique \"préférée\"", "HTTPS://games.example/store?q=coop"},
        StoreLink{"Games", "https://another.example/"},
    };
    const auto json = serializeStoreLinks(std::span<const StoreLink>(links));
    REQUIRE(json.has_value());
    const auto parsed = parseStoreLinks(*json);
    REQUIRE(parsed.has_value());
    REQUIRE(parsed->size() == links.size());
    CHECK((*parsed)[0].name == links[0].name);
    CHECK((*parsed)[0].url == "https://games.example/store?q=coop");
    CHECK((*parsed)[1].name == links[1].name);

    const auto empty = parseStoreLinks("");
    REQUIRE(empty.has_value());
    CHECK(empty->empty());
    CHECK_FALSE(parseStoreLinks("{").has_value());
    CHECK_FALSE(parseStoreLinks(R"json([{"name":"bad","url":"javascript:alert(1)"}])json").has_value());
    const std::array invalid = {StoreLink{"Missing URL", "http://example.com"}};
    CHECK_FALSE(serializeStoreLinks(std::span<const StoreLink>(invalid)).has_value());
}
