// Tests of the matching rules (match.ts). Run: node --test supabase/functions/metadata/
// (Node 22.6+ reads TypeScript directly; Deno can run them too: deno test).
import assert from "node:assert/strict";
import { test } from "node:test";

import { bestMatch, folderMatch, fullName, looksLikeExtra, looksLikePatchNotes, namesOf, sameGame, words } from "./match.ts";

test("words: no accents, symbols or case", () => {
  assert.deepEqual(words("Overwatch® 2"), ["overwatch", "2"]);
  assert.deepEqual(words("Honkai: Star Rail"), ["honkai", "star", "rail"]);
  assert.deepEqual(words("Assassin’s Creed Origins"), ["assassins", "creed", "origins"]);
  assert.deepEqual(words("Pokémon"), ["pokemon"]);
});

test("sameGame: an edition of the game yes, another game no", () => {
  assert.ok(sameGame("Portal 2", "Portal 2"));
  assert.ok(sameGame("Overwatch® 2", "Overwatch 2"));
  assert.ok(sameGame("The Witcher 3: Wild Hunt - Game of the Year Edition", "The Witcher 3 Wild Hunt"));
  assert.ok(sameGame("Celeste", "Celeste Deluxe Edition")); // a local folder named after its edition
  assert.ok(!sameGame("Minecraft Dungeons II", "Minecraft"));
  assert.ok(!sameGame("Minecraft Legends", "Minecraft"));
  assert.ok(!sameGame("Portal", "Portal 2"));
  assert.ok(!sameGame("", "Portal"));
});

test("looksLikeExtra: bundles, packs and passes are not the game", () => {
  assert.ok(looksLikeExtra("Overwatch® - Ultimate Battle Pass Bundle 2026: Season 5"));
  assert.ok(looksLikeExtra("Overwatch® Starter Pack 2026: Season 5"));
  assert.ok(looksLikeExtra("Overwatch 2: Invasion Bundle"));
  assert.ok(looksLikeExtra("Minecraft Dungeons II Deluxe Upgrade"));
  assert.ok(!looksLikeExtra("Overwatch 2"));
  assert.ok(!looksLikeExtra("Packing Up")); // "pack" must be a whole word
});

test("looksLikePatchNotes: version notes are not a description", () => {
  assert.ok(looksLikePatchNotes("Version 4.2 of Genshin Impact, which includes: • New characters"));
  assert.ok(looksLikePatchNotes("Version 2.3 of Honkai: Star Rail, which includes: • New characters"));
  assert.ok(looksLikePatchNotes("Patch 1.3 is live with new maps"));
  assert.ok(looksLikePatchNotes("Update 2.0: the biggest update yet"));
  assert.ok(!looksLikePatchNotes("Step into Teyvat, a vast world teeming with life and flowing with elemental energy."));
  assert.ok(!looksLikePatchNotes("Honkai Impact 3rd - Ultimate anime action made real!"));
});

test("bestMatch: the real game first, nothing rather than a wrong one", () => {
  const minecraft = [
    { name: "Minecraft Dungeons II", id: 1 },
    { name: "Minecraft Dungeons", id: 2 },
    { name: "Minecraft Legends", id: 3 },
  ];
  assert.equal(bestMatch(minecraft, "Minecraft"), null);
  const overwatch = [
    { name: "Overwatch® - Ultimate Battle Pass Bundle 2026: Season 5", id: 1 },
    { name: "Overwatch® Starter Pack 2026: Season 5", id: 2 },
  ];
  assert.equal(bestMatch(overwatch, "Overwatch 2"), null);
  // The game itself, renamed "Overwatch" by Blizzard, is found under its old name.
  const steam = [{ name: "Overwatch® - Invasion Bundle", id: 2437280 }, { name: "Overwatch®", id: 2357570 }];
  assert.equal(bestMatch(steam, "Overwatch 2")?.id, 2357570);
  const portal = [{ name: "Portal 2 - Soundtrack", id: 1 }, { name: "Portal", id: 2 }, { name: "Portal 2", id: 3 }];
  assert.equal(bestMatch(portal, "Portal 2")?.id, 3);
  const witcher = [{ name: "The Witcher 3: Wild Hunt - Game of the Year Edition", id: 9 }];
  assert.equal(bestMatch(witcher, "The Witcher 3 Wild Hunt")?.id, 9);
});

test("namesOf: a renamed game is also looked for under its new name, others are not", () => {
  assert.deepEqual(namesOf("Overwatch 2"), ["Overwatch 2", "Overwatch"]);
  assert.deepEqual(namesOf("Portal 2"), ["Portal 2"]);
  assert.ok(sameGame("Overwatch®", "Overwatch 2"));
  assert.ok(!sameGame("Portal", "Portal 2"));
});

test("fullName: the usual short names are written in full, at the start of the name only", () => {
  assert.equal(fullName("GTA VI"), "Grand Theft Auto VI");
  assert.equal(fullName("gta5"), "Grand Theft Auto 5");
  assert.equal(fullName("GTA San Andreas"), "Grand Theft Auto San Andreas");
  assert.equal(fullName("RDR2"), "Red Dead Redemption 2");
  assert.equal(fullName("NFS Heat"), "Need for Speed Heat");
  assert.equal(fullName("Portal 2"), "Portal 2");
  assert.equal(fullName("Code Vein"), "Code Vein"); // "cod" must be a whole word
});

test("sameGame: Roman numbers and a leading The do not make another game", () => {
  assert.ok(sameGame("Fable III", "Fable 3"));
  assert.ok(sameGame("Grand Theft Auto V", "Grand Theft Auto 5"));
  assert.ok(sameGame("The Legend of Zelda: Ocarina of Time", "Legend of Zelda - Ocarina of Time"));
  assert.ok(sameGame("Minecraft", "Minecraft - Bedrock Edition"));
  assert.ok(!sameGame("Grand Theft Auto V", "Grand Theft Auto VI"));
  assert.ok(!sameGame("Mega Man 10", "Mega Man X")); // X is a name there, not a number
});

test("GTA VI never gets the pictures of GTA Underground", () => {
  // The real case: SteamGridDB's first answer was the mod "GTA Underground".
  const found = [{ name: "GTA: Underground", id: 1 }, { name: "Grand Theft Auto V", id: 2 }];
  const wanted = fullName("GTA VI");
  assert.equal(bestMatch(found, wanted), null);
  assert.equal(folderMatch(found, wanted), null);
  assert.equal(bestMatch([...found, { name: "Grand Theft Auto VI", id: 3 }], wanted)?.id, 3);
});

test("folderMatch: a folder name with words too many, never another episode", () => {
  const wilds = [{ name: "Outer", id: 1 }, { name: "Outer Wilds", id: 2 }, { name: "Outer Wilds Ventures", id: 3 }];
  assert.equal(folderMatch(wilds, "Outer-Wilds-SomeSite")?.id, 2);
  assert.equal(folderMatch([{ name: "Outer Wilds", id: 2 }], "Outer Wilds 2"), null);
  assert.equal(folderMatch([{ name: "Grand Theft Auto", id: 1 }], "Grand Theft Auto VI"), null);
  assert.equal(folderMatch([{ name: "Fable", id: 1 }], "Fable Anniversary Thing"), null); // one word says too little
  assert.equal(folderMatch([{ name: "Tools Up!", id: 1 }], "Tools"), null);
});
