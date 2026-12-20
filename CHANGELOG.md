**English** · [Français](CHANGELOG.fr.md)

# Changelog

What changes in each version of Hurbex, for players. Format inspired by
[Keep a Changelog](https://keepachangelog.com); versions follow [Semantic Versioning](https://semver.org).

## Lamine10x's fork, on top of 1.0.2

Everything of version 1.0.2 below, and:

### Added
- **Intro video** when Hurbex starts, before the logo: skipped by any key, click or controller
  button; "Intro video" in Settings turns it off; its sound follows Interface sounds.
- Home **Row view** (third view, V or the toolbar): large covers on one line, the one you stop on
  growing; the chosen game's picture at the top right fades into your own wallpaper; its name, Play
  and Favorite below, and its hub on the other side: your captures (Steam, Xbox Game Bar, read on
  the PC), the game's Steam news, "Where I was", last game, playtime and save copies.
- Your own static wallpaper for Home (Settings > Look). While it is set, the pictures of the games
  stay off behind the carousel and the grid, unless you turn them on.
- Featured and Alerts: news from public RSS / Atom feeds, by subject, on Home and on a page of its own.
- Store tab: links to the official stores, and your own; local time, date and battery in the header.
- Session recap: the game's banner over the background and its cover beside its name; the average
  FPS is always shown ("not measured" when it could not be read), with the 1% low when known.
- "Edit the visuals": each cover keeps its own Home background. Choose a cover, then its background;
  coming back to that cover brings its background back. The sets you leave are listed at the top of
  the window (12 per game): one click shows both again, the cross forgets a set.
- The PS / Guide button works during a game, as on a console: Hurbex shows Home with the game marked
  "Running"; press it again, or Resume, to go back. The game goes on behind Hurbex, it is not frozen.
  Only when Hurbex is in full screen; in a simple window it leaves the button alone.
- Starting another game while one runs asks first, closes the first one, then starts the second. A
  game that does not close can be forced to.
- "Close the game" on the running game: the button next to Resume, or the game's menu.

### Changed
- The intro video is now in 4K: the logo and its slogan are sharp on a big screen.
- The button the controller chose and the selected game have a rounded glass edge, not a white ring.
- With a controller: Down from the games reaches Play and the hub (Row view) or the news; LB / RB
  go through Home, Statistics, Featured and Store; R3 on Home changes the view (elsewhere it still
  opens the profile); Up from the games goes straight to the view buttons.

### Fixed
- With a controller, the game menu opens next to the chosen card in every view, and a screen just
  opened starts on its own buttons, not on the header's.
- The news panel opens above the rest of Home; no more white frame on the launch screen.

## 1.0.2 — 2026-12-15

### Fixed
- After using a controller, white frames no longer appear around the panels of Home (info panel,
  carousel, toolbar…), even back with the keyboard or the mouse. Only the button the controller
  chose has a white ring, and only while the controller is in use.

## 1.0.1 — 2026-12-15

### Added
- Controllers: Xbox, PlayStation (DualShock 4, DualSense), Nintendo (Switch Pro, Joy-Con) and most
  other controllers drive Hurbex, recognised automatically, several at once, wired or wireless,
  without DS4Windows. The arrows move through the games and every screen, Cross / A confirms,
  Circle / B goes back, LB / RB switch the tabs, LT / RT and the right stick scroll, Triangle / Y
  searches, Start opens the settings. On Nintendo controllers the buttons keep their own places.
- The PS / Guide / Home button brings Hurbex to the front.
- The shortcut hints under the games show the buttons of the controller in use.
- The connected controllers in the header, with their battery; a notification when one is low.
- Thanks to Lamine10x, whose fork of Hurbex showed the way for the focus moves and scrolling.
- The selected game's picture behind Home, sharp and fading from one game to the next; a switch
  in Settings > Animations and sounds. In "Edit the visuals", each game chooses its own: its banner, its cover, a
  picture from the PC or none.
- Home's info panel can be hidden and shown again (I key, L3 on a controller, or the button in the
  toolbar); the games then take the whole width. Shown by default, the choice is remembered.

### Changed
- Covers show only their picture, without the game's name, on Home, the game page and the
  profile; the name stays on games that have no cover yet. The reflection under the carousel is
  the cover upside down.

### Fixed
- Home is smooth again (60 fps) on modest PCs.
- README: the command to try Hurbex with fake games is `--demo`.

### Removed
- The menu music is put aside for now: its switch is no longer in Settings.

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
- English and French, interface sounds, tray icon.
- Export of the player's data as JSON and CSV.
- Start-up screen: the Hurbex logo fades in on black while Hurbex loads, instead of a white window.
- Launch screen: the game's cover above its name, on a background in the colour of the cover.
- Profile: the banner of the most played game at the top (SteamGridDB), or the colour of its cover.
- Game page: the game's banner at the top, or a glow in the colour of its cover.
- Game descriptions translated automatically between English and French (MyMemory), marked as such.
- Games folders and the saves folder of a game are chosen in the Windows folder window
  (several games folders at once), instead of typing their path.
- Notifications can be deleted one by one (the cross) or all at once ("Clear all").
- "Delete all my data" in Settings, with a confirmation; the copies of game saves are kept unless
  the player asks otherwise.
- Game pages: genres shown in the player's language, descriptions asked again after a change of
  language, and no more HTML codes (such as &#39;) in translated texts.
- Full screen window without the Windows title bar: Hurbex's own bar (minimise, simple window,
  close) comes down when the mouse touches the top of the screen. The simple window has the
  Windows title bar; its "maximize" button returns to full screen; the choice is kept. Full screen
  comes back after a game, even if the game changed the screen resolution.
- Windows installer, per user, without administrator rights.
- Updates: a new version of Hurbex is offered in the header and installed only when the player
  says so (never during a game), after checking its signature; can be turned off in the settings.
- The "Edit Artwork" window: names, SteamGridDB covers and banners, PC image, and reverting to original assets.
- Security fixes based on audit findings.
- A fix for image files that were being left open.
- Legal notice and privacy policy, in Settings → About and in the documentation.

### Fixed (beta)
- Games whose executable requires administrator rights now start (Windows asks for confirmation).
- A cover lost with the connection is asked for again.
- "Original cover" no longer removes the downloaded cover: it only forgets the one the player chose.
- A missing sound file can no longer make Hurbex read freed memory (miniaudio, found by AddressSanitizer).
