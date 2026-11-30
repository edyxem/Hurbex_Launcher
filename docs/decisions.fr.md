[English](decisions.md) · **Français**

# Décisions

Les choix importants du projet, avec leur date et leur raison. Avant de remettre l'un d'eux en
question, lis pourquoi il a été pris ; pour en changer un, ouvre d'abord une issue. Les nouvelles
décisions s'ajoutent à la fin de leur section.

## Produit

| Date | Décision | Pourquoi |
|---|---|---|
| 2026-10 | Montrer **seulement les jeux installés**, jamais la liste des jeux possédés | Hurbex montre ce qui se joue maintenant ; il n'a pas besoin de compte de boutique |
| 2026-10 | **Lancement direct** : l'exécutable du jeu quand c'est possible, sinon la commande officielle de la boutique cachée en arrière-plan ; jamais de contournement de connexion, d'anti-triche ou de protection | Le but est zéro launcher visible, sans aucun risque de bannissement |
| 2026-10 | **Launchers au minimum** : retirés du démarrage de Windows sur demande, fermés après la partie (après la synchro cloud), jamais pendant un jeu ni quand le joueur les a ouverts | De la mémoire pour les jeux ; ne jamais perdre une sauvegarde cloud |
| 2026-10 | **Badge de mise à jour** pour les boutiques qui l'indiquent dans leurs fichiers locaux ; Jouer devient « Mettre à jour » et ouvre la boutique sur la bonne page | Le seul moment où une fenêtre de boutique est utile |
| 2026-10 | Succès des boutiques retirés, remplacés par les **badges et niveaux Hurbex** (+10 XP par heure, +50 par partie entre amis, +100 à +500 par badge, +30 par série de jours) | Pareil pour toutes les boutiques |
| 2026-10 | Seulement les performances du jeu (HUD, derniers FPS, FPS par session, récap) ; **pas de page « Performances »** pour le launcher lui-même | Seules les performances du jeu comptent pour le joueur |
| 2026-10 | **Sauvegardes** : une copie locale après chaque session, restauration toujours précédée d'une copie de sécurité, garder 5/10/20 copies | Une sauvegarde ne doit jamais être perdue |
| 2026-10 | Wishlist avec la meilleure offre **légale** (GG.deals, cité avec un lien) ; ni recherche ni lien vers des sites de piratage | Légal, et protège le projet open source |
| 2026-10 | Comptes de boutique : liaison **facultative**, seulement par les connexions officielles (Steam OpenID, Battle.net OAuth, Epic Account Services), ou un pseudo saisi à la main ; jamais de mot de passe dans Hurbex | Vie privée et confiance |
| 2026-10 | Infos des jeux par **API officielles seulement** (API de la boutique Steam, IGDB, SteamGridDB), gardées en cache local ; aucun scraping | Fiable et respecte les conditions des boutiques |
| 2026-10 | Anglais et français dès la v1 | Les premiers joueurs parlent les deux |
| 2026-11-10 | **Connexion avec Discord uniquement** (OAuth2 via Supabase Auth, dans le navigateur), à la place des codes par e-mail. *Élargie le 2026-11-27, voir plus bas* | Les joueurs l'ont déjà, les amis viennent avec, aucun mot de passe à gérer |
| 2026-11-28 | **« Rejoindre » passe en v1.2**, en trois niveaux : rejoindre la partie (liens officiels de Steam, quand elle est rejoignable), lancer pour rejoindre (la plupart des jeux : finir depuis la liste d'amis du jeu), rien pour les jeux solo ; jeux classés solo / multijoueur / coop d'après les catégories Steam et les modes de jeu IGDB. La v1.1 garde comptes, amis, présence, chat et invitations | Un launcher ne peut pas faire rejoindre une partie pour tous les jeux : seul le jeu ou sa boutique le peut. Le bouton ne doit promettre que ce qui va se passer |
| 2026-11-10 | Amis Discord importés seulement si Discord accorde l'accès Social SDK (`relationships.read`) ; sinon suggestions par serveurs Discord communs (`guilds`), ajout par pseudo et lien d'invitation | Discord limite l'accès à la liste d'amis |
| 2026-11-27 | **Deux façons de se connecter**, toutes deux par Supabase Auth : Discord (la plus simple, recommandée) ou un **e-mail et un mot de passe**. Protection de base d'abord (confirmation de l'e-mail, 8 caractères minimum, limites de tentatives de Supabase) ; sécurité renforcée plus tard | Tous les joueurs n'utilisent pas Discord. Supabase Auth ne garde qu'une empreinte du mot de passe, Hurbex ne le garde jamais |
| 2026-11-29 | **La v1.1 ne synchronise rien de personnel** : seuls le profil, la présence « Joue à » et ce que le joueur choisit de partager vont en ligne ; la bibliothèque et les sessions restent sur le PC (F-PL-08) | Le local d'abord ; sans synchronisation, aucun conflit entre les données locales et en ligne |
| 2026-11-29 | **Suivi de la bêta (v1.0.x)** : journal local, « Signaler un problème » sous forme d'issue GitHub pré-remplie que le joueur relit d'abord, rapports de plantage envoyés seulement avec son accord (F-RA-01 à 04) | Les testeurs ont besoin d'un moyen simple de signaler ; aucune donnée ne quitte le PC sans leur accord |
| 2026-11-30 | **Liens de boutiques seulement** : boutiques officielles intégrées et liens HTTPS personnalisés gardés localement ; ouverture dans le navigateur, sans intégrer les pages ni installer les jeux | Les boutiques gardent la responsabilité de leurs sites, connexions et installations ; Hurbex reste léger |
| 2026-11-30 | Afficher la date/heure locale et le pourcentage/l'état de charge si Windows signale une batterie | Information utile d'un coup d'œil, sans interrogation permanente ni batterie inutile sur un PC fixe |
| 2026-11-30 | **Fonds fixes d'abord** : convertir l'image locale choisie en 1920 × 1080 ; reporter les vidéos jusqu'à l'évaluation de leur coût au repos en CPU, GPU et mémoire | Personnaliser sans compromettre le rendu à la demande ni ajouter de dépendance vidéo |
| 2026-11-30 | **Panneau d'actualités repliable sur l'Accueil** : récupérer les flux RSS/Atom publics seulement à l'ouverture, afficher titre/source/date, ouvrir l'article original dans le navigateur et garder un cache local | Des actualités sans scraping ni republication du texte, sans masquer le carrousel par défaut |
| 2026-11-30 | **Tableau de bord Actu Geek** : une page dédiée dans la navigation avec des widgets Hardware, Jeux vidéo, Comics, Anime/Manga, Films et Tech activables individuellement ; choix mémorisés localement et titres RSS/Atom publics | Chaque joueur peut privilégier ses sujets sans copier le texte des articles ni ajouter de dépendance |

