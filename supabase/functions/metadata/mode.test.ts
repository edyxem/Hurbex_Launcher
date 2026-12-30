// Tests of "solo or multiplayer" (mode.ts). Run: node --test supabase/functions/metadata/
import assert from "node:assert/strict";
import { test } from "node:test";

import { igdbMode, steamMode } from "./mode.ts";

const steam = (...ids: number[]) => steamMode(ids.map((id) => ({ id, description: "" })));

test("steamMode: one category played with others is enough", () => {
  assert.equal(steam(2, 22, 28, 23), "solo"); // Hades: single-player, achievements, controller, cloud
  assert.equal(steam(2, 1, 49, 36, 9, 38, 22), "multiplayer"); // Elden Ring: online co-op and PvP
  assert.equal(steam(1, 27, 29), "multiplayer"); // Counter-Strike 2: no single-player
  assert.equal(steam(2, 39), "multiplayer"); // co-op on the same screen
});

test("steamMode: nothing said is not solo", () => {
  assert.equal(steam(), "");
  assert.equal(steam(22, 23), "");
  assert.equal(steamMode(undefined), "");
  assert.equal(steamMode([null, "x"]), "");
});

test("igdbMode: only single player is solo", () => {
  assert.equal(igdbMode([1]), "solo");
  assert.equal(igdbMode([1, 3]), "multiplayer");
  assert.equal(igdbMode([6]), "multiplayer"); // battle royale
  assert.equal(igdbMode([]), "");
  assert.equal(igdbMode(undefined), "");
});
