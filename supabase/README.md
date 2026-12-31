# Supabase — the online part of Hurbex

Hurbex uses two databases (see [docs/architecture.md](../docs/architecture.md#3-data)): SQLite on
the player's PC for everything personal, and Supabase (Postgres, free tier, EU region) online.

- **v1**: only the **Edge Functions**, which keep the secret API keys (SteamGridDB, IGDB,
  GG.deals). The app never has a secret key; it only knows the project's public address and
  "anon" key (`assets/online.json`).
- **v1.1**: accounts (login with Discord, or with an e-mail and a password), profiles, friends, presence, chat, invitations,
  planned games.
- **v1.2**: wishlist and deals.

## Content

| Path | Role |
|---|---|
| `config.toml` | The login settings of the online project (`supabase config diff`, then `supabase config push`) |
| `templates/` | The two e-mails of the account: confirmation code, new password code |
| `migrations/` | SQL schema of the online tables, with Row Level Security on every table |
| `tests/` | Plays the rules of `migrations/` with several test players, on this PC only (see below) |
| `functions/metadata/` | Name, description, genres, solo or multiplayer, cover and banner of a game (Steam store API, IGDB, SteamGridDB "grids" and "heroes") |
| `functions/deals/` | Best legal deal of a game (GG.deals, credited with a link) — v1.2 |
| `.env.example` | Names of the secrets to set (the real `.env` is never committed) |

## Commands

```powershell
supabase login
supabase link --project-ref <ref>
supabase db push                                  # applies migrations/
supabase secrets set --env-file supabase/.env     # file ignored by git
supabase functions deploy metadata
```

## Testing the rules with several players

```powershell
powershell -ExecutionPolicy Bypass -File supabase/tests/run.ps1
powershell -ExecutionPolicy Bypass -File supabase/tests/run.ps1 -Serve 54400
```

It starts a throw-away PostgreSQL server in a temporary folder, applies every migration, then test
players become friends, talk, create a group and try what is forbidden. The online project is never
contacted. It needs the programs of PostgreSQL (https://www.postgresql.org/download/windows/).
The tests are played twice, at the same time: in a database where new tables are closed, and in one
where they are open to signed-in players, as in older Supabase projects. Run it after any change in
`migrations/`.

`-Serve 54400` runs no test: it keeps that server on, behind a small imitation of Supabase
(`tests/server.mjs`, needs Node.js; accounts are accepted without an e-mail), so that several Hurbex
can talk to each other on this PC: see "Trying the friends" in
[docs/development.md](../docs/development.md). Enter stops it, and everything in it is erased.

## Covers and game information (v1)

1. Put the SteamGridDB key in `supabase/.env` as `STEAMGRIDDB_API_KEY=...` (optional:
   `TWITCH_CLIENT_ID` and `TWITCH_CLIENT_SECRET` for IGDB), then `supabase secrets set --env-file
   supabase/.env` and `supabase functions deploy metadata`.
2. Copy the project's address and its public **anon** key (Project Settings > API) into
   `assets/online.json`. Only these two public values ship in the app; empty values keep Hurbex
   offline.
3. Hurbex asks the function once per game (setting "Get covers and information online"),
   downloads the cover and the banner and keeps everything in `%LOCALAPPDATA%\Hurbex`.
4. Translations of descriptions (English <-> French): put a contact e-mail in `supabase/.env` as
   `MYMEMORY_EMAIL=...` (MyMemory, free, no key; the e-mail raises its quota to 50,000 characters
   a day) and apply the migration `20261127000000_translations.sql` (`supabase db push`): the
   table `translations` keeps every translation for all players. Without the e-mail, nothing is
   translated.
5. After a change of `functions/metadata/` (for example the banner), deploy it again:
   `supabase functions deploy metadata`. An older function simply answers without a banner.
6. Shared cache and limit (migration `20261130000000_metadata_cache.sql`, `supabase db push`):
   every answer is kept 30 days for all players, and one caller gets at most 1000 new answers an
   hour (HTTP 429 beyond: Hurbex asks again at the next scan). Without the migration the
   function still works, without cache nor limit.
7. Who reads which profile (migration `20261229000000_profile_privacy.sql`, before v1.1): only
   friends and players with a request see a profile, nobody else sees the Discord name, and other
   players are found by their exact username only. Deploy the functions `metadata` and `visuals`
   again: the fingerprint of an address is now made with the function's secret.

## Login with Discord (v1.1)

1. Create an application on https://discord.com/developers/applications (OAuth2 tab) and add
   Supabase's callback address: `https://<project>.supabase.co/auth/v1/callback`.
2. In Supabase: Authentication > Providers > Discord, paste the Client ID and the Client Secret
   (the secret stays at Supabase, never in the app).
3. In Supabase: Authentication > URL Configuration, `hurbex://auth-callback` must be among the redirect
   URLs (it is in `config.toml`). Hurbex opens the page in the browser, which comes back with that link.
   Migration `20261230060000_discord_name.sql`: the Hurbex name is taken from the Discord name.
   Migration `20261230090000_photos.sql`: the profile photos (table `photos`, 40 KB at most each).
   Migration `20261230100000_shared_profiles.sql`: the library and the figures shown to friends (private by default).
   Migration `20261229120000_blocks.sql`: the blocked players (table `blocks`).
   Migration `20261230210000_delete_account.sql`: `delete_account()`, called by "Delete my account". Check it once
   online with a trial account: the `postgres` role must be allowed to delete a row of `auth.users`.
   Migration `20261230220000_limits.sql`: the limits against abuse (table `private.spent`; the numbers are in `private.limits()`).
   Then put `"discord": true` in `assets/online.json`: without it Hurbex shows no Discord button.
4. Discord friends: the `relationships.read` scope needs access to Discord's Social SDK (request
   form on Discord's OAuth2 documentation page). Without it, Hurbex suggests players who share a
   Discord server (`guilds` scope).

## Login with an e-mail and a password (v1.1)

1. The settings are in `config.toml`: e-mail confirmation on, 8 characters minimum, and the two
   e-mails of `templates/`, which carry a **code** typed in Hurbex (no link). `supabase config diff`
   shows what would change online, `supabase config push` sends it.
2. **An e-mail service (SMTP) is needed before players use it**: Supabase's own sends 2 e-mails an
   hour, and only to the addresses of the project's team. Authentication > Emails > SMTP Settings.
3. Hurbex sends the e-mail and the password to Supabase Auth over HTTPS with the public anon key;
   Supabase keeps only a hash of the password. Hurbex never stores the password.
4. Later: two-factor authentication and a check against leaked passwords (see docs/roadmap.md).

Docs: https://supabase.com/docs/guides/auth/passwords ·
https://supabase.com/docs/guides/functions · https://supabase.com/docs/guides/database/postgres/row-level-security ·
https://supabase.com/docs/guides/auth/social-login/auth-discord · https://docs.discord.com/developers/topics/oauth2
