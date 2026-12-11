[English](CHANGELOG.md) · **Français**

# Journal des changements

Ce qui change dans chaque version d'Hurbex, pour les joueurs. Format inspiré de
[Keep a Changelog](https://keepachangelog.com) ; les versions suivent le
[versionnage sémantique](https://semver.org/lang/fr/).

## 1.0.1 — pas encore sortie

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

### Corrigé
- README : la commande pour essayer Hurbex avec de faux jeux est `--demo`.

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
