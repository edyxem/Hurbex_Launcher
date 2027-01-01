**English** · [Français](architecture.fr.md)

# Architecture

How the code of Hurbex is organised, and why. To build and run it, see
[development.md](development.md).

## 1. The big picture

Hurbex is one native Windows program (C++20), with one process and no DLL of its own. The
interface is written in RML/RCSS (HTML/CSS-like files) and drawn by RmlUi with Direct3D 11. A frame
is drawn only when something moves: when nothing changes, Hurbex uses no CPU at all.

The code follows a layered "ports and adapters" design: a pure core in the middle; everything that
touches Windows, the disk, the network or a store plugs into it through an interface (a *port*).

```
                        src/app  (creates and wires everything)
                           │
   ui/ (RML, RCSS, i18n) ──┤── src/ui  (one view-model per screen, MVVM)
                           │
                        src/services  (library, launch, sessions, saves, metadata…)
                           │
                        src/core  (domain types, events, event bus, ports)
                           ▲
            implemented by │
        src/platforms/*  (one folder per store)    src/adapters/*  (Windows, SQLite, HTTP, images, audio)
```

### Rules that keep the code maintainable

1. **Dependencies only go down**: ui → services → core. `core` includes nothing from Windows,
   RmlUi, SQLite or Supabase. Each module is its own CMake library with its public headers in
   `<module>/include/hurbex/...`, so a forbidden `#include` does not compile.
2. **One store = one module** implementing `IPlatform` (`detect`, `launch`, `needsUpdate`,
   `launcherProcess`, `closeLauncher`). It is registered in `src/app/Composition.cpp`; the rest of
   the code never knows its name.
3. **Modules talk through events**, not direct calls: `JeuDetecte` (game found), `JeuRetire`
   (game removed), `MiseAJourRequise` (update required), `PartieCommencee` / `PartieTerminee`
   (game started / ended), `SauvegardeCopiee` (save copied), `LauncherFerme` (launcher closed),
   `ConnexionChangee` (online / offline). The recap and the saves both listen to the end of a
   game, and neither knows the other. (The event names are French, from the first version.)
4. **The interface has no business logic**: each screen is a View (`ui/screens/*.rml` +
   `ui/styles/*.rcss`), a view-model in `src/ui` (data + actions, bound with RmlUi data binding),
   and the Model (services and core). Small pure rules of the interface live in `src/ui/logic`
   and are unit-tested without RmlUi.
5. **The UI never waits** for the disk or the network: that work runs on other threads, and
   `UiDispatcher` brings the results back to the UI thread.
6. **An optional module may be missing**: without the social module (CMake option
   `HURBEX_WITH_SOCIAL`, v1.1) Hurbex builds and works fully offline.
7. **Every module is tested with fakes** (fake store folders, fake database, fake network), so the
   tests run without a real game or a real store.

## 2. Folder map

### Repository root

| Path | Content |
|---|---|
| `src/` | All the C++ code, one CMake module per folder (details below) |
| `ui/` | The View: `screens/*.rml`, `styles/*.rcss`, `i18n/en.json` and `fr.json` (every displayed text) |
| `assets/` | Shipped with the app: `fonts/`, `icons/`, `images/`, `sfx/` (each with its licences), `online.json` (public Supabase address and anon key) |
| `tests/` | Catch2 tests, one file per subject, and `fakes/` |
| `supabase/` | Online part: SQL migrations (with Row Level Security) and Edge Functions |
| `server/` | The server of Hurbex (v1.1, not online yet): modules with an API, and the live connection ([its README](../server/README.md)) |
| `third_party/rmlui_backends/` | The official RmlUi 6.3 Win32 + DX11 backend, copied (MIT), with a few Hurbex changes listed in its README |
| `cmake/` | `HurbexModule.cmake` (`hurbex_module()` creates a module), `HurbexWarnings.cmake` (/W4 /WX, ASan) |
| `scripts/` | `setup.ps1` (tools), `dev.bat` (build console), `make_installer.ps1`, Python generators for the icon, sounds, icons and pre-drawn images |
| `installer/` | Inno Setup script (`hurbex.iss`) |
| `bench/` | The benchmark that checks the budgets (`run.ps1`, see its README) |
| `.github/` | CI: build, tests, AddressSanitizer and clang-tidy on Windows |
| `.vscode/` | Recommended VS Code settings, tasks and debugger |

