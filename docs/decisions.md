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
| 2026-11-28 | **Updates of Hurbex made in-house** instead of WinSparkle: the latest GitHub release, an installer signed with ECDSA P-256 (key kept as a GitHub secret, signature checked with Windows' CNG), offered in the header and installed only when the player says so and no game runs | No new library or DLL: Windows already has HTTPS and signature checking. The installer is not code-signed yet, so this signature is what proves it comes from the project |
| 2026-11-29 | **No Windows code outside the adapters and platforms**, from now on: `core`, `services` and `ui/logic` include no Windows header | Prepares the Linux and macOS port (v2.0): replacing adapters, not rewriting Hurbex |
| 2026-11-29 | Downloads (v1.5) over **WinHTTP**, not libcurl; libtorrent-rasterbar (BitTorrent) and libarchive (archives), both BSD, to be confirmed after measuring their size | No duplicate HTTP library; the installer must stay under 25 MB |
| 2026-12-10 | **Controllers with SDL3** (zlib licence, about 2.4 MB in the .exe), only its controller part, on its own thread, read by polling; DS4Windows' copies hidden; the controller buttons become the keys Hurbex already knows | SDL3 knows hundreds of controllers (Xbox, PlayStation, Nintendo, others) and their battery; XInput alone misses PlayStation controllers. SDL3 is also what v2.0 uses on Linux and macOS. Polling costs almost nothing where waiting for events cost 4.5 % of a core. A small CPU share is accepted while a controller is connected |
| 2026-12-29 | Friends of the stores: **official sign-in only**, never read from the files of the installed launchers, even when it is technically possible | Those files hold the data of other people, who agreed to nothing; the terms of the stores ask for the player's request and a privacy policy |

## Later features

| Date | Decision | Why |
|---|---|---|
| 2026-10-25 | **Emulators**: emulated games in the library like any other; one data profile per emulator; Hurbex never provides, downloads or searches for ROMs, BIOS or firmware | Wanted by players; legal only with the player's own files |
| 2026-11-27 | Emulators planned for **v1.2** | Fits with the gamepad and TV mode |
| 2026-10-25 | **Cloud saves** only for games without a store cloud (local folder, emulators…), never for games already synced (Steam Cloud…); optional, needs an account | Two clouds on the same save would conflict |
| 2026-11-27 | **Translation of game descriptions** (English ↔ French) after the login (v1.1), through a server function, cached locally; then more interface languages | Many descriptions only exist in English; the key must stay on the server |
| 2026-11-27 | Translation **moved into v1**, with **MyMemory** (free, no key, no card; 50,000 characters a day with a contact e-mail kept as a server secret). Each translation kept in a shared table (`translations`), so a description is translated once for everyone; marked "translated automatically" in the app | Completely free; the shared table keeps the daily quota enough. Behind one function, so the service can change later (Cloudflare, DeepL) |
| 2026-11-29 | **Order after v1.2**: v1.3 consolidation (March 2027), v1.4 launcher manager (April), v1.5 acquisition engine (May → July), v2.0 Linux and macOS (August → October), v2.x community ecosystem; about one step a month, a version ships only when its checklist is green | One visible step at a time; quality before the calendar |
| 2026-11-29 | **Acquisition engine (v1.5)** on Hydra's model, simpler and more automatic: games listed in a Catalogue, direct download links added by the community or fetched from built-in sources by a server API, community sources as JSON manifests; Hurbex hosts no game file. Sources are untrusted until validated, no script runs automatically, every installation is confirmed, links can be reported and removed | Getting a game becomes as simple as launching it |
| 2026-11-29 | **Hurbex on Linux and macOS in v2.0**; Windows keeps Win32 + Direct3D 11, the other systems use SDL3; no FPS where it cannot be measured without injection | More players, the same account and friends everywhere; the Windows budgets stay measured |
| 2026-12-10 | **Controllers brought forward to 1.0.1**; the bridge that shows other controllers to games as an Xbox controller (virtual driver, optional) in 1.0.2; the TV mode stays later | Asked by players; Hurbex is made for the couch and the big screen |
| 2026-12-15 | **1.0.2 is a fix release** (white frames after using a controller); the controller bridge for games moves to a later version, to be decided | A visible bug found by a tester is fixed first, alone, through the built-in update |
| 2026-12-25 | **1.0.3 takes what was ready on the branch 1.1** (save copies after each session, "what's new" window, Install button in Settings > About); the number 1.1 stays for accounts and friends | Fixes reach the players without waiting for the online features; 1.1 keeps the meaning announced to them |
| 2026-12-29 | **E-mail login before Discord login**; the confirmation and "Forgot password" e-mails carry a **code typed in Hurbex**, not a link | A code also works when the e-mail is read on a phone, where a `hurbex://` link opens nothing |
| 2026-12-29 | **No picture rather than another game's**: the automatic cover is only taken when the name is the same game (short names such as GTA, Roman numbers and extra words in a folder name are understood) | "GTA VI" had received the cover of a mod |
| 2026-12-29 | **The account is offered once to the players who already use Hurbex**, after the update, on a second page of the "What's new" window | A button under the notes would be missed; asking again at each start would annoy, the account is optional |
| 2026-12-15 | **Home background chosen per game**, from pictures prepared once on the PC (sharp copy of the banner, cover reflection drawn in advance); no `mask-image`, at most 2 full-screen layers, empty layers hidden | Measured on the UHD 600: a mask or each extra full-screen layer cost about 2 ms per frame and dropped Home from 60 to 30 fps (bench/README.md) |
| 2026-12-15 | **Menu music put aside** (its code, track and setting stay, it no longer plays, no switch) | Not finished enough to be offered; easy to bring back |
| 2026-12-15 | **One git branch per version** (e.g. `1.0.1`), merged into `main` when the version is published | `main` always matches the latest published version |
| 2026-12-05 | Hurbex opens **full screen without the Windows title bar**; its own bar (minimise, simple window, close) comes down when the mouse touches the top; the simple window (Windows title bar, "maximize" = back to full screen) is remembered; `--windowed` forces a normal window | A launcher for the couch and the big screen; nothing of Windows on top of the covers |
| 2026-12-29 | The edges of round shapes are **smoothed one shape at a time** (`SmoothEdges.h`), MSAA stays off; RmlUi draws **straight onto the window** | Jagged circles and buttons; MSAA x4 measured again: 30 fps and 39 MiB more, the band costs nothing measurable |
| 2026-12-30 | The friends are **asked regularly** (one function, `sync_friends`), no permanent connection; only the game being played is sent, neither the list of installed games nor the playtime | Simple, 0 % CPU between two questions, works on the free tier; the privacy policy says that the library stays on the PC |
| 2026-12-30 | **Solo or multiplayer** is known from v1.1 (Steam store categories first, then IGDB), and an invitation can be to **any multiplayer game of the player**, not only to the games in common. A game nobody describes stays allowed; the friend who does not have the game is told so | The friends' libraries are not sent online, so "games in common" was empty most of the time; refusing a game because nobody describes it would block real multiplayer games |
| 2026-12-30 | **Invitation link** made of 64 random bits placed after `#`, sent by the player themself. Opening it creates nothing: the owner said yes by sending it, the other one by accepting. What follows `--link` on the command line is only searched for a code | No contact list, no e-mail sent by Hurbex, and the website never receives the code. A page that opens the link by surprise learns nothing about the player. Any website can write a `hurbex://` link: it must never become an option of the program |
| 2026-12-30 | **The welcome screen offers an account first**; "Later" is always there, never chosen by Enter, and then asks only for a name kept on the PC. The profile takes the Hurbex name, and follows it until the player types another one there | One question at a time: the name of the account and the name of the profile are never both asked. One form (`ui/screens/account_form.rml`) serves the welcome screen and the Settings |
| 2026-12-30 | **Login with Discord by PKCE**: the browser hands Hurbex a code through `hurbex://auth-callback`, worth nothing without a secret made for that login and kept in memory. The server takes the name from what Discord told Supabase (`auth.identities`), not from what the player can rewrite | Any website or program can open a `hurbex://` link: alone, such a link must never sign anybody in. No local web server, no port to open |
| 2026-12-30 | **Profile photos kept in the database**, as small JPEGs (40 KB at most), not in Supabase Storage. The friends list only carries a fingerprint of each photo; the photo is asked once, checked, then read from the PC | The same rules (RLS) as the friends protect them, with no public address to a photo; nothing is downloaded twice |
| 2026-12-30 | **Friends of Steam and Epic moved to a later version** (F-AM-03), the friends of Discord wait for Discord's answer; v1.1 ships with adding by name and the invitation link | The owner's choice: accounts, friends and photos first. The invitation link already reaches a friend of any store |
| 2026-12-30 | **A player can show their library and their figures to their friends** (F-AM-18), private by default. This changes the decision "neither the list of installed games nor the playtime" of the same day. Only names travel, in one text per player (128 KB at most); the friends list carries its fingerprint, and the games are asked when a panel opens. The table itself refuses data that is private | Asked by the owner; "games in common" finally works. Private by default keeps the promise of the privacy policy: nothing new goes online without a yes |

The details of each later feature are in [roadmap.md](roadmap.md).
