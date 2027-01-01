**English** · [Français](roadmap.fr.md)

# Roadmap

What comes when. The requirements of v1, v1.1 and v1.2 are in [product.md](product.md); those of the
later versions are here. The reasons behind the order are in [decisions.md](decisions.md). What
changed in each released version: [CHANGELOG.md](../CHANGELOG.md).

**Vision**: Hurbex is the one place where a PC player organises their library, finds their
friends, manages their launchers and gets their games from community-fed sources.

**Rules of this roadmap**

- Dates are targets, not promises: a version ships when its checklist is green, never by
  sacrificing the tests or the budgets (memory, CPU, 60 fps, first frame under 1 s).
- About one step a month; each month is cut into visible steps (one step = one work session =
  one commit).
- Each version keeps everything that already works; the social module stays optional
  (`HURBEX_WITH_SOCIAL`): without it, Hurbex works offline.
- Each requirement has an ID (`F-XX-nn`), cited by the code and the tests.

## Overview

| Target | Version | Theme | Priority |
|---|---|---|---|
| 5 December 2026 | **v1.0** | Public beta: the library | Critical |
| December 2026 | **v1.0.x** | Beta follow-up, error reports | Critical |
| End of January 2027 | **v1.1** | Online: accounts and friends | High |
| February 2027 | **v1.2** | Wishlist, with the best legal deal | High |
| March 2027 | **v1.3** | Join a friend in game, emulators | High |
| April 2027 | **v1.4** | Consolidation (beta feedback) | High |
| May 2027 | **v1.5** | Launcher manager | Medium |
| June → August 2027 | **v1.6** | Acquisition engine (sources, downloads, installation) | High |
| September → November 2027 | **v2.0** | Hurbex on Linux and macOS | High |
| December 2027 → | **v2.x** | Community ecosystem, mobile app | Progressive |

**Prepared from now on**: no Windows code outside `src/adapters/windows`, the other adapters and
the platforms; `src/core`, `src/services` and `src/ui/logic` include no Windows header. Every new
Windows feature goes through a port of `core`. That way v2.0 will replace adapters instead of
rewriting Hurbex.

---

## v1.0 — Public beta (5 December 2026)

Done in the code (version 1.0.0, CI green, signed installer); the tag `v1.0.0` and the website
remain, on the same day.

The library of installed games from 10 stores and local folders, direct launch, launchers closed
automatically, update badge, game page and properties, sessions and recap, save copies, search,
collections, statistics, local profile with badges and share card, data export, notifications,
settings (including the interface size), English and French, game descriptions translated automatically between English and French (MyMemory, kept
for everyone and on the PC), sounds, Windows installer, Hurbex updates.