### `src/core` — the domain (depends on nothing)

| File | Role |
|---|---|
| `Types.h` | `GameId`, `PlatformId` (the stores + Demo), `toKey`, `makeGameId` |
| `Game.h`, `Session.h`, `SaveCopy.h`, `Collection.h`, `Notification.h` | Domain types: an installed game, a play session, a save copy, a collection, a notification |
| `Events.h`, `EventBus.h` | Every event between modules; thread-safe publish / subscribe |
| `PlatformRegistry.h` | The registry of the stores |
| `Utf8Path.h` | Paths with accents read from the registry or JSON |
| `ports/` | The interfaces the outside world implements: `IPlatform`, `IStorage`, `ISystem`, `INetwork`, `IFolderWatcher`, `IStartupEntries`, `ICoverImages`, `IShareCard`, `IFilePicker`, `ISignatureCheck` |

### `src/services` — the logic

| Folder | Content |
|---|---|
| `library/` | `LibraryService` (merges all stores, keeps the player's choices), `LibraryQuery` (sorts, letter jump, search without case or accents), `GameSettings`, `CoverService` (covers and banners, downloaded or chosen by the player, and the tint of each cover, `CoverTint`) |
| `launch/` | `LaunchService` (launch, automatic "open the launcher" fallback, never closes a launcher during a game) and `GameProcessTracker` (finds the game started by its store, follows relaunches) |
| `sessions/` | `SessionService` (each session, total playtime), `PlayStats` (statistics), `Progress` (XP, levels, badges) |
| `saves/` | `SaveService`: copy, restore with a mandatory safety copy, keep 5/10/20 copies; `AutoSaveCopy`: the copy after each session (setting on, saves folder known, saves changed), on the background queue |
| `metadata/` | `MetadataService`: name, description, genres, solo or multiplayer, cover and banner through the Supabase function, cached locally (works offline once fetched) |
| `notifications/` | `NotificationService` (the list, kept in the database); `FriendsNotifier`: what the friends and groups do becomes notifications, told once, gone once dealt with |
| `journal/` | `Journal`: the technical journal, written by its own thread; `JournalEvents`: writes the events of the bus in it, without anything personal |
| `startup/` | `LauncherStartupService`: store launchers started with Windows, turned off or on only on request |
| `export/` | `DataExport`: the player's data as JSON and CSV |
| `update/` | `UpdateService`: asks GitHub for the latest release, compares versions, downloads the installer and checks its signature before it is run; `WhatsNew`: the notes to show once after an update, read from the changelog shipped with the app |
| `gamepad/` | `GamepadService`: the controllers' buttons become actions (repeat while held, Nintendo layout), copies made by DS4Windows hidden, low battery, only the PS / Guide button when Hurbex is behind |
| `social/` | Optional module (v1.1). `AccountService`: account with Discord, or an e-mail and a password (Supabase Auth), session renewed by itself; `OnlineFriends`: the friends of the server, asked every 3 to 60 s depending on what is on screen (a few bytes when nothing changed), messages kept while offline; messages, invitations and groups go through `server/`, which warns the others, or straight to the database when it is away; `LiveNews`: keeps the live connection with `server/`, which says when to ask at once; `DemoFriends`: the fake ones |
| `photos/` | `ProfilePhotos` (F-PL-10): the photo of the player (chosen, or taken from Discord) and the ones of their friends, kept as files on the PC; decides which one wins between the PC, the server and Discord. Works without the social module |

### `src/platforms` — one store per folder

All detect **installed** games only, from the store's own local files.

| Folder | Detection | Launch (fallback: open the launcher) |
|---|---|---|
| `common/` | `UninstallRegistry` (Windows "Apps & features" list) | `ExecutablePlatform`: starts an .exe, closes the launcher politely |
| `steam/` | `libraryfolders.vdf` + `appmanifest_*.acf`; update badge from the manifest state | `steam://rungameid/…` |
| `epic/` | `*.item` manifests in ProgramData | `com.epicgames.launcher://…?action=launch&silent=true` |
| `gog/` | Registry `GOG.com\Games\<id>` (DLC skipped) | The game's .exe with its launch parameters |
| `ubisoft/` | Registry `Ubisoft\Launcher\Installs\<id>` | `uplay://launch/<id>/0` |
| `ea/` | Apps & features (Electronic Arts) + `installerdata.xml` | The game's .exe |
| `battlenet/` | Apps & features (Blizzard) → product code | `Battle.net.exe --exec="launch <code>"` |
| `riot/` | `ProgramData\Riot Games` files | `RiotClientServices.exe --launch-product=…` |
| `hoyoplay/` | Registry (HoYoPlay) | The game's .exe |
| `rockstar/` | Registry `Rockstar Games\<title>` | The game's .exe |
| `xbox/` | `.GamingRoot` + `MicrosoftGame.config` + installed packages | `shell:AppsFolder\<AUMID>` |
| `local/` | Sub-folders of the folders the player chose, biggest .exe | The .exe |
| `demo/` | 50 fake games (`--demo`) | Nothing |

### `src/adapters` — technical access

| Folder | Content |
|---|---|
| `sqlite/` | `SqliteStorage` (`IStorage`): versioned schema with migrations, WAL mode |
| `windows/` | `WindowsSystem` (`ISystem`: processes, registry, URIs, start as administrator when Windows requires it), `AppPaths`, `SingleInstance`, `ProcessWatcher`, `FolderWatcher`, `ForegroundWatcher`, `StartupEntries`, `TrayIcon`, `FilePicker`, `ProcessStats`, `EcdsaSignatureCheck` (`ISignatureCheck`: update signatures, ECDSA P-256 with CNG), `DpapiSecretStore` (`ISecretStore`: the login session, encrypted by Windows) |
| `http/` | `WinHttpNetwork` (`INetwork`): HTTPS on a dedicated thread, with Windows' own TLS; `WinHttpLive` (`ILiveConnection`): the live connection (WebSocket), without a thread that waits |
| `images/` | `WicImageDecoder` and `WicCoverImages` (covers, WIC), `WicPhotoImages` (profile photos: small JPEG, round picture), `ShareCardRenderer` (share card, Direct2D + DirectWrite) |
| `audio/` | `SoundPlayer` (miniaudio, preloaded sounds) |
| `gamepad_sdl/` | `SdlGamepads` (`IGamepads`): SDL3's controller part on its own thread, the only module that includes SDL |
| `presentmon/`, `discord/` | `FpsMonitor` (FPS without injection) and `DiscordPresence` (Discord status): planned, skeletons today |

### `src/ui` and `src/app`

| Path | Content |
|---|---|
| `src/ui/*ViewModel` | One view-model per screen: Home, Game, Session, Stats, Profile, Settings, Platforms, Welcome, Notifications, Palette (search), Nav (header) |
| `src/ui/HomeCollections`, `HomeDrag`, `HomeDice` | Parts of the Home view-model, each in its own file: the collections and the menu of a game, moving a card, the dice |
| `src/ui/Toast`, `PlayTogether`, `FriendsKit` | Shared by several view-models: the short message at the bottom, the games to invite to and the choice of hours, what the friends screens need |
| `src/ui/Translator`, `TranslatingSystemInterface` | Load `ui/i18n/<language>.json` and translate every text of the screens |
| `src/ui/logic/` | Pure rules, unit-tested: colours, animation level, interface size, filters, card drag, menus, difficult cases… |
| `src/app/main.cpp` | Opens the window, loads fonts and translations, creates the parts below in order, runs the render-on-demand loop |
| `src/app/StartOptions`, `OpenLibrary`, `Shortcuts` | What the command line asks for, opening the library file, the keyboard shortcuts |
| `src/app/Shell` | What every part needs (window, library, settings, sounds…), gathered in one structure |
| `src/app/parts/` | One file per subject, each joining its view-models to the services: covers, game page, friends, photos, profile, settings, welcome, search, title bar, news, updates, controllers, launching |
| `src/app/Composition.cpp` | Creates every module and registers the stores |
| `src/app/UiDispatcher`, `BackgroundQueue`, `FrameScheduler`, `WindowSleep`, `Alarm`, `Bench` | Results back to the UI thread, background work, when to draw a frame, sleep during a game, reminders that also work while minimized, benchmark mode |

## 3. Data

Almost everything lives on the player's PC; the server only keeps what must be shared with friends.

| | SQLite (local) | Supabase (online) |
|---|---|---|
| Where | `%LOCALAPPDATA%\Hurbex\hurbex.db` (demo mode: `demo.db`) | Postgres, free tier, EU region |
| When | v1 | v1: server functions only (they keep the API keys); v1.1: accounts and social |
| Content | Games and the player's choices (favorite, hidden, order), sessions, playtime, FPS, save copies, notes, collections, settings, cache of game information | Profiles, friendships, presence, messages, invitations, planned games, wishlist |
| Code | `src/adapters/sqlite` (implements `IStorage`) | `supabase/migrations`, `supabase/functions`, `src/services/social` |
| Security | Local file, WAL mode | Row Level Security on every table: a player only reads their own data and what friends share |
| Offline | Everything works | Social features come back by themselves |

Next to the database, `%LOCALAPPDATA%\Hurbex` holds `covers/` (downloaded and chosen covers and banners) and
`saves/` (copies of game saves).

**Keys.** The secret API keys (SteamGridDB, IGDB/Twitch, GG.deals) are Supabase secrets, never in
the repository or the app. The app only ships the public Supabase address and "anon" key
(`assets/online.json`); an empty file keeps Hurbex fully offline.

## 4. Where the data comes from (no scraping)

| Data | Source |
|---|---|
| Installed games, folders, executables, updates required | Each store's local files |
| Name, description, genres, solo or multiplayer | Steam store API (official text, French included, no key); IGDB as a fallback — through the `metadata` function |
| Covers and banners | SteamGridDB ("grids" and "heroes"), through the `metadata` function |
| Prices and deals (v1.2) | GG.deals, credited with a link, through the `deals` function |
| Save locations | The folder set by the player; Ludusavi's community manifest is planned |
| Account (v1.1) | Supabase Auth: Discord OAuth2, or e-mail and password |
| Playtime, sessions, FPS | Measured by Hurbex |

Every answer is cached: a game page or a cover is downloaded once, then works offline.

## 5. Dependencies

C++ libraries, installed by vcpkg at the first build (versions pinned by `builtin-baseline` in
`vcpkg.json`, static triplet `x64-windows-static`: everything in one .exe):

| Library | Role | Licence |
|---|---|---|
| RmlUi (+ FreeType) | Interface (HTML/CSS-like), animations, data binding | MIT (FreeType: FTL) |
| SQLite | Local database | Public domain |
| yyjson | JSON | MIT |
| miniaudio | Interface sounds | Public domain / MIT-0 |
| stb | Image loading in the RmlUi backend; Vorbis decoding | Public domain / MIT |
| SDL3 (controllers only) | Controllers: buttons, sticks, battery, hundreds of models | zlib |
| Catch2 | Tests | BSL-1.0 |

Provided by Windows (nothing to ship): Win32, Direct3D 11 / DXGI, WinHTTP, WIC, Direct2D and
DirectWrite, CNG (update signatures), ETW. Planned: PresentMon (FPS, MIT).

Other shipped material: fonts Anybody, Rubik and Oxanium (SIL OFL 1.1, `assets/fonts`), sounds
(CC0 and MIT, listed in `assets/sfx/LICENCES.md`), icons and images drawn for Hurbex (MIT).

A new library is only added after explaining why, its licence and its size.

## 6. Performance by design

- **Render on demand**: the loop waits for a Windows event and draws only when an animation runs
  or data changed.
- **Pre-drawn effects**: the ambient background is the cover shrunk then enlarged (a free blur);
  the glass of the cards is one pre-drawn picture instead of gradients on every card; no MSAA: a one-pixel band smooths the round shapes
  (`SmoothEdges.h`), and everything is drawn straight onto the window, without a copy.
- **Sleep during a game**: the window is hidden, rendering stops, the memory is given back to
  Windows; everything comes back from the disk cache after the game.
- **Interface size**: dp units, multiplied by Windows' scale and by the player's interface size
  setting (`src/ui/logic/InterfaceSize.cpp`, `third_party/rmlui_backends`).

The budgets are checked by the benchmark (`bench/`), see [development.md](development.md).

## 7. Ready for what comes next

- **Emulators (v1.3)**: one new platform, `src/platforms/emulators`, with one data profile per
  emulator in `assets/emulators/<name>.json`: adding an emulator = adding a profile, no new code.
- **Cloud saves**: on top of `SaveService`, storage behind a port (Supabase Storage first,
  Cloudflare R2 or Backblaze B2 possible later).
- **Translation of descriptions**: a Supabase function, the result kept in the local cache.

Details in [roadmap.md](roadmap.md).
