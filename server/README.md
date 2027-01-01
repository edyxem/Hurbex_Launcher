# The server of Hurbex

*[Français](README.fr.md)*

A small server in front of Supabase. It adds what Supabase alone does not give for free: **modules**
of our own with a clear API, and a **live connection** (WebSocket), so that a friend who arrives,
plays, leaves or writes is seen at once instead of a few seconds or minutes later.

Not online yet. Without it Hurbex works as before: it asks every few seconds.

| Piece | Choice | Licence | Price |
|---|---|---|---|
| Where it runs | Cloudflare Workers and Durable Objects, free plan | | 0 € |
| Routes | Hono | MIT | |
| Language | TypeScript | Apache-2.0 | |
| Tool | wrangler (runs it on a PC, puts it online) | MIT / Apache-2.0 | |
| Accounts and data | Supabase, unchanged ([supabase/](../supabase/README.md)) | | 0 € |

None of this ships with Hurbex.

## How it is organised

| Path | Role |
|---|---|
| `src/index.ts` | Where a request arrives; the list of the modules |
| `src/modules/` | One subject = one module = its routes under `/v1/<name>` |
| `src/core/` | What the modules share: who is signed in (`auth`), Supabase (`supabase`), limits, small bodies, what a request must hold (`check`), who to warn (`news`), and the three together in one line per route (`action`) |
| `src/live/Hub.ts` | Holds the open connections, says "something changed" to the right friends |
| `wrangler.jsonc` | The settings of Cloudflare. Nothing secret |
| `tests/` | The whole server, started for real, with a fake Supabase |

| Route | Who | What |
|---|---|---|
| `GET /v1/health` | anybody | `{"ok":true}` |
| `GET /v1/live` | a player | opens the live connection |
| `PUT /v1/presence` | a player | `{"game": "Elden Ring" or null, "since": milliseconds or null}` |
| `POST /v1/messages/…` | a player | `send`, `invite` (to play), `answer` (an invitation), `plan` (a game), `delete` (one's own message) |
| `POST /v1/groups/…` | a player | `create`, `add`, `leave`, `send`, `invite`, `answer`, `plan`, `delete` |

What each route takes is written at the top of its module: the same fields as the function of the
database it runs.

Errors are one word: `{"error":"signed_out"}`, `too_fast`, `bad_request`, `unavailable`…

Next modules: friends, profiles, games. **To add one**: write
`src/modules/<name>.ts` on the model of `messages.ts`, add it to the list in `src/index.ts`, add its
tests. The other modules do not change.

## Security

- **The live connection carries nothing private**: only `{"type":"changed","what":"messages"}`.
  Hurbex then asks its usual question, and the Row Level Security of the database decides.
- **Every request is checked**: the token is read from a header (never from the address, which ends
  up in logs) and Supabase says whose it is. What a player writes is written with *their* rights.
- **The server's own key** (`SUPABASE_SERVER_KEY`) is only used for the few functions that no player
  can call (`supabase/migrations/…_live.sql`, `…_live_chat.sql`): they say who to warn, never what was
  written. It is kept by Cloudflare, never in this folder.
- **Limits**: by address before the sign-in, by player after it, 10 connections opened a minute and
  5 at a time per player, small bodies only. The exact limits stay in the database.
- **The logs** hold neither a token, nor a key, nor what a player sent.

## On your PC

```powershell
cd server
npm install
npm run check     # the types
npm test          # about 25 s
npm run trial     # in front of the trial Supabase: see docs/development.md
```

## Putting it online (later)

1. Create a free Cloudflare account, then `npx wrangler login`.
2. Apply the migrations of `supabase/` to the online project (`supabase db push`).
3. `npx wrangler secret put SUPABASE_SERVER_KEY`: paste the *secret* key of the Supabase project.
4. `npx wrangler deploy`, then open `/v1/health`.
5. Put its address in `assets/online.json` (`serverUrl`).
6. Name Cloudflare in the privacy policy (`docs/privacy.md` and the website): it sees the IP address
   of the players and carries their requests; the connections are kept in the European Union.
7. Read the real processor time per request in Cloudflare's dashboard: the free plan allows 10 ms.
   On a PC our own code takes about 0.2 ms, the tool around it far more.

Free plan: 100,000 requests a day. Beyond, the server answers with an error until midnight (UTC),
nothing is billed, and Hurbex does everything with Supabase directly, which it asks every few seconds.
