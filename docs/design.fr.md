[English](design.md) · **Français**

# Design

L'identité visuelle et les règles d'interaction d'Hurbex. Un changement d'interface les suit ; un
changement des règles elles-mêmes se discute d'abord (voir [CONTRIBUTING.fr.md](../CONTRIBUTING.fr.md)).

## 1. Identité

Noir et blanc ; **la seule couleur vient des jaquettes** : c'est le jeu qui habille l'interface.

| Élément | Règle |
|---|---|
| Couleurs | Fond `#000`, surfaces `#0b0b0b` et `#161616`, lignes `#262626`, texte `#f2f2f2`, texte discret `#a3a3a3` |
| Couleur d'ambiance | Le fond reprend la couleur qui ressort de la jaquette du jeu choisi (calculée une fois par jaquette, `CoverTint`), avec une force réglable ; un jeu sans jaquette garde sa propre couleur stable |
| Démarrage | Le logo Hurbex (`docs/brand/`) apparaît en fondu sur fond noir pendant le chargement, puis s'efface au-dessus du premier écran |
| Polices | Anybody (titres, étirée à 125 %), Rubik (texte), Oxanium (chiffres et libellés) — SIL OFL, dans `assets/fonts` |
| Jaquettes | Effet verre avec des reflets variés, coins arrondis, un reflet qui suit la souris |
| Icônes | Icônes au trait fin (cadre 24 × 24, traits ronds de 2 unités), versions blanches et « -dark » ; pas d'emoji |

## 2. Mouvement

Tout bouge pour une raison, avec un langage commun :

| Jeton | Durée | Pour |
|---|---|---|
| Flash | 140 ms | Survol, appui, interrupteurs |
| Base | 260 ms | Apparition, onglets, menus |
| Wide | 600 ms | Carrousel, panneaux, ambiance |
| Hero | 900 ms | Lancement d'un jeu, récap, badge débloqué |

- Courbes : une sortie douce (`cubic-out`) pour ce qui bouge, un petit rebond (`back-out`) pour ce qu'on touche.
- Les listes entrent en cascade, un élément toutes les 60 ms, le reste ensemble après 10 éléments.
- **Un seul réglage** : Complètes, Réduites (plus courtes, fondus seulement) ou Aucune. Il suit le
  réglage Windows « réduire les animations » ; sur un PC modeste, il est prévu de le baisser
  automatiquement.
- Code : `src/ui/logic/AnimationLevel.cpp`, `src/ui/Motion.cpp`, animations dans `ui/styles/base.rcss`.

## 3. Interactions

- **Lancer** : double-clic, Entrée ou le bouton Jouer.
- **Agir** : clic droit sur une jaquette, ou la touche Menu (Maj+F10).
- **Chercher** : / ou Ctrl K, une seule recherche pour les jeux, les actions (et les amis en v1.1).
- **Ranger** : glisser une carte pour la déplacer ; elle penche vers le curseur au survol.
- **Retour** : chaque action importante confirme par un message bref, avec « Annuler » quand elle est réversible.
- **Panneaux** : le chat et la fiche d'un ami s'ouvrent en panneau latéral, fermé par Échap ou un clic à côté.

| Touche | Action |
|---|---|
| Flèches | Parcourir |
| Entrée | Jouer |
| F | Favori |
| R | Jeu au hasard (le dé) |
| V | Grille ou carrousel |
| / ou Ctrl K | Recherche |
| Maj+F1 | HUD (FPS par-dessus le jeu) |
| Échap | Fermer / retour |

## 4. Sons

Des sons d'interface courts, dans `assets/sfx/ui`, `launch` et `notify`. On peut les couper et
régler leur volume dans les paramètres. Chaque son a une ligne avec sa source et sa licence dans
`assets/sfx/LICENCES.md`.

## 5. Accessibilité

- Tout est utilisable au clavier ; vrais boutons et liens, libellés pour les lecteurs d'écran.
- Contraste du texte d'au moins 4,5:1.
- Le réglage Windows « réduire les animations » est respecté.
- Réglage **Taille de l'interface** (Auto, Normale, Grande, Très grande) pour les grands écrans ou
  les écrans très denses, en plus de l'échelle de Windows ; réduit automatiquement (sous 100 % s'il le faut) quand un écran
  ne tiendrait plus en 1180 × 700.

## 6. Les écrans et la maquette

L'interface a d'abord été dessinée sous forme de maquette interactive (une page HTML par écran).
Les fichiers de la maquette sont gardés par le propriétaire du projet et ne sont pas dans le
dépôt ; le code désigne un écran par « mockup screen *Nom* ». Les vrais écrans sont montrés dans
le [README](../README.md).

| Nom dans la maquette | Écran | Dans le code |
|---|---|---|
| Main | Accueil : carrousel 3D, grille, résumé du jeu choisi | `home.rml`, `header.rml` |
| Commande | Recherche (palette de commandes) | `palette.rml` |
| Session | Lancement, veille, récap de fin de partie | `session.rml` |
| Fiche | Fiche d'un jeu : Aperçu, Sessions, Propriétés, Sauvegardes | `game.rml` |
| Stats | Statistiques | `stats.rml` |
| Profil | Profil du joueur, niveau, badges | `profile.rml` |
| Notifications | Panneau de notifications | `notifications.rml` |
| Parametres | Paramètres | `settings.rml` |
| Bienvenue | Premier lancement | `welcome.rml` |
| Etats | Cas difficiles (exécutable introuvable, bibliothèque vide…) | dans les écrans concernés |
| Plateformes | Boutiques détectées | `platforms.rml` |
| Animations, Identite | Langage de mouvement, identité visuelle | `base.rcss`, ce document |
| Amis, Wishlist, Systeme | Amis, wishlist, barre des tâches et notifications Windows | v1.1, wishlist v1.2 / barre des tâches dans `src/adapters/windows` |
