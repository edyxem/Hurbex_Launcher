**English** · [Français](product.fr.md)

# Hurbex — the product

What Hurbex does, for whom, and what it promises. Each requirement has an ID (for example
`F-LA-01`); the code and the tests cite these IDs.

## 1. In one minute

A PC player today has Steam, Epic, Battle.net, EA, Ubisoft, Riot, HoYoPlay… Each one has its own
window, starts with Windows and uses memory in the background. The games are scattered, and modest
PCs suffer.

Hurbex is a free, open source (MIT) game launcher for Windows 10 and 11 that:

- finds the **installed** games by itself, with no account and no connection;
- launches them in one click, **without showing their store launcher**;
- keeps the other launchers closed when they are not needed, and shows the memory saved;
- tracks playtime and FPS, and protects game saves;
- makes the library beautiful and fun, and (from v1.1) lets players play with their friends.

"Hurbex" is a working name.

### Principles that never change

| Principle | What it means |
|---|---|
| Local first | Everything works offline; the Internet is only used for covers, prices and friends |
| Light | Smooth on a modest PC, almost nothing in memory while a game runs |
| Installed games only | Never the list of owned games |
| Respect for games and players | No injection into a game, no bypassing of anti-cheat or protection |
| Privacy | No platform password in Hurbex, minimal personal data, GDPR respected (see [privacy.md](privacy.md)) |

## 2. Goals

| Goal | Measure | Target |
|---|---|---|
| All games in one place | Installed games found automatically | 100 % of the games of the supported stores |
| Launch without friction | Player actions between opening Hurbex and the game starting | Under 3 s |
| No visible launcher | Launches without a store window | At least 9 out of 10 (updates excluded) |
| Light, window open | Memory when idle | ≤ 90 MB aimed, 140 MB maximum |
| Light, during a game | Memory while sleeping | ≤ 25 MB, GPU released |
| Discreet | CPU when nothing moves | 0 % (no frame drawn) |
| Smooth | Frames per second during animations | 60 on the reference PC |
| Fast start | First frame | < 1 s on SSD, < 2.5 s on a hard disk |
| Small | Installer size | < 25 MB |
| Reliable | Game saves lost | None |

## 3. Who it is for

| Profile | Situation | What they expect |
|---|---|---|
| The demanding player (the reference) | 100+ games on 5 to 10 stores, plays every evening | See everything, launch fast, advanced properties, FPS, safe saves, zero ban risk |
| The player on a modest PC (the constraint) | 4 GB of RAM, integrated GPU | A launcher that does not slow the games down and closes greedy launchers |
| The group player | Plays online with friends, lives on Discord | See who plays, invite, join, plan a game |

Reference alternatives: Playnite and GOG Galaxy. Hurbex stands out with its design, its active
management of the other launchers' memory, and friends built in.

## 4. Scope

- **v1 (target: 5 December 2026)** — everything that works without a server: installed games of
  10 stores + a local folder, direct launch, launchers closed automatically, update badge, game
  page and properties, sessions and recap, saves, search, collections, statistics,
  local profile with badges, notifications, settings, English and
  French, sounds, Hurbex updates.
- **v1.1 (about end of January 2027)** — login with Discord or with an e-mail and a password, online profile, friends,
  chat, invitations, planned games, Shelf view (switched off for now), public profile page, tray icon, "Report a problem".
- **v1.2 (February 2027)** — wishlist with the best legal deal.
- **v1.0.x (December 2026)** — beta follow-up: local log (section 6.13), fixes.
- **Later** — see [roadmap.md](roadmap.md): join a friend and emulators (v1.3), consolidation,
  FPS and HUD, Discord status, crash reports with consent, player guide (v1.4), launcher manager (v1.5), acquisition engine (v1.6), Linux and macOS (v2.0), community
  ecosystem, mobile app and cloud saves (v2.x).

### Never (deliberate choices, not omissions)

| Excluded | Why |
|---|---|
| Showing owned games that are not installed | Hurbex shows what can be played now |
| Store achievements | Replaced by Hurbex badges and levels |
| Injecting into games, bypassing anti-cheat, login or protection | Ban risk, terms of service |
| Typing a store password into Hurbex | Logins only happen on the official pages |
| macOS and Linux (before v2.0) | Windows 10 and 11 only until the port planned for v2.0 ([roadmap.md](roadmap.md)) |

