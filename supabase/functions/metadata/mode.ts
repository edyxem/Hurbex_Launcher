// Is a game played alone or with others? Read from what the store and IGDB declare, never guessed:
// Hurbex only refuses an invitation when a game is known to be a solo one (F-AM-07).
// Tests: mode.test.ts (node --test supabase/functions/metadata/).

export type Mode = "solo" | "multiplayer" | ""; // "": nobody says

// The numbers of the Steam store's categories: "Single-player", then all that is played with others
// (multi-player, co-op, MMO, cross-platform, PvP and co-op online, on a local network or a shared screen).
const STEAM_ALONE = 2;
const STEAM_TOGETHER = new Set([1, 9, 20, 24, 27, 36, 37, 38, 39, 47, 48, 49]);

export function steamMode(categories: unknown): Mode {
  if (!Array.isArray(categories)) return "";
  const ids = categories.map((c) => Number(c?.id));
  if (ids.some((id) => STEAM_TOGETHER.has(id))) return "multiplayer";
  return ids.includes(STEAM_ALONE) ? "solo" : "";
}

// IGDB's game modes: 1 = single player, the others are all played with somebody.
const IGDB_ALONE = 1;

export function igdbMode(modes: unknown): Mode {
  if (!Array.isArray(modes)) return "";
  const ids = modes.map(Number).filter((id) => Number.isInteger(id) && id > 0);
  if (ids.length === 0) return "";
  return ids.some((id) => id !== IGDB_ALONE) ? "multiplayer" : "solo";
}
