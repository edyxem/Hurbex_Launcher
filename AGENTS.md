# Hurbex — rules for AI coding tools

This file is read by AI coding tools (Claude Code, Codex, Cursor…). Humans: start with
[CONTRIBUTING.md](CONTRIBUTING.md). The rules below are the same for everyone.

## What Hurbex is
A game launcher for Windows 10/11 64-bit, free and open source (MIT).
It shows ONLY installed games, launches them without showing their store launcher,
and keeps the other launchers closed when they are not needed.

Read before a big change: [docs/product.md](docs/product.md) (what it does, requirement IDs such as
F-LA-01), [docs/architecture.md](docs/architecture.md) (how the code is organised),
[docs/decisions.md](docs/decisions.md) (why), [docs/roadmap.md](docs/roadmap.md) (what comes when).
Features planned for later (emulators, launcher manager, acquisition engine, Linux and macOS, cloud saves, more languages) are described in
the roadmap: keep the architecture ready for them, but do not build them before their version.

## Stack (do not change without asking)
- C++20, MSVC (Build Tools), CMake + Ninja, vcpkg in manifest mode (vcpkg.json)
- UI: RmlUi with the official Win32_DX11 backend (copied in third_party/rmlui_backends); screens are RML/RCSS in ui/
- Data: two databases
  - SQLite (WAL) on the player's PC: library, playtime, sessions, saves, settings, cache (src/adapters/sqlite)
  - Supabase (free tier, EU region) online: server functions that keep the API keys (v1); accounts and social features (v1.1)
- Server (v1.1, `server/`): TypeScript + Hono on Cloudflare Workers, WebSocket through a Durable Object, free plan only; one module per subject under `/v1/<name>`; accounts and data stay in Supabase
- Login (v1.1), both through Supabase Auth: with Discord (OAuth2 in the system browser, the simplest) or with an e-mail and a password. Hurbex never stores a password; it never asks for a store password
- WinHTTP + yyjson, WIC, Direct2D/DirectWrite, miniaudio, CNG (update signatures), SDL3 (controllers only, src/adapters/gamepad_sdl); planned: PresentMon
- Updates of Hurbex: home-made (src/services/update), GitHub Releases + installer signed in CI (.github/workflows/release.yml)
- Metadata from official APIs only (Steam store API, IGDB, SteamGridDB, GG.deals, Ludusavi manifest) — no scraping
- No new library without saying why, its licence and its size

## Budgets (exceeding one = the task is not done)
- Window open and idle: <= 140 MB (90 MB aimed), 0 % CPU, no frame drawn
- Minimized or sleeping during a game: <= 25 MB, GPU released
- 60 fps during animations on the reference PC
- First frame in under 1 s
Measured with the benchmark (bench/README.md).

## Architecture
- Layers: src/core (domain, ports, event bus) <- src/services <- src/ui; src/platforms and src/adapters implement the core ports; src/app wires everything
- core includes nothing from Windows, RmlUi, SQLite or Supabase; every module is its own CMake target (cmake/HurbexModule.cmake)
- No Windows code outside src/adapters and src/platforms: services and ui/logic include no Windows header either (prepares the Linux and macOS port, v2.0)
- Each module exposes its headers in `<module>/include/hurbex/...`: a module only sees the headers of the modules it depends on
- One platform = one folder src/platforms/<name> implementing IPlatform, registered in src/app/Composition.cpp
- Modules talk through events (core/Events.h, core/EventBus.h), not direct calls
- Screens use MVVM: View (ui/screens/*.rml + ui/styles/*.rcss), one view-model per screen in src/ui (data + actions, no business logic), Model = services. Small pure rules go in src/ui/logic (unit-tested, no RmlUi)
- The social module is optional (CMake option HURBEX_WITH_SOCIAL): without it Hurbex builds and works offline

## Where things go
| I want to add…                                  | Folder                                  |
|-------------------------------------------------|-----------------------------------------|
| a domain type, an event, a port                 | src/core                                |
| business logic (library, sessions, saves…)      | src/services/<feature>                  |
| detect / launch games of a store                | src/platforms/<platform>                |
| an emulator (v1.3)                              | assets/emulators/<name>.json (profile)  |
| talk to Windows, SQLite, network, audio         | src/adapters/<tech>                     |
| an online table, policy or server function      | supabase/migrations, supabase/functions |
| a route of the server, something live           | server/src/modules                      |
| a screen                                        | ui/screens + ui/styles + src/ui         |
| a displayed text                                | ui/i18n/en.json and fr.json             |
| a sound                                         | assets/sfx/<ui/launch/notify> + assets/sfx/LICENCES.md |
| a test                                          | tests/                                  |

## Code rules
- No raw new/delete: std::unique_ptr, std::vector, standard containers
- /W4 /WX, AddressSanitizer in Debug (preset debug-asan), clang-tidy in CI
- The UI never waits for disk or network (dedicated threads; UiDispatcher brings results back)
- No hard-coded text: everything goes through the translation files (en, fr)
- No secret key in the repo; secrets live server-side (Supabase Edge Function secrets). Only the public "anon" key may ship in the app
- Every Supabase table has Row Level Security enabled
- Never inject into a game, never bypass anti-cheat, login or protection
- Never ask for a platform password; never link to or search piracy sites; no scraping
- A game save is never overwritten without a safety copy
- Hurbex never downloads, provides, links to or searches for ROMs, BIOS or firmware

## How to work
- Propose a short plan before coding; keep each change small and focused
- Build, run the tests, and say what to check on screen (`hurbex.exe --demo` shows 50 fake games)
- One commit per working step, in English, format `type: summary` (feat, fix, test, docs, refactor, build, chore)
- Documentation is written in English (`name.md`) with a French version next to it (`name.fr.md`); update both

## Commands (from the console opened by scripts/dev.bat)
- Install the tools (once): powershell -ExecutionPolicy Bypass -File scripts/setup.ps1
- Build: cmake --preset debug && cmake --build --preset debug
- Run: build/debug/src/app/hurbex.exe (add --demo for fake games)
- Tests: ctest --preset debug
- Server: in server/, npm install, then npm run check and npm test
- Optimized build: cmake --preset release && cmake --build --preset release
- Installer: powershell -ExecutionPolicy Bypass -File scripts/make_installer.ps1 (Inno Setup 6.3+)
- Benchmark: powershell -ExecutionPolicy Bypass -File bench/run.ps1 -Preset release (about 55 s, hands off)
- Debug keys: F8 reload styles, F9 frame counter, F11 cycle the animations setting
Details: docs/development.md.
