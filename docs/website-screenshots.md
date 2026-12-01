# Website screenshots — plan

French version: [website-screenshots.fr.md](website-screenshots.fr.md).

Status (2026-11-27): **showcase mode chosen by the owner; step 2 built** (showcase platform,
`showcase.db`, sample history). Steps 3 to 5 are still to do.
Today the site mockup shows the screens of the app **mockup** (`design/captures/*.png`, tagged
`MAQUETTE`). The real site needs screenshots of the **real app** showing **real games** with
their real covers, names, descriptions and genres: the final product.

## 1. Problem
- `hurbex.exe --demo` shows 50 invented games (`Lumen Drift`, `Vortel Frontier`…) with no cover:
  good for testing, useless for selling.
- The owner's own library shows real games, but also private things: folder names and paths
  (Properties tab), personal play history, games the owner may not want on a public site.
- Some screens need data a fresh PC does not have: a year of sessions (Stats, Profile
  badges), a running game (Session), friends online (Friends).

## 2. Chosen approach: a "showcase" mode
`hurbex.exe --showcase` = the real app with a curated sample library, used only to take
screenshots. Same idea as `--demo`, but with real games.

| Piece | What it does | Where | State |
|---|---|---|---|
| Showcase platform | 31 well-known games, each declared under its **real** store and id (Steam app id, Epic, Riot, HoYoPlay…), so the normal metadata path brings real covers, names, descriptions and genres. One stand-in per store, so every game shows its real store tag. Play starts nothing (like the demo). | `src/platforms/showcase` | built |
| Own database | `showcase.db`, never mixed with `hurbex.db` or `demo.db`. | `src/app/Composition.cpp` (`LibraryMode::Showcase`) | built |
| Sample history | A year of believable sessions, Red Dead Redemption 2 the most played and the last played (so it opens in the middle of the carousel). | `ShowcasePlatform::showcaseSessions` | built |
| Fixed window | Opens at exactly 1920 × 1080, interface size Normal, animations on. | `src/app` | to do |
| Capture key | One key (F12; F10 is reserved by Windows), showcase only, saves the window to `screens/<screen>-<lang>.png` without the cursor. | `src/adapters/windows` (WIC already used for images) | to do |

Rules it must keep (AGENTS.md):
- No launcher, no game, nothing installed or injected. Covers and texts come through the
  existing `metadata` function, so no key in the repo and no scraping.
- Visible on screenshots = sample data. The site says so once, discreetly (stats page footnote).
- Friends: the Friends screen does not exist yet. Its screenshot waits for the screen; until
  then the site keeps the drawn friends panel.
- Descriptions: Steam games get theirs in French from the Steam store; the others depend on
  IGDB (English only, and only when its secrets are set on the server).

Alternative (no code): the owner installs free games and captures his own library after a few
weeks of play. Slow, heavy (hundreds of GB) and exposes private paths and history. Not chosen.

## 3. Sample library (chosen by the owner)
Hero game, in the middle of the carousel: **Red Dead Redemption 2**.

| Store | Games |
|---|---|
| Steam (17) | Red Dead Redemption 2, Elden Ring, Cyberpunk 2077, Baldur's Gate 3, Counter-Strike 2, Marvel Rivals, Helldivers 2, Black Myth: Wukong, Hades II, Hollow Knight: Silksong, Balatro, Stardew Valley, Forza Horizon 5, Monster Hunter Wilds, Clair Obscur: Expedition 33, God of War, Resident Evil 4 |
| Epic | Fortnite |
| Riot | Valorant, League of Legends |
| HoYoPlay | Genshin Impact, Honkai: Star Rail, Zenless Zone Zero |
| Battle.net | Overwatch 2, Diablo IV |
| EA app | EA Sports FC 25 |
| Ubisoft Connect | Assassin's Creed Shadows |
| Xbox | Minecraft |
| Rockstar | Grand Theft Auto V |
| GOG | The Witcher 3: Wild Hunt |
| Local folder | Celeste |

## 4. Shot list
One file per screen and language (`fr`, `en`), PNG, 1920 × 1080, saved by the capture key, then
exported to WebP for the site (`website/public/screens/`).

| File | Screen and state | Used on the site |
|---|---|---|
| `home` | Library, 3D carousel centred on Red Dead Redemption 2, summary and ▶ Jouer visible | Home hero, Download hero, News "À la une", release article |
| `session` | A game "running": session screen with time and FPS | Home "Un clic. Le jeu démarre." |
| `game` | Game page of a well-known game: cover, description, sessions, genres | Features: "Une bibliothèque qui claque" |
| `palette` | Ctrl K open, three letters typed, results shown | Features: "Trouve tout, tout de suite" |
| `stats` | Statistics, full year, top games with real covers | Features, Stats page hero |
| `profile` | Level, badges, showcase of favourite games | Features, Stats page "Profil" |
| `settings` | Appearance (interface size; later themes) | News about interface size and themes |
| `platforms` | Detected stores with game counts | Optional: Download page |
| `friends` | Friends online, an invitation (when the screen exists) | Home "Joue avec tes potes" |

## 5. Steps (one visible step per session)
1. ~~Owner picks the sample library and approves the showcase approach.~~ Done.
2. ~~Showcase platform + `showcase.db` + sample sessions; tests.~~ Done.
3. Fixed 1920 × 1080 window and the capture key.
4. Capture every screen in French and English; owner checks each picture.
5. Replace the mockup pictures in the site; remove the `MAQUETTE` tags.

## 6. Open question
- `--showcase` is available in every build, like `--demo` (it only uses its own database).
  Keep it that way, or limit it to debug builds?
