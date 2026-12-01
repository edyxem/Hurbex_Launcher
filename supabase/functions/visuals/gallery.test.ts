// Tests of the pure rules of the "visuals" function (gallery.ts).
// Run: node --test supabase/functions/visuals/
import assert from "node:assert/strict";
import { test } from "node:test";

import { galleryQuery, MAX_PAGE, PAGE_SIZE, readGalleryRequest, toPictures } from "./gallery.ts";

const ask = (query: string) => readGalleryRequest(new URLSearchParams(query));

test("readGalleryRequest: covers or banners, page by page", () => {
  assert.deepEqual(ask("name=Hades&platform=steam&id=1145360&lang=fr&kind=grids&page=2"),
    { name: "Hades", platform: "steam", id: "1145360", lang: "fr", kind: "grids", page: 2 });
  assert.equal((ask("name=Hades&platform=local&id=&kind=heroes") as { page: number }).page, 0); // no page: the first
});

test("readGalleryRequest: refused before any work", () => {
  assert.equal(typeof ask("name=Hades&platform=steam&kind=logos"), "string"); // only covers and banners
  assert.equal(typeof ask("name=Hades&platform=steam&kind=grids&page=-1"), "string");
  assert.equal(typeof ask("name=Hades&platform=steam&kind=grids&page=1.5"), "string");
  assert.equal(typeof ask(`name=Hades&platform=steam&kind=grids&page=${MAX_PAGE + 1}`), "string");
  assert.equal(typeof ask("name=Hades&platform=piratebay&kind=grids"), "string"); // the checks of "metadata"
  assert.equal(typeof ask("platform=steam&kind=grids"), "string");
});

test("galleryQuery: still pictures, PNG or JPEG, no adult nor joke pictures, one page", () => {
  const q = galleryQuery("grids", 3);
  for (const part of ["dimensions=600x900", "types=static", "mimes=image/png,image/jpeg", "nsfw=false", "humor=false",
    `limit=${PAGE_SIZE}`, "page=3"]) {
    assert.ok(q.includes(part), part);
  }
  assert.ok(galleryQuery("heroes", 0).includes("dimensions=1920x620,3840x1240"));
});

test("toPictures: only SteamGridDB pictures over https, PNG or JPEG", () => {
  const good = {
    id: 7,
    url: "https://cdn2.steamgriddb.com/grid/a.png",
    thumb: "https://cdn2.steamgriddb.com/thumb/a.jpg",
    width: 600,
    height: 900,
  };
  assert.deepEqual(toPictures([good]), [good]);
  assert.deepEqual(toPictures([
    { ...good, url: "http://cdn2.steamgriddb.com/grid/a.png" }, // not https
    { ...good, url: "https://evil.example/grid/a.png" }, // another server
    { ...good, url: "https://steamgriddb.com.evil.example/a.png" }, // a look-alike name
    { ...good, url: "https://cdn2.steamgriddb.com/grid/a.webp" }, // not PNG or JPEG
    { ...good, url: "https://cdn2.steamgriddb.com/grid/a.gif" }, // could be animated
    { ...good, thumb: "file:///C:/Windows/x.png" }, // a local file
    { ...good, nsfw: true },
    { ...good, humor: true },
    null,
    "text",
  ]), []);
  assert.deepEqual(toPictures(null), []);
  assert.deepEqual(toPictures({ success: false }), []);
});
