**English** · [Français](CONTRIBUTING.fr.md)

# Contributing to Hurbex

Thank you for your interest! Hurbex is a free, open source (MIT) game launcher for Windows. Bug
reports, ideas, code, translations and tests are all welcome.

## Before you start

- Read [docs/product.md](docs/product.md) (what Hurbex does, and the things it will never do) and
  [docs/architecture.md](docs/architecture.md) (how the code is organised).
- For anything bigger than a small fix, **open an issue first** to discuss it: it avoids work
  that cannot be merged (for example a feature planned for a later version, see
  [docs/roadmap.md](docs/roadmap.md)).
- Be kind: see the [code of conduct](CODE_OF_CONDUCT.md).

## Non-negotiable rules

A change that breaks one of these rules is not merged, whatever its quality:

- **Never inject into a game**, never bypass anti-cheat, login or any protection.
- **Never ask for a store password**; logins only happen on the official pages.
- **No piracy**: no link to or search on piracy sites; Hurbex never provides, downloads or
  searches for ROMs, BIOS or firmware.
- **No scraping**: game information comes from official APIs only.
- **No secret key in the repository or the app**: secrets live in Supabase server functions;
  only the public "anon" key ships. Every online table has Row Level Security.
- **A game save is never overwritten without a safety copy.**
- **Installed games only**: Hurbex never shows the list of owned games.
- **Budgets**: idle with the window open ≤ 140 MB (90 MB aimed), 0 % CPU, no frame drawn;
  ≤ 25 MB during a game; 60 fps during animations; first frame under 1 s. A change that exceeds
  one is not finished.
- **No new library** without explaining why, its licence and its size.

## Set up and build

Everything is in [docs/development.md](docs/development.md). In short: run `scripts\setup.ps1`
once, then build from the console opened by `scripts\dev.bat`:

```powershell
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
build\debug\src\app\hurbex.exe --demo
```

## Code rules

- C++20, MSVC, warnings as errors (`/W4 /WX`), style from `.clang-format` (applied on save in VS Code).
- No raw `new` / `delete`: `std::unique_ptr`, `std::vector` and the standard containers.
- Respect the layers: `src/core` includes nothing from Windows, RmlUi, SQLite or Supabase; modules
  talk through events; view-models hold no business logic.
- The interface never waits for the disk or the network.
- No hard-coded text: every displayed text goes in `ui/i18n/en.json` **and** `ui/i18n/fr.json`.
- Every sound or picture added has its licence listed (`assets/sfx/LICENCES.md`, `assets/images/LICENCES.md`).
- Comments and documentation in English.

### Where things go

| I want to add… | Folder |
|---|---|
| a domain type, an event, a port | `src/core` |
| business logic (library, sessions, saves…) | `src/services/<feature>` |
| detect / launch the games of a store | `src/platforms/<store>` |
| talk to Windows, SQLite, the network, audio | `src/adapters/<tech>` |
| an online table, policy or server function | `supabase/migrations`, `supabase/functions` |
| a screen | `ui/screens` + `ui/styles` + `src/ui` |
| a displayed text | `ui/i18n/en.json` and `fr.json` |
| a sound | `assets/sfx/<ui/launch/notify>` + `assets/sfx/LICENCES.md` |
| a test | `tests/` |

Step-by-step recipes (a store, a screen, a text, a sound, a setting): [docs/development.md](docs/development.md#8-recipes).

## Tests

- Every fix comes with a test that fails without it; every new rule comes with tests.
- Use the fakes in `tests/fakes/`: a test needs no real store, game or Internet connection.
- `ctest --preset debug` must be green before you open a pull request. The CI also builds with
  AddressSanitizer and runs clang-tidy.
- For a visible change, check it on screen with `hurbex.exe --demo` and add a screenshot to the
  pull request.

## Commits and pull requests

- One commit per working step, in English, format `type: summary`, for example
  `fix: show the game covers on the profile share card`.
  Types: `feat`, `fix`, `test`, `docs`, `refactor`, `build`, `chore`.
- One pull request per subject, small enough to review. Say what changed, why, and how you
  checked it (tests, screen).
- A change to the behaviour or the code organisation updates the documentation in **both**
  languages (`docs/name.md` and `docs/name.fr.md`).

## Translations

The interface texts are in `ui/i18n/`. To fix a translation, edit the JSON file. New interface
languages are planned after v1.3 (see the roadmap): open an issue to coordinate before starting.

## AI coding tools

Everyone is free to use the tools they want, including any AI, on two conditions: the result
does not harm the project (it follows the rules above, its licence allows it to be published under
MIT), and **you can explain what you submit** — what it does, why, and how you checked it. A pull
request whose author cannot answer questions about it is not merged.

[AGENTS.md](AGENTS.md) gives AI tools the project rules (Claude Code reads it through `CLAUDE.md`).
You remain responsible for the code you submit: read it, build it, test it.

## Licence

By contributing, you agree that your contribution is published under the project's
[MIT licence](LICENSE).
