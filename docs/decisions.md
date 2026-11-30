**English** · [Français](decisions.fr.md)

# Decisions

The important choices of the project, with their date and their reason. Before reopening one of
them, read why it was taken; to change one, open an issue first. New decisions are added at the
end of their section.

## Product

| Date | Decision | Why |
|---|---|---|
| 2026-10 | Show **installed games only**, never the list of owned games | Hurbex is about what can be played now; it also needs no store account |
| 2026-10 | **Direct launch**: the game's executable when possible, otherwise the store's official command hidden in the background; never bypass a login, anti-cheat or protection | The goal is no visible launcher, without any ban risk |
| 2026-10 | **Launchers kept to a minimum**: removed from Windows start-up on request, closed after the game (after the cloud sync), never during a game nor when the player opened them | Memory for the games; never lose a cloud save |
| 2026-10 | **Update badge** for stores that report it in their local files; Play becomes "Update" and opens the store at the right page | The only moment a store window is useful |
| 2026-10 | Store achievements removed, replaced by **Hurbex badges and levels** (+10 XP per hour, +50 per game with friends, +100 to +500 per badge, +30 per day streak) | Works the same for every store |
| 2026-10 | Game performance only (HUD, last FPS, FPS per session, recap); **no "Performance" page** for the launcher itself | Only the game's performance matters to the player |
| 2026-10 | **Saves**: a local copy after each session, restore always preceded by a safety copy, keep 5/10/20 copies | A save must never be lost |
| 2026-10 | Wishlist with the best **legal** deal (GG.deals, credited with a link); no search or link to piracy sites | Legal, and protects the open source project |
| 2026-10 | Store accounts: **optional** link, through official logins only (Steam OpenID, Battle.net OAuth, Epic Account Services), or a name typed by hand; never a password in Hurbex | Privacy and trust |
| 2026-10 | Game information from **official APIs only** (Steam store API, IGDB, SteamGridDB), cached locally; no scraping | Reliable and respects the stores' terms |
| 2026-10 | English and French from v1 | The first players speak both |
| 2026-11-10 | **Login with Discord only** (OAuth2 through Supabase Auth, in the browser), replacing e-mail codes. *Widened on 2026-11-27, see below* | Players already have it, friends come with it, no password to manage |
| 2026-11-28 | **"Join" moves to v1.2**, with three levels: join the session (Steam's official links, when joinable), launch to join (most games: finish from the game's own friends list), nothing for solo games; games classified solo / multiplayer / co-op from Steam categories and IGDB game modes. v1.1 keeps accounts, friends, presence, chat and invitations | A launcher cannot join a session for every game: only the game or its store can. The button must promise only what will happen |
| 2026-11-10 | Discord friends imported only if Discord grants Social SDK access (`relationships.read`); otherwise suggestions from shared Discord servers (`guilds`), add by name and invitation link | Discord restricts the friends list |
| 2026-11-27 | **Two ways to log in**, both through Supabase Auth: Discord (the simplest, recommended) or an **e-mail and a password**. Basic protection first (e-mail confirmation, 8 characters minimum, Supabase's rate limits); stronger security later | Not every player uses Discord. Supabase Auth keeps only a hash of the password, Hurbex never stores it |
| 2026-11-29 | **v1.1 syncs nothing personal**: only the profile, the "Playing" presence and what the player chooses to share go online; the library and the sessions stay on the PC (F-PL-08) | Local first; no sync means no conflict between local and online data |
| 2026-11-29 | **Beta follow-up (v1.0.x)**: local log, "Report a problem" as a pre-filled GitHub issue the player reads first, crash reports sent only with consent (F-RA-01 to 04) | Beta testers need a simple way to report; no data leaves the PC without their agreement |
| 2026-11-30 | **Store links only**: built-in official stores plus custom HTTPS links saved locally; open in the system browser, never embed pages or install games | The stores remain responsible for their websites, logins and installations; Hurbex stays light |
| 2026-11-30 | Show local time/date and battery percentage/charging state when Windows reports a battery | Useful at a glance, without polling continuously or showing a meaningless battery on desktops |
| 2026-11-30 | **Static Home wallpapers first**: convert a chosen local image to 1920 × 1080; defer video backgrounds until their idle CPU, GPU and memory costs can be evaluated | Personalisation without compromising render-on-demand or adding a video dependency |
| 2026-11-30 | **Expandable Home news panel**: fetch public publisher RSS/Atom feeds only when opened; show titles, source and date, open the original article in the browser, and cache locally | Useful news without scraping, republishing article text, or covering the game carousel by default |
| 2026-11-30 | **Actu Geek dashboard**: a dedicated navigation screen with individually enabled Hardware, Gaming, Comics, Anime/Manga, Films and Tech widgets; remember choices locally and use public RSS/Atom headlines | Each player can focus on the subjects they want, without copying article text or adding another service dependency |

## Technical

| Date | Decision | Why |
|---|---|---|
| 2026-10 | **C++20** for the whole launcher (MSVC); Rust possible later for an isolated module reading untrusted data; no assembly | Same speed and memory as Rust, but the best interface and Windows building blocks are in C++. Assembly brings nothing to a program that mostly waits for the GPU, the disk and the network |
| 2026-10 | **RmlUi** for the interface (HTML/CSS-like, MIT), official Win32 + Direct3D 11 backend | The only light engine with the blur, shadows, gradients and 3D the design needs. Rejected: Qt Quick (too heavy to ship), WebView2 / Electron / Tauri (100 MB and more), WinUI 3 (runtime to install), Slint (blur only with the heavier Skia renderer; plan B) |
| 2026-10 | **Render on demand**: no frame drawn when nothing moves | 0 % CPU when idle |
| 2026-10 | **Two databases**: SQLite (WAL) on the PC for everything personal; Supabase (free tier, EU) online only for what is shared with friends | Local first, works offline, GDPR |
| 2026-10 | **Secret keys only on the server** (Supabase Edge Functions); the app ships only the public anon key | An open source app cannot hide a key |
| 2026-10 | Modules compiled into one .exe, static libraries (`x64-windows-static`), no DLL | Simpler, faster start, no memory overhead |
| 2026-10 | FPS measured with **PresentMon** (ETW traces), never by injection; the HUD is a separate window over the game | No anti-cheat risk |
| 2026-11-24 | Memory budget when idle: **90 MB aimed, 140 MB accepted** | The maximized window, ten screens and the covers brought it to about 96 MB |
| 2026-11-24 | Hurbex opens maximized; the carousel adapts to the window (minimum size 1180 × 700) | Uses big screens, still fits small ones |
| 2026-11-24 | **No MSAA**; the gradients of every card replaced by one pre-drawn picture | MSAA halved the frame rate in full screen on a modest GPU |
| 2026-11-24 | Installer: **Inno Setup**, per user, without administrator rights; uninstalling keeps the player's data. Not signed yet | Free and open source; MSIX outside the Store needs a paid certificate |
| 2026-11-27 | **Interface size** setting: Auto (follows the window, up to 125 %), Normal, Large (115 %), Larger (130 %), on top of Windows' scale, reduced when the screens would not fit | Testers found the text too small on some big screens |
| 2026-11-27 | A game whose executable requires administrator rights is started elevated (Windows confirmation) instead of failing | Some local games refused to start |
| 2026-11-30 | **Gamepad navigation**: XInput first on all screens (D-pad/left stick, A confirm, B back); DualShock 4 and DualSense use DS4Windows, started only when a Sony controller is detected. No non-XInput HID/DirectInput support or virtual keyboard in this first version | Windows supplies XInput for Xbox-compatible controllers; DS4Windows exposes Sony controllers as virtual Xbox controllers |
| 2026-11-28 | **Updates of Hurbex made in-house** instead of WinSparkle: the latest GitHub release, an installer signed with ECDSA P-256 (key kept as a GitHub secret, signature checked with Windows' CNG), offered in the header and installed only when the player says so and no game runs | No new library or DLL: Windows already has HTTPS and signature checking. The installer is not code-signed yet, so this signature is what proves it comes from the project |
| 2026-11-29 | **No Windows code outside the adapters and platforms**, from now on: `core`, `services` and `ui/logic` include no Windows header | Prepares the Linux and macOS port (v2.0): replacing adapters, not rewriting Hurbex |
| 2026-11-29 | Downloads (v1.5) over **WinHTTP**, not libcurl; libtorrent-rasterbar (BitTorrent) and libarchive (archives), both BSD, to be confirmed after measuring their size | No duplicate HTTP library; the installer must stay under 25 MB |

## Later features

| Date | Decision | Why |
|---|---|---|
| 2026-10-25 | **Emulators**: emulated games in the library like any other; one data profile per emulator; Hurbex never provides, downloads or searches for ROMs, BIOS or firmware | Wanted by players; legal only with the player's own files |
| 2026-11-27 | Emulators planned for **v1.2** | Fits with TV mode |
| 2026-10-25 | **Cloud saves** only for games without a store cloud (local folder, emulators…), never for games already synced (Steam Cloud…); optional, needs an account | Two clouds on the same save would conflict |
| 2026-11-27 | **Translation of game descriptions** (English ↔ French) after the login (v1.1), through a server function, cached locally; then more interface languages | Many descriptions only exist in English; the key must stay on the server |
| 2026-11-27 | Translation **moved into v1**, with **MyMemory** (free, no key, no card; 50,000 characters a day with a contact e-mail kept as a server secret). Each translation kept in a shared table (`translations`), so a description is translated once for everyone; marked "translated automatically" in the app | Completely free; the shared table keeps the daily quota enough. Behind one function, so the service can change later (Cloudflare, DeepL) |
| 2026-11-29 | **Order after v1.2**: v1.3 consolidation (March 2027), v1.4 launcher manager (April), v1.5 acquisition engine (May → July), v2.0 Linux and macOS (August → October), v2.x community ecosystem; about one step a month, a version ships only when its checklist is green | One visible step at a time; quality before the calendar |
| 2026-11-29 | **Acquisition engine (v1.5)** on Hydra's model, simpler and more automatic: games listed in a Catalogue, direct download links added by the community or fetched from built-in sources by a server API, community sources as JSON manifests; Hurbex hosts no game file. Sources are untrusted until validated, no script runs automatically, every installation is confirmed, links can be reported and removed | Getting a game becomes as simple as launching it |
| 2026-11-29 | **Hurbex on Linux and macOS in v2.0**; Windows keeps Win32 + Direct3D 11, the other systems use SDL3; no FPS where it cannot be measured without injection | More players, the same account and friends everywhere; the Windows budgets stay measured |

The details of each later feature are in [roadmap.md](roadmap.md).
