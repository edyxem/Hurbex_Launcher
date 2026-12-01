// The pure rules of the "visuals" function (index.ts): what may be asked, which SteamGridDB
// address answers it, and which pictures of the answer are kept. No network here.
// Tests: gallery.test.ts (node --test supabase/functions/visuals/).

import { type MetadataRequest, readRequest } from "../metadata/request.ts";

// "grids" = box covers (600 x 900), "heroes" = banners (the wide picture at the top of a page).
export type Kind = "grids" | "heroes";

export type GalleryRequest = MetadataRequest & { kind: Kind; page: number };

// One picture of the gallery: a small one to show in the list, the full one to keep.
export type Picture = { id: number; thumb: string; url: string; width: number; height: number };

export const PAGE_SIZE = 24;
export const MAX_PAGE = 20; // 21 pages of 24: far more than a player looks at

// The checked request (the same checks as "metadata", plus the kind and the page), or a reason
// to answer 400.
export function readGalleryRequest(params: URLSearchParams): GalleryRequest | string {
  const base = readRequest(params);
  if (typeof base === "string") return base;
  const kind = params.get("kind");
  if (kind !== "grids" && kind !== "heroes") return "unknown kind";
  const pageText = params.get("page") ?? "0";
  if (!/^\d{1,2}$/.test(pageText)) return "bad page";
  const page = Number(pageText);
  if (page > MAX_PAGE) return "bad page";
  return { ...base, kind, page };
}

// Still pictures only (no animation), never adult or joke pictures, PNG or JPEG only (Windows
// reads them without any extra codec), the shapes Hurbex shows.
export function galleryQuery(kind: Kind, page: number): string {
  const dimensions = kind === "grids" ? "600x900" : "1920x620,3840x1240";
  return `?dimensions=${dimensions}&types=static&mimes=image/png,image/jpeg&nsfw=false&humor=false` +
    `&limit=${PAGE_SIZE}&page=${page}`;
}

// Only pictures served by SteamGridDB over HTTPS, as PNG or JPEG: anything else in the answer
// is dropped, never passed on to Hurbex.
function isSteamGridDbPicture(address: unknown): address is string {
  if (typeof address !== "string") return false;
  let url: URL;
  try {
    url = new URL(address);
  } catch {
    return false;
  }
  const host = url.hostname;
  return url.protocol === "https:" && (host === "steamgriddb.com" || host.endsWith(".steamgriddb.com")) &&
    /\.(png|jpe?g)$/i.test(url.pathname);
}

// The kept pictures of one SteamGridDB answer ("data" of /grids/... or /heroes/...).
export function toPictures(data: unknown): Picture[] {
  if (!Array.isArray(data)) return [];
  const out: Picture[] = [];
  for (const item of data) {
    if (typeof item !== "object" || item === null) continue;
    const p = item as Record<string, unknown>;
    if (p.nsfw === true || p.humor === true) continue; // asked away already; checked again
    if (!isSteamGridDbPicture(p.url) || !isSteamGridDbPicture(p.thumb)) continue;
    out.push({
      id: typeof p.id === "number" ? p.id : 0,
      thumb: p.thumb,
      url: p.url,
      width: typeof p.width === "number" ? p.width : 0,
      height: typeof p.height === "number" ? p.height : 0,
    });
  }
  return out;
}
