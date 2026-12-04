// Translation of a game description (English <-> French) for the "metadata" function.
//
// Service: MyMemory (https://mymemory.translated.net), free, no key. With a contact e-mail (the
// secret MYMEMORY_EMAIL, never in the repository) the quota is 50,000 characters a day; one
// request may carry at most 500 bytes and one paragraph, so the text is cut into sentences.
// Without the secret, nothing is translated (the description stays in its own language).
//
// Every translation is kept in the table public.translations (supabase/migrations), shared by
// all players: a description is translated once, whoever asks for it next gets it from there.
// Only this function touches the table, with the service role key Supabase gives it.
//
// To use another service later, only translateText() changes.

import { service, sha256Hex } from "./db.ts";
import type { Lang } from "./request.ts";

const MYMEMORY = "https://api.mymemory.translated.net/get";
const MAX_BYTES = 450; // MyMemory accepts 500 bytes per request: a margin for the encoding

// Is this text English rather than French? Small common words of each language (the same
// rule as looksEnglish() in Hurbex, src/services/metadata/MetadataService.cpp).
const EN = new Set(["the", "and", "of", "to", "you", "your", "with", "is", "in", "for",
  "this", "that", "are", "it", "from", "into", "its", "their", "can", "be"]);
const FR = new Set(["le", "la", "les", "et", "de", "des", "du", "un", "une", "vous", "votre", "est",
  "dans", "pour", "avec", "sur", "au", "aux", "qui", "que", "ce", "cette", "son", "ses"]);

export function looksEnglish(text: string): boolean {
  let en = 0;
  let fr = 0;
  for (const word of text.toLowerCase().split(/[^a-z]+/)) {
    if (EN.has(word)) en++;
    else if (FR.has(word)) fr++;
  }
  return en >= 2 && en > fr;
}

const bytes = (s: string) => new TextEncoder().encode(s).length;

// A character by its number; a number that is no character keeps its code (never an error).
const character = (n: number, code: string) =>
  n > 0 && n <= 0x10ffff && !(n >= 0xd800 && n <= 0xdfff) ? String.fromCodePoint(n) : code;

// MyMemory answers with HTML codes in the text ("l&#39;aventure"): put back as characters.
export function unescapeHtml(s: string): string {
  return s
    .replace(/&#x([0-9a-f]{1,6});/gi, (code, h) => character(parseInt(h, 16), code))
    .replace(/&#(\d{1,7});/g, (code, d) => character(Number(d), code))
    .replace(/&quot;/g, '"').replace(/&apos;/g, "'").replace(/&lt;/g, "<").replace(/&gt;/g, ">")
    .replace(/&nbsp;/g, " ").replace(/&amp;/g, "&");
}

// Pieces of at most MAX_BYTES: whole sentences when possible, words when a sentence is too long.
export function pieces(text: string): string[] {
  const out: string[] = [];
  let current = "";
  const push = (part: string) => {
    if (current && bytes(current + " " + part) > MAX_BYTES) {
      out.push(current);
      current = "";
    }
    current = current ? current + " " + part : part;
  };
  for (const sentence of text.split(/(?<=[.!?…])\s+/)) {
    if (bytes(sentence) <= MAX_BYTES) {
      push(sentence);
      continue;
    }
    for (const word of sentence.split(/\s+/)) push(word);
  }
  if (current) out.push(current);
  return out;
}

// One translation through MyMemory; null on any problem (quota reached, network, no e-mail).
async function translateText(text: string, from: Lang, to: Lang): Promise<string | null> {
  const email = Deno.env.get("MYMEMORY_EMAIL");
  if (!email) return null;
  const done: string[] = [];
  for (const piece of pieces(text)) {
    const url = `${MYMEMORY}?q=${encodeURIComponent(piece)}&langpair=${from}|${to}&de=${encodeURIComponent(email)}`;
    const r = await fetch(url);
    if (!r.ok) return null;
    const j = await r.json();
    const translated: unknown = j?.responseData?.translatedText;
    // A refused request still answers 200 with a warning in place of the text.
    if (Number(j?.responseStatus) !== 200 || typeof translated !== "string" || translated === "" ||
        /MYMEMORY WARNING|QUERY LENGTH LIMIT|INVALID/i.test(translated)) {
      return null;
    }
    done.push(unescapeHtml(translated));
  }
  return done.join(" ");
}

// The kept translations (public.translations), through the database's REST interface (db.ts).
function table(): { url: string; headers: Record<string, string> } | null {
  const db = service();
  return db ? { url: `${db.base}/rest/v1/translations`, headers: db.headers } : null;
}

// The description in `to`, from the shared table or translated now (then kept). Null when it
// cannot be translated now: Hurbex shows the original and asks again another day.
export async function translateCached(text: string, from: Lang, to: Lang): Promise<string | null> {
  if (!text || from === to) return null;
  const key = await sha256Hex(`${from}|${to}|${text}`);
  const db = table();
  if (db) {
    const r = await fetch(`${db.url}?key=eq.${key}&select=translated`, { headers: db.headers });
    if (r.ok) {
      const rows = await r.json();
      if (Array.isArray(rows) && rows.length > 0 && typeof rows[0].translated === "string") {
        return unescapeHtml(rows[0].translated); // kept before the codes were decoded
      }
    }
  }
  const translated = await translateText(text, from, to);
  if (translated && db) {
    await fetch(db.url, {
      method: "POST",
      headers: { ...db.headers, Prefer: "resolution=ignore-duplicates" },
      body: JSON.stringify({ key, source_lang: from, target_lang: to, translated }),
    });
  }
  return translated;
}
