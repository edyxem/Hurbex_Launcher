**English** · [Français](development.fr.md)

# Development guide

Everything needed to build, run, test and measure Hurbex, plus step-by-step recipes for the most
common changes. How the code is organised: [architecture.md](architecture.md). How to propose a
change: [CONTRIBUTING.md](../CONTRIBUTING.md).

## 1. What you need

- Windows 10 or 11, 64-bit.
- About 15 GB free on the disk: the C++ compiler takes about 8 GB, the libraries and a build
  folder a few more. A full disk shows up as strange errors (see [Troubleshooting](#7-troubleshooting)).
- An Internet connection for the first build (vcpkg downloads the libraries).

## 2. Install the tools (once)

```powershell
powershell -ExecutionPolicy Bypass -File scripts\setup.ps1
```

The script uses `winget` (part of Windows) and installs Git, CMake, Ninja, VS Code and its C++
extensions, the **Build Tools for Visual Studio** (MSVC compiler, "Desktop development with C++"),
and **vcpkg** in `C:\dev\vcpkg` (it also sets the `VCPKG_ROOT` user variable). It never touches
the project. Close and reopen the terminal afterwards.

## 3. Build and run

### The build console

Always build from the console opened by **`scripts\dev.bat`** (double click it). It loads the
64-bit compiler, points `VCPKG_ROOT` to `C:\dev\vcpkg` and opens the project folder.

> Do not use the "Developer Command Prompt / PowerShell for Visual Studio": it points
> `VCPKG_ROOT` to Visual Studio's own copy of vcpkg, which is too old for this project
> (error `Operation REMOVE_DUPLICATES not recognized`).

### Commands

```powershell
cmake --preset debug            # first time: 10 to 30 min, vcpkg builds the libraries
cmake --build --preset debug
ctest --preset debug
build\debug\src\app\hurbex.exe --demo
```

| Preset | Use |
|---|---|
| `debug` | Everyday work |
| `debug-asan` | Debug with AddressSanitizer (memory errors); also run by the CI |
| `release` | Optimised build with LTO, no tests: for the benchmark and the installer |

The CMake options are in `CMakeLists.txt`: `HURBEX_BUILD_TESTS` (on), `HURBEX_WITH_SOCIAL`
(on since v1.1; a build folder made before keeps its old value: add `-DHURBEX_WITH_SOCIAL=ON` once), `HURBEX_ASAN`, `HURBEX_LTO`.

### Running Hurbex

| Command line | Effect |
|---|---|
| `hurbex.exe` | Your real library (`%LOCALAPPDATA%\Hurbex\hurbex.db`) |
| `hurbex.exe --demo` | 50 fake games and a year of fake sessions, in a separate `demo.db`: your real library is never touched. Use it to check screens |
| `hurbex.exe --windowed` | Opens a normal window of 1280 × 800 instead of full screen |
| `hurbex.exe --demo --bench` | Benchmark mode (see section 5) |
| `hurbex.exe --demo --preview-update` | The "What's new" window with its account page, and the offer of a version that does not exist (header, Settings > About); Install fails on purpose |
| `hurbex.exe --demo --friends=100` | The demo with that many friends (1000 at most), some with very long names: to check that the friends' screens hold |

Debug keys (debug builds): **F8** reloads the styles (edit an `.rcss` file and see the result
without restarting), **F9** shows the number of frames drawn (checks render on demand), **F11**
cycles the animations setting, **F7** pretends the running games ended (demo games never end).

## 4. Tests

```powershell
ctest --preset debug
```

- Catch2, one file per subject in `tests/` (`test_steam.cpp`, `test_saves.cpp`…), registered in
  `tests/CMakeLists.txt`.
- `tests/fakes/` holds the fakes: `FakeSystem`, `FakeNetwork`, `FakePlatform`, `MemoryStorage`,
  `TempDir`… A test never needs a real store, a real game or the Internet.
- Files ending in `_windows.cpp` use real Windows parts (WIC, the real SQLite file, the
  registry read-only); they are in the `WIN32` section of `tests/CMakeLists.txt`.
- Each fix comes with a test that fails without it.

**CI** (`.github/workflows/build.yml`): on every push, Windows builds `debug` and `debug-asan`,
runs the tests and clang-tidy. Code style: `.clang-format` (applied by VS Code on save),
warnings are errors (`/W4 /WX`).

## 5. Benchmark (the budgets)

```powershell
cmake --preset release
cmake --build --preset release
powershell -ExecutionPolicy Bypass -File bench\run.ps1 -Preset release
```

About 55 seconds, hands off the mouse and keyboard. It measures the first frame, the frame rate
while the carousel moves, then CPU, frames and memory while idle, and compares them with the
budgets. The results go to `bench/results/<date>_<time>.csv` (not committed). Details and
reference numbers: [bench/README.md](../bench/README.md).

## 6. Installer

Needs [Inno Setup](https://jrsoftware.org/isinfo.php) 6.3 or later (free).

```powershell
powershell -ExecutionPolicy Bypass -File scripts\make_installer.ps1
```

It builds the release version and writes `build\installer\Hurbex-<version>-setup.exe` (about
5 MB). Hurbex installs for the current user only, without administrator rights, in
`%LOCALAPPDATA%\Programs\Hurbex`. Uninstalling keeps the player's data (`%LOCALAPPDATA%\Hurbex`).
The installer is not signed yet, so Windows SmartScreen shows a warning ("More info", then
"Run anyway").

### Publishing a version

Versions are published by GitHub Actions (`.github/workflows/release.yml`), never from a PC.

1. Once: in the GitHub repository, **Settings → Secrets and variables → Actions → New repository
   secret**, named `HURBEX_UPDATE_KEY`, containing the whole private update key (a PEM text that
   starts with `-----BEGIN EC PRIVATE KEY-----`). Its public half is in `src/app/UpdateKey.h`.
   Keep a copy of the private key in a safe place (a password manager) and never commit it: without
   it, the installed copies of Hurbex can no longer accept a new version.
   Optional: a second secret, `DISCORD_WEBHOOK`, with the address of a webhook of the Discord
   server (channel settings → Integrations → Webhooks). Whoever has this address can post in the
   channel: never commit it.
2. Change the version in `CMakeLists.txt`: `project(Hurbex VERSION 1.0.0 ...)`.
3. In `CHANGELOG.md` and `CHANGELOG.fr.md`, rename the "Unreleased" heading to
   `## 1.0.0 — 2026-12-05`. The text under this heading in `CHANGELOG.md` becomes the notes of the
   release. After the update, Hurbex shows what is new ("What's new"), without the "Fixed" section:
   a version that only corrects shows no window. Write for players. A test fails when a version has no notes, or not as many in both languages.
4. Commit, then push a tag with the same version:

```powershell
git tag v1.0.0
git push origin main v1.0.0
```

The workflow checks that the tag matches the version, runs the tests, builds the installer, signs
it (`Hurbex-1.0.0-setup.exe.sig`, ECDSA P-256 over SHA-256) and creates the GitHub release with
both files. It then posts a short message on Discord, if `DISCORD_WEBHOOK` is set. Follow it in the
**Actions** tab of the repository.

On the players' side, when the setting "Check for updates" is on, Hurbex asks GitHub for the latest
release once at start (`src/services/update`) and offers it in the header. It downloads it only when
the player clicks Install, refuses while a game runs, checks the signature against
`UpdateKey.h`, then starts the installer silently and closes; the installer opens the new version.

A new key pair, if one is ever needed (the last 65 bytes of `hurbex-update-public.der` then go into
`UpdateKey.h`, and only the versions built with it can install the next ones):

```powershell
openssl ecparam -name prime256v1 -genkey -noout -out hurbex-update-private.pem
openssl ec -in hurbex-update-private.pem -pubout -outform DER -out hurbex-update-public.der
```

## 7. Troubleshooting

| Symptom | Cause and fix |
|---|---|
| `Operation REMOVE_DUPLICATES not recognized` during `cmake --preset` | Wrong console: use `scripts\dev.bat` |
| `No space left on device`, `LNK1140`, a build that stops for no reason | The disk is full: free space, delete `build\debug\src\app\hurbex.pdb` and `.ilk`, build again |
| A crash right after changing a header, or code that seems not to be rebuilt | Ninja lost track of the header dependencies. Cause: a French MSVC writes "Remarque : inclusion du fichier" with a no-break space, written in the console's code page; Ninja only recognises it in UTF-8. `dev.bat` now switches the console to UTF-8 (`chcp 65001`). A console opened another way: type `chcp 65001` first. Then rebuild everything once: `cmake --build --preset debug --clean-first` |
| The first build is very long | Normal: vcpkg builds every library once, then reuses them |
| `Could not resolve hostname` while vcpkg builds a library | A network hiccup while vcpkg downloads a helper tool. Delete the `.part` file it names in `C:\dev\vcpkg\downloads` and run the command again |
| A controller does nothing, or you want to see what SDL reads | Build the probe once: `cmake --preset release -B build/probe -DHURBEX_BUILD_TOOLS=ON` then `cmake --build build/probe --target gamepad_probe`. Run `build\probe\tools\gamepad_probe.exe --mode=poll`: it prints each controller (name, family, labels, battery) and each button; Ctrl+C prints the memory and CPU it used |

## 8. Recipes

### Add a store (platform)

1. Create `src/platforms/<name>/` with a class that implements `IPlatform`
   (`src/core/include/hurbex/core/ports/IPlatform.h`). Copy a similar store: `gog/` for a registry
   store, `epic/` for manifest files, `common/ExecutablePlatform` to start an .exe.
2. Detect **installed** games only, from the store's local files (registry, manifests). Never
   ask for a password, never use the network for detection.
3. Add the platform to `PlatformId` and its key to `toKey` (`src/core/include/hurbex/core/Types.h`).
4. Register it in `src/app/Composition.cpp`.
5. Add `tests/test_<name>.cpp` with fixture files (fake folders or a fake registry through
   `FakeSystem`): detection, launch command, fallback.
6. Add its name to `ui/i18n/en.json` and `fr.json` if it is displayed.

### Add a screen

1. `ui/screens/<screen>.rml` (structure) and `ui/styles/<screen>.rcss` (look).
2. A view-model `src/ui/<Screen>ViewModel.h/.cpp`: data and actions bound with RmlUi data
   binding, no business logic (it calls services).
3. Pure rules (counts, choices, formatting) in `src/ui/logic/` with a test.
4. Every text through `ui/i18n` (next recipe).
5. Check it in `--demo`, with F8 to adjust the styles.

### Add a displayed text

Add the same key to `ui/i18n/en.json` and `ui/i18n/fr.json`, then use the key in the RML file
(or through the `Translator` in C++). Never write displayed text directly in the code.

> RmlUi tip: in data-binding expressions, `size` is a reserved word (`.size` is the length of a
> list). Pick another name for a variable.

### Add a sound

Put the file in `assets/sfx/ui`, `launch` or `notify` (`.wav` or `.ogg`, short, mono) and add a
line to `assets/sfx/LICENCES.md` with its source, author and licence (CC0 preferred). A sound
without a licence line is not accepted.

### Add a setting

Store it through `IStorage` settings (a short text key such as `ui.size`), expose it in
`SettingsViewModel`, add its texts in both languages, and put its pure rule in `src/ui/logic`
with a test (example: `InterfaceSize`).

### Online part (Supabase)

The `supabase/` folder holds the SQL migrations (every table with Row Level Security) and the
Edge Functions that keep the API keys. `supabase/tests/run.ps1` tests the rules with several players
on a throw-away local server. Setup and commands: [supabase/README.md](../supabase/README.md).
Without a project, `assets/online.json` can stay empty: Hurbex then works fully offline.

**Trying the friends on one PC** (debug build; needs PostgreSQL and Node.js). Start the trial server,
then one Hurbex per player, each with its own data in `%LOCALAPPDATA%\Hurbex\trials\<name>`:

```powershell
powershell -ExecutionPolicy Bypass -File supabase/tests/run.ps1 -Serve 54400
build\debug\src\app\hurbex.exe --demo --try-online=http://127.0.0.1:54400 --try-folder=aya
build\debug\src\app\hurbex.exe --demo --try-online=http://127.0.0.1:54400 --try-folder=bob
```

With the live connection too (a friend arriving, playing, leaving or writing is seen at once), start the server
of Hurbex in another console (`cd server`, `npm install` once, `npm run trial`), and add
`--try-live=http://127.0.0.1:54401` to each Hurbex.

Create an account in each (any address, any password of 8 characters), choose a name, add the other
one. Nothing leaves the PC. These three options do not exist in the published version.

An invitation link, as a click on it would open it (the installer declares `hurbex://` to Windows; a
build of yours is not declared): `build\debug\src\app\hurbex.exe --try-folder=bob --link
"hurbex://invite/<code>"` while bob's Hurbex is open. `--link` must come last.

The login with Discord: no browser opens in a trial, the address of the page is written in
`discord.txt` in the trial folder. Ask for it with `&trial_user=<Discord name>` at the end, and give the
`Location` of the answer to `--link`. Without `trial_user`, Discord refuses.
