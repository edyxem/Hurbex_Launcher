[English](product.md) · **Français**

# Hurbex — le produit

Ce que fait Hurbex, pour qui, et ce qu'il promet. Chaque exigence a un identifiant (par exemple
`F-LA-01`) ; le code et les tests citent ces identifiants.

## 1. En une minute

Un joueur PC a aujourd'hui Steam, Epic, Battle.net, EA, Ubisoft, Riot, HoYoPlay… Chacun a sa
fenêtre, démarre avec Windows et prend de la mémoire en arrière-plan. Les jeux sont éparpillés et
les PC modestes en souffrent.

Hurbex est un launcher de jeux gratuit et open source (MIT) pour Windows 10 et 11 qui :

- trouve tout seul les jeux **installés**, sans compte ni connexion ;
- les lance en un clic, **sans afficher le launcher de leur boutique** ;
- garde les autres launchers fermés quand ils ne servent pas, et montre la mémoire libérée ;
- suit le temps de jeu et les FPS, et protège les sauvegardes ;
- rend la bibliothèque belle et amusante, et (à partir de la v1.1) permet de jouer avec ses amis.

« Hurbex » est un nom provisoire.

### Principes qui ne changent jamais

| Principe | Ce que ça veut dire |
|---|---|
| Local d'abord | Tout marche hors ligne ; Internet sert seulement aux jaquettes, aux prix et aux amis |
| Léger | Fluide sur un PC modeste, presque rien en mémoire pendant qu'on joue |
| Seulement les jeux installés | Jamais la liste des jeux possédés |
| Respect des jeux et des joueurs | Aucune injection dans un jeu, aucun contournement d'anti-triche ou de protection |
| Vie privée | Aucun mot de passe de plateforme dans Hurbex, données personnelles minimales, RGPD respecté (voir [privacy.fr.md](privacy.fr.md)) |

## 2. Objectifs

| Objectif | Mesure | Cible |
|---|---|---|
| Tous les jeux au même endroit | Jeux installés trouvés automatiquement | 100 % des jeux des boutiques prises en charge |
| Lancer sans friction | Actions du joueur entre l'ouverture d'Hurbex et le jeu qui démarre | Moins de 3 s |
| Aucun launcher visible | Lancements sans fenêtre de boutique | Au moins 9 sur 10 (hors mises à jour) |
| Léger, fenêtre ouverte | Mémoire au repos | ≤ 90 Mo visés, 140 Mo au maximum |
| Léger, pendant un jeu | Mémoire en veille | ≤ 25 Mo, GPU libéré |
| Discret | CPU quand rien ne bouge | 0 % (aucune image dessinée) |
| Fluide | Images par seconde pendant les animations | 60 sur le PC de référence |
| Démarrage rapide | Première image | < 1 s sur SSD, < 2,5 s sur disque dur |
| Petit | Taille de l'installateur | < 25 Mo |
| Fiable | Sauvegardes de jeux perdues | Aucune |

## 3. Pour qui

| Profil | Situation | Ce qu'il attend |
|---|---|---|
| Le joueur exigeant (la référence) | Plus de 100 jeux sur 5 à 10 boutiques, joue tous les soirs | Tout voir, lancer vite, propriétés avancées, FPS, sauvegardes sûres, zéro risque de bannissement |
| Le joueur sur PC modeste (la contrainte) | 4 Go de RAM, GPU intégré | Un launcher qui ne ralentit pas ses jeux et ferme les launchers gourmands |
| Le joueur en groupe | Joue en ligne avec ses amis, vit sur Discord | Voir qui joue, inviter, rejoindre, prévoir une partie |

Alternatives de référence : Playnite et GOG Galaxy. Hurbex se distingue par son design, sa gestion
active de la mémoire des autres launchers et les amis intégrés.

## 4. Périmètre

- **v1 (objectif : 5 décembre 2026)** — tout ce qui marche sans serveur : jeux installés de
  10 boutiques + un dossier local, lancement direct, launchers fermés automatiquement, badge de
  mise à jour, fiche et propriétés, sessions et récap, sauvegardes, recherche,
  collections, statistiques, profil local avec badges, notifications, paramètres, anglais et français, sons, mises à jour d'Hurbex.
