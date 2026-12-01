# Captures du site web — plan

Version anglaise : [website-screenshots.md](website-screenshots.md).

État (27/11/2026) : **mode vitrine choisi par le propriétaire ; étape 2 construite** (plateforme
vitrine, `showcase.db`, historique d'exemple). Les étapes 3 à 5 restent à faire.
Aujourd'hui, la maquette du site montre les écrans de la **maquette** de l'app
(`design/captures/*.png`, étiquette `MAQUETTE`). Le vrai site a besoin de captures de la **vraie
app** avec de **vrais jeux** : vraies jaquettes, vrais noms, descriptions et genres. Le produit final.

## 1. Le problème
- `hurbex.exe --demo` montre 50 jeux inventés (`Lumen Drift`, `Vortel Frontier`…) sans jaquette :
  bien pour tester, inutile pour donner envie.
- La bibliothèque du propriétaire montre de vrais jeux, mais aussi des choses privées : noms de
  dossiers et chemins (onglet Propriétés), historique de jeu, jeux qu'il ne veut pas forcément
  montrer sur un site public.
- Certains écrans ont besoin de données qu'un PC neuf n'a pas : une année de parties (Stats,
  badges du Profil), un jeu en cours (Session), des amis en ligne (Amis).

## 2. Approche choisie : un mode « vitrine »
`hurbex.exe --showcase` = la vraie app avec une bibliothèque d'exemple choisie, utilisée seulement
pour prendre les captures. Même idée que `--demo`, mais avec de vrais jeux.

| Morceau | Ce qu'il fait | Où | État |
|---|---|---|---|
| Plateforme vitrine | 31 jeux connus, chacun déclaré sur sa **vraie** boutique avec son vrai identifiant (numéro Steam, Epic, Riot, HoYoPlay…) : le chemin normal des métadonnées apporte les vraies jaquettes, noms, descriptions et genres. Une « doublure » par boutique, donc chaque jeu affiche la bonne étiquette de boutique. Jouer ne lance rien (comme la démo). | `src/platforms/showcase` | fait |
| Base séparée | `showcase.db`, jamais mélangée avec `hurbex.db` ou `demo.db`. | `src/app/Composition.cpp` (`LibraryMode::Showcase`) | fait |
| Historique d'exemple | Une année de parties crédibles ; Red Dead Redemption 2 est le plus joué et le dernier joué (il s'ouvre donc au centre du carrousel). | `ShowcasePlatform::showcaseSessions` | fait |
| Fenêtre fixe | S'ouvre en 1920 × 1080 exactement, taille d'interface Normale, animations activées. | `src/app` | à faire |
| Touche de capture | Une touche (F12 ; F10 est réservée par Windows), seulement en vitrine, enregistre la fenêtre dans `screens/<écran>-<langue>.png` sans le curseur. | `src/adapters/windows` (WIC sert déjà pour les images) | à faire |

Règles à respecter (AGENTS.md) :
- Aucun launcher, aucun jeu, rien d'installé ni d'injecté. Jaquettes et textes passent par la
  fonction `metadata` existante : aucune clé dans le dépôt, aucun scraping.
- Ce qu'on voit sur les captures = des données d'exemple. Le site le dit une fois, discrètement
  (note en bas de la page Stats).
- Amis : l'écran Amis n'existe pas encore. Sa capture attendra l'écran ; d'ici là, le site garde
  le panneau d'amis dessiné.
- Descriptions : les jeux Steam ont la leur en français (magasin Steam) ; les autres dépendent
  d'IGDB (en anglais seulement, et seulement si ses secrets sont réglés sur le serveur).

Autre possibilité (sans code) : le propriétaire installe des jeux gratuits et capture sa propre
bibliothèque après quelques semaines de jeu. Lent, lourd (des centaines de Go) et montre des
chemins et un historique privés. Non retenue.

## 3. Bibliothèque d'exemple (choisie par le propriétaire)
Jeu au centre du carrousel : **Red Dead Redemption 2**.

| Boutique | Jeux |
|---|---|
| Steam (17) | Red Dead Redemption 2, Elden Ring, Cyberpunk 2077, Baldur's Gate 3, Counter-Strike 2, Marvel Rivals, Helldivers 2, Black Myth: Wukong, Hades II, Hollow Knight: Silksong, Balatro, Stardew Valley, Forza Horizon 5, Monster Hunter Wilds, Clair Obscur: Expedition 33, God of War, Resident Evil 4 |
| Epic | Fortnite |
| Riot | Valorant, League of Legends |
| HoYoPlay | Genshin Impact, Honkai: Star Rail, Zenless Zone Zero |
| Battle.net | Overwatch 2, Diablo IV |
| EA app | EA Sports FC 25 |
| Ubisoft Connect | Assassin's Creed Shadows |
| Xbox | Minecraft |
| Rockstar | Grand Theft Auto V |
| GOG | The Witcher 3: Wild Hunt |
| Dossier local | Celeste |

## 4. Liste des captures
Un fichier par écran et par langue (`fr`, `en`), PNG, 1920 × 1080, enregistré avec la touche de
capture, puis converti en WebP pour le site (`website/public/screens/`).

| Fichier | Écran et état | Utilisé sur le site |
|---|---|---|
| `home` | Bibliothèque, carrousel 3D centré sur Red Dead Redemption 2, résumé et ▶ Jouer visibles | Haut de l'accueil, haut de Télécharger, news « À la une », article de sortie |
| `session` | Un jeu « en cours » : écran de session avec durée et FPS | Accueil « Un clic. Le jeu démarre. » |
| `game` | Fiche d'un jeu connu : jaquette, description, sessions, genres | Fonctionnalités : « Une bibliothèque qui claque » |
| `palette` | Ctrl K ouvert, trois lettres tapées, résultats affichés | Fonctionnalités : « Trouve tout, tout de suite » |
| `stats` | Statistiques, année complète, top des jeux avec vraies jaquettes | Fonctionnalités, haut de la page Stats |
| `profile` | Niveau, badges, vitrine des jeux préférés | Fonctionnalités, page Stats « Profil » |
| `settings` | Apparence (taille de l'interface ; plus tard les thèmes) | News sur la taille de l'interface et les thèmes |
| `platforms` | Boutiques détectées avec leur nombre de jeux | Facultatif : page Télécharger |
| `friends` | Amis en ligne, une invitation (quand l'écran existera) | Accueil « Joue avec tes potes » |

## 5. Étapes (une étape visible par session)
1. ~~Le propriétaire choisit la bibliothèque d'exemple et valide le mode vitrine.~~ Fait.
2. ~~Plateforme vitrine + `showcase.db` + parties d'exemple ; tests.~~ Fait.
3. Fenêtre fixe en 1920 × 1080 et touche de capture.
4. Capturer chaque écran en français et en anglais ; le propriétaire vérifie chaque image.
5. Remplacer les images de maquette sur le site ; retirer les étiquettes `MAQUETTE`.

## 6. Question ouverte
- `--showcase` est disponible dans toutes les versions, comme `--demo` (il n'utilise que sa
  propre base). On garde ça, ou on le limite aux versions de développement ?
