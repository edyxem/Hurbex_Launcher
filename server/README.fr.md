# Le serveur de Hurbex

*[English](README.md)*

Un petit serveur devant Supabase. Il ajoute ce que Supabase seul ne donne pas gratuitement : des
**modules** à nous, avec une API claire, et une **connexion en direct** (WebSocket). Un ami qui
arrive, joue, part ou écrit est vu tout de suite, et non quelques secondes ou minutes plus tard.

Pas encore en ligne. Sans lui, Hurbex marche comme avant : il demande toutes les quelques secondes.

| Pièce | Choix | Licence | Prix |
|---|---|---|---|
| Où il tourne | Cloudflare Workers et Durable Objects, offre gratuite | | 0 € |
| Routes | Hono | MIT | |
| Langage | TypeScript | Apache-2.0 | |
| Outil | wrangler (le lance sur un PC, le met en ligne) | MIT / Apache-2.0 | |
| Comptes et données | Supabase, inchangé ([supabase/](../supabase/README.md)) | | 0 € |

Rien de tout cela n'est livré avec Hurbex.

## Comment il est rangé

| Chemin | Rôle |
|---|---|
| `src/index.ts` | Là où arrive une requête ; la liste des modules |
| `src/modules/` | Un sujet = un module = ses routes sous `/v1/<nom>` |
| `src/core/` | Ce que les modules partagent : qui est connecté (`auth`), Supabase (`supabase`), limites, petits contenus, erreurs, ce qu'une requête doit contenir (`check`), qui prévenir (`news`), et les trois réunis en une ligne par route (`action`) |
| `src/live/Hub.ts` | Tient les connexions ouvertes, dit « il y a du nouveau » aux bons amis |
| `wrangler.jsonc` | Les réglages de Cloudflare. Rien de secret |
| `tests/` | Le serveur entier, lancé pour de vrai, avec un faux Supabase |

| Route | Qui | Quoi |
|---|---|---|
| `GET /v1/health` | tout le monde | `{"ok":true}` |
| `GET /v1/live` | un joueur | ouvre la connexion en direct |
| `PUT /v1/presence` | un joueur | `{"game": "Elden Ring" ou null, "since": millisecondes ou null}` |
| `POST /v1/messages/…` | un joueur | `send` (écrire), `invite` (à jouer), `answer` (répondre à une invitation), `plan` (prévoir une partie), `delete` (supprimer son message) |
| `POST /v1/groups/…` | un joueur | `create`, `add`, `leave`, `send`, `invite`, `answer`, `plan`, `delete` |

Ce que prend chaque route est écrit en haut de son module : les mêmes champs que la fonction de la
base qu'elle lance.

Une erreur tient en un mot : `{"error":"signed_out"}`, `too_fast`, `bad_request`, `unavailable`…

Prochains modules : amis, profils, jeux. **Pour en ajouter un** : écris
`src/modules/<nom>.ts` sur le modèle de `messages.ts`, ajoute-le à la liste de `src/index.ts`, ajoute
ses tests. Les autres modules ne changent pas.

## Sécurité

- **La connexion en direct ne transporte rien de privé** : seulement
  `{"type":"changed","what":"messages"}`. Hurbex pose alors sa question habituelle, et la Row Level
  Security de la base décide.
- **Chaque requête est contrôlée** : le jeton est lu dans un en-tête (jamais dans l'adresse, qui finit
  dans des journaux) et Supabase dit à qui il est. Ce qu'un joueur écrit l'est avec *ses* droits.
- **La clé du serveur** (`SUPABASE_SERVER_KEY`) ne sert qu'aux quelques fonctions qu'aucun joueur ne
  peut appeler (`supabase/migrations/…_live.sql`, `…_live_chat.sql`) : elles disent qui prévenir, jamais
  ce qui a été écrit. Cloudflare la garde, elle n'est jamais dans ce dossier.
- **Des limites** : par adresse avant la connexion, par joueur après, 10 connexions ouvertes par
  minute et 5 à la fois par joueur, petits contenus seulement. Les limites exactes restent dans la base.
- **Les journaux** ne contiennent ni jeton, ni clé, ni ce qu'un joueur a envoyé.

## Sur ton PC

```powershell
cd server
npm install
npm run check     # les types
npm test          # environ 25 s
npm run trial     # devant le Supabase d'essai : voir docs/development.fr.md
```

## Le mettre en ligne (plus tard)

1. Crée un compte Cloudflare gratuit, puis `npx wrangler login`.
2. Applique les migrations de `supabase/` au projet en ligne (`supabase db push`).
3. `npx wrangler secret put SUPABASE_SERVER_KEY` : colle la clé *secrète* du projet Supabase.
4. `npx wrangler deploy`, puis ouvre `/v1/health`.
5. Mets son adresse dans `assets/online.json` (`serverUrl`).
6. Nomme Cloudflare dans la politique de confidentialité (`docs/privacy.fr.md` et le site) : il voit
   l'adresse IP des joueurs et transporte leurs requêtes ; les connexions sont gardées dans l'Union
   européenne.
7. Lis le vrai temps de processeur par requête dans le tableau de bord de Cloudflare : l'offre
   gratuite permet 10 ms. Sur un PC, notre code prend environ 0,2 ms, l'outil autour bien plus.

Offre gratuite : 100 000 requêtes par jour. Au-delà, le serveur répond par une erreur jusqu'à minuit
(UTC), rien n'est facturé, et Hurbex fait tout avec Supabase directement, qu'il interroge toutes les quelques secondes.
