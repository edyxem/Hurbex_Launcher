// Edge Function "metadata": the cover and the banner (SteamGridDB), the proper name, the description and the
// genres of one game, in the player's language when possible. The API keys STAY HERE, in the
// function's secrets; Hurbex only knows the public "anon" key of the project.
//
// Sources: the Steam store API (official names and descriptions, in French too; no key),
// IGDB as a fallback (English only), SteamGridDB for the cover and the banner ("hero").
//
// Call from Hurbex: GET /functions/v1/metadata?name=<name>&platform=steam&id=570&lang=fr
// Answer (JSON): { "name": "...", "cover": "<image url>" | null, "coverSource": ..., "banner": "<image url>" | null,
//                  "description": "...", "descriptionLang": "fr" | "en", "translatedFrom": "en" | "fr" | null,
//                  "translationPending": false, "genres": ["..."], "mode": "solo" | "multiplayer" | "" }
// A description that is not in the player's language is translated (translate.ts, MyMemory).
// Secrets (supabase secrets set): STEAMGRIDDB_API_KEY; optional TWITCH_CLIENT_ID and
// TWITCH_CLIENT_SECRET for IGDB; MYMEMORY_EMAIL (contact e-mail) for the translations.
// Docs: https://www.steamgriddb.com/api/v2 · https://api-docs.igdb.com/

import { allowNewAnswer, cachedAnswer, keepAnswer, sha256Hex } from "./db.ts";
import { bestMatch, folderMatch, fullName, looksLikeExtra, looksLikePatchNotes, sameGame } from "./match.ts";
import { igdbMode, type Mode, steamMode } from "./mode.ts";
import { cacheText, callerAddress, igdbText, type MetadataRequest, readRequest } from "./request.ts";
import { looksEnglish, translateCached } from "./translate.ts";

const SGDB = "https://www.steamgriddb.com/api/v2";

type Answer = {
  name: string;
  cover: string | null;
  coverSource: string | null;
  banner: string | null;
  description: string;
  descriptionLang: string;
  translatedFrom: string | null;  // "en" or "fr" when the description was translated automatically
  translationPending: boolean;    // a translation was needed but failed (quota): ask again later
  genres: string[];
  mode: Mode;                     // played alone or with others ("" = nobody says)
};

// ---- Steam store (official name, description and genres in the player's language) ----
const STEAM_LANG: Record<string, string> = { fr: "french", en: "english" };

