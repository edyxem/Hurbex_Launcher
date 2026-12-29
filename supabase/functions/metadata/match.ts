// Is this result the player's game? Small rules for the "metadata" function, kept apart so they
// are tested (match.test.ts, run with: node --test supabase/functions/metadata/).
//
// Mistakes these rules prevent (seen on real libraries):
// - "Minecraft" matched "Minecraft Dungeons II" (another game whose name starts the same);
// - "Overwatch 2" matched "Overwatch 2: Invasion Bundle" (a bundle, not the game);
// - Genshin Impact and Honkai: Star Rail got the notes of a version ("Version 4.2 of …") because
//   IGDB lists each update as its own entry;
// - "GTA VI" (a local folder) got the cover of the mod "GTA: Underground": no result was the same
//   game, so the first one was taken.
// A doubtful match is refused: the next source is asked, or the game keeps no text.

// Words that only name an edition of the same game: "Portal 2 Game of the Year Edition" is still
// Portal 2, "Minecraft Dungeons II" is not Minecraft.
const EDITION_WORDS = new Set([
  "edition", "deluxe", "goty", "game", "of", "the", "year", "complete", "definitive", "ultimate",
  "enhanced", "remastered", "directors", "director", "cut", "anniversary", "standard", "gold",
  "premium", "collectors", "collector", "special", "legendary", "digital", "classic", "pc",
  "bedrock", "java", // the two editions of Minecraft
]);

// Lower-case words without accents, symbols (® ™ : -) or apostrophes: "Overwatch® 2" -> overwatch 2.
export function words(name: string): string[] {
  return name
    .normalize("NFD")
    .replace(/[\u0300-\u036f]/g, "")
    .toLowerCase()
    .replace(/['’]/g, "")
    .split(/[^a-z0-9]+/)
    .filter((w) => w !== "");
}

// Short names players give to their folders, never used by the stores: "GTA VI" finds nothing at
// Steam or IGDB, "Grand Theft Auto VI" does. Only as the first word, with or without a number
// stuck to it ("GTA5", "GTAV").
const SHORT_NAMES: Record<string, string> = {
  gta: "Grand Theft Auto",
  rdr: "Red Dead Redemption",
  nfs: "Need for Speed",
  cod: "Call of Duty",
};

export function fullName(name: string): string {
  const m = name.trim().match(/^(gta|rdr|nfs|cod)(\d+|iii|iv|vi|v)?(?![a-z0-9])(.*)$/i);
  if (!m) return name;
  return SHORT_NAMES[m[1].toLowerCase()] + (m[2] ? ` ${m[2]}` : "") + m[3];
}

// Roman numbers as digits: "Fable III" is "Fable 3". Not "i" nor "x", too often a word or a name
// ("Mega Man X" is not "Mega Man 10").
const ROMAN: Record<string, string> = {
  ii: "2", iii: "3", iv: "4", v: "5", vi: "6", vii: "7", viii: "8", ix: "9",
  xi: "11", xii: "12", xiii: "13", xiv: "14", xv: "15", xvi: "16",
};

// The words two names are compared on: numbers in digits, without a "The" in front ("Legend of
// Zelda" is "The Legend of Zelda").
function compared(name: string): string[] {
  const all = words(name).map((w) => ROMAN[w] ?? w);
  return all.length > 1 && all[0] === "the" ? all.slice(1) : all;
}

// Games renamed by their publisher, under their old name in the stores' local files: Blizzard
// dropped the "2" of Overwatch 2 (same Steam app 2357570, now "Overwatch®"). Old words -> new name.
const RENAMED: Record<string, string> = {
  "overwatch 2": "Overwatch",
};

// The names to look for: the game's own, and its new name when it was renamed.
export function namesOf(wanted: string): string[] {
  const renamed = RENAMED[words(wanted).join(" ")];
  return renamed ? [wanted, renamed] : [wanted];
}

// Same game: the same words, or one name is the other plus edition words only (also under the
// game's new name when it was renamed).
export function sameGame(candidate: string, wanted: string): boolean {
  return namesOf(wanted).some((name) => sameWords(candidate, name));
}

function sameWords(candidate: string, wanted: string): boolean {
  const c = compared(candidate);
  const w = compared(wanted);
  if (c.length === 0 || w.length === 0) return false;
  const [short, long] = c.length <= w.length ? [c, w] : [w, c];
  for (let i = 0; i < short.length; i++) {
    if (short[i] !== long[i]) return false;
  }
  return long.slice(short.length).every((x) => EDITION_WORDS.has(x));
}

// Store items that are never the game itself, whatever their name says.
const NOT_A_GAME = /\b(bundle|pack|season pass|battle pass|soundtrack|ost|dlc|demo|upgrade|expansion pass|skin|cosmetic)\b/i;

export function looksLikeExtra(name: string): boolean {
  return NOT_A_GAME.test(name);
}

// The notes of one version instead of a description: "Version 4.2 of Genshin Impact, which
// includes: …", "Patch 1.3 notes", "Update 2.0: …".
export function looksLikePatchNotes(text: string): boolean {
  const start = text.trim().slice(0, 120);
  return /^(version|update|patch|v)\s*\d+(\.\d+)+/i.test(start) ||
    /\bversion\s+\d+(\.\d+)+\s+of\b/i.test(start) ||
    /\bpatch notes\b/i.test(start);
}

// The best result of a name search: the same game (exact words first), never an extra.
export function bestMatch<T extends { name: string }>(items: T[], wanted: string): T | null {
  const games = items.filter((it) => !looksLikeExtra(it.name));
  const exact = namesOf(wanted)
    .map((name) => games.find((it) => words(it.name).join(" ") === words(name).join(" ")))
    .find((it) => it !== undefined);
  return exact ?? games.find((it) => sameGame(it.name, wanted)) ?? null;
}

// For a local folder only, when bestMatch() found nothing: its name may carry words that are not
// the game's ("Outer-Wilds-SomeSite"). The game whose whole name (two words at least) starts the
// folder's name, the longest one; never when a number is left over ("Outer Wilds 2" is another
// game). The other way round is always refused: a result with more words than the folder is
// another game ("GTA: Underground").
export function folderMatch<T extends { name: string }>(items: T[], folder: string): T | null {
  const w = compared(folder);
  let best: T | null = null;
  let length = 1;
  for (const item of items) {
    const c = compared(item.name);
    if (c.length <= length || c.length >= w.length || looksLikeExtra(item.name)) continue;
    if (c.every((x, i) => x === w[i]) && !w.slice(c.length).some((x) => /^\d+$/.test(x))) {
      best = item;
      length = c.length;
    }
  }
  return best;
}
