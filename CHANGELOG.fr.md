[English](CHANGELOG.md) · **Français**

# Journal des changements

Ce qui change dans chaque version d'Hurbex, pour les joueurs. Format inspiré de
[Keep a Changelog](https://keepachangelog.com) ; les versions suivent le
[versionnage sémantique](https://semver.org/lang/fr/).

## 1.1.0 — à venir

### Ajouté
- Un compte Hurbex, facultatif : avec Discord, ou avec un e-mail et un mot de passe. Sans compte,
  Hurbex marche comme avant. Tout se règle dans Paramètres > Compte, même supprimer le compte.
- Les amis : ajoute-les avec leur pseudo ou envoie-leur un lien d'invitation. Vois qui joue, et à
  quoi, dès l'accueil.
- Les messages avec tes amis, et les groupes (jusqu'à 20 joueurs) pour parler ou jouer ensemble. Un
  message écrit sans connexion part tout seul plus tard, et tu peux supprimer les tiens pour tous.
- Les invitations à jouer, pour les jeux multijoueurs, et les parties prévues à une heure précise.
- Une photo de profil, si tu en veux une : celle de Discord ou une image de ton PC.
- Ta bibliothèque et tes infos (niveau, temps de jeu, badges) peuvent être montrées à tes amis, avec
  vos jeux en commun. Privé tant que tu ne changes rien.
- Un jeu peut être caché à tes amis seulement : clic droit > Cacher à mes amis. Tu le gardes dans ta
  bibliothèque.
- La vue de l'accueil que tu choisis (carrousel ou grille, touche V) est gardée.
- Ta page de joueur sur hurbex.games, si tu l'actives : ton pseudo, et ce que tu as rendu public,
  pour ceux qui ont le lien (Paramètres › Compte).
- Retirer un ami ou bloquer un joueur : il n'est pas prévenu.
- Le temps de jeu compte aussi quand un jeu est lancé sans Hurbex.

### Modifié
- La page Statistiques est plus claire : tes grands chiffres en haut, comparés à la période d'avant,
  puis une carte par jeu avec son temps et ses sessions.
- Un jeu masqué n'est plus nommé nulle part : ni dans les statistiques, ni dans le profil, ni dans
  les notifications, ni chez tes amis.
- Hurbex s'ouvre plus vite, prend moins de mémoire avec une grande bibliothèque et fait moins
  travailler le processeur ; les bords, les petites jaquettes et les icônes sont lisses.
- Pendant une partie, Hurbex rend presque toute sa mémoire au jeu, y compris celle de la carte
  graphique.

### Corrigé
- Un jeu ne reçoit plus les images d'un autre au nom proche (GTA VI, par exemple).
- La corbeille et les dossiers de Windows ne sont plus pris pour des jeux.
- L'heure de début s'affiche bien quand tu rouvres Hurbex pendant une partie.
- Lancer un deuxième jeu pendant que le premier tourne encore : les deux tournent, et Hurbex se
  remet en veille au lieu de rester ouvert.

## 1.0.4 — 2027-01-01

### Corrigé
- Vie privée : pour trouver la jaquette d'un jeu ajouté depuis un dossier, Hurbex n'envoie plus que
  son nom.
- Les favoris, les jeux masqués et « Ma disposition » reviennent avec le jeu quand il a été
  désinstallé ou que son disque était débranché. Ils étaient perdus pour de bon.
- Si Hurbex ou le PC s'arrête pendant une partie, le temps joué est compté au démarrage suivant.
  Si le jeu tourne encore, Hurbex reprend son suivi.
- Un jeu désinstallé garde son nom dans les statistiques, le profil, les notifications et l'export
  de tes données, qui contient maintenant aussi sa note.
- Accueil : un double-clic sur le jeu choisi le lance, comme c'est écrit en bas. Sa fiche s'ouvre
  par « Voir la fiche complète » ou par un clic droit.
- Fiche d'un jeu : Échap et B reviennent de nouveau en arrière après un clic sur un bouton.
- Hurbex suit l'échelle d'affichage de Windows : sur un écran réglé à 125 % ou plus, il était trop
  petit.
- « Supprimer toutes mes données », depuis la démo, n'efface que la démo.

## 1.0.3 — 2026-12-25

### Ajouté
- L'écran de fin de partie indique « Sauvegarde copiée » quand la copie automatique a réussi.

### Corrigé
- Les sauvegardes d'un jeu sont maintenant vraiment copiées après chaque session, comme annoncé
  depuis la 1.0.0 : jusqu'ici, seul le bouton « Copier maintenant » faisait une copie. Le jeu doit
  avoir son dossier de sauvegardes (fiche du jeu), et « Copier les sauvegardes des jeux » doit être
  activé dans les paramètres (il l'est par défaut). Pas de nouvelle copie si rien n'a changé.
- L'onglet Sauvegardes ne montre plus d'anciennes copies automatiques dont Hurbex a déjà supprimé
  les fichiers.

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