// The store's short description is HTML-escaped text, sometimes with a few tags.
function plain(html: string): string {
  return html
    .replace(/<[^>]*>/g, " ")
    .replace(/&quot;/g, '"').replace(/&#39;|&apos;/g, "'").replace(/&amp;/g, "&")
    .replace(/&lt;/g, "<").replace(/&gt;/g, ">").replace(/&nbsp;/g, " ")
    .replace(/\s+/g, " ").trim();
}

async function steamStore(name: string, platform: string, id: string, lang: string):
    Promise<{ name: string; description: string; genres: string[]; mode: Mode } | null> {
  const l = STEAM_LANG[lang] ?? "english";
  let appid = platform === "steam" && /^\d+$/.test(id) ? id : "";
  if (!appid) {
    // Search by name; keep a result only when it is the same game (match.ts): never another game
    // whose name starts the same, never a bundle or a pack.
    const r = await fetch(
      `https://store.steampowered.com/api/storesearch/?term=${encodeURIComponent(name)}&l=${l}&cc=FR`,
    );
    if (!r.ok) return null;
    const j = await r.json();
    const items: { name: string; id: number; type?: string }[] = Array.isArray(j?.items) ? j.items : [];
    const hit = bestMatch(items.filter((it) => !it.type || it.type === "app"), name);
    if (!hit) return null;
    appid = String(hit.id);
  }
  const r = await fetch(`https://store.steampowered.com/api/appdetails?appids=${appid}&l=${l}&filters=basic,genres,categories`);
  if (!r.ok) return null;
  const j = await r.json();
  const data = j?.[appid]?.success ? j[appid].data : null;
  if (!data) return null;
  const description = plain(data.short_description ?? "");
  return {
    name: data.name ?? "",
    description: looksLikePatchNotes(description) ? "" : description, // then IGDB's summary
    genres: Array.isArray(data.genres) ? data.genres.map((g: { description: string }) => g.description) : [],
    mode: steamMode(data.categories),
  };
}

async function sgdb(path: string): Promise<any | null> {
  const key = Deno.env.get("STEAMGRIDDB_API_KEY");
  if (!key) return null;
  const r = await fetch(`${SGDB}${path}`, { headers: { Authorization: `Bearer ${key}` } });
  if (!r.ok) return null;
  const j = await r.json();
  return j?.success ? j.data : null;
}

// A box cover (600 × 900, still picture, no logo-only or animated grids).
const GRID = "?dimensions=600x900&types=static&nsfw=false&humor=false";
// A banner ("hero", 1920 × 620, still picture): the wide picture at the top of the profile.
const HERO = "?dimensions=1920x620&types=static&nsfw=false&humor=false";

// How SteamGridDB knows the game: by its Steam app id (the surest match), else by the best
// match of a name search (other stores and local folders). Null when it does not know it.
async function steamGridGame(name: string, platform: string, id: string): Promise<string | null> {
  if (platform === "steam" && /^\d+$/.test(id)) return `steam/${id}`;
  const found = await sgdb(`/search/autocomplete/${encodeURIComponent(name)}`);
  if (!Array.isArray(found) || found.length === 0) return null;
  // Only the same game: no picture rather than the picture of another game (match.ts).
  const hit = bestMatch(found, name) ?? (platform === "local" ? folderMatch(found, name) : null);
  return hit ? `game/${hit.id}` : null;
}

// The first picture of this kind ("grids" = covers, "heroes" = banners), or null.
async function steamGridPicture(kind: "grids" | "heroes", game: string | null, filter: string): Promise<string | null> {
  if (!game) return null;
  const pictures = await sgdb(`/${kind}/${game}${filter}`);
  return Array.isArray(pictures) && pictures.length > 0 ? pictures[0].url : null;
}

async function steamGridCover(name: string, platform: string, id: string): Promise<{ cover: string | null; banner: string | null }> {
  let game = await steamGridGame(name, platform, id);
  let cover = await steamGridPicture("grids", game, GRID);
  if (!cover && game?.startsWith("steam/")) {
    // A Steam game without a cover under its app id: try the name search too.
    const found = await sgdb(`/search/autocomplete/${encodeURIComponent(name)}`);
    const hit = Array.isArray(found) ? bestMatch(found, name) : null;
    if (hit) {
      game = `game/${hit.id}`;
      cover = await steamGridPicture("grids", game, GRID);
    }
  }
  const banner = await steamGridPicture("heroes", game, HERO);
  return { cover, banner };
}

// IGDB (optional): description and genres. Skipped when the Twitch secrets are not set.
let token: { value: string; expires: number } | null = null;

type IgdbGame = { name?: string; summary?: string; genres?: { name: string }[]; game_modes?: number[]; total_rating_count?: number };
const NONE = { name: "", description: "", genres: [] as string[], mode: "" as Mode };

async function igdbQuery(endpoint: string, body: string): Promise<any[]> {
  const id = Deno.env.get("TWITCH_CLIENT_ID");
  const secret = Deno.env.get("TWITCH_CLIENT_SECRET");
  if (!id || !secret) return [];
  if (!token || token.expires <= Date.now()) {
    const t = await fetch(
      `https://id.twitch.tv/oauth2/token?client_id=${id}&client_secret=${secret}&grant_type=client_credentials`,
      { method: "POST" },
    );
    if (!t.ok) return [];
    const j = await t.json();
    token = { value: j.access_token, expires: Date.now() + (j.expires_in - 60) * 1000 };
  }
  const r = await fetch(`https://api.igdb.com/v4/${endpoint}`, {
    method: "POST",
    headers: { "Client-ID": id, Authorization: `Bearer ${token.value}` },
    body,
  });
  if (!r.ok) return [];
  const j = await r.json();
  return Array.isArray(j) ? j : [];
}

const page = (g: IgdbGame | null) =>
  g ? { name: g.name ?? "", description: g.summary ?? "", genres: (g.genres ?? []).map((x) => x.name), mode: igdbMode(g.game_modes) } : NONE;

async function igdb(name: string, platform: string, id: string): Promise<typeof NONE> {
  const fields = "name,summary,genres.name,game_modes,total_rating_count";
  // Steam games: IGDB knows them by their Steam app id (external game source 1 = Steam).
  if (platform === "steam" && /^\d+$/.test(id)) {
    const found = await igdbQuery(
      "external_games",
      `fields ${fields.split(",").map((f) => "game." + f).join(",")}; where uid = "${id}" & external_game_source = 1; limit 1;`,
    );
    const game = found[0]?.game as IgdbGame | undefined;
    if (game?.summary && !looksLikePatchNotes(game.summary)) return page(game);
  }
  // Otherwise by name. IGDB lists updates, DLC and bundles as games too ("Genshin Impact:
  // Masquerade of the Guilty" = the notes of version 4.2): only the same game (match.ts) is kept,
  // never version notes; the best known one when several remain. Nothing rather than a wrong one.
  // First by exact name (case and accents aside): a game with dozens of seasons or versions
  // ("Overwatch 2", "Genshin Impact") fills a whole search page without the base game itself.
  const quoted = igdbText(name);
  let games = (await igdbQuery(
    "games",
    `fields ${fields}; where name ~ "${quoted}" & version_parent = null & summary != null; limit 10;`,
  )) as IgdbGame[];
  if (!games.some((g) => sameGame(g.name ?? "", name) && !looksLikePatchNotes(g.summary ?? ""))) {
    games = (await igdbQuery(
      "games",
      `search "${quoted}"; fields ${fields}; where version_parent = null & summary != null; limit 50;`,
    )) as IgdbGame[];
  }
  const pool = games.filter((g) =>
    sameGame(g.name ?? "", name) && !looksLikeExtra(g.name ?? "") && !looksLikePatchNotes(g.summary ?? "")
  );
  if (pool.length === 0) return NONE;
  pool.sort((a, b) => (b.total_rating_count ?? 0) - (a.total_rating_count ?? 0));
  return page(pool[0]);
}

// The answer for one game, from the three sources. One source that fails (network, quota, a
// changed API) only leaves its part empty: never an error for the whole answer.
async function build({ name: asked, platform, id, lang }: MetadataRequest): Promise<Answer> {
  const name = fullName(asked); // "GTA VI" -> "Grand Theft Auto VI"
  const [pictures, store, info] = await Promise.all([
    steamGridCover(name, platform, id).catch(() => ({ cover: null, banner: null })),
    steamStore(name, platform, id, lang).catch(() => null),
    igdb(name, platform, id).catch(() => NONE),
  ]);
  // The store's text is in the player's language: it wins; IGDB fills what is missing.
  const useStore = !!store && store.description !== "";
  let description = useStore ? store!.description : info.description;
  // The store gives its English text when a game has none in French: checked by its words.
  let descriptionLang: "en" | "fr" = useStore ? lang : "en";
  if (descriptionLang === "fr" && looksEnglish(description)) descriptionLang = "en";
  // Not in the player's language: translated automatically (translate.ts), once for everyone.
  let translatedFrom: string | null = null;
  let translationPending = false;
  if (description !== "" && descriptionLang !== lang) {
    const translated = await translateCached(description, descriptionLang, lang).catch(() => null);
    if (translated) {
      translatedFrom = descriptionLang;
      description = translated;
      descriptionLang = lang;
    } else {
      translationPending = !!Deno.env.get("MYMEMORY_EMAIL");
    }
  }
  const answer: Answer = {
    name: store?.name || info.name || "",
    cover: pictures.cover,
    coverSource: pictures.cover ? "steamgriddb" : null,
    banner: pictures.banner,
    description,
    descriptionLang,
    translatedFrom,
    translationPending,
    genres: useStore && store!.genres.length > 0 ? store!.genres : info.genres,
    mode: store?.mode || info.mode, // what the publisher declares on the store comes first
  };
  return answer;
}

const json = (answer: unknown) =>
  new Response(JSON.stringify(answer), {
    headers: { "Content-Type": "application/json", "Cache-Control": "public, max-age=86400" },
  });

Deno.serve(async (req) => {
  const request = readRequest(new URL(req.url).searchParams);
  if (typeof request === "string") return new Response(request, { status: 400 });
  // Asked before by any player: the kept answer, without asking the sources again (db.ts).
  const key = await sha256Hex(cacheText(request));
  const kept = await cachedAnswer(key).catch(() => null);
  if (kept) return json(kept);
  // A new answer costs searches with the API keys: at most 1000 an hour for one caller.
  if (!(await allowNewAnswer(callerAddress(req.headers)).catch(() => true))) {
    return new Response("too many requests", { status: 429, headers: { "Retry-After": "3600" } });
  }
  const answer = await build(request);
  if (!answer.translationPending) {
    await keepAnswer(key, answer).catch(() => {}); // a pending translation is asked again later
  }
  return json(answer);
});
