**English** · [Français](privacy.fr.md)

# Privacy policy

*Last updated: 29 November 2026 — Hurbex v1.0.*

Hurbex is local first: your library, your playtime and your saves stay on your PC. This policy
says what stays on the PC, what goes online, why, and what your rights are. The same text is in
the app (Settings → About). The legal notice is in [legal.md](legal.md).

## 1. Who is responsible

Hurbex is published by **edyxem**, an independent developer; it is a free, personal project.
Contact for any question about your data: **contact.hurbex@protonmail.com**.

Hurbex has no advertising, no tracking, no usage statistics and no cookies. The project sells and
shares no data.

## 2. On your PC only

Everything below is in `%LOCALAPPDATA%\Hurbex` and never leaves the PC. Nobody but you, not even
the publisher, has access to it.

| What | Where |
|---|---|
| Your library: installed games, favorites, hidden games, collections, card order | `hurbex.db` (SQLite) |
| Playtime, sessions, FPS, notes ("Where I was"), badges, XP, settings, news widgets, custom feeds, website bookmarks and article actions | `hurbex.db` |
| Cached news titles, source, date, feed-provided image URLs and article links | `hurbex.db` |
| Covers and banners downloaded or chosen by you | `covers\` |
| Cached news thumbnails | `news\images\` |
| Copies of your game saves | `saves\` |
| Downloaded Hurbex updates | `updates\` |

To detect your games, Hurbex **reads** the local files and registry entries of your stores. It
never changes them, except the Windows start-up entries of a launcher, and only when you ask.

You can export all your data as JSON and CSV (Settings), and delete it by deleting the
`%LOCALAPPDATA%\Hurbex` folder. Uninstalling Hurbex keeps this folder, so that a reinstall finds
your library again.

## 3. What goes online, why, and how to stop it

### Game information and covers (can be turned off)

When the setting **"Get covers and information online"** is on, Hurbex asks the project's server
function (hosted by Supabase in the European Union), once per game, for its name, description,
genres, cover and banner. The request contains only:

- the game's name, its store and its store identifier (for example `steam` and `570`);
- the interface language (`en` or `fr`).

It contains no account, no identifier of you or of your PC, and nothing about your playtime. The
server function asks the Steam store, IGDB and SteamGridDB; when the description is not in your
language, it has it translated by MyMemory. These services receive the server's request, not
yours: they see neither your IP address nor anything about you. Translations of descriptions
(public texts) are kept on the server for every player. Hurbex then downloads the pictures from
their hosts (Steam, IGDB, SteamGridDB). The answers are kept on your PC, so each game is asked
only once.

**Why**: to show your library with its pictures and descriptions, the service you ask for by
turning this setting on. **To stop it**: turn the setting off; without a connection, Hurbex makes
no request either.

### v1 — news views (only when opened)

The Home "Featured" newspaper reads its cached stories locally. Hurbex requests public RSS/Atom
feeds only when you open Alerts or the Featured page. Requests contain no account, game library,
or player identifier. Hurbex keeps story titles, publisher names, dates, categories, HTTPS links
and thumbnail URLs supplied by those feeds; article descriptions and full text are ignored. Feed
thumbnails are downloaded and cached locally. Custom feeds, website bookmarks, widget preferences
and Save/Read/Not interested choices stay in the local database. Hurbex never scrapes websites.
Feed and image hosts see your IP address as with any web request; opening an article or bookmark
sends you to that website in your system browser.

### Game news in Home's Row view (can be turned off)

When you stop on a Steam game in the Row view, and **"Get covers and information online"** is on,
Hurbex asks Steam's public news API (`api.steampowered.com`, ISteamNews) for that game's two
latest announcements. The request contains only the game's Steam number (for example `208650`);
no account, no identifier of you, nothing about your playtime. Steam sees your IP address, as with
any web request. Hurbex keeps the titles, dates and links while it runs; opening one sends you to
Steam in your system browser.

**Why**: to show what is new for the game you chose. **To stop it**: turn the setting off.

Your **captures** shown in the same hub (Steam screenshots, Xbox Game Bar captures) are read on
your PC only; small copies of them are kept in Hurbex's `captures` folder, and nothing about them
goes online.

### Hurbex updates (can be turned off)

When the setting **"Check for updates"** is on (it is by default), Hurbex asks GitHub once at start
which version of Hurbex is the latest (the project's public release page). The request contains
nothing about you, your games or your PC. A new version is only shown in the header: Hurbex
downloads it from GitHub only when you click Install, checks that it is signed by the project,
then installs it. Never during a game.

**Why**: to offer you fixes and new features. **To stop it**: turn the setting off.

### Your IP address

As with any web request, the servers your PC contacts (Supabase, GitHub, the picture hosts) see
your IP address. They may keep it for a short time in their technical logs, under their own
rules; the project does not use it and links it to nothing.

The project's server function counts how many new game pages one address asks for in an hour, so
that nobody can use up its quotas. It keeps only a fingerprint of the address (SHA-256, from which
the address cannot be read back), deleted after one day, and links it to nothing else.

## 4. Later: account and friends (v1.1, optional)

None of this exists in v1.0. This policy will be updated before v1.1, and Hurbex will tell you.
What is planned, only if you sign in:

- **Discord login** (OAuth2, on Discord's own page in your browser): your Discord identifier, name
  and avatar, and the list of your Discord servers (to suggest friends). Hurbex never sees your
  Discord password.
- **E-mail login**: your e-mail and password go only to Supabase Auth. Supabase keeps your e-mail
  and a hash of the password, never the password itself.
- **Online data** (Supabase, in the EU): your profile, friendships, the game you are playing (only
  if you share it), messages and invitations. A player only reads their own data and what their
  friends share.
- You will be able to delete your account and its online data in one click.

## 5. What Hurbex never does

- Ask for or store a store password.
- Read or send the list of games you own but have not installed.
- Inject anything into a game, or bypass anti-cheat, login or protection.
- Sell, share or analyse your data for advertising.
- Put a secret key in the app: the API keys stay on the server.

## 6. Your rights

You have the right to know which data concerns you, to receive it, to correct it, to delete it and
to object to its processing. For the data on your PC, you do it yourself: export in Settings,
deletion by deleting the folder. For anything else, write to **contact.hurbex@protonmail.com**;
you get an answer within one month.

Hurbex is published from Côte d'Ivoire: the Ivorian law no. 2013-450 on the protection of personal
data applies, and you can turn to the **ARTCI** (the telecommunications and ICT regulator of Côte
d'Ivoire). If you live in the European Union, the GDPR also protects you, and you can turn to the
authority of your country (in France, the CNIL).

## 7. Changes

If this policy changes, the date at the top changes, and Hurbex's changelog says so. Any change
that would send new data online stays off until you agree to it.
