#pragma once
// Which pictures of games may leave the graphics memory (budget: 140 MB, window open).
//
// RmlUi keeps every picture it has drawn until Hurbex closes: 1.2 MB for a cover, 2.6 MB for the
// banner of a game's page. With a big library, everything browsed would add up. So once Home has
// stopped moving, HomeView lists what is used and gives the rest back. A freed picture is simply
// read again from its file the next time it is drawn.
//
// No RmlUi here: only the choice, unit-tested (tests/test_picture_memory.cpp).

#include <string>
#include <vector>

namespace hurbex {

// Cards of the carousel kept ready on each side of the selected one: the 4 drawn, and 3 more.
constexpr int kCardsKept = 7;

// `loaded`: the pictures RmlUi knows, by path. `folder`: where the pictures of games are; those of
// Hurbex itself (icons, logo) are elsewhere and never freed. `used`: the decorators of what is on
// the screen or close to it, which name their picture: image("C:/…/covers/a.tga" cover).
[[nodiscard]] std::vector<std::string> picturesToFree(const std::vector<std::string>& loaded, const std::string& folder,
                                                      const std::vector<std::string>& used);

} // namespace hurbex
