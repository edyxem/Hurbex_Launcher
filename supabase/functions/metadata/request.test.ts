// Tests of the checks of a call (request.ts). Run: node --test supabase/functions/metadata/
import assert from "node:assert/strict";
import { test } from "node:test";

import { callerFingerprint } from "./db.ts";
import { cacheText, callerAddress, igdbText, readRequest } from "./request.ts";

const ask = (query: string) => readRequest(new URLSearchParams(query));

test("readRequest: a normal call", () => {
  assert.deepEqual(ask("name=Hades&platform=steam&id=1145360&lang=fr"),
    { name: "Hades", platform: "steam", id: "1145360", lang: "fr" });
  assert.equal((ask("name=Hades&platform=local&id=") as { lang: string }).lang, "en"); // any other language: English
});

test("readRequest: refused before any work", () => {
  assert.equal(typeof ask("platform=steam&id=1"), "string"); // no name
  assert.equal(typeof ask(`name=${"a".repeat(201)}&platform=steam`), "string");
  assert.equal(typeof ask("name=Hades&platform=piratebay"), "string"); // not a store of Hurbex
  assert.equal(typeof ask(`name=Hades&platform=epic&id=${"x".repeat(301)}`), "string");
  assert.equal(typeof ask("name=Hades&platform=steam&id=1%0Aevil"), "string"); // a line break
});

test("readRequest: the path of a local game is never kept", () => {
  // Hurbex 1.0.3 and older send the path of the program as the id of a local game.
  const path = encodeURIComponent("C:/Users/Someone/Games/Hades/Hades.exe");
  assert.equal((ask(`name=Hades&platform=local&id=${path}`) as { id: string }).id, "");
  assert.equal((ask(`name=Hades&platform=local&id=${"x".repeat(301)}`) as { id: string }).id, "");
  assert.equal((ask("name=Dota 2&platform=steam&id=570") as { id: string }).id, "570");
});

test("igdbText: a name can never end the query string early", () => {
  assert.equal(igdbText('Hades"; fields *; where id = 1'), "Hades  fields *  where id = 1");
  assert.equal(igdbText("Back\slash\\"), "Backslash");
});

test("cacheText: the same game in another language or store is another answer", () => {
  const a = { name: "Hades", platform: "steam", id: "1", lang: "fr" as const };
  assert.equal(cacheText(a), cacheText({ ...a, name: "HADES" }));
  assert.notEqual(cacheText(a), cacheText({ ...a, lang: "en" }));
  assert.notEqual(cacheText(a), cacheText({ ...a, platform: "epic" }));
});

test("callerAddress: the first address of x-forwarded-for", () => {
  assert.equal(callerAddress(new Headers({ "x-forwarded-for": "203.0.113.7, 10.0.0.1" })), "203.0.113.7");
  assert.equal(callerAddress(new Headers()), "unknown");
});

test("callerFingerprint: needs the secret, changes every day, never shows the address", async () => {
  const day = new Date("2026-12-29T10:00:00Z");
  const one = await callerFingerprint("203.0.113.7", "secret", day);
  assert.match(one, /^[0-9a-f]{64}$/);
  assert.equal(await callerFingerprint("203.0.113.7", "secret", new Date("2026-12-29T23:00:00Z")), one);
  assert.notEqual(await callerFingerprint("203.0.113.7", "secret", new Date("2026-12-30T10:00:00Z")), one);
  assert.notEqual(await callerFingerprint("203.0.113.7", "other", day), one);
  assert.notEqual(await callerFingerprint("203.0.113.8", "secret", day), one);
});
