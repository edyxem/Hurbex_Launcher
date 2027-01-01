// Tests of "what's new" after an update (src/services/update/WhatsNew.cpp): when the window is
// shown, and the notes read from a changelog. The two real changelogs are checked too: a version
// without notes, or written in one language only, must not be released.
#include "hurbex/update/WhatsNew.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <fstream>
#include <iterator>

using namespace hurbex;
using Kind = NoteLine::Kind;

namespace {

const std::string kLog = "**English** · [Français](CHANGELOG.fr.md)\n"
                         "\n"
                         "# Changelog\n"
                         "\n"
                         "What changes in each version.\n"
                         "\n"
                         "## 1.1.0 — unreleased\n"
                         "\n"
                         "### Added\n"
                         "- Not ready.\n"
                         "\n"
                         "## 1.0.3 — 2026-12-25\n"
                         "\n"
                         "### Added\n"
                         "- A window with `code`, **bold\n"
                         "  text** and a [link](https://example.org).\n"
                         "- Second.\n"
                         "\n"
                         "### Fixed\n"
                         "- A bug.\n"
                         "\n"
                         "## [1.0.2] - 2026-12-15\r\n"
                         "\r\n"
                         "### Fixed\r\n"
                         "- White frames.\r\n"
                         "\n"
                         "## 1.0.1 — 2026-12-15\n"
                         "- Old.\n";

} // namespace

TEST_CASE("What's new: shown once after an update, never on a first installation") {
    const Version current{1, 0, 3};
    CHECK(isNewVersion("1.0.1", current, true));
    CHECK_FALSE(isNewVersion("1.0.3", current, true)); // already seen
    CHECK_FALSE(isNewVersion("1.1.0", current, true)); // an older version installed again

    // Before 1.0.3 the setting did not exist: a known player has just updated.
    CHECK(isNewVersion(std::nullopt, current, true));
    CHECK(isNewVersion("not a version", current, true));
    CHECK_FALSE(isNewVersion(std::nullopt, current, false)); // first installation
}

TEST_CASE("What's new: the notes of this version alone, in plain text") {
    const std::vector<NoteLine> expected = {
        {Kind::Section, "Added"},
        {Kind::Item, "A window with code, bold text and a link."},
        {Kind::Item, "Second."},
        {Kind::Section, "Fixed"},
        {Kind::Item, "A bug."},
    };
    CHECK(notesOf(kLog, {1, 0, 3}) == expected);

    // Windows line ends, and a heading with brackets.
    CHECK(notesOf(kLog, {1, 0, 2}) == std::vector<NoteLine>{{Kind::Section, "Fixed"}, {Kind::Item, "White frames."}});
    CHECK(notesOf(kLog, {1, 0, 4}).empty()); // a version without notes: no window
    CHECK(notesOf("", {1, 0, 3}).empty());
}

TEST_CASE("What's new: the window shows what is new, never the corrections") {
    CHECK(newsOf(kLog, {1, 0, 3}) == std::vector<NoteLine>{{Kind::Section, "Added"},
                                                           {Kind::Item, "A window with code, bold text and a link."},
                                                           {Kind::Item, "Second."}});
    CHECK(newsOf(kLog, {1, 0, 2}).empty()); // only corrections: no window
    CHECK(newsOf("## 2.0.0\n### Corrigé\n- Un bug.\n### Modifié\n- Une page.\n", {2, 0, 0}) ==
          std::vector<NoteLine>{{Kind::Section, "Modifié"}, {Kind::Item, "Une page."}});
}

TEST_CASE("What's new: both changelogs describe this version") {
    const auto current = parseVersion(HURBEX_VERSION);
    REQUIRE(current);
    const auto itemsOf = [&](const char* file) {
        std::ifstream in(std::string(HURBEX_ROOT_DIR) + "/" + file, std::ios::binary);
        const std::string text{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
        return std::ranges::count(notesOf(text, *current), Kind::Item, &NoteLine::kind);
    };
    const auto english = itemsOf("CHANGELOG.md");
    CHECK(english > 0);
    CHECK(itemsOf("CHANGELOG.fr.md") == english);
}
