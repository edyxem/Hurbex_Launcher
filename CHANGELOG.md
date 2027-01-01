**English** · [Français](CHANGELOG.fr.md)

# Changelog

What changes in each version of Hurbex, for players. Format inspired by
[Keep a Changelog](https://keepachangelog.com); versions follow [Semantic Versioning](https://semver.org).

## 1.1.0 — coming

### Added
- A Hurbex account, optional: with Discord, or with an e-mail and a password. Without one, Hurbex
  works as before. Everything is in Settings > Account, even deleting the account.
- Friends: add them by name or send them an invitation link. See who is playing, and what, right
  from Home.
- Messages with your friends, and groups (up to 20 players) to talk or play together. A message
  written without a connection leaves by itself later, and you can delete yours for everyone.
- Invitations to play, for multiplayer games, and games planned at a set time.
- A profile photo, if you want one: the one from Discord or a picture from your PC.
- Your library and your figures (level, playtime, badges) can be shown to your friends, with the
  games you have in common. Private as long as you change nothing.
- A game can be hidden from your friends only: right-click > Hide from my friends. You keep it in
  your library.
- The view of Home you choose (carousel or grid, V key) is remembered.
- Your player page on hurbex.games, if you turn it on: your username, and what you made public, for
  the people who have the link (Settings > Account).
- Remove a friend or block a player: they are not told.
- Playtime now counts too when a game is started without Hurbex.

### Changed
- The Statistics page is clearer: your main figures at the top, compared with the period before, then
  one card per game with its time and its sessions.
- A hidden game is no longer named anywhere: not in the statistics, the profile or the
  notifications, nor on your friends' side.
- Hurbex opens faster, takes less memory with a big library and makes the processor work less;
  edges, small covers and icons are smooth.
- During a game, Hurbex gives almost all its memory back to the game, the graphics card's included.

### Fixed
- A game no longer gets the pictures of another one with a close name (GTA VI, for example).
- The recycle bin and the Windows folders are no longer taken for games.
- The start time shows properly when you open Hurbex during a game.
- Starting a second game while the first one still runs: both run, and Hurbex goes back to sleep
  instead of staying open.

## 1.0.4 — 2027-01-01

### Fixed
- Privacy: to find the cover of a game added from a folder, Hurbex now sends only its name.
- Favorites, hidden games and "My layout" come back with the game when it was uninstalled, or
  when its disk was unplugged. They were lost for good.
- If Hurbex or the PC stops during a game, the time played is counted at the next start. If the
  game is still running, Hurbex follows it again.
- An uninstalled game keeps its name in the statistics, the profile, the notifications and the
  export of your data, which now also holds its note.
- Home: a double click on the chosen game starts it, as written at the bottom. Its page opens with
  "See the full page" or a right click.
- Page of a game: Escape and B go back again after a click on a button.
- Hurbex follows the display scale of Windows: on a screen set to 125 % or more, it was too small.
- "Delete all my data", used from the demo, deletes only the demo.

## 1.0.3 — 2026-12-25

### Added
- The screen shown at the end of a game says "Saves copied" once the automatic copy has succeeded.

### Fixed
- The saves of a game are now really copied after each session, as announced since 1.0.0: until
  now only the "Copy now" button made a copy. The game needs its saves folder (game page), and
  "Copy the game saves" must be on in the settings (it is by default). No new copy when the saves
  did not change.
- The Saves tab no longer lists old automatic copies whose files Hurbex has already deleted.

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