- **v1.1 (vers fin janvier 2027)** — connexion avec Discord ou avec un e-mail et un mot de passe, profil en ligne, amis,
  chat, invitations, parties prévues, vue Étagère (désactivée pour l'instant), page de profil publique, icône près de l'horloge, « Signaler un problème ».
- **v1.2 (février 2027)** — wishlist avec la meilleure offre légale.
- **v1.0.x (décembre 2026)** — suivi de la bêta : journal local (section 6.13), corrections.
- **Plus tard** — voir [roadmap.fr.md](roadmap.fr.md) : rejoindre un ami et émulateurs (v1.3),
  consolidation, FPS et HUD, statut Discord, rapports de plantage avec accord, guide du joueur (v1.4), gestionnaire de launchers (v1.5), moteur d'acquisition (v1.6), Linux et
  macOS (v2.0), écosystème communautaire, application mobile et sauvegardes cloud (v2.x).

### Jamais (des choix, pas des oublis)

| Exclu | Pourquoi |
|---|---|
| Afficher les jeux possédés non installés | Hurbex montre ce qui se joue maintenant |
| Succès des boutiques | Remplacés par les badges et niveaux Hurbex |
| Injection dans les jeux, contournement d'anti-triche, de connexion ou de protection | Risque de bannissement, conditions d'utilisation |
| Saisir un mot de passe de boutique dans Hurbex | Les connexions se font seulement sur les pages officielles |
| macOS et Linux (avant la v2.0) | Windows 10 et 11 seulement jusqu'au portage prévu en v2.0 ([roadmap.fr.md](roadmap.fr.md)) |

## 5. La boucle principale

Choisir un jeu → jouer → voir le récap, sans jamais passer par un autre launcher. Une fenêtre de
boutique n'apparaît que quand un jeu exige une mise à jour ; sinon la boutique reste cachée et se
ferme après la partie.

## 6. Exigences fonctionnelles

La colonne Version dit quand une exigence arrive.

### 6.1 Premier lancement
| ID | Exigence | Version |
|---|---|---|
| F-PL-01 | Écran d'accueil. Sa première étape propose « Créer un compte », « Se connecter » ou « Plus tard », avec le même formulaire que Paramètres › Compte. Après une inscription par e-mail, il demande le pseudo Hurbex (un pseudo est proposé, gardé si on ne tape rien) et si les amis voient les jeux joués ; à un compte qui a déjà un pseudo, il demande s'il le garde. « Plus tard », ou un Hurbex sans comptes, demande un nom gardé sur le PC, comme en v1. Rien n'est obligatoire | v1 (compte en v1.1) |
| F-PL-02 | Analyse automatique des boutiques et d'un dossier de jeux choisi, avec progression visible | v1 |
| F-PL-03 | Choix de l'exécutable quand un jeu en a plusieurs | v1 |
| F-PL-04 | Jaquette générée quand aucune info n'existe en ligne | v1 |
| F-PL-05 | Connexion avec Discord (page OAuth2 officielle dans le navigateur ; Hurbex ne voit jamais le mot de passe Discord). Rien d'autre n'est demandé : le pseudo Hurbex (3 à 20 caractères, a-z 0-9 _ ., unique) vient du pseudo Discord, avec quatre chiffres derrière s'il est déjà pris ; le joueur le change quand il veut dans Paramètres › Compte | v1.1 |
| F-PL-06 | Compte e-mail et mot de passe : inscription avec un e-mail et un mot de passe (8 caractères minimum), confirmation de l'e-mail et « Mot de passe oublié » par un code envoyé par e-mail et tapé dans Hurbex, puis le même @username et la même bio qu'en F-PL-05. Le mot de passe ne part que vers Supabase Auth (HTTPS), qui n'en garde qu'une empreinte ; Hurbex ne le garde jamais. Les amis Discord demandent une connexion Discord | v1.1 |
| F-PL-07 | La session de connexion est gardée de façon sûre sur le PC (jeton chiffré par Windows, DPAPI), renouvelée toute seule ; « Se déconnecter » l'efface | v1.1 |
| F-PL-08 | Ce qui va en ligne : seulement le profil, la présence « Joue à » et ce que le joueur choisit de partager (badges, wishlist, temps de jeu). Le nom des jeux installés part en ligne seulement si le joueur rend sa bibliothèque publique (F-AM-18) ; le reste de la bibliothèque et les sessions restent sur le PC : pas de synchronisation, donc pas de conflit à gérer | v1.1 |
| F-PL-09 | Après la mise à jour qui apporte les comptes, un joueur qui utilisait déjà Hurbex se voit proposer d'en créer un (Discord ou e-mail), une seule fois, sur une deuxième page de la fenêtre des nouveautés. « Plus tard » la ferme pour de bon ; le compte reste dans Paramètres › Compte. Pas affichée à un joueur connecté, ni à la première installation (F-PL-01 le propose alors) | v1.1 |
| F-PL-10 | Photo de profil, toujours facultative (les initiales sans elle). Avec Discord, la photo Discord est prise toute seule, et suit Discord tant que le joueur n'en choisit ou n'en retire pas une ; sinon le joueur choisit une image de son PC (JPEG, PNG…), à l'accueil, sur le profil ou dans Paramètres › Compte, et la change ou la retire quand il veut. Elle marche sans compte (elle reste alors sur le PC). Elle est coupée en carré, réduite (256 px, 40 Ko au plus) et perd ses informations cachées (lieu, appareil) avant de quitter le PC. Seuls les amis et les membres des mêmes groupes la voient, pas les joueurs avec une demande en attente | v1.1 |

### 6.2 Bibliothèque (accueil)
| ID | Exigence | Version |
|---|---|---|
| F-BI-01 | Vue carrousel 3D en verre et vue grille, bascule avec V | v1 |
| F-BI-02 | Vue Étagère : les jeux rangés par la tranche, comme des boîtiers de jeu, le jeu choisi montre sa jaquette ; V passe du carrousel à la grille puis à l'étagère, et le choix est retenu. **Désactivée depuis le 2026-12-31** (`kShelfView` dans `Shelf.h`) : carrousel et grille seulement | désactivée |
| F-BI-03 | Tri : récents, plus joués, A → Z avec saut par lettre, « Ma disposition » | v1 |
| F-BI-04 | Filtres : Tous, Favoris, collections personnelles (création avec +), Masqués quand il y en a | v1 |
| F-BI-05 | Résumé du jeu choisi : nom, genres, boutique, description sur 3 lignes, heures, sessions, dernière fois, derniers FPS, « Où j'en étais » | v1 |
| F-BI-06 | Lancer : bouton Jouer, Entrée, double-clic | v1 |
| F-BI-07 | Menu clic droit (aussi touche Menu, Maj+F10) : Jouer ou Mettre à jour, fiche, propriétés, sauvegardes, dossier, raccourci bureau, favori, masquer, désinstaller | v1 |
| F-BI-08 | Masquer un jeu avec « Annuler » pendant 5 s | v1 |
| F-BI-14 | Un jeu masqué n'est nommé nulle part hors du filtre « Masqués » : ni dans les statistiques, ni dans le profil, ni sur la carte à partager, ni dans les notifications. Son temps compte toujours dans les totaux. Il reste masqué après avoir été désinstallé puis réinstallé | v1.1 |
| F-BI-09 | Cartes qui penchent vers le curseur avec un reflet ; cartes déplaçables, ordre mémorisé | v1 |
| F-BI-10 | Dé « Je sais pas à quoi jouer » (R) | v1 |
| F-BI-11 | Fond d'ambiance aux couleurs de la jaquette, avec l'image du jeu sélectionné derrière (bannière par défaut) | v1 |
| F-BI-12 | Barre de raccourcis : Jouer, clic droit, recherche, lien vers tous les raccourcis | v1 |
| F-BI-13 | Colonne des amis connectés | v1.1 |

### 6.3 Recherche
| ID | Exigence | Version |
|---|---|---|
| F-RE-01 | Une seule recherche, ouverte par / ou Ctrl K | v1 |
| F-RE-02 | Trouve jeux (nom et genre), actions et amis ; Entrée lance le premier résultat | v1 (amis en v1.1) |

### 6.4 Lancement et boutiques
| ID | Exigence | Version |
|---|---|---|
| F-LA-01 | Détection des jeux installés : Steam, Epic, GOG, Ubisoft Connect, EA app, Battle.net, Xbox, Riot Client, HoYoPlay, Rockstar Games Launcher, dossier local | v1 |
| F-LA-02 | Dossiers surveillés : un jeu installé apparaît, un jeu désinstallé disparaît, sans action | v1 |
| F-LA-03 | Lancement direct : l'exécutable quand le jeu démarre seul, sinon la commande officielle de la boutique, cachée en arrière-plan | v1 |
| F-LA-04 | Repli par jeu : « Ouvrir le launcher de la boutique » | v1 |
| F-LA-05 | Proposer de retirer les launchers du démarrage de Windows ; les lancer seulement quand un jeu l'exige | v1 |
| F-LA-06 | Fermer proprement le launcher après la partie, après la synchro cloud ; jamais pendant un jeu, jamais un launcher ouvert par le joueur | v1 |
| F-LA-07 | Badge « MISE À JOUR » pour les boutiques qui l'indiquent ; Jouer devient « Mettre à jour » et ouvre la boutique sur la bonne page | v1 |
| F-LA-08 | Page Plateformes : par boutique, jeux installés, dossier, inclure ou non, « Analyser à nouveau » | v1 |
| F-LA-09 | Liaison facultative des comptes (Steam seul d'abord, puis Battle.net, Epic) ou pseudo saisi à la main, pour le jeu en ligne | plus tard (v1.4) |

### 6.5 Session de jeu
| ID | Exigence | Version |
|---|---|---|
| F-SE-01 | Animation de lancement, complète puis raccourcie après 5 parties, toujours passable (Espace, Échap, clic) | v1 |
| F-SE-02 | Veille pendant le jeu (ou fermeture, au choix) : rendu coupé, mémoire rendue à Windows | v1 |
| F-SE-03 | Temps de jeu et sessions enregistrés automatiquement | v1 |
| F-SE-04 | Récap de fin : durée, série de la semaine, FPS, XP, badge gagné, sauvegarde copiée, launcher fermé et mémoire libérée, « Où en es-tu ? » | v1 |
| F-SE-05 | FPS mesurés sans injection (PresentMon) ; HUD par-dessus le jeu, position réglable, Maj+F1 | plus tard (v1.4) |
| F-SE-06 | Jeux lancés sans Hurbex : leur temps compte aussi, dès que leur fenêtre passe au premier plan (Windows prévient Hurbex : aucune injection, aucune surveillance en boucle) ; Hurbex ne se met pas en veille et ne ferme aucun launcher pour eux. Désactivable | v1.1 |

### 6.6 Fiche d'un jeu
| ID | Exigence | Version |
|---|---|---|
| F-FI-01 | Onglet Aperçu : description, captures, « Où j'en étais » modifiable, collections, emplacement et taille sur le disque | v1 |
| F-FI-02 | Onglet Sessions : dernières sessions avec durée et FPS, FPS moyen, 1 % bas, session moyenne et la plus longue | v1 |
| F-FI-03 | Onglet Propriétés : exécutable, rendu, résolution, arguments, mode de lancement, administrateur, optimisations plein écran, compatibilité, scripts avant et après, « avant de lancer » (Ne pas déranger, HUD), masquer, vérifier, désinstaller | v1 |
| F-FI-04 | Onglet Sauvegardes : copie après chaque session, copie manuelle, restauration confirmée avec copie de sécurité préalable, garder 5, 10 ou 20 copies | v1 |
| F-FI-05 | Modifier la fiche : nom affiché, jaquette, bannière parmi plusieurs propositions ou image importée, genres ; fond de l'accueil du jeu : sa bannière (par défaut), sa jaquette adoucie, une image à lui, ou aucun | v1 |
| F-FI-06 | « J'ai terminé ce jeu » : c'est le joueur qui le dit (Hurbex ne peut pas le savoir), la date est affichée et exportée, un second clic l'annule | v1.1 |

### 6.7 Statistiques, profil et badges
| ID | Exigence | Version |
|---|---|---|
| F-ST-01 | Statistiques sur une semaine, un mois ou un an : temps total (comparé à la période d'avant), sessions, calendrier d'activité, jour et heure préférés, séries, puis une carte par jeu avec sa part du temps et ses propres chiffres | v1 |
| F-ST-02 | Profil : niveau, titre, barre d'XP, explication des gains d'XP (+10/heure, +50/partie entre amis, +100 à +500/badge, +30/série de jours) | v1 |
| F-ST-03 | Badges débloqués et à débloquer avec progression, dont un badge secret | v1 |
| F-ST-04 | Vitrine de 3 jeux et activité récente | v1 |
| F-ST-05 | Pseudo, bio, statut, photo modifiables ; comptes de jeu liés affichés | v1.1 |
| F-ST-06 | Export des données du joueur : bibliothèque, temps de jeu, sessions, notes et collections, en JSON (tout) et CSV (sessions), enregistré où le joueur veut. Local, sans réseau | v1 |
| F-ST-07 | Image de partage : une image PNG du profil (nom, niveau, titre, temps de jeu, 3 jeux favoris avec leurs jaquettes, badges), enregistrée ou copiée. Faite sur le PC, sans réseau | v1 |
| F-ST-08 | Lien de partage : une page de joueur en ligne (`hurbex.games/profil`), désactivée au départ, ouverte à qui a le lien : son pseudo, et ses jeux et ses infos s'il les a rendus publics (F-AM-18), jamais sa photo. La désactiver ferme le lien pour toujours | v1.1 |

### 6.8 Amis (v1.1)
| ID | Exigence | Version |
|---|---|---|
| F-AM-01 | Hub : demandes d'ami, tous les amis dans un seul bloc (ceux qui jouent : une ligne large avec le jeu derrière, depuis quand, Rejoindre quand c'est possible ; les autres : une petite carte avec leur dernier jeu, ou seulement en ligne ou hors ligne ; une recherche à partir de 13 amis), parties prévues, activité des amis | v1.1 |
| F-AM-14 | Colonne d'amis de l'accueil : ceux qui jouent d'abord, avec la jaquette de leur jeu ; un clic ouvre l'ami, « + » en ajoute un | v1.1 |
| F-AM-02 | Ajouter un ami par pseudo ; accepter ou refuser une demande | v1.1 |
| F-AM-03 | Amis des boutiques, seulement par des voies officielles, après une connexion sur la page de la boutique, jamais un mot de passe. **Steam** : « Se connecter via Steam » puis l'API Web de Steam depuis la fonction serveur (la liste d'amis Steam doit être publique). **Epic** : seulement les amis qui ont aussi accepté Hurbex (règle d'Epic). GOG, Ubisoft, EA, Xbox, Battle.net, Riot : aucune voie officielle trouvée, pas proposé. « Ajouter » s'ils utilisent Hurbex, sinon « Inviter sur Hurbex ». Le formulaire de connexion nomme, dans son introduction, les boutiques qui marchent, et aucune autre | plus tard (v1.4) |
| F-AM-04 | Panneau d'ami, onglet Profil : pseudos de boutique, jeux installés en commun avec Inviter, prévoir une partie (rappel 15 min avant pour les deux) (Rejoindre en v1.3, temps comparé en v1.4) | v1.1 |
| F-AM-05 | Panneau d'ami, onglet Messages : chat et invitations (Lancer le jeu, Plus tard) ; le chat ne s'ouvre que sur demande. Une invitation peut porter sur n'importe quel jeu multijoueur du joueur, que son ami l'ait ou non : l'ami qui ne l'a pas est prévenu, et n'a pas de bouton « Rejoindre ». Seul le nom du jeu de cette invitation est envoyé, que la bibliothèque soit publique ou non. Quand l'ami dit oui, le joueur reçoit une notification, et Hurbex leur dit de se retrouver par la liste d'amis du jeu. « Plus tard » n'est pas un refus : l'ami peut encore rejoindre, et le joueur voit « plus tard ». Une invitation expire au bout de 4 heures | v1.1 |
| F-AM-19 | Rien de ce qui est écrit ne se perd : un message écrit sans connexion est gardé sur le PC, même si Hurbex est fermé, affiché en attente, et part une seule fois, dans l'ordre, quand la connexion revient. Un clic sur un de ses propres messages propose « Supprimer pour tous » : il disparaît chez l'ami ou dans tout le groupe. Pendant que le joueur relit d'anciens messages, rien ne bouge : « Nouveau message » apparaît, et le message compte comme lu seulement une fois à l'écran | v1.1 |
| F-AM-06 | Rejoindre un ami en jeu, autant que le jeu et sa boutique le permettent (section 6.8.1) | v1.3 |
| F-AM-07 | Chaque jeu sait comment il se joue : solo seulement, multijoueur (en ligne, local) et/ou coopération, d'après les catégories de la boutique Steam et les modes de jeu d'IGDB ; affiché sur la fiche du jeu | v1.1 (solo ou non) ; le détail et la fiche du jeu en v1.3 |
| F-AM-08 | Un jeu uniquement solo ne propose jamais Rejoindre ni Inviter : les amis voient seulement « Joue à X ». Un jeu dont personne ne dit rien peut quand même servir à inviter | v1.1 |
| F-AM-09 | Retirer un ami (il n'est pas prévenu) : bouton « … » de son panneau, avec une confirmation. Les parties prévues ensemble disparaissent ; les messages reviennent si l'amitié reprend | v1.1 |
| F-AM-10 | Bloquer un joueur : il ne peut plus me trouver, m'écrire ni m'inviter, et n'est pas prévenu. Depuis le panneau d'un ami, une demande d'ami ou les membres d'un groupe (où ses messages me sont alors cachés). La liste des joueurs bloqués, avec « Débloquer », est dans Paramètres > Compte | v1.1 |
| F-AM-11 | « Montrer à mes amis à quoi je joue » (Paramètres, activé par défaut, demandé à la première connexion) : désactivé, les amis me voient en ligne sans jeu, et aucun jeu n'est envoyé au serveur | v1.1 |
| F-AM-12 | Cacher un jeu à mes amis seulement (« Cacher à mes amis » du clic droit, ou Propriétés de la fiche) : je le garde dans ma bibliothèque ; quand j'y joue, les amis me voient en ligne sans jeu, et il n'est pas dans la bibliothèque que je leur montre. Son nom n'est jamais envoyé au serveur des amis (filtré sur le PC, pas seulement caché à l'écran) ; caché en pleine partie, il quitte aussitôt leur écran. Paramètres > Compte liste ces jeux et permet de les remontrer. « Masquer le jeu » (F-BI-14) le retire aussi des écrans du joueur | v1.1 |
| F-AM-13 | Groupes d'amis (20 personnes au plus), pour discuter ou pour jouer : chat commun, invitation de tout le groupe à un jeu multijoueur, parties prévues ; chaque membre peut partir ; on trouve ses amis en tapant une partie de leur nom. Deux joueurs dont l'un a bloqué l'autre ne sont jamais réunis dans un groupe par quelqu'un d'autre : Hurbex dit que ces joueurs ne peuvent pas être ensemble, sans dire pourquoi | v1.1 |
| F-AM-15 | L'activité des amis dit seulement ce que Hurbex peut savoir sans regarder dans les jeux : premier lancement avec Hurbex, temps joué, plus longue partie, nombre rond d'heures, badge, et « terminé » quand le joueur l'a dit. Le Profil montre au joueur les mêmes lignes | plus tard (v1.4) |
| F-AM-16 | Avec beaucoup d'amis (essayé avec 1 000) : la colonne de l'accueil en montre autant que la hauteur le permet, puis « +92 » ; la page Amis montre 6 amis en jeu et 24 amis, puis « Voir plus » | v1.1 |
| F-AM-17 | « Inviter un ami sur Hurbex » : le joueur copie son propre lien (`https://hurbex.games/invitation#<code>`) et l'envoie lui-même, où il veut ; Hurbex ne contacte personne. La page explique comment installer Hurbex et lui passe le code (`hurbex://invite/<code>`) ; le lien peut aussi être collé dans « Ajouter un ami ». Celui qui l'ouvre, une fois connecté, trouve le joueur dans ses demandes d'ami : s'il accepte, ils sont amis aussitôt et le joueur reçoit une notification ; avant cela, personne n'apprend rien. Le lien ne montre aucun nom sur le site, marche 30 jours après la dernière copie, et s'arrête quand le joueur le désactive ou met fin à une amitié | v1.1 |
| F-AM-18 | Voir la bibliothèque d'un ami : onglet « Bibliothèque » dans son panneau, les jeux en commun d'abord (un clic invite), puis ses autres jeux, avec une recherche. Dans Paramètres > Compte, le joueur choisit privé ou public pour deux choses séparées : « Ma bibliothèque » (le nom des jeux installés, jamais les jeux masqués) et « Mes infos » (niveau, temps de jeu total, nombre de badges, montrés dans l'onglet Profil). Public = ses amis Hurbex seulement, ni les membres d'un groupe ni les joueurs avec une demande en cours. Les deux sont privés au départ ; de retour en privé, ce qui avait été envoyé est effacé du serveur | v1.1 |

#### 6.8.1 Ce que veut dire « Rejoindre »

Rejoindre un ami, c'est arriver dans **la même partie** que lui. Hurbex ne peut pas le faire seul
pour tous les jeux : un jeu ne laisse rejoindre que par sa propre liste d'amis, l'overlay de sa
boutique ou ses serveurs. Hurbex propose donc le maximum possible, **seulement par des moyens
officiels** (jamais d'injection, jamais d'API non officielle), dans cet ordre :

| Niveau | Quand | Ce que fait « Rejoindre » |
|---|---|---|
| 1. Rejoindre la partie | Jeu Steam, l'ami est dans un salon ou sur un serveur rejoignable, son profil Steam est public (présence de la Steam Web API) | Ouvre le lien officiel de Steam (`steam://joinlobby/<jeu>/<salon>/<ami>` ou l'adresse du serveur) : le joueur arrive dans la partie de son ami |
| 2. Lancer pour rejoindre | Jeu multijoueur installé, aucune partie rejoignable visible (Battle.net, Riot, Epic, EA, Ubisoft, dossiers locaux, la plupart des jeux) | Lance le jeu et explique comment finir : « Rejoins-le depuis la liste d'amis du jeu ». L'ami est prévenu que le joueur arrive |
| 3. Obtenir le jeu | Le jeu n'est pas installé | Pas de Rejoindre : « Ouvrir dans la boutique » (la page de la boutique), jamais de téléchargement par Hurbex |
| — | Jeu uniquement solo | Ni Rejoindre ni Inviter : seulement l'activité de l'ami |

Le bouton dit ce qui va vraiment se passer (« Rejoindre la partie », « Lancer pour rejoindre ») :
jamais une promesse que le jeu ne peut pas tenir.


### 6.9 Notifications et barre des tâches
| ID | Exigence | Version |
|---|---|---|
| F-NO-01 | Panneau de notifications filtrable (Tout, Invitations, Amis, Système), « Tout marquer comme lu », actions directes | v1 (sociales en v1.1) |
| F-NO-02 | La croix réduit Hurbex dans la barre des tâches (réglable : Réduire ou Quitter), avec une notification la première fois | v1.1 |
| F-NO-03 | Icône : clic pour ouvrir ; clic droit pour profil, 3 derniers jeux, « launchers ouverts pour rien » si besoin, Amis, Notifications, Hors ligne, Paramètres, Quitter | v1.1 |
| F-NO-04 | Notifications Windows quand Hurbex est réduit : demandes d'ami, messages, invitations, parties prévues (15 min avant), promos. Elles montrent qui, jamais le texte d'un message ; aucune pendant une partie ; désactivables | v1.1 |
| F-NO-05 | Une seule instance (relancé, Hurbex remet devant la fenêtre ouverte) ; liens hurbex:// pour ouvrir une invitation (v1.1) et pour lancer un jeu ; raccourcis bureau | v1 |
| F-NO-06 | Statut Discord « Joue à X · via Hurbex », désactivable | plus tard (v1.4) |

### 6.10 Wishlist (v1.2)
| ID | Exigence | Version |
|---|---|---|
| F-WI-01 | Ajouter un jeu par son seul nom | v1.2 |
| F-WI-02 | Meilleure offre légale trouvée automatiquement : prix, boutique, plus bas historique, « Voir l'offre » ; GG.deals cité avec un lien | v1.2 |
| F-WI-03 | Alertes de sortie et de promo, par jeu | v1.2 |
| F-WI-04 | Wishlist visible par les amis (réglable), « Aya le veut aussi » | v1.2 |

### 6.11 Paramètres et modes
| ID | Exigence | Version |
|---|---|---|
| F-PA-01 | Bibliothèque : vue, boutiques, dossiers, copie des sauvegardes, jeux masqués, analyse au démarrage, infos en ligne | v1 |
| F-PA-02 | Apparence : taille de l'interface (Auto, Normale, Grande, Très grande) ; un seul réglage d'animations (Complètes, Réduites, Aucune), choisi seul sur PC modeste ; fond d'ambiance et sa force ; image du jeu sélectionné en fond de l'accueil (oui/non) ; sons d'interface | v1 |
| F-PA-03 | Jeu : quand un jeu se lance (En veille ou Fermer), HUD par défaut et sa position, récap, launchers seulement si besoin, les fermer après la partie, bouton fermer, démarrer hors ligne, lancer avec Windows | v1 |
| F-PA-04 | Amis et confidentialité : qui peut m'inviter, montrer à quoi je joue, partager mes badges, statut Discord, wishlist visible | v1 (social en v1.1, wishlist en v1.2) |
| F-PA-05 | Raccourcis clavier listés | v1 |
| F-PA-06 | Mode hors ligne : pastille EN LIGNE / HORS LIGNE, bandeau explicatif, tout le local reste utilisable | v1 |
| F-PA-07 | Langue : anglais et français | v1 |

### 6.12 Cas difficiles et petits plaisirs
| ID | Exigence | Version |
|---|---|---|
| F-CD-01 | Exécutable introuvable : chercher automatiquement, choisir le fichier, retirer le jeu (avec Annuler) | v1 |
| F-CD-02 | Jeu sans infos : jaquette générée, choix ou import d'une image | v1 |
| F-CD-03 | Bibliothèque vide : choisir un autre dossier, ajouter un jeu à la main | v1 |
| F-CD-04 | Jeu fermé aussitôt : relancer en DirectX 11, en administrateur, voir les propriétés. Un jeu dont l'exécutable exige les droits administrateur est lancé en administrateur (confirmation Windows) | v1 |
| F-CD-05 | Easter eggs : code Konami (mode arcade), logo cliqué 5 fois | v1 |

Rejoindre (F-AM-06 à 08, section 6.8.1) arrive en v1.3. Les exigences des émulateurs (F-EM-01 à 09)
des sauvegardes cloud (F-SC-01 à 05) et de l'application mobile (F-MO-01 à 07), ainsi que celles des v1.5, v1.6 et v2.0, sont dans
[roadmap.fr.md](roadmap.fr.md).

### 6.13 Rapports et aide
| ID | Exigence | Version |
|---|---|---|
| F-RA-01 | Journal technique local (`%LOCALAPPDATA%\Hurbex\hurbex.log`, deux fichiers de 256 Ko au plus, sans nom de jeu, d'ami, de chemin ni d'e-mail), ouvert depuis Paramètres > Bibliothèque | v1.1 |
| F-RA-02 | « Signaler un problème » (Paramètres et menu de la barre des tâches) : ouvre une issue GitHub pré-remplie (version, Windows, GPU, fin du journal) que le joueur relit avant d'envoyer | v1.1 |
| F-RA-03 | Rapport de plantage (minidump + journal) préparé au démarrage suivant, envoyé **seulement si le joueur accepte** (NF-VP-02) | plus tard (v1.4) |
| F-RA-04 | Guide du joueur : premiers pas, FAQ (jeu non trouvé, launcher resté ouvert, antivirus), sur le site et dans le dépôt | plus tard (v1.4) |

## 7. Exigences non fonctionnelles

Une version qui dépasse un budget de performance ne sort pas.

| ID | Domaine | Exigence |
|---|---|---|
| NF-PE-01 | Performance | Mémoire ≤ 90 Mo visés fenêtre ouverte au repos (marge acceptée jusqu'à 140 Mo) ; ≤ 25 Mo réduit ou en veille |
| NF-PE-02 | Performance | 0 % CPU et aucune image dessinée quand rien ne bouge ; 60 images/s pendant les animations |
| NF-PE-03 | Performance | Première image < 1 s sur SSD, < 2,5 s sur disque dur ; installateur < 25 Mo |
| NF-PE-04 | Performance | Mode PC modeste automatique : flou en temps réel et inclinaison des cartes coupés |
| NF-CO-01 | Compatibilité | Windows 10 et 11, 64 bits ; 2 cœurs, 4 Go de RAM, GPU Direct3D 11 (niveau 10_0) |
| NF-CO-02 | Compatibilité | Installation par utilisateur, sans droits administrateur |
| NF-AC-01 | Accessibilité | Tout est utilisable au clavier, et à la manette dès la 1.0.1 ; vrais boutons et liens, libellés pour les lecteurs d'écran |
| NF-AC-02 | Accessibilité | Respect du réglage Windows « réduire les animations » ; contraste du texte d'au moins 4,5:1 |
| NF-IN-01 | Langues | Aucun texte en dur ; anglais et français complets |
| NF-SE-01 | Sécurité | Aucune clé secrète dans l'appli ni dans le dépôt public ; appels aux API par une fonction serveur |
| NF-SE-02 | Sécurité | Aucun mot de passe de boutique saisi dans Hurbex ; connexions sur les pages officielles |
| NF-SE-03 | Sécurité | Aucune injection dans un jeu ; aucun contournement d'anti-triche, de connexion ou de protection |
| NF-SE-04 | Sécurité | Anti-abus : le serveur compte ce que chaque joueur envoie et refuse au-delà d'une limite, loin au-dessus d'un usage normal (30 messages par minute, 500 par heure ; 10 demandes d'ami par minute, 100 par jour ; 10 invitations par minute ; 10 groupes par heure…). Un message écrit trop vite n'est pas perdu : il attend et part tout seul |
| NF-VP-01 | Vie privée | RGPD : politique de confidentialité, suppression du compte depuis Paramètres > Compte (une confirmation, effet immédiat), hébergement dans l'UE, données minimales |
| NF-VP-02 | Vie privée | Rapports de plantage envoyés seulement après accord du joueur |
| NF-FI-01 | Fiabilité | Aucune sauvegarde de jeu écrasée sans copie de sécurité ; une copie abîmée n'est jamais restaurée ; base locale en mode WAL, avec une copie de secours chaque jour et avant chaque changement de ses tables |
| NF-FI-02 | Fiabilité | Hors ligne, tout le local reste utilisable ; le social revient tout seul |
| NF-MA-01 | Maintenabilité | Code open source MIT ; tests automatiques, CI, avertissements traités comme des erreurs |
| NF-LE-01 | Légal | Licences des bibliothèques, polices (OFL) et sons listées ; conditions des API respectées (GG.deals cité avec un lien) |

## 8. Recette (v1)

La v1 est acceptée quand tous ces scénarios passent sur 3 PC modestes, de bout en bout, sans aide :

- Installer Hurbex sans droits administrateur ; première analyse : tous les jeux installés des boutiques présentes apparaissent avec une jaquette
- Installer puis désinstaller un jeu depuis sa boutique : il apparaît puis disparaît seul, son temps de jeu est gardé
- Lancer un jeu Steam, Epic, Battle.net et Riot par double-clic : aucune fenêtre de launcher ne s'affiche (hors mise à jour)
- Jouer 30 minutes : Hurbex reste à 25 Mo ou moins, le récap affiche la bonne durée, les FPS, la sauvegarde copiée et la mémoire libérée
- Restaurer une ancienne sauvegarde : le jeu la charge, et la sauvegarde précédente existe toujours en copie
- Un jeu Steam qui demande une mise à jour affiche le badge, et « Mettre à jour » ouvre Steam au bon endroit
- Retrouver un jeu parmi 100 avec / ou Ctrl K et le lancer en moins de 3 secondes
- Masquer un jeu, annuler, le masquer à nouveau, le retrouver dans « Masqués »
- Fermer la fenêtre : Hurbex passe dans la barre des tâches ; relancer un jeu récent depuis son menu
- Couper Internet : tout le local marche, le bandeau hors ligne s'affiche ; au retour, tout se rétablit
- Fenêtre ouverte immobile : 0 % CPU et ≤ 90 Mo pendant 10 minutes ; carrousel à 60 images/s
- Passer l'interface en anglais : aucun texte français restant (et l'inverse)
- Activer « réduire les animations » dans Windows : Hurbex le respecte
- Tout faire au clavier, de l'accueil au lancement d'un jeu

**La v1.1 ajoute :** se connecter avec Discord, créer un compte et se connecter avec un e-mail et un mot de passe (et le réinitialiser), ajouter un ami, retirer et bloquer un joueur, le
voir jouer, lancer le même jeu depuis son invitation, prévoir une partie et recevoir le rappel, supprimer son
compte.

**La v1.2 ajoute :** ajouter un jeu à la wishlist, voir sa meilleure offre légale, recevoir une alerte de promo.

## 9. Glossaire

| Terme | Sens |
|---|---|
| Launcher / boutique | Programme d'une boutique (Steam, Epic…) qui installe et lance ses jeux |
| Lancement direct | Lancer un jeu sans afficher son launcher |
| Veille | État d'Hurbex pendant un jeu : fenêtre cachée, rendu coupé, mémoire rendue |
| Récap | Écran de fin de partie avec durée, FPS, XP, badges |
| HUD | Petit affichage des FPS par-dessus le jeu |
| 1 % bas | FPS des 1 % d'images les plus lentes ; révèle les saccades |
| Budget | Limite de mémoire, de CPU ou de temps à ne pas dépasser |
| PC de référence | Le PC modeste sur lequel les budgets sont mesurés (Intel UHD Graphics 600, 60 Hz) |
| Fonction serveur | Petit programme en ligne qui garde les clés d'API secrètes (Supabase Edge Function) |
