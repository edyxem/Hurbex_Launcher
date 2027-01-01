**English** · [Français](design.fr.md)

# Design

The visual identity and the interaction rules of Hurbex. A change to the interface should follow
them; a change to the rules themselves is discussed first (see [CONTRIBUTING.md](../CONTRIBUTING.md)).

## 1. Identity

Black and white; **the only colour comes from the covers**: the game dresses the interface.

| Element | Rule |
|---|---|
| Colours | Background `#000`, surfaces `#0b0b0b` and `#161616`, lines `#262626`, text `#f2f2f2`, quiet text `#a3a3a3` |
| Ambient colour | The background takes the colour that stands out in the chosen game's cover (computed once per cover, `CoverTint`), with an adjustable strength; a game without a cover has its own stable colour |
| Start-up | The Hurbex logo (`docs/brand/`) fades in on black while Hurbex loads, then fades out above the first screen |
| Fonts | Anybody (titles, 125 % wide), Rubik (text), Oxanium (numbers and labels) — SIL OFL, in `assets/fonts` |
| Covers | Glass effect with varied reflections, rounded corners, a reflection that follows the mouse |
| Icons | Thin line icons (24 × 24 view box, 2-unit round strokes), white and "-dark" versions; no emoji |

## 2. Motion

Everything moves for a reason, with one shared language:

| Token | Duration | Used for |
|---|---|---|
| Flash | 140 ms | Hover, press, switches |
| Base | 260 ms | Something appearing, tabs, menus |
| Wide | 600 ms | Carousel, panels, ambience |
| Hero | 900 ms | Game launch, recap, badge unlocked |

- Curves: a soft exit (`cubic-out`) for what moves, a small rebound (`back-out`) for what is touched.
- Lists enter in a cascade, one item every 60 ms, the rest together after 10 items.
- **One single setting**: Full, Reduced (shorter, fades only) or None. It follows Windows'
  "reduce animations" setting; on a modest PC it is meant to be lowered automatically.
- Code: `src/ui/logic/AnimationLevel.cpp`, `src/ui/Motion.cpp`, keyframes in `ui/styles/base.rcss`.

## 3. Interactions

- **Launch**: double click, Enter or the Play button.
- **Act**: right click on a cover, or the Menu key (Shift+F10).
- **Search**: / or Ctrl K, one single search for games, actions (and friends in v1.1).
- **Arrange**: drag a card to move it; it tilts towards the cursor on hover.
- **Feedback**: each important action confirms with a short message, with "Undo" when it can be undone.
- **Panels**: chat and a friend's page open as side panels, closed with Esc or a click outside.

| Key | Action |
|---|---|
| Arrows | Browse |
| Enter | Play |
| F | Favorite |
| R | Random game (the dice) |
| V | Grid or carousel |
| / or Ctrl K | Search |
| Shift+F1 | HUD (FPS over the game) |
| Esc | Close / back |

## 4. Sounds

Short interface sounds, in `assets/sfx/ui`, `launch` and `notify`. They can be turned off and
their volume set in the settings. Every sound has a line with its source and licence in
`assets/sfx/LICENCES.md`.

## 5. Accessibility

- Everything works with the keyboard; real buttons and links, labels for screen readers.
- Text contrast at least 4.5:1.
- Windows' "reduce animations" setting is respected.
- **Interface size** setting (Auto, Normal, Large, Larger) for big or high-density screens, on top
  of Windows' own scale; reduced automatically (below 100 % if needed) when a screen would no longer fit in 1180 × 700.

## 6. Screens and the mockup

The interface was designed first as an interactive mockup (one HTML page per screen). The mockup
files are kept by the project owner and are not in the repository; the code names a screen as
"mockup screen *Name*". The real screens are shown in the [README](../README.md).

| Mockup name | Screen | In the code |
|---|---|---|
| Main | Home: 3D carousel, grid, summary of the chosen game | `home.rml`, `header.rml` |
| Commande | Search (command palette) | `palette.rml` |
| Session | Launch, sleep, end-of-game recap | `session.rml` |
| Fiche | Game page: Overview, Sessions, Properties, Saves | `game.rml` |
| Stats | Statistics | `stats.rml` |
| Profil | Player profile, level, badges | `profile.rml` |
| Notifications | Notifications panel | `notifications.rml` |
| Parametres | Settings | `settings.rml` |
| Bienvenue | First launch | `welcome.rml` |
| Etats | Difficult cases (executable not found, empty library…) | inside the screens concerned |
| Plateformes | Detected stores | `platforms.rml` |
| Animations, Identite | Motion language, visual identity | `base.rcss`, this document |
| Amis, Wishlist, Systeme | Friends, wishlist, tray and Windows notifications | v1.1, wishlist v1.2 / tray in `src/adapters/windows` |
