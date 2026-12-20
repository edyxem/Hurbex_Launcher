[English](CHANGELOG.md) · **Français**

# Journal des changements

Ce qui change dans chaque version d'Hurbex, pour les joueurs. Format inspiré de
[Keep a Changelog](https://keepachangelog.com) ; les versions suivent le
[versionnage sémantique](https://semver.org/lang/fr/).

## Fork de Lamine10x, par-dessus la 1.0.2

Tout ce que contient la version 1.0.2 ci-dessous, et :

### Ajouté
- **Vidéo d'intro** au démarrage d'Hurbex, avant le logo : une touche, un clic ou un bouton de
  manette la passe ; « Vidéo d'intro » dans les Paramètres la coupe ; son son suit Sons de l'interface.
- **Vue Rangée** de l'Accueil (3e vue, V ou la barre d'outils) : de grandes jaquettes sur une ligne,
  celle du jeu sur lequel on s'arrête s'agrandit ; l'image du jeu choisi, en haut à droite, se fond
  dans ton fond d'écran ; son nom, Jouer et Favori dessous, et son hub de l'autre côté : tes captures
  (Steam, Xbox Game Bar, lues sur le PC), les actualités Steam du jeu, « Où j'en étais », dernière
  partie, temps de jeu et copies de sauvegarde.
- Ton propre fond d'écran fixe pour l'Accueil (Paramètres > Apparence). Tant qu'il est choisi, les
  images des jeux restent coupées derrière le carrousel et la grille, sauf si tu les actives.
- À la une et Alertes : des actualités de flux publics RSS / Atom, par thème, sur l'Accueil et sur leur page.
- Onglet Boutique : les liens des boutiques officielles, et les tiens ; heure, date et batterie du PC
  dans l'en-tête.
- Récap de session : la bannière du jeu en fond et sa jaquette à côté de son nom ; les FPS moyens
  toujours affichés (« non mesurés » quand ils n'ont pas pu être lus), avec le 1 % bas quand il est connu.
- « Modifier les visuels » : chaque jaquette garde son propre fond d'accueil. Choisis une jaquette,
  puis son fond ; revenir à cette jaquette remet son fond. Les combinaisons que tu quittes sont
  listées en haut de la fenêtre (12 par jeu) : un clic remet les deux, la croix en oublie une.
- Le bouton PS / Guide marche pendant un jeu, comme sur une console : Hurbex affiche l'Accueil avec
  le jeu marqué « En cours » ; appuie encore, ou sur Reprendre, pour y revenir. Le jeu continue
  derrière Hurbex, il n'est pas gelé. Seulement quand Hurbex est en plein écran ; en simple fenêtre,
  il ne touche pas au bouton.
- Lancer un autre jeu pendant une partie demande d'abord, ferme le premier, puis lance le second. Un
  jeu qui ne se ferme pas peut être fermé de force.
- « Fermer le jeu » sur le jeu en cours : le bouton à côté de Reprendre, ou le menu du jeu.

### Modifié
- La vidéo d'intro est maintenant en 4K : le logo et son slogan sont nets sur un grand écran.
- Le bouton choisi à la manette et le jeu sélectionné ont un contour arrondi en verre, pas un anneau blanc.
- À la manette : Bas depuis les jeux mène à Jouer et au hub (vue Rangée) ou aux actualités ; LB / RB
  parcourent Accueil, Statistiques, À la une et Boutique ; R3 sur l'Accueil change de vue (ailleurs,
  il ouvre toujours le profil) ; Haut depuis les jeux mène droit aux boutons de vue.

### Corrigé
- À la manette, le menu du jeu s'ouvre à côté de la carte choisie dans toutes les vues, et un écran
  qui vient de s'ouvrir commence sur ses propres boutons, pas sur ceux de l'en-tête.
- Le panneau des actualités s'ouvre au-dessus du reste de l'Accueil ; plus de cadre blanc sur
  l'écran de lancement.

## 1.0.2 — 2026-12-15

### Corrigé
- Après avoir utilisé une manette, des cadres blancs n'apparaissent plus autour des blocs de
  l'accueil (panneau d'infos, carrousel, barre d'outils…), même revenu au clavier ou à la souris.
  Seul le bouton choisi à la manette a un anneau blanc, et seulement en mode manette.

## 1.0.1 — 2026-12-15

### Ajouté
- Manettes : Xbox, PlayStation (DualShock 4, DualSense), Nintendo (Switch Pro, Joy-Con) et la
  plupart des autres manettes pilotent Hurbex, reconnues automatiquement, plusieurs à la fois, avec
  ou sans fil, sans DS4Windows. Les flèches parcourent les jeux et tous les écrans, Croix / A
  valide, Rond / B revient, LB / RB changent d'onglet, LT / RT et le stick droit font défiler,
  Triangle / Y cherche, Start ouvre les paramètres. Sur les manettes Nintendo, les boutons gardent
  leur place habituelle.
- Le bouton PS / Guide / Home ramène Hurbex au premier plan.
- Les raccourcis sous les jeux montrent les boutons de la manette utilisée.
- Les manettes connectées dans l'en-tête, avec leur batterie ; une notification quand l'une est faible.
- Merci à Lamine10x, dont la fork d'Hurbex a montré le chemin pour le déplacement du focus et le défilement.
- L'image du jeu sélectionné derrière l'accueil, nette, en fondu d'un jeu à l'autre ; un
  interrupteur dans Paramètres > Animations et sons. Dans « Modifier les visuels », chaque jeu choisit la
  sienne : sa bannière, sa jaquette, une image du PC ou aucune.
- Le panneau d'infos de l'accueil se masque et se réaffiche (touche I, L3 sur une manette ou le
  bouton de la barre d'outils) ; les jeux prennent alors toute la largeur. Affiché par défaut, le
  choix est retenu.

### Modifié
- Les jaquettes montrent seulement leur image, sans le nom du jeu, sur l'accueil, la fiche du jeu
  et le profil ; le nom reste sur les jeux qui n'ont pas encore de jaquette. Le reflet sous le
  carrousel est la jaquette à l'envers.

### Corrigé
- L'accueil est de nouveau fluide (60 images/s) sur les PC modestes.
- README : la commande pour essayer Hurbex avec de faux jeux est `--demo`.

### Retiré
- La musique du menu est mise de côté pour l'instant : son interrupteur n'est plus dans les Paramètres.

## 1.0.0 — 2026-12-05

### Ajouté
- Bibliothèque des jeux installés de Steam, Epic, GOG, Ubisoft Connect, EA app, Battle.net, Xbox,
  Riot Client, HoYoPlay, Rockstar Games Launcher et des dossiers locaux, mise à jour quand un jeu
  est installé ou désinstallé.
- Lancement direct sans la fenêtre de la boutique, avec un repli « ouvrir le launcher » ;
  launchers fermés après la partie ; badge de mise à jour.
- Accueil avec un carrousel 3D et une grille, tris, filtres, collections, favoris, jeux masqués,
  cartes déplaçables, le dé au hasard, recherche avec / ou Ctrl K.
- Fiche d'un jeu (aperçu, sessions, propriétés, sauvegardes), écran de session avec le récap de
  fin de partie, statistiques, profil local avec niveaux et badges, image de partage avec les
  jaquettes des jeux.
- Copies des sauvegardes après chaque session, restauration avec copie de sécurité.
- Jaquettes et infos des jeux par des API officielles, gardées sur le PC pour le hors ligne.
- Paramètres, dont la taille de l'interface pour les grands écrans et un seul réglage d'animations.
- Anglais et français, sons d'interface, icône dans la barre des tâches.
- Export des données du joueur en JSON et CSV.
- Écran de démarrage : le logo Hurbex apparaît en fondu sur fond noir pendant le chargement, au lieu d'une fenêtre blanche.
- Écran de lancement : la jaquette du jeu au-dessus de son nom, sur un fond de la couleur de la jaquette.
- Profil : la bannière du jeu le plus joué en haut (SteamGridDB), ou la couleur de sa jaquette.
- Fiche d'un jeu : sa bannière en haut, ou une lueur de la couleur de sa jaquette.
- Descriptions des jeux traduites automatiquement entre l'anglais et le français (MyMemory), avec une mention.
- Les dossiers de jeux et le dossier des sauvegardes d'un jeu se choisissent dans la fenêtre
  Windows des dossiers (plusieurs dossiers de jeux d'un coup), au lieu de taper leur chemin.
- Les notifications se suppriment une par une (la croix) ou toutes d'un coup (« Tout effacer »).
- « Supprimer toutes mes données » dans les Paramètres, avec une confirmation ; les copies des
  sauvegardes sont gardées sauf si le joueur demande le contraire.
- Fiches des jeux : genres dans la langue du joueur, descriptions redemandées après un changement
  de langue, et plus de codes HTML (comme &#39;) dans les textes traduits.
- Fenêtre en plein écran sans la barre de titre de Windows : la barre d'Hurbex (réduire, simple
  fenêtre, fermer) descend quand la souris touche le haut de l'écran. La simple fenêtre a la barre
  de titre de Windows ; son bouton « Agrandir » revient au plein écran ; le choix est retenu. Le
  plein écran revient après une partie, même si le jeu a changé la résolution de l'écran.
- Installateur Windows, par utilisateur, sans droits administrateur.
- Mises à jour : une nouvelle version d'Hurbex est proposée dans l'en-tête et installée seulement si
  le joueur le veut (jamais pendant une partie), après vérification de sa signature ; désactivable
  dans les réglages.
- la fenêtre « Modifier les visuels » : nom, jaquettes et bannières SteamGridDB, image du PC, retour d'origine.
- les corrections de sécurité de l'audit.
- la correction des fichiers images qui restaient ouverts.
- Mentions légales et politique de confidentialité, dans Paramètres → À propos et dans la documentation.

### Corrigé (bêta)
- Les jeux dont l'exécutable exige les droits administrateur démarrent maintenant (Windows demande
  une confirmation).
- Une jaquette perdue avec la connexion est redemandée.
- « Jaquette d'origine » n'efface plus la jaquette téléchargée : elle oublie seulement celle choisie par le joueur.
- Un fichier son manquant ne peut plus faire lire à Hurbex de la mémoire déjà libérée (miniaudio, trouvé par AddressSanitizer).
