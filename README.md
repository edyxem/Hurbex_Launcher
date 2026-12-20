<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/brand/hurbex-logo-white.png">
    <img src="docs/brand/hurbex-logo-black.png" alt="Hurbex" width="380">
  </picture>
</p>

<p align="center">
  <b>All your installed games in one place. Launched in one click, without their store launchers.</b><br>
  A free, open source game launcher for Windows 10 and 11 — light, local first, made in C++.
</p>

<p align="center">
  <b>English</b> · <a href="README.fr.md">Français</a>
</p>

<p align="center">
  <img src="docs/images/en/home.jpg" alt="The Hurbex home screen: a 3D carousel of game covers, the chosen game's summary on the left" width="900">
</p>

## Why Hurbex

A PC player today has Steam, Epic, Battle.net, EA, Ubisoft, Riot, HoYoPlay… Each one has its own
window, starts with Windows and uses memory in the background, and the games are scattered
across all of them. Hurbex brings them together:

- **Finds your installed games by itself** — no account, no connection needed: Steam, Epic Games,
  GOG, Ubisoft Connect, EA app, Battle.net, Xbox, Riot Client, HoYoPlay, Rockstar Games Launcher,
  and your own game folders.
- **Launches them directly**, without showing their store's window, and closes the launchers you
  do not need once the game is over.
- **Stays out of the way**: no frame drawn when nothing moves, and Hurbex goes to sleep (almost
  no memory, GPU released) while you play.
- **Makes your library beautiful**: covers, banners and descriptions from official sources,
  the selected game's picture behind Home, a 3D carousel or a grid, collections, favorites.
- **Remembers your games**: playtime, sessions, "where I was" notes, statistics, a profile with
  levels and badges, and a picture of it to share.
- **Protects your saves**: a copy after each session, and a safety copy before any restore.
- **Plays from the couch**: Xbox, PlayStation, Nintendo and most other controllers drive Hurbex,
  without DS4Windows; the PS / Guide button brings it to the front.
- **Works offline**: everything is kept on your PC.

<table>
  <tr>
    <td width="50%"><img src="docs/images/en/game.jpg" alt="The page of a game: cover, playtime, description, Play button"></td>
    <td width="50%"><img src="docs/images/en/session.jpg" alt="The launch screen: the game's cover above its name, on a background of its colour"></td>
  </tr>
  <tr>
    <td align="center">Every game has its page: playtime, sessions, properties, saves.</td>
    <td align="center">Launching: the cover, the colours of the game, then Hurbex sleeps.</td>
  </tr>
  <tr>
    <td colspan="2"><img src="docs/images/en/profile.jpg" alt="The profile: level, playtime, the banner of the most played game, the showcase"></td>
  </tr>
  <tr>
    <td colspan="2" align="center">Your profile: level, badges, the banner of your most played game, and a picture to share.</td>
  </tr>
</table>

## Hurbex's promises

- **Never** asks for a store password: logins only happen on the official pages.
- **Never** shows the games you own but have not installed.
- **No tracking, no advertising.** What goes online and why: [privacy](docs/privacy.md).

## Download

**[Download this version of Hurbex for Windows](https://github.com/Lamine10x/Hurbex_Launcher/releases/latest)**:
on the Releases page, take the file that ends with `-setup.exe` and run it.

- Windows 10 or 11, 64-bit; a Direct3D 11 graphics chip (any PC from the last ten years).
- Installs for your Windows account only, **without administrator rights**. Uninstalling keeps
  your library, playtime and save copies.
- The installer is not signed yet: Windows SmartScreen may warn you ("More info", then "Run anyway").
- Hurbex tells you when a new version is out, and installs it only if you say so.

## Documentation

| I want to… | Read |
|---|---|
| Know everything Hurbex does, and will never do | [Product](docs/product.md) |
| See what comes next (friends, joining a friend in game, emulators…) | [Roadmap](docs/roadmap.md) |
| Understand why things are done this way | [Decisions](docs/decisions.md) |
| Understand how the code is organised | [Architecture](docs/architecture.md) |
| Build, test and measure Hurbex | [Development guide](docs/development.md) |
| Follow the visual identity | [Design](docs/design.md) |
| Know what stays on my PC and what goes online | [Privacy policy](docs/privacy.md) |
| Know who publishes Hurbex, its licence and credits | [Legal notice](docs/legal.md) |
| See what changed in each version | [Changelog](CHANGELOG.md) |

## Build it yourself

```powershell
powershell -ExecutionPolicy Bypass -File scripts\setup.ps1   # the tools, once
# then, in the console opened by scripts\dev.bat:
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
build\debug\src\app\hurbex.exe --demo                            # 50 fake games to look around
```

C++20, CMake and Ninja, vcpkg, RmlUi (HTML/CSS-like interface) with Direct3D 11, SQLite. Every
step is explained in the [development guide](docs/development.md).

## Contributing

Bug reports, ideas, code, translations and tests are welcome. Start with
[CONTRIBUTING.md](CONTRIBUTING.md); please respect the [code of conduct](CODE_OF_CONDUCT.md).
A security problem? See [SECURITY.md](SECURITY.md) and report it privately.

## Licence and credits

Hurbex is free software under the [MIT licence](LICENSE).

- Fonts: Anybody, Rubik and Oxanium (SIL Open Font License), in `assets/fonts`.
- Interface sounds: Kenney and Lokif (CC0) and Hurbex's own, listed in `assets/sfx/LICENCES.md`.
- Menu music (put aside for now, not played): "Horizon Menu" by Touré Lamine (MIT, with the project), in `assets/music/LICENCES.md`.
- Game information and pictures: the Steam store, IGDB and SteamGridDB, through their official APIs.
- The interface engine RmlUi (MIT) and its official Win32 / DirectX 11 backend.

Hurbex is not affiliated with any of the stores it supports; their names and logos belong to
their owners.
