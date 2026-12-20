#include "hurbex/adapters/XmlRssParser.h"

#include <catch2/catch_test_macros.hpp>

using namespace hurbex;

TEST_CASE("RSS parser reads titles, links and dates while ignoring plain descriptions") {
    XmlRssParser parser;
    const std::string xml = R"(<?xml version="1.0"?>
        <rss version="2.0"><channel>
          <item>
            <title>Game &amp; expansion</title>
            <link>https://www.gamespot.com/articles/example/</link>
            <description>Long article text is ignored.</description>
            <pubDate>Tue, 03 Jan 2023 12:00:00 +0000</pubDate>
          </item>
        </channel></rss>)";

    const auto items = parser.parse(xml);
    REQUIRE(items.has_value());
    REQUIRE(items->size() == 1);
    CHECK(items->front().title == "Game & expansion");
    CHECK(items->front().url == "https://www.gamespot.com/articles/example/");
    CHECK(items->front().published == "Tue, 03 Jan 2023 12:00:00 +0000");
    CHECK(items->front().imageUrl.empty());
}

TEST_CASE("Atom parser reads link attributes and updated date") {
    XmlRssParser parser;
    const std::string xml = R"(<?xml version="1.0"?>
        <feed xmlns="http://www.w3.org/2005/Atom">
          <entry>
            <title type="html"><![CDATA[News title]]></title>
            <link rel="alternate" href="https://www.theverge.com/article"/>
            <updated>2026-11-30T01:12:28+00:00</updated>
          </entry>
        </feed>)";

    const auto items = parser.parse(xml);
    REQUIRE(items.has_value());
    REQUIRE(items->size() == 1);
    CHECK(items->front().title == "News title");
    CHECK(items->front().url == "https://www.theverge.com/article");
    CHECK(items->front().published == "2026-11-30T01:12:28+00:00");
}

TEST_CASE("RSS parser reads feed-provided thumbnail URLs") {
    XmlRssParser parser;
    const std::string xml = R"(<?xml version="1.0"?>
        <rss version="2.0" xmlns:media="http://search.yahoo.com/mrss/"><channel>
          <item>
            <title>Hardware review</title>
            <link>https://publisher.example/review</link>
            <pubDate>Tue, 03 Jan 2023 12:00:00 +0000</pubDate>
            <media:thumbnail url="https://images.example/thumb.jpg"/>
          </item>
        </channel></rss>)";

    const auto items = parser.parse(xml);
    REQUIRE(items.has_value());
    REQUIRE(items->size() == 1);
    CHECK(items->front().imageUrl == "https://images.example/thumb.jpg");
}

TEST_CASE("RSS parser extracts an image embedded in the feed description") {
    XmlRssParser parser;
    const std::string xml = R"(<?xml version="1.0"?>
        <rss version="2.0"><channel>
          <item>
            <title>Comic story</title>
            <link>https://publisher.example/story</link>
            <description><![CDATA[<figure><img alt="Story art" src="https://images.example/story.jpg?w=1056" /></figure>Summary.]]></description>
          </item>
        </channel></rss>)";

    const auto items = parser.parse(xml);
    REQUIRE(items.has_value());
    REQUIRE(items->size() == 1);
    CHECK(items->front().imageUrl == "https://images.example/story.jpg?w=1056");
}

TEST_CASE("RSS parser rejects malformed, DTD-based and oversized documents") {
    XmlRssParser parser;
    CHECK_FALSE(parser.parse("<rss><channel>"));
    CHECK_FALSE(parser.parse("<!DOCTYPE rss [<!ENTITY x SYSTEM 'file:///C:/Windows/win.ini'>]><rss>&x;</rss>"));
    CHECK_FALSE(parser.parse(std::string(1024 * 1024 + 1, 'x')));
}
