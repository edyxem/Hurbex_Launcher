// Edge Function « deals » (v1.2) : meilleure offre LÉGALE d'un jeu via GG.deals.
// Toujours afficher « Prix fournis par GG.deals » avec un lien (conditions de l'API).
// Jamais de recherche ni de lien vers des sites de piratage.
// Doc : https://gg.deals/api/   Secret : GGDEALS_API_KEY

Deno.serve(async (req) => {
  const name = new URL(req.url).searchParams.get("name");
  if (!name) return new Response("missing name", { status: 400 });
  // TODO (v1.2) : appeler l'API GG.deals avec Deno.env.get("GGDEALS_API_KEY") et renvoyer
  // { price, shop, historicalLow, url, source: "GG.deals", sourceUrl: "https://gg.deals" }.
  return new Response(JSON.stringify({ todo: true }), { headers: { "Content-Type": "application/json" } });
});
