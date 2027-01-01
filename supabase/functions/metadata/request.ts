// What a call to the "metadata" function may ask, checked before any work (index.ts).
// The function is public (the anon key ships in the app): every value is checked here, and the
// key of the shared cache (db.ts) is made from the checked values only.
// Tests: request.test.ts (node --test supabase/functions/metadata/).

export type Lang = "en" | "fr";

export type MetadataRequest = {
  name: string;
  platform: string;
  id: string;
  lang: Lang;
};

// The stores of Hurbex (src/core/Types.cpp, toKey): anything else is refused.
export const PLATFORMS = new Set([
  "steam", "epic", "gog", "ubisoft", "ea", "battlenet", "xbox", "riot", "hoyoplay", "rockstar", "local",
]);

const MAX_NAME = 200;
const MAX_ID = 300; // an Epic id is "<namespace>%3A<item>%3A<app>", an Xbox one an AUMID

// The checked request, or a reason to answer 400.
export function readRequest(params: URLSearchParams): MetadataRequest | string {
  const name = (params.get("name") ?? "").trim();
  if (!name || name.length > MAX_NAME) return "missing or too long name";
  const platform = params.get("platform") ?? "";
  if (!PLATFORMS.has(platform)) return "unknown platform";
  // The id of a local game is the path of its program on the player's PC (Hurbex 1.0.3 and older
  // send it): it is dropped here, before any check, and never kept nor used.
  const id = platform === "local" ? "" : params.get("id") ?? "";
  if (id.length > MAX_ID || /[\u0000-\u001f]/.test(id)) return "bad id";
  const lang: Lang = params.get("lang") === "fr" ? "fr" : "en";
  return { name, platform, id, lang };
}

// A game name inside an IGDB query string ("..."): only what a game name needs. A backslash or
// a quote would end the string early and change the query.
export function igdbText(name: string): string {
  return name.replace(/["\\]/g, "").replace(/[\u0000-\u001f;]/g, " ").trim();
}

// The version of the matching rules (match.ts) and of what an answer holds. Raise it when they
// change: the answers kept with the older ones (30 days, db.ts) are then no longer used.
const RULES = "rules3"; // 3: the answer says "solo" or "multiplayer"

// The text whose SHA-256 is the cache key of one answer: the same game, store and language.
export function cacheText(r: MetadataRequest): string {
  return `${RULES}|${r.platform}|${r.id}|${r.name.toLowerCase()}|${r.lang}`;
}

// The address of the caller, for the limit of new answers per hour (db.ts). Supabase puts the
// real address first in x-forwarded-for.
export function callerAddress(headers: Headers): string {
  const forwarded = headers.get("x-forwarded-for") ?? "";
  return forwarded.split(",")[0].trim() || "unknown";
}