## 5. The core loop

Choose a game → play → see the recap, without ever going through another launcher. A store window
only appears when a game requires an update; otherwise the store stays hidden and is closed after
the game.

## 6. Functional requirements

The Version column says when a requirement arrives.

### 6.1 First launch
| ID | Requirement | Version |
|---|---|---|
| F-PL-01 | Welcome screen. Its first step offers "Create an account", "Sign in" or "Later", with the same form as Settings > Account. After an e-mail sign-up it asks for the Hurbex name (one is suggested, kept when nothing is typed) and whether friends see the games being played; an account that already has a name is asked whether to keep it. "Later", or a Hurbex built without accounts, asks for a name kept on the PC, as in v1. Nothing is mandatory | v1 (account v1.1) |
| F-PL-02 | Automatic scan of the stores and of a chosen games folder, with visible progress | v1 |
| F-PL-03 | Choice of the executable when a game has several | v1 |
| F-PL-04 | Generated cover when no information exists online | v1 |
| F-PL-05 | Discord login (official OAuth2 page in the browser; Hurbex never sees the Discord password). Nothing more is asked: the Hurbex name (3–20 characters, a-z 0-9 _ ., unique) is taken from the Discord name, with four digits after it when it is taken; the player changes it whenever they want in Settings > Account | v1.1 |
| F-PL-06 | E-mail and password account: sign up with an e-mail and a password (8 characters minimum), e-mail confirmation and "Forgot password" through a code sent by e-mail and typed in Hurbex, then the same @username and bio as F-PL-05. The password only goes to Supabase Auth (HTTPS), which keeps a hash of it; Hurbex never stores it. Discord friends need a Discord login | v1.1 |
| F-PL-07 | The login session is kept safely on the PC (token encrypted by Windows, DPAPI), renewed by itself; "Sign out" erases it | v1.1 |
| F-PL-08 | What goes online: only the profile, the "Playing" presence and what the player chooses to share (badges, wishlist, playtime). The names of the installed games go online only if the player makes their library public (F-AM-18); the rest of the library and the sessions stay on the PC: no sync, so no conflict to handle | v1.1 |
| F-PL-09 | After the update that brings the accounts, a player who already used Hurbex is offered to create one (Discord or e-mail), once, on a second page of the "What's new" window. "Later" closes it for good; the account stays in Settings > Account. Not shown to a signed-in player, nor on a first installation (F-PL-01 offers it there) | v1.1 |
| F-PL-10 | Profile photo, always optional (the initials without one). With Discord, the Discord photo is taken by itself, and follows Discord until the player chooses or removes one; otherwise the player picks a picture of their PC (JPEG, PNG…), in the welcome screen, on the profile or in Settings > Account, and changes or removes it whenever they want. It works without an account (it then stays on the PC). It is cut into a square, made small (256 px, 40 KB at most) and loses its hidden information (place, camera) before it leaves the PC. Only friends and members of the same groups see it, not the players with a pending request | v1.1 |

### 6.2 Library (home screen)
| ID | Requirement | Version |
|---|---|---|
| F-BI-01 | 3D glass carousel and grid views, switched with V | v1 |
| F-BI-02 | Shelf view: the games side by side by their spines, like game cases, the chosen one shows its cover; V goes from the carousel to the grid then the shelf, and the choice is remembered. **Switched off since 2026-12-31** (`kShelfView` in `Shelf.h`): carousel and grid only | off |
| F-BI-03 | Sorts: recent, most played, A → Z with letter jump, "My layout" | v1 |
| F-BI-04 | Filters: All, Favorites, personal collections (created with +), Hidden when there are some | v1 |
| F-BI-05 | Summary of the chosen game: name, genres, store, 3-line description, hours, sessions, last time, last FPS, "Where I was" | v1 |
| F-BI-06 | Launch: Play button, Enter, double click | v1 |
| F-BI-07 | Right-click menu (also the Menu key, Shift+F10): Play or Update, game page, properties, saves, folder, desktop shortcut, favorite, hide, uninstall | v1 |
| F-BI-08 | Hide a game with "Undo" for 5 s | v1 |
| F-BI-14 | A hidden game is named nowhere outside the "Hidden" filter: not in the statistics, the profile, the share card or the notifications. Its time still counts in the totals. It stays hidden after being uninstalled and installed again | v1.1 |
| F-BI-09 | Cards tilt towards the cursor with a reflection; cards can be moved, the order is kept | v1 |
| F-BI-10 | "I don't know what to play" dice (R) | v1 |
| F-BI-11 | Ambient background in the colours of the cover, with the selected game's picture behind it (banner by default) | v1 |
| F-BI-12 | Shortcut bar: Play, right click, search, link to all shortcuts | v1 |
| F-BI-13 | Column of online friends | v1.1 |

