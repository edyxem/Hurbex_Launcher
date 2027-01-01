**English** · [Français](privacy.fr.md)

# Privacy policy

*Last updated: 1 January 2027 — Hurbex v1.1.*

Hurbex is local first: your library, your playtime and your saves stay on your PC, unless you choose to show the first
two to your friends. This policy
says what stays on the PC, what goes online, why, and what your rights are. The same text is in
the app (Settings → About). The legal notice is in [legal.md](legal.md).

## 1. Who is responsible

Hurbex is published by **edyxem**, an independent developer; it is a free, personal project.
Contact for any question about your data: **contact.hurbex@protonmail.com**.

Hurbex has no advertising, no tracking, no usage statistics and no cookies. The project sells and
shares no data.

## 2. On your PC only

Everything below is in `%LOCALAPPDATA%\Hurbex` and does not leave the PC, except what you choose
yourself to show to your friends (part 4). Nobody but you, not even
the publisher, has access to it.

| What | Where |
|---|---|
| Your library: installed games, favorites, hidden games, collections, card order | `hurbex.db` (SQLite) |
| Playtime, sessions, FPS, notes ("Where I was"), badges, XP, settings, notifications | `hurbex.db` |
| Covers and banners downloaded or chosen by you | `covers\` |
| Copies of your game saves | `saves\` |
| Safety copy of the library, made once a day | `hurbex.db.bak` |
| Technical journal: what Hurbex did and what failed, without the name of a game, a friend or your e-mail | `hurbex.log` |
| Downloaded Hurbex updates | `updates\` |

To detect your games, Hurbex **reads** the local files and registry entries of your stores. It
never changes them, except the Windows start-up entries of a launcher, and only when you ask.

To count the time of a game you started without Hurbex, it checks, when a window comes to the
front, whether its program is one of your installed games. Nothing about your other programs is
kept or sent. It can be turned off (Settings → Game and performance).

You can export all your data as JSON and CSV (Settings), and delete it with "Delete all my
data" (Settings) or by deleting the `%LOCALAPPDATA%\Hurbex` folder. Uninstalling Hurbex keeps this folder, so that a reinstall finds
your library again.

## 3. What goes online, why, and how to stop it

### Game information and covers (can be turned off)

When the setting **"Get covers and information online"** is on, Hurbex asks the project's server
function (hosted by Supabase in the European Union), once per game, for its name, description,
genres, cover and banner. The request contains only:

- the game's name, its store and its store identifier (for example `steam` and `570`);
- the interface language (`en` or `fr`).

A game added from a folder has no store: only its name is sent. Up to version 1.0.3, the path of
its program was sent as its identifier, by mistake; since 1.0.4 it never leaves your PC.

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
rules; the project links it to nothing.

The project's server function counts how many new game pages one address asks for in an hour, so
that nobody can use up its quotas. It keeps a fingerprint of the address, not the address itself,
deleted after one day, and links it to nothing else.

## 4. Account, friends and groups (version 1.1, optional)

Hurbex works without an account. Nothing in this section exists until you create one yourself, and
your notes and your saves stay on your PC even with an account. So do your library and your playtime,
unless you make them public yourself (Settings → Account): both are private at the start.

| What | Who can see it |
|---|---|
| E-mail sign-in: your e-mail, and a fingerprint (hash) of your password. The password itself is never kept, neither by Hurbex nor by the server | Nobody else |
| Discord sign-in: what Discord's own page lists before you accept (your identifier, name, avatar and e-mail). Hurbex never sees your Discord password. Your username and your photo are first taken from Discord; you can change both | Nobody else sees your Discord identifier and e-mail. Your username and photo: see below |
| Photo (optional): a small copy (256 px) without the hidden information of the file (place, camera) | Your friends and the members of your groups. Removing it deletes it from the server |
| Profile: username, short bio, colour, level | Your friends and the players you have a request with. Anybody else only finds you by typing your exact username |
| Friendships and requests | The two players |
| The game you are playing, since when | Your friends, and only while you share it. A game you hide from your friends is never sent |
| Your library, only if you make it public: the names of your installed games, never the ones you have hidden, from everybody or from your friends | Your friends (and your player page, if you turn it on). Back to private: erased from the server |
| Your figures, only if you make them public: level, total playtime, number of badges | Your friends (and your player page, if you turn it on). Back to private: erased from the server |
| Your player page (`hurbex.games/profil`), only if you turn it on: your username, and your library and your figures if they are public. Never your photo | Anybody who has the link, even without an account. Turning it off closes that link for good |
| Messages and invitations, planned games | The players they are between; in a group, its members |
| The players you blocked | Only you. Hurbex does not tell them |
| Against abuse: how many messages, requests or invitations you sent in the last minute, hour or day. Numbers only, neither the texts nor who received them | Nobody |

- **Where**: at Supabase, in the European Union. The server checks each reading: a player only gets
  their own data and what their friends share.
- **Messages** travel encrypted, but they are not end-to-end encrypted: the server keeps them
  readable, so the publisher could technically reach them. They are used for nothing else than
  showing them to the players concerned. Do not send a password or a bank card number in them.
- **Deleting a message**: click one of yours, then "Delete for everyone". Its text is erased from the
  server at once, and from the screen of the others as soon as their Hurbex hears about it. For 30
  days the server keeps its number, without the text, to tell the PCs that were off.
- **How long**: until you delete them or your account. Deleting an account deletes at once its
  profile, photo, friendships, messages (also for those who received them), invitations, planned
  games, blocks and these numbers.
- **Deleting your account**: Settings → Account → "Delete my account". What is on your PC does not
  change. The permission you gave Hurbex at Discord is removed in Discord's own settings. If you
  cannot open Hurbex, write to **contact.hurbex@protonmail.com** from the e-mail address of the account.
- **On your PC**: the sign-in is kept in `account.dat`, encrypted by Windows for your session only.
  Signing out deletes it. A message written without a connection waits in Hurbex's database, on
  your PC, until it is sent, even if you sign out meanwhile.

**Why**: to give you the account and the friends you ask for by signing up. **To stop it**: sign
out, or delete the account.

### Notifications

They are made on your PC. A notification of Windows shows who wrote or invites you, never the text
of the message. They can be turned off (Settings → Animations and sounds).

## 5. What Hurbex never does

- Ask for or store a store password.
- Read or send the list of games you own but have not installed.
- Inject anything into a game, or bypass anti-cheat, login or protection.
- Sell, share or analyse your data for advertising.
- Put a secret key in the app: the API keys stay on the server.

## 6. Your rights

You have the right to know which data concerns you, to receive it, to correct it, to delete it and
to object to its processing. For the data on your PC, you do it yourself: export in Settings,
deletion by deleting the folder. Your account is deleted in Settings → Account. For anything else, write to **contact.hurbex@protonmail.com**;
you get an answer within one month.

Hurbex is published from Côte d'Ivoire: the Ivorian law no. 2013-450 on the protection of personal
data applies, and you can turn to the **ARTCI** (the telecommunications and ICT regulator of Côte
d'Ivoire). If you live in the European Union, the GDPR also protects you, and you can turn to the
authority of your country (in France, the CNIL).

## 7. Changes

If this policy changes, the date at the top changes, and Hurbex's changelog says so. Any change
that would send new data online stays off until you agree to it.
