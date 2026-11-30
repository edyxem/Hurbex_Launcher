**English** · [Français](CHANGELOG.fr.md)

# Changelog

What changes in each version of Hurbex, for players. Format inspired by
[Keep a Changelog](https://keepachangelog.com); versions follow [Semantic Versioning](https://semver.org).

## 1.0.0 — 2026-12-05

### Added
- Library of installed games from Steam, Epic, GOG, Ubisoft Connect, EA app, Battle.net, Xbox,
  Riot Client, HoYoPlay, Rockstar Games Launcher and local folders, updated when a game is
  installed or uninstalled.
- Direct launch without the store window, with an "open the launcher" fallback; launchers closed
  after the game; update badge.
- Home screen with a 3D carousel and a grid, sorts, filters, collections, favorites, hidden games,
  cards that can be moved, the random dice, search with / or Ctrl K.
- Game page (overview, sessions, properties, saves), session screen with the end-of-game recap,
  statistics, local profile with levels and badges, share card with the game covers.
- Copies of game saves after each session, restore with a safety copy.
- Covers and game information from official APIs, kept on the PC for offline use.
- Settings, including the interface size for big screens and one animations setting.
- XInput gamepad navigation across all screens, every button has a role: D-pad/left stick to move,
  A confirm, B back, X game menu, Y search, LB/RB previous/next tab, LT/RT page up/down, right
  stick scroll, Start settings, View notifications, L3 home, R3 profile. Xbox and compatible XInput controllers work over USB or Bluetooth; DS4Windows starts only when
  a Sony controller is detected and an installed executable is found. Text entry still requires
  a physical keyboard.
- English and French, interface sounds, tray icon.
- Export of the player's data as JSON and CSV.
- Start-up screen: the Hurbex logo fades in on black while Hurbex loads, instead of a white window.
- Launch screen: the game's cover above its name, on a background in the colour of the cover.
- Profile: the banner of the most played game at the top (SteamGridDB), or the colour of its cover.
- Game page: the game's banner at the top, or a glow in the colour of its cover.
- Game descriptions translated automatically between English and French (MyMemory), marked as such.
- Windows installer, per user, without administrator rights.
- Updates: a new version of Hurbex is offered in the header and installed only when the player
  says so (never during a game), after checking its signature; can be turned off in the settings.
- Legal notice and privacy policy, in Settings → About and in the documentation.

### Fixed (beta)
- Games whose executable requires administrator rights now start (Windows asks for confirmation).
- A cover lost with the connection is asked for again.
- "Original cover" no longer removes the downloaded cover: it only forgets the one the player chose.
- A missing sound file can no longer make Hurbex read freed memory (miniaudio, found by AddressSanitizer).