### 6.3 Search
| ID | Requirement | Version |
|---|---|---|
| F-RE-01 | One single search, opened with / or Ctrl K | v1 |
| F-RE-02 | Finds games (name and genre), actions and friends; Enter launches the first result | v1 (friends v1.1) |

### 6.4 Launching and stores
| ID | Requirement | Version |
|---|---|---|
| F-LA-01 | Installed games detected: Steam, Epic, GOG, Ubisoft Connect, EA app, Battle.net, Xbox, Riot Client, HoYoPlay, Rockstar Games Launcher, local folder | v1 |
| F-LA-02 | Folders watched: an installed game appears, an uninstalled game disappears, with no action | v1 |
| F-LA-03 | Direct launch: the executable when the game starts alone, otherwise the store's official command, hidden in the background | v1 |
| F-LA-04 | Fallback per game: "Open the store's launcher" | v1 |
| F-LA-05 | Offer to remove the launchers from Windows start-up; start them only when a game needs them | v1 |
| F-LA-06 | Close the launcher properly after the game, after the cloud sync; never during a game, never a launcher the player opened | v1 |
| F-LA-07 | "UPDATE" badge for the stores that report it; Play becomes "Update" and opens the store at the right page | v1 |
| F-LA-08 | Platforms page: per store, installed games, folder, include or not, "Scan again" | v1 |
| F-LA-09 | Optional link of store accounts (Steam alone first, then Battle.net, Epic) or a name typed by hand, for online play | later (v1.4) |

### 6.5 Game session
| ID | Requirement | Version |
|---|---|---|
| F-SE-01 | Launch animation, full then shorter after 5 games, always skippable (Space, Esc, click) | v1 |
| F-SE-02 | Sleep during the game (or quit, as chosen): no rendering, memory given back to Windows | v1 |
| F-SE-03 | Playtime and sessions recorded automatically | v1 |
| F-SE-04 | End recap: duration, weekly streak, FPS, XP, badge earned, save copied, launcher closed and memory saved, "Where are you?" | v1 |
| F-SE-05 | FPS measured without injection (PresentMon); HUD over the game, position adjustable, Shift+F1 | later (v1.4) |
| F-SE-06 | Games started without Hurbex: their time counts too, once their window comes to the front (Windows tells Hurbex: nothing injected, no polling); Hurbex neither sleeps nor closes a launcher for them. Can be turned off | v1.1 |

### 6.6 Game page
| ID | Requirement | Version |
|---|---|---|
| F-FI-01 | Overview tab: description, screenshots, editable "Where I was", collections, location and size on disk | v1 |
| F-FI-02 | Sessions tab: last sessions with duration and FPS, average FPS, 1 % low, average and longest session | v1 |
| F-FI-03 | Properties tab: executable, renderer, resolution, arguments, launch mode, administrator, fullscreen optimizations, compatibility, scripts before and after, "before launching" (Do not disturb, HUD), hide, verify, uninstall | v1 |
| F-FI-04 | Saves tab: copy after each session, manual copy, confirmed restore with a safety copy first, keep 5, 10 or 20 copies | v1 |
| F-FI-05 | Edit the page: displayed name, cover, banner among several proposals or an imported picture, genres; Home background of the game: its banner (default), its softened cover, a picture of its own, or none | v1 |
| F-FI-06 | "I finished this game": the player says it (Hurbex cannot know it), the date is shown and exported, a second click takes it back | v1.1 |

