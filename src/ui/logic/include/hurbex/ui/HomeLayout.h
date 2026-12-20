#pragma once
// The three ways the Home screen shows the games (V and the toolbar buttons switch between them):
// - Carousel: the 3D cards around the chosen game, its summary sheet on the left;
// - Grid: a tile per game;
// - Row: one row of tiles at the top, the chosen game's picture over the whole background and its
//   hub below (activities, captures, news), as on a games console.

#include <optional>
#include <string>
#include <string_view>

namespace hurbex {

enum class HomeLayout { Carousel, Grid, Row };

// The next layout for V: Carousel -> Grid -> Row -> Carousel.
[[nodiscard]] HomeLayout nextHomeLayout(HomeLayout layout);

// "carousel", "grid", "row": the RML calls set_view('row') with these.
[[nodiscard]] std::string_view homeLayoutKey(HomeLayout layout);
[[nodiscard]] std::optional<HomeLayout> homeLayoutFromKey(std::string_view key);

// The picture behind the Row view (UTF-8 paths, empty = none): the game's banner (wide, made for
// it), else its cover, else none (the background keeps the colour of the game).
[[nodiscard]] std::string backdropPicture(const std::string& banner, const std::string& cover);

} // namespace hurbex