**Exit criterion**: a player installs Hurbex, their games appear and launch without technical
help — the acceptance scenarios of [product.md](product.md#8-acceptance-v1), on 3 modest PCs.

## v1.0.x — Beta follow-up (December 2026)

Small fix releases (1.0.1, 1.0.2…), delivered by the built-in update. Requirements F-RA-01 to 04
are in [product.md](product.md#613-reports-and-help). The local log is done; "Report a problem" comes
in v1.1, the crash report (sent only with the player's consent) and the player guide in v1.4.

Every week the beta feedback is sorted: blocking → 1.0.x, the rest → v1.4. Targeted tests: paths
with accents, spaces, non-Latin characters, network drives.

- **1.0.1 — Controllers** (brought forward from the later features, asked by players): every
  controller SDL3 knows (Xbox, PlayStation, Nintendo, most others), several at once, without
  DS4Windows; navigation on every screen, the PS / Guide button brings Hurbex to the front,
  controller hints, the controllers and their battery in the header. Hurbex only reads the
  controllers while it is in front or waiting; it stops during a game.
  Also in 1.0.1 (released 2026-12-15): the selected game's picture behind Home (chosen per game:
  banner, cover, own picture or none), Home's info panel that can be hidden, covers without the
  game's name, Home back to 60 fps on the reference PC; the menu music is put aside.
- **1.0.2 — Fix** (released 2026-12-15): no more white frames around Home's panels after using a
  controller.
- **1.0.3 — Saves and what's new** (released 2026-12-25): the saves of a game are really copied after
  each session, and the recap says so. After an update, the first start shows once its number and
  what it changes (the changelog ships with the app: it also works offline). An update
  put off with "Later" stays in Settings > About, with an Install button.
- **1.0.4 — Fixes** (2027-01-01): the path of a local game no longer goes online; favorites, hidden
  games and order come back with the game; a game cut by a shutdown is counted; double click,
  Escape and the demo's "Delete all my data" fixed; Windows' display scale followed.
- **Controller bridge for games** (optional, in a later version, to be decided): a PlayStation or other controller seen by
  games as an Xbox controller, without DS4Windows, through a virtual controller driver
  (ViGEmBus or its successor; administrator rights once, only if the player turns it on).
  Never inside a game, never around an anti-cheat.
- Later: an assistant for controllers SDL3 does not know, a smaller SDL3.

**Exit criterion**: no blocking bug open, budgets checked on 3 modest PCs.

---

## v1.1 — Online: accounts and friends (end of January 2027)

Login with Discord or with an e-mail and a password, online profile with an optional
photo, friends, remove or block a player, "Playing" presence, chat, invitations, planned games, a friend's library when they make it public (F-AM-18),
Shelf view (switched off for now), public profile link, account
deletion. Everything local keeps working if the server is down. A privacy policy is published
first.

Only the profile, the presence and what the player chooses to share go online: the library and
the sessions stay on the PC, with no sync (F-PL-08). Requirements: [product.md](product.md)
(sections 6.1, 6.8).

**Play in private**: the player can stop showing what they play, for every game or for one game
only (F-AM-11, F-AM-12). A hidden game is filtered on the PC before anything is sent: the server
never knows it, friends just see "online".

**Done, on the PC only (nothing is online yet)**: login by e-mail and with Discord, profile and photo,
friend requests, invitation link, remove and block, presence with the games hidden from friends, Friends
page and column on Home, chat, groups, invitations, planned games, public player page, account deletion;
on the server side (`server/`), the live connection, presence, messages and groups.

**Left to do, in this order (one step at a time)**:

1. **Safe messages and invitations**: delete one's own message; a message written offline is never lost,
   a new message is always signalled; "Later" is no longer a refusal, an invitation expires; a player
   does not end up in a group with somebody they blocked; a maximum size for everything an account can
   write.
2. **Server: friends and profiles**, and fewer questions to the server while the live connection works.
3. **Reliable game tracking**: the PC's sleep no longer counts as playtime, a game started by a small
   program is followed properly, a newly installed game appears without restarting Hurbex, a database
   error no longer closes Hurbex, an update never comes during a game.
4. **Window and Home**: the close button minimizes Hurbex to the tray (F-NO-02, F-NO-03), Home offers
   first to resume the last game, no empty or misleading block (friends' activity, compared playtime,
   "Join").
5. **Texts and help**: "Report a problem" (F-RA-02), an accurate privacy policy, a website that promises
   only what exists.
6. **Going online** for the server and the database, then acceptance with two real accounts.
7. **Release of 1.1**.

**Live connection (before 1.1 is released)**: the trials between players use a small server on the
developer's PC, and Hurbex asks it for news every few seconds. The real server keeps a WebSocket
open instead: messages, presence and invitations arrive at once, with less traffic. Asking every few
seconds stays as the fallback when the connection drops. The idle budget holds (0 % CPU, no frame
drawn), and the security rules of the tables apply to what the connection sends too.

**Exit criterion**: two players create an account, add each other, see each other play, invite
each other and see what the other shares; everything local works with the server down.

---

## v1.2 — Wishlist (February 2027)

The games the player wants, with the best legal deal, moved from v1.1 so that accounts and friends
ship first. Requirements: [product.md](product.md) (section 6.10, F-WI-01 to 04).

**Steps (one per session)**: 1. the Wishlist screen and adding a game by its name · 2. the best legal
deal (GG.deals, credited with a link) · 3. release and sale alerts, per game · 4. the wishlist shown to
friends, if the player wants it · 5. acceptance.

**Exit criterion**: add a game by its name, see its best legal deal and open it, get an alert when it
goes on sale; a friend sees the wishlist only when it is shared.

---

## v1.3 — Join a friend, emulators (March 2027)

### Join a friend in game

Knowing how each game is played in detail (online, local, co-op; solo or not came with v1.1), and
"Join" at the level each game and store allow: join the session itself through Steam's official links when the
friend's session is joinable, otherwise launch the game and finish from its own friends list;
nothing for solo games. Details: [product.md](product.md#681-what-join-means) (F-AM-06 to 08).

### Emulators

Games played through an emulator (Dolphin, RetroArch, PCSX2, DuckStation, PPSSPP…) appear in the
library like any other game.

| ID | Requirement |
|---|---|
| F-EM-01 | Emulated games appear in the library like the others (cover, page, playtime, collections) |
| F-EM-02 | The player chooses each emulator's executable and the games folders per system |
| F-EM-03 | Games detected by file extension (.iso, .chd, .rvz, .nds, .gba, .m3u for multi-disc…), folders watched |
| F-EM-04 | Play launches the emulator with the game in one step (for example `Dolphin.exe -b -e "{rom}"`, `retroarch.exe -L <core>.dll "{rom}"`), full screen when asked; playtime follows the emulator's process |
| F-EM-05 | Each emulator is a data profile (`assets/emulators/<name>.json`: executable, command template, systems, extensions, save folders): adding an emulator = adding a profile, no new code |
| F-EM-06 | Per game: another emulator or RetroArch core, extra arguments |
| F-EM-07 | System label on the cover ("GameCube · Dolphin") and game information for the right system |
| F-EM-08 | Emulator saves (memory cards, save states) copied like the other games' saves |
| F-EM-09 | Hurbex never provides, downloads, searches for or links to ROMs, BIOS or firmware — always |

In the code: one new platform, `src/platforms/emulators` (one `IPlatform`).

**Customisation** if time allows (otherwise v1.4): themes chosen by the player, a more personal
profile.

**Exit criterion**: join a friend in a joinable Steam game; launch a GameCube game and a PS1 game
from the library, with playtime and the save copied.

---

## v1.4 — Consolidation (April 2027)

Deliberately flexible: **the priorities come from the feedback of the beta and of v1.1 to v1.3**.
Nothing is invented just to fill the number. Leads, sorted at the start of the month:

- **Library**: advanced filters (store, genre, game mode, never played), sort by date added and
  by genre, smart collections (rule-based), customisable display, better metadata correction.
- **Games found without a store, by themselves** (to think through first): Hurbex suggests the
  games it finds on the PC outside the stores, with signs left by the games themselves, read on
  the PC (UnityPlayer.dll and a `*_Data` folder, Unreal's `Engine\Binaries`, a Godot `.pck`,
  itch.io's `.itch.toml`, GOG's `goggame-*.info`), only in the usual places (`C:\Games`, the
  first level of each drive). The player confirms each suggestion. Never a scan of the whole
  disk (disk and CPU budgets), never the names of the PC's folders sent online (privacy):
  SteamGridDB only gives the pictures afterwards.
- **Friends of Steam and Epic** (F-AM-03, moved from v1.1): sign in on the store's own page, then
  find the friends who already use Hurbex; the others get the invitation link, sent by the player.
  Steam first (its friends list must be public), then Epic (only friends who also accepted Hurbex).
- **Moved from earlier versions**: FPS and the display over the game (F-SE-05), Discord status
  (F-NO-06), crash report and player guide (F-RA-03, F-RA-04), linked store accounts, Steam alone first
  (F-LA-09), friends' activity and compared playtime (F-AM-15, F-AM-04).
- **Social**: custom statuses, activity history shared according to permissions, richer
  profiles.
- **Stronger e-mail login**: two-factor authentication, a check against leaked passwords.
- **Languages**: new `ui/i18n/<language>.json` files, open to contributions.
- **Experience**: performance, transitions, navigation, reported fixes.

**Exit criterion**: beta feedback handled, no regression, budgets checked, new features
documented.

---

## v1.5 — Launcher manager (May 2027)

Hurbex already detects the games and already manages starting and closing the launchers. v1.5
adds **a layer that manages the launchers themselves**, in **Settings › Launchers** (it extends
the Platforms page, F-LA-08).

| ID | Requirement |
|---|---|
| F-LM-01 | Launchers detected: Steam, Epic, GOG Galaxy, Ubisoft Connect, EA app, Battle.net, Xbox, Riot, HoYoPlay, Rockstar; state (installed, open, starts with Windows), version, folder |
| F-LM-02 | Fix the path of a launcher installed elsewhere (Hurbex looks elsewhere, it moves nothing) |
| F-LM-03 | Preferences per launcher: never at start-up, close after the game or leave open, launch mode (direct executable or official command) |
| F-LM-04 | Launch parameters of the launcher (documented official arguments, for example `-silent` for Steam) |
| F-LM-05 | Launcher update: Hurbex reports it when the provider allows it and **delegates** it to the provider's official mechanism; it never replaces a launcher's files |
| F-LM-06 | Game updates: separate from the launcher's, always done by the launcher ("Update" badge, already in v1) |
| F-LM-07 | Memory used by each open launcher, and "Close" in one click (never during a game) |

In the code: a `src/services/launchers` service, built on the existing `IPlatform`s (each
platform already knows where its launcher is).

**Exit criterion**: the main launchers are detected and managed without replacing their
proprietary features; updates are delegated to the providers.

---

## v1.6 — Acquisition engine (June → August 2027)

Hurbex no longer only lists the installed games: it lets players **get and install** them from
community-fed sources, on Hydra's model, simpler and more automatic. Hurbex hosts no game file.

### How it works

1. **A game is listed by default** in Hurbex's Catalogue (name, cover, description, publisher,
   editions — from IGDB, like the library).
2. **A direct download link can be added to it**; everyone can then download the game from that
   link.
3. Links come from **sources**:
   - **built-in sources**, added upstream by the project; an API (Supabase server function)
     fetches them regularly and merges them into the Catalogue;
   - **community sources**, added by players (URL of a JSON manifest, a format inspired by
     Hydra's), or a link added directly on a game's page.
4. The player picks a source, confirms, and Hurbex does the rest: download, check, extraction,
   analysis, installation, added to the library.

### A. Catalogue

| ID | Requirement |
|---|---|
| F-CA-01 | **Catalogue** screen: search a game that is not installed, see its page (information, screenshots, editions) |
| F-CA-02 | On the page: the available links, with source, size, version, edition, date, state |
| F-CA-03 | "Get" when at least one link exists; otherwise "Add to my wishlist" |
| F-CA-04 | Add a direct link on a game's page (account needed) |

### B. Sources

| ID | Requirement |
|---|---|
| F-SO-01 | Built-in sources, fetched by the project's API (server function) |
| F-SO-02 | Add a source by URL or by importing a JSON manifest |
| F-SO-03 | Refresh, turn off, remove a source; see its origin, history and state (available or not) |
| F-SO-04 | Report a source or a link (broken, fake, dangerous) |
| F-SO-05 | Versioned manifest format, strictly validated (JSON schema); an invalid manifest is refused as a whole |
| F-SO-06 | Removing a source never removes a game already installed |

### C. Game matching

| ID | Requirement |
|---|---|
| F-MA-01 | Recognise the same game under several names ("The Witcher 3", "The Witcher 3: Wild Hunt", "Witcher 3 Complete Edition") from the IGDB ID, the normalised name, the publisher, the platform |
| F-MA-02 | Tell apart the editions and versions of the same game |
| F-MA-03 | Uncertain match: proposed to the player, who confirms or corrects it |

### D. Downloads

| ID | Requirement |
|---|---|
| F-DL-01 | Direct HTTP/HTTPS (WinHTTP, already used; resume through byte ranges) |
| F-DL-02 | BitTorrent (magnet links and .torrent files) |
| F-DL-03 | Pause, resume, queue, speed limit, automatic retry after a cut |
| F-DL-04 | Tasks kept in SQLite: they resume after a restart or a crash |
| F-DL-05 | During a game: downloads paused or slowed down (setting), so the game is not disturbed |

### E. Archives

| ID | Requirement |
|---|---|
| F-AR-01 | Formats: ZIP, 7Z, TAR, GZ, multi-part archives |
| F-AR-02 | Format detection, integrity check (SHA-256 hash when the source gives one) |
| F-AR-03 | Disk space checked first; temporary files cleaned up afterwards |
| F-AR-04 | Safe extraction: no file written outside the target folder (`..`, absolute paths and links refused) |

### F. Analysis and installation

| ID | Requirement |
|---|---|
| F-IN-01 | Folder analysis: executables, official installer if any, dependencies (DirectX, VC++), secondary executables |
| F-IN-02 | Main executable proposed; the player can correct it (like F-PL-03) |
| F-IN-03 | Game with an installer: started only after the player confirms, never silently |
| F-IN-04 | Final folder chosen by the player (default `Hurbex Games`); game added to the library with its metadata, ready to launch |
| F-IN-05 | Uninstall a game obtained through Hurbex, with a safety copy of its saves first |

### The full path

```
Catalogue → source chosen → confirmation (source, destination, size)
  → download (HTTP / BitTorrent) → check and extraction
  → analysis and installation → library (ready to play)
```

### Cut into three months

| Month | Steps | Delivered |
|---|---|---|
| June 2027 | Downloads (HTTP then BitTorrent), persistence, Downloads screen | internal |
| July 2027 | Manifest format, built-in sources and server API, community sources, Catalogue, game matching | internal |
| August 2027 | Archives, analysis, installation, full path, reporting, acceptance | **public v1.6** |

### Code and libraries (to confirm at that time)

- New modules: `src/services/acquisition` (sources, matching, path), `src/services/downloads`,
  `src/services/install`, `src/adapters/torrent`, `src/adapters/archive`; on the server, tables
  `sources`, `catalog_links`, `reports` (RLS) and a `sources-sync` function.
- HTTP: **WinHTTP**, already there (rather than libcurl: no duplicate).
- BitTorrent: **libtorrent-rasterbar** (BSD licence); its size must be measured, the installer
  must stay under 25 MB.
- Archives: **libarchive** (BSD licence) for ZIP, 7Z, TAR and GZ; multi-part RAR to be checked
  (the official decompressor is not under a free licence).

### Security and trust

- A community source is **untrusted** data until validated.
- No script from a source is ever run automatically; confirmation before any installation.
- Hashes and signatures checked when they exist; a clear warning otherwise.
- Controlled extraction (F-AR-04); downloaded files scanned by Windows Defender before
  installation.
- History of operations (what, from where, when).
- A reported source or link can be removed; a takedown procedure is published for rights
  holders.

**Exit criterion**: a player picks a game in the Catalogue, downloads it from a source, and Hurbex
extracts, checks, installs and adds it to the library with no manual step; an interrupted download
resumes after a restart.

**To update at that time**: the "Installed games only" principle of [product.md](product.md) (the
Library stays the installed games, the Catalogue shows the games that can be obtained), the
"Never" table, `AGENTS.md`, [privacy.md](privacy.md) and [legal.md](legal.md).

---

## v2.0 — Hurbex on Linux and macOS (September → November 2027)

The same application, the same screens, the same account and the same friends on Windows, Linux
and macOS. The Windows version loses nothing and keeps its budgets.

### What changes in the code

| Part | Windows (today) | Linux | macOS |
|---|---|---|---|
| Window and rendering (RmlUi) | Win32 + Direct3D 11 (kept) | SDL3 + OpenGL or Vulkan | SDL3 + Metal or OpenGL |
| Network | WinHTTP | libcurl | libcurl (or NSURLSession) |
| Images | WIC | portable library (to choose) | same |
| Share card (text, drawing) | Direct2D / DirectWrite | FreeType (already used by RmlUi) | same |
| Update signatures | CNG | OpenSSL or libsodium | same |
| Login token | DPAPI | Secret Service (libsecret) | Keychain |
| Notification icon | Tray | StatusNotifierItem | Menu bar |
| FPS and HUD | PresentMon (no injection) | to study, otherwise no FPS | to study, otherwise no FPS |
| Sound, SQLite, JSON, Discord | miniaudio, SQLite, yyjson | same | same |
| Compiler | MSVC | GCC or Clang | Apple Clang (Intel and Apple Silicon) |

The rule does not change: never inject into a game, so no FPS on a system where it cannot be
measured without injection.

### Requirements

| ID | Requirement |
|---|---|
| F-OS-01 | Linux: Steam (native and Proton), Heroic (Epic, GOG, Amazon), Lutris, Bottles, local folders |
| F-OS-02 | macOS: Steam, Epic, GOG Galaxy, Battle.net, local folders (`.app` applications) |
| F-OS-03 | Each store of a system = one `IPlatform` in `src/platforms/<name>`, as on Windows |
| F-OS-04 | Same account, same friends, same "Playing" presence on the three systems |
| F-OS-05 | Installation without administrator rights; built-in Hurbex updates on each system |

### Cut into three months

| Month | Steps |
|---|---|
| September 2027 | Build Hurbex with Clang and GCC, CI on the three systems, missing ports in `core`, RmlUi SDL3 backend |
| October 2027 | **Linux**: adapters, platforms (Steam, Heroic, Lutris), AppImage or Flatpak package |
| November 2027 | **macOS**: adapters, platforms, signed and notarised `.dmg` package |

Linux comes before macOS: more PC players, the Steam Deck, free distribution.

**To decide at that time**: the Apple Developer account (about $99 a year, needed for macOS to
open the app without a warning); acquisition (v1.6) on Linux and macOS, where most Windows games
run through Proton or Wine; a reference Linux PC and Mac for the budgets.

**Exit criterion**: on Linux and on macOS, install Hurbex, see the installed games, launch them,
track playtime and find friends, within the same budgets as on Windows.

**To update at that time**: `AGENTS.md` ("Windows 10/11 64-bit" and the stack), the "macOS and
Linux" line of the "Never" table in [product.md](product.md), [architecture.md](architecture.md),
[development.md](development.md).

---

## v2.x — Hurbex ecosystem (from December 2027)

Each block will become a version (v2.1, v2.2…), in the order chosen at that time.

- **Source community**: public directory of sources, presentation pages, manifest versioning,
  moderation, change history, reliability indicator (working links, reports).
- **Community hub**: customisable public profiles, shareable libraries and collections, favourite
  games, reviews and ratings, community recommendations.
- **Advanced statistics**: per week and per month, yearly review, personal goals, comparison with
  friends (shared data only).
- **Wishlist and recommendations**: games to watch, availability (a link arrives in the
  Catalogue), recommendations by genre, notifications on conditions.
- **Mobile app** (below): the library, the statistics, the friends and the downloads of the PC, from the
  phone.
- **Cloud saves** (below).
- **Others**: TV mode (controllers came in 1.0.1), library import, F12 screenshots, full artwork (logo; the banner behind Home came in 1.0.1),
  donations.
- **Beyond PC games** (leads, not priorities): software library, media.

### Mobile app

Hurbex on the phone (Android and iPhone), with the same account: the library in the pocket, and the PC
at a distance. PC games do not run on the phone: a download started from the phone happens on the PC.

| ID | Requirement |
|---|---|
| F-MO-01 | The whole library on the phone: covers, game pages, search, collections, favourites; changes made on the phone reach the PC |
| F-MO-02 | Statistics: playtime, sessions, recaps, badges and level |
| F-MO-03 | Pick a game in the Catalogue (v1.6) and start its download on the PC; follow it, pause it, resume it |
| F-MO-04 | PC off or asleep: the request waits and starts when Hurbex is back on the PC |
| F-MO-05 | Friends: presence, chat, invitations, planned games, with notifications on the phone |
| F-MO-06 | Wishlist and its release and sale alerts |
| F-MO-07 | Linking a phone to a PC is optional, off by default and confirmed on the PC; a lost phone is unlinked from the PC or from the account |

**To decide at that time**:

- **How the phone sees the library.** Today the library and the sessions stay on the PC, with no sync
  (F-PL-08). Either a private copy on the server (readable with the PC off, but personal data goes
  online), or a direct link to the PC (nothing stored online, but the PC must be on).
- **The technology**: the Windows interface (RmlUi) is not made for phones; either the C++ `core` shared
  under a mobile interface, or a separate app that talks to the same server.
- **Distribution**: Google Play (about $25 once) and the App Store (Apple Developer account, about $99 a
  year, shared with macOS). Their rules may refuse the downloads part (F-MO-03): to check before coding it.

**To update at that time**: F-PL-08 in [product.md](product.md), [privacy.md](privacy.md),
[legal.md](legal.md), [architecture.md](architecture.md), `AGENTS.md`.

### Cloud saves

Only for games without a store cloud (local folder, emulators, stores without sync), never for
games already synced by their launcher:

| ID | Requirement |
|---|---|
| F-SC-01 | Optional, off by default, needs an account |
| F-SC-02 | Sent after the local end-of-session copy, only when the save changed (hash); files compressed |
| F-SC-03 | Never for a game already synced by its launcher (Steam Cloud…) |
| F-SC-04 | Restore with a safety copy first; on a conflict between two PCs, the player chooses |
| F-SC-05 | The last 2 or 3 versions kept per game, quota per player shown |

Storage: Supabase Storage (a private folder per player, access rules), the database keeping only
the index (game, date, size, hash); behind a port, so it can move to Cloudflare R2 or Backblaze B2.

---

## Release checklists

| Version | To tick before release |
|---|---|
| v1.0 | Installation and launch · reliable detection · stable library · budgets on 3 modest PCs |
| v1.0.x | No blocking bug |
| v1.1 | Secure authentication · sessions · friend requests · privacy · account deletion · messages limited and deletable · trial with two real accounts · everything local works with the server down |
| v1.2 | Only legal deals, GG.deals credited · alerts tested · wishlist hidden from friends when the player chooses |
| v1.3 | Join tested on Steam · two emulators tested · no ROM provided |
| v1.4 | Beta feedback handled · regressions fixed · performance checked · new features documented |
| v1.5 | Launchers detected · integrations tested · paths handled · updates delegated |
| v1.6 | Sources validated · resumable downloads · safe extraction · executable analysis · automatic adding · recovery after a crash · installer < 25 MB |
| v2.0 | Acceptance passed on Linux and macOS · budgets measured on the three systems · no regression on Windows · installation without administrator rights |

## Principles behind every decision

1. **Centralisation**: one place for the whole library.
2. **Interoperability**: work with the launchers, not replace them.
3. **Automation**: fewer manual steps.
4. **Community**: players enrich the ecosystem.
5. **Security**: sources, files and operations under control.
6. **Modularity**: each domain has its module and interfaces, independent of the user interface.
7. **Lightness**: every version respects the budgets.
