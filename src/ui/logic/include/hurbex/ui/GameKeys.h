#pragma once
// What a key does on the page of a game. A button keeps the focus after a click (a tab, a
// switch…), and Escape, or B on a controller, must still go back; only a text box keeps the
// keys typed in it. Pure rule, tested.

#include <string_view>

namespace hurbex {

enum class PageKey { Escape, Enter, Other };
enum class GameKeyAction { None, Back, Play };

// `targetTag`: the element that has the focus ("body" when nothing has it).
[[nodiscard]] GameKeyAction gameKeyAction(std::string_view targetTag, PageKey key);

} // namespace hurbex
