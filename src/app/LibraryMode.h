#pragma once

namespace hurbex {

// Which games the app shows. Demo and Showcase each have their own database: the player's real
// library (hurbex.db) is never touched.
enum class LibraryMode {
    Real,     // the games installed on this PC (hurbex.db)
    Demo,     // hurbex.exe --demo: 50 invented games (demo.db)
    Showcase, // hurbex.exe --showcase: ~30 well-known real games for the website screenshots (showcase.db)
};

} // namespace hurbex