## Technique

| Date | Décision | Pourquoi |
|---|---|---|
| 2026-10 | **C++20** pour tout le launcher (MSVC) ; Rust possible plus tard pour un module isolé qui lit des données non fiables ; pas d'assembleur | Même vitesse et même mémoire que Rust, mais les meilleures briques d'interface et Windows sont en C++. L'assembleur n'apporte rien à un programme qui attend surtout le GPU, le disque et le réseau |
| 2026-10 | **RmlUi** pour l'interface (proche du HTML/CSS, MIT), backend officiel Win32 + Direct3D 11 | Le seul moteur léger qui fait le flou, les ombres, les dégradés et la 3D du design. Écartés : Qt Quick (trop lourd à livrer), WebView2 / Electron / Tauri (100 Mo et plus), WinUI 3 (runtime à installer), Slint (flou seulement avec le moteur Skia, plus lourd ; plan B) |
| 2026-10 | **Rendu à la demande** : aucune image dessinée quand rien ne bouge | 0 % CPU au repos |
| 2026-10 | **Deux bases** : SQLite (WAL) sur le PC pour tout ce qui est personnel ; Supabase (offre gratuite, UE) en ligne seulement pour ce qui se partage avec les amis | Local d'abord, marche hors ligne, RGPD |
| 2026-10 | **Clés secrètes seulement sur le serveur** (Supabase Edge Functions) ; l'appli ne contient que la clé publique anon | Une appli open source ne peut pas cacher une clé |
| 2026-10 | Modules compilés dans un seul .exe, bibliothèques statiques (`x64-windows-static`), aucune DLL | Plus simple, démarrage plus rapide, aucun surcoût en mémoire |
| 2026-10 | FPS mesurés avec **PresentMon** (traces ETW), jamais par injection ; le HUD est une fenêtre séparée par-dessus le jeu | Aucun risque avec les anti-triche |
| 2026-11-24 | Budget mémoire au repos : **90 Mo visés, 140 Mo acceptés** | La fenêtre agrandie, les dix écrans et les jaquettes l'ont fait monter à environ 96 Mo |
| 2026-11-24 | Hurbex s'ouvre agrandi ; le carrousel s'adapte à la fenêtre (taille minimale 1180 × 700) | Profite des grands écrans, tient dans les petits |
| 2026-11-24 | **Pas de MSAA** ; les dégradés de chaque carte remplacés par une image pré-dessinée | Le MSAA divisait par deux les images par seconde en plein écran sur un GPU modeste |
| 2026-11-24 | Installateur : **Inno Setup**, par utilisateur, sans droits administrateur ; la désinstallation garde les données du joueur. Pas encore signé | Gratuit et open source ; MSIX hors Store demande un certificat payant |
| 2026-11-27 | Réglage **Taille de l'interface** : Auto (suit la fenêtre, jusqu'à 125 %), Normale, Grande (115 %), Très grande (130 %), en plus de l'échelle de Windows, réduit quand les écrans ne tiendraient plus | Des testeurs trouvaient le texte trop petit sur certains grands écrans |
| 2026-11-27 | Un jeu dont l'exécutable exige les droits administrateur est lancé en administrateur (confirmation Windows) au lieu d'échouer | Certains jeux locaux refusaient de démarrer |
| 2026-11-30 | **Navigation à la manette** : XInput d'abord sur tous les écrans (croix/stick gauche, A pour valider, B pour revenir) ; DualShock 4 et DualSense passent par DS4Windows, lancé seulement quand une manette Sony est détectée. Pas de HID/DirectInput non XInput ni de clavier virtuel pour cette première version | Windows fournit XInput aux manettes compatibles Xbox ; DS4Windows expose les manettes Sony comme des manettes Xbox virtuelles |
| 2026-11-28 | **Mises à jour d'Hurbex faites maison** au lieu de WinSparkle : la dernière version GitHub, un installateur signé en ECDSA P-256 (clé gardée en secret GitHub, signature vérifiée avec CNG, fourni par Windows), proposée dans l'en-tête et installée seulement si le joueur le veut et qu'aucun jeu ne tourne | Aucune nouvelle bibliothèque ni DLL : Windows a déjà le HTTPS et la vérification de signature. L'installateur n'est pas encore signé par un certificat, donc cette signature prouve qu'il vient du projet |
| 2026-11-29 | **Aucun code Windows hors des adaptateurs et des plateformes**, dès maintenant : `core`, `services` et `ui/logic` n'incluent aucun en-tête Windows | Prépare le portage Linux et macOS (v2.0) : remplacer des adaptateurs, pas réécrire Hurbex |
| 2026-11-29 | Téléchargements (v1.5) par **WinHTTP**, pas libcurl ; libtorrent-rasterbar (BitTorrent) et libarchive (archives), toutes deux BSD, à confirmer après avoir mesuré leur taille | Pas de bibliothèque HTTP en double ; l'installateur doit rester sous 25 Mo |