### 6.7 Statistics, profile and badges
| ID | Requirement | Version |
|---|---|---|
| F-ST-01 | Statistics over a week, a month or a year: total time (compared with the period before), sessions, activity calendar, favourite day and hour, streaks, then one card per game with its share of the time and its own figures | v1 |
| F-ST-02 | Profile: level, title, XP bar, how XP is earned (+10/hour, +50/game with friends, +100 to +500/badge, +30/day streak) | v1 |
| F-ST-03 | Unlocked and locked badges with progress, including a secret badge | v1 |
| F-ST-04 | Showcase of 3 games and recent activity | v1 |
| F-ST-05 | Editable name, bio, status, picture; linked game accounts shown | v1.1 |
| F-ST-06 | Export of the player's data: library, playtime, sessions, notes and collections, as JSON (everything) and CSV (sessions), saved where the player chooses. Local, no network | v1 |
| F-ST-07 | Share card: a PNG picture of the profile (name, level, title, playtime, top 3 games with covers, badges), saved or copied. Made on the PC, no network | v1 |
| F-ST-08 | Share link: a player page online (`hurbex.games/profil`), off at the start, open to whoever has the link: their name, and their games and figures if they made them public (F-AM-18), never their photo. Turning it off closes the link for good | v1.1 |

### 6.8 Friends (v1.1)
| ID | Requirement | Version |
|---|---|---|
| F-AM-01 | Hub: friend requests, all friends in one block (who plays: a wide row with the game behind, since when, Join when it is possible; the others: a small card with their last game, or only online or offline; a search from 13 friends), planned games, friends' activity | v1.1 |
| F-AM-14 | Friends' column on Home: those playing first, with the cover of their game; a click opens the friend, "+" adds one | v1.1 |
| F-AM-02 | Add a friend by name; accept or decline a request | v1.1 |
| F-AM-03 | Friends of the stores, only through official ways, after a sign-in on the store's own page, never a password. **Steam**: "Sign in through Steam" then Steam's Web API from the server function (the Steam friends list must be public). **Epic**: only the friends who also accepted Hurbex (Epic's own rule). GOG, Ubisoft, EA, Xbox, Battle.net, Riot: no official way found, not offered. "Add" if they use Hurbex, otherwise "Invite to Hurbex". The sign-in form names, in its introduction, the stores that work, and no other | later (v1.4) |
| F-AM-04 | Friend panel, Profile tab: store names, installed games in common with Invite, plan a game (reminder 15 min before for both) (Join in v1.3, compared playtime in v1.4) | v1.1 |
| F-AM-05 | Friend panel, Messages tab: chat and invitations (Launch the game, Later); the chat only opens on request. An invitation can be to any multiplayer game of the player, whether or not the friend has it: a friend who does not have it is told so, and has no "Join" button. Only the name of the game of that invitation is sent, whether the library is public or not. When the friend says yes, the player gets a notification, and both are told to meet through the game's own friends list. "Later" is not a refusal: the friend can still join, and the player is told "later". An invitation is over after 4 hours | v1.1 |
| F-AM-19 | Nothing written is lost: a message written without a connection is kept on the PC, even if Hurbex is closed, shown as waiting, and leaves once, in order, when the connection is back. A click on one's own message offers "Delete for everyone": it disappears at the friend's or in the whole group. While the player reads older messages nothing moves: "New message" appears, and the message counts as read only once it is on screen | v1.1 |
| F-AM-06 | Join a friend in game, as far as the game and its store allow it (section 6.8.1) | v1.3 |
| F-AM-07 | Each game knows how it is played: solo only, multiplayer (online, local) and/or co-op, from the Steam store's categories and IGDB's game modes; shown on the game page | v1.1 (solo or not); the details and the game page in v1.3 |
| F-AM-08 | A solo-only game never offers Join or Invite: friends only see "Playing X". A game nobody describes can still be invited to | v1.1 |
| F-AM-09 | Remove a friend (they are not told): "…" button of their panel, with a confirmation. The games planned together go away; the messages come back if they become friends again | v1.1 |
| F-AM-10 | Block a player: they can no longer find me, write to me or invite me, and are not told. From the panel of a friend, a friend request or the members of a group (where their messages are then hidden from me). The list of blocked players, with "Unblock", is in Settings > Account | v1.1 |
| F-AM-11 | "Show my friends what I play" (Settings, on by default, asked at the first sign-in): off, friends see me online without a game, and no game is sent to the server | v1.1 |
| F-AM-12 | Hide a game from my friends only ("Hide from my friends" of the right-click menu, or the Properties of the game page): I keep it in my library; while I play it, friends see me online without a game, and it is not in the library I show them. Its name is never sent to the friends' server (filtered on the PC, not only hidden on screen); hidden in the middle of a game, it leaves their screen at once. Settings > Account lists these games and can show them again. "Hide the game" (F-BI-14) also takes it off the player's own screens | v1.1 |
| F-AM-13 | Groups of friends (20 people at most), to talk or to play: common chat, invitation of the whole group to a multiplayer game, planned games; any member may leave; friends are found by typing a part of their name. Two players of whom one blocked the other are never put in the same group by somebody else: Hurbex says that these players cannot be together, without saying why | v1.1 |
| F-AM-15 | Friends' activity says only what Hurbex can know without looking inside the games: first launch with Hurbex, time played, longest session, round number of hours, badge, and "finished" when the player said so. The Profile shows the player the same lines | later (v1.4) |
| F-AM-16 | With many friends (tried with 1,000): the Home column shows as many as the height allows, then "+92"; the Friends page shows 6 friends playing and 24 friends, then "Show more" | v1.1 |
| F-AM-17 | "Invite a friend to Hurbex": the player copies their own link (`https://hurbex.games/invitation#<code>`) and sends it themself, wherever they like; Hurbex contacts nobody. The page explains how to install Hurbex and hands the code over to it (`hurbex://invite/<code>`); the link can also be pasted in "Add a friend". Whoever opens it, once signed in, finds the player among their friend requests: accepted, they are friends at once and the player is notified; until then nobody is told anything. The link shows no name on the website, works for 30 days after it was last copied, and stops when the player turns it off or ends a friendship | v1.1 |
| F-AM-18 | See a friend's library: "Library" tab in their panel, the games in common first (a click invites), then their other games, with a search. In Settings > Account, the player chooses private or public for two things, each one apart: "My library" (the names of the installed games, never the hidden ones) and "My figures" (level, total playtime, number of badges, shown on the Profile tab). Public = their Hurbex friends only, not the members of a group nor the players with a request. Both are private at the start; back to private, what was sent is erased from the server | v1.1 |

#### 6.8.1 What "Join" means

Joining a friend means getting into **the same game session** as them. Hurbex cannot do it by
itself for every game: a game lets players join only through its own friends list, its store's
overlay or its servers. Hurbex therefore offers the most it can, through **official ways only**
(never injection, never an unofficial API), in this order:

| Level | When | What "Join" does |
|---|---|---|
| 1. Join the session | Steam game, the friend is in a joinable lobby or on a server, their Steam profile is public (Steam Web API presence) | Opens Steam's official join link (`steam://joinlobby/<app>/<lobby>/<friend>` or the game server address): the player lands in the friend's session |
| 2. Launch to join | Multiplayer game installed, no joinable session visible (Battle.net, Riot, Epic, EA, Ubisoft, local folders, most games) | Launches the game and says how to finish: "Join them from the game's friends list". The friend is told the player is coming |
| 3. Get the game | The game is not installed | No Join: "Open in the store" (the store's own page), never a download from Hurbex |
| — | Solo-only game | No Join and no Invite: the friend's activity only |

The button says what will really happen ("Join the session", "Launch to join"): never a promise
the game cannot keep.


### 6.9 Notifications and tray
| ID | Requirement | Version |
|---|---|---|
| F-NO-01 | Notifications panel with filters (All, Invitations, Friends, System), "Mark all as read", direct actions | v1 (social v1.1) |
| F-NO-02 | The close button minimizes Hurbex to the tray (setting: Minimize or Quit), with a notification the first time | v1.1 |
| F-NO-03 | Tray icon: click opens; right click shows profile, 3 last games, "launchers open for nothing" when needed, Friends, Notifications, Offline, Settings, Quit | v1.1 |
| F-NO-04 | Windows notifications when Hurbex is minimized: friend requests, messages, invitations, planned games (15 min before), deals. They show who, never the text of a message; none during a game; can be turned off | v1.1 |
| F-NO-05 | One instance only (started again, it brings the open one to the front); hurbex:// links to open an invitation (v1.1) and to launch a game; desktop shortcuts | v1 |
| F-NO-06 | Discord status "Playing X · via Hurbex", can be turned off | later (v1.4) |

### 6.10 Wishlist (v1.2)
| ID | Requirement | Version |
|---|---|---|
| F-WI-01 | Add a game by its name only | v1.2 |
| F-WI-02 | Best legal deal found automatically: price, store, historical low, "See the deal"; GG.deals credited with a link | v1.2 |
| F-WI-03 | Release and sale alerts, per game | v1.2 |
| F-WI-04 | Wishlist visible to friends (setting), "Aya wants it too" | v1.2 |

### 6.11 Settings and modes
| ID | Requirement | Version |
|---|---|---|
| F-PA-01 | Library: view, stores, folders, save copies, hidden games, scan at start-up, online information | v1 |
| F-PA-02 | Look: interface size (Auto, Normal, Large, Larger); one animations setting (Full, Reduced, None), chosen automatically on a modest PC; ambient background and its strength; the selected game's picture behind Home (on/off); interface sounds | v1 |
| F-PA-03 | Game: when a game starts (Sleep or Quit), default HUD and its position, recap, launchers only when needed, close them after the game, close button, start offline, start with Windows | v1 |
| F-PA-04 | Friends and privacy: who can invite me, show what I play, share badges, Discord status, wishlist visibility | v1 (social v1.1, wishlist v1.2) |
| F-PA-05 | Keyboard shortcuts listed | v1 |
| F-PA-06 | Offline mode: ONLINE / OFFLINE badge, explanation banner, everything local still works | v1 |
| F-PA-07 | Language: English and French | v1 |

### 6.12 Difficult cases and small pleasures
| ID | Requirement | Version |
|---|---|---|
| F-CD-01 | Executable not found: search automatically, choose the file, remove the game (with Undo) | v1 |
| F-CD-02 | Game without information: generated cover, choose or import a picture | v1 |
| F-CD-03 | Empty library: choose another folder, add a game by hand | v1 |
| F-CD-04 | Game closed right away: relaunch with DirectX 11, as administrator, see the properties. A game whose executable requires administrator rights is started elevated (Windows confirmation) | v1 |
| F-CD-05 | Easter eggs: Konami code (arcade mode), logo clicked 5 times | v1 |

Join (F-AM-06 to 08, section 6.8.1) comes in v1.3. The requirements for emulators (F-EM-01 to 09)
cloud saves (F-SC-01 to 05) and the mobile app (F-MO-01 to 07), and those of v1.5, v1.6 and v2.0, are in
[roadmap.md](roadmap.md).

### 6.13 Reports and help
| ID | Requirement | Version |
|---|---|---|
| F-RA-01 | Local technical journal (`%LOCALAPPDATA%\Hurbex\hurbex.log`, two files of 256 KB at most, no name of a game, a friend, a path or an e-mail), opened from Settings > Library | v1.1 |
| F-RA-02 | "Report a problem" (Settings and tray menu): opens a pre-filled GitHub issue (version, Windows, GPU, end of the log) that the player reads before sending | v1.1 |
| F-RA-03 | Crash report (minidump + log) prepared at the next start, sent **only if the player agrees** (NF-VP-02) | later (v1.4) |
| F-RA-04 | Player guide: first steps, FAQ (game not found, launcher left open, antivirus), on the website and in the repository | later (v1.4) |

## 7. Non-functional requirements

A version that exceeds a performance budget is not released.

| ID | Area | Requirement |
|---|---|---|
| NF-PE-01 | Performance | Memory ≤ 90 MB aimed with the window open and idle (accepted margin up to 140 MB); ≤ 25 MB minimized or sleeping |
| NF-PE-02 | Performance | 0 % CPU and no frame drawn when nothing moves; 60 fps during animations |
| NF-PE-03 | Performance | First frame < 1 s on SSD, < 2.5 s on a hard disk; installer < 25 MB |
| NF-PE-04 | Performance | Modest PC mode, automatic: real-time blur and card tilt turned off |
| NF-CO-01 | Compatibility | Windows 10 and 11, 64-bit; 2 cores, 4 GB of RAM, Direct3D 11 GPU (feature level 10_0) |
| NF-CO-02 | Compatibility | Per-user installation, without administrator rights |
| NF-AC-01 | Accessibility | Everything works with the keyboard, and with a controller from 1.0.1; real buttons and links, labels for screen readers |
| NF-AC-02 | Accessibility | Windows' "reduce animations" setting respected; text contrast at least 4.5:1 |
| NF-IN-01 | Languages | No hard-coded text; English and French complete |
| NF-SE-01 | Security | No secret key in the app or in the public repository; API calls go through a server function |
| NF-SE-02 | Security | No store password typed into Hurbex; logins on the official pages |
| NF-SE-03 | Security | No injection into a game; no bypassing of anti-cheat, login or protection |
| NF-SE-04 | Security | Against abuse: the server counts what each player sends and refuses beyond a limit, far above a normal use (30 messages a minute, 500 an hour; 10 friend requests a minute, 100 a day; 10 invitations a minute; 10 groups an hour…). A message written too fast is not lost: it waits and leaves by itself |
| NF-VP-01 | Privacy | GDPR: privacy policy, account deletion from Settings > Account (one confirmation, at once), hosting in the EU, minimal data |
| NF-VP-02 | Privacy | Crash reports sent only after the player agrees |
| NF-FI-01 | Reliability | No game save overwritten without a safety copy; a damaged copy is never restored; local database in WAL mode, with a safety copy every day and before each change of its tables |
| NF-FI-02 | Reliability | Offline, everything local stays usable; social features come back by themselves |
| NF-MA-01 | Maintainability | MIT open source code; automatic tests, CI, warnings treated as errors |
| NF-LE-01 | Legal | Licences of libraries, fonts (OFL) and sounds listed; API terms respected (GG.deals credited with a link) |

## 8. Acceptance (v1)

The v1 is accepted when all these scenarios pass on 3 modest PCs, end to end, without help:

- Install Hurbex without administrator rights; first scan: every installed game of the present stores appears with a cover
- Install then uninstall a game from its store: it appears then disappears by itself, its playtime is kept
- Launch a Steam, Epic, Battle.net and Riot game with a double click: no launcher window appears (updates excluded)
- Play 30 minutes: Hurbex stays at 25 MB or less, the recap shows the right duration, the FPS, the save copied and the memory saved
- Restore an old save: the game loads it, and the previous save still exists as a copy
- A Steam game that needs an update shows the badge, and "Update" opens Steam at the right place
- Find a game among 100 with / or Ctrl K and launch it in under 3 seconds
- Hide a game, undo, hide it again, find it in "Hidden"
- Close the window: Hurbex goes to the tray; relaunch a recent game from its menu
- Cut the Internet: everything local works, the offline banner shows; when it comes back, everything recovers
- Window open and still: 0 % CPU and ≤ 90 MB for 10 minutes; carousel at 60 fps
- Switch the interface to French: no English text left (and the other way round)
- Turn on "reduce animations" in Windows: Hurbex follows it
- Do everything with the keyboard, from the home screen to launching a game

**v1.1 adds:** sign in with Discord, sign up and sign in with an e-mail and a password (and reset it), add a friend, remove and block a player, see them playing, launch
the same game from their invitation, plan a game and get the reminder, delete the account.

**v1.2 adds:** add a game to the wishlist, see its best legal deal, get a sale alert.

## 9. Glossary

| Term | Meaning |
|---|---|
| Launcher / store | A store's program (Steam, Epic…) that installs and launches its games |
| Direct launch | Launching a game without showing its launcher |
| Sleep | Hurbex's state during a game: window hidden, no rendering, memory given back |
| Recap | End-of-game screen with duration, FPS, XP, badges |
| HUD | Small FPS display over the game |
| 1 % low | FPS of the slowest 1 % of frames; reveals stutters |
| Budget | A memory, CPU or time limit that must not be exceeded |
| Reference PC | The modest PC on which the budgets are measured (Intel UHD Graphics 600, 60 Hz) |
| Server function | A small online program that keeps the API keys secret (Supabase Edge Function) |
