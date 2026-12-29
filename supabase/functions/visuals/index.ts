// Edge Function "visuals": one page of the covers ("grids") or banners ("heroes") that
// SteamGridDB has for a game, for the "Edit the visuals" window of the game page (F-FI-05).
// The SteamGridDB key STAYS HERE, in the function's secrets; Hurbex only knows the public
// "anon" key. The function "metadata" (one automatic cover and banner) is not changed.
//
// Call from Hurbex: GET /functions/v1/visuals?name=<name>&platform=steam&id=570&kind=grids&page=0
// Answer (JSON): { "kind": "grids", "page": 0, "hasMore": true, "source": "SteamGridDB",
//                  "pictures": [ { "id": 1, "thumb": "<small picture>", "url": "<full picture>",
//                                  "width": 600, "height": 900 } ] }
// A game SteamGridDB does not know: "pictures": [] (never an error).
// Answers are kept 30 days for all players, and new answers count in the same limit per caller
// as "metadata" (../metadata/db.ts).
// Docs: https://www.steamgriddb.com/api/v2

import { allowNewAnswer, cachedAnswer, keepAnswer, sha256Hex } from "../metadata/db.ts";
import { bestMatch, folderMatch, fullName, looksLikeExtra } from "../metadata/match.ts";
import { cacheText, callerAddress } from "../metadata/request.ts";
import { galleryQuery, type GalleryRequest, PAGE_SIZE, type Picture, readGalleryRequest, toPictures } from "./gallery.ts";

const SGDB = "https://www.steamgriddb.com/api/v2";

async function sgdb(path: string): Promise<unknown | null> {
  const key = Deno.env.get("STEAMGRIDDB_API_KEY");
  if (!key) return null;
  const r = await fetch(`${SGDB}${path}`, { headers: { Authorization: `Bearer ${key}` } });
  if (!r.ok) return null;
  const j = await r.json();
  return j?.success ? j.data : null;
}

// The game found by a name search (other stores, local folders), the same rules as "metadata",
// then the first result: here the player looks at the pictures and chooses.
async function gameByName(asked: string): Promise<string | null> {
  const name = fullName(asked);
  const found = await sgdb(`/search/autocomplete/${encodeURIComponent(name)}`).catch(() => null);
  if (!Array.isArray(found) || found.length === 0) return null;
  const hit = bestMatch(found, name) ?? folderMatch(found, name) ??
    (looksLikeExtra(found[0].name ?? "") ? null : found[0]);
  return hit ? `game/${hit.id}` : null;
}

async function page(key: string, request: GalleryRequest): Promise<Picture[]> {
  const data = await sgdb(`/${request.kind}/${key}${galleryQuery(request.kind, request.page)}`).catch(() => null);
  return toPictures(data).slice(0, PAGE_SIZE);
}

async function build(request: GalleryRequest) {
  // By the Steam app id first (the surest); only when it has nothing, the game found by its name.
  let pictures: Picture[] = [];
  if (request.platform === "steam" && /^\d+$/.test(request.id)) {
    pictures = await page(`steam/${request.id}`, request);
  }
  if (pictures.length === 0) {
    const key = await gameByName(request.name);
    if (key) pictures = await page(key, request);
  }
  return {
    kind: request.kind,
    page: request.page,
    hasMore: pictures.length === PAGE_SIZE,
    source: "SteamGridDB",
    pictures,
  };
}

const json = (answer: unknown) =>
  new Response(JSON.stringify(answer), {
    headers: { "Content-Type": "application/json", "Cache-Control": "public, max-age=86400" },
  });

Deno.serve(async (req) => {
  const request = readGalleryRequest(new URL(req.url).searchParams);
  if (typeof request === "string") return new Response(request, { status: 400 });
  const key = await sha256Hex(`visuals|${request.kind}|${request.page}|${cacheText(request)}`);
  const kept = await cachedAnswer(key).catch(() => null);
  if (kept) return json(kept);
  if (!(await allowNewAnswer(await sha256Hex(callerAddress(req.headers))).catch(() => true))) {
    return new Response("too many requests", { status: 429, headers: { "Retry-After": "3600" } });
  }
  const answer = await build(request);
  if (answer.pictures.length > 0) {
    // An empty page is never kept: SteamGridDB may only have been down for a moment.
    await keepAnswer(key, answer).catch(() => {});
  }
  return json(answer);
});