## Fonctions à venir

| Date | Décision | Pourquoi |
|---|---|---|
| 2026-10-25 | **Émulateurs** : les jeux émulés dans la bibliothèque comme les autres ; un profil de données par émulateur ; Hurbex ne fournit, ne télécharge et ne cherche jamais de ROM, BIOS ou firmware | Demandé par les joueurs ; légal seulement avec les fichiers du joueur |
| 2026-11-27 | Émulateurs prévus en **v1.2** | Va bien avec le mode TV |
| 2026-10-25 | **Sauvegardes cloud** seulement pour les jeux sans cloud de boutique (dossier local, émulateurs…), jamais pour les jeux déjà synchronisés (Steam Cloud…) ; facultatif, demande un compte | Deux clouds sur la même sauvegarde entreraient en conflit |
| 2026-11-27 | **Traduction des descriptions de jeux** (anglais ↔ français) après la connexion (v1.1), par une fonction serveur, gardée en cache local ; ensuite d'autres langues d'interface | Beaucoup de descriptions n'existent qu'en anglais ; la clé doit rester sur le serveur |
| 2026-11-27 | Traduction **avancée en v1**, avec **MyMemory** (gratuit, sans clé ni carte ; 50 000 caractères par jour avec un e-mail de contact gardé en secret serveur). Chaque traduction est gardée dans une table partagée (`translations`) : une description n'est traduite qu'une fois pour tout le monde ; mention « traduite automatiquement » dans l'appli | Entièrement gratuit ; la table partagée suffit à tenir le quota du jour. Derrière une seule fonction, pour pouvoir changer de service plus tard (Cloudflare, DeepL) |
| 2026-11-29 | **Ordre après la v1.2** : v1.3 consolidation (mars 2027), v1.4 gestionnaire de launchers (avril), v1.5 moteur d'acquisition (mai → juillet), v2.0 Linux et macOS (août → octobre), v2.x écosystème communautaire ; environ un palier par mois, une version ne sort que quand sa checklist est verte | Une étape visible à la fois ; la qualité avant le calendrier |
| 2026-11-29 | **Moteur d'acquisition (v1.5)** sur le modèle d'Hydra, en plus simple et plus automatique : jeux listés dans un Catalogue, liens de téléchargement direct ajoutés par la communauté ou récupérés depuis les sources de base par une API serveur, sources communautaires en manifestes JSON ; Hurbex n'héberge aucun fichier de jeu. Sources non fiables jusqu'à validation, aucun script lancé automatiquement, chaque installation confirmée, liens signalables et retirables | Obtenir un jeu devient aussi simple que le lancer |
| 2026-11-29 | **Hurbex sur Linux et macOS en v2.0** ; Windows garde Win32 + Direct3D 11, les autres systèmes utilisent SDL3 ; pas de FPS là où on ne peut pas le mesurer sans injection | Plus de joueurs, le même compte et les mêmes amis partout ; les budgets Windows restent mesurés |

Le détail de chaque fonction à venir est dans [roadmap.fr.md](roadmap.fr.md).
