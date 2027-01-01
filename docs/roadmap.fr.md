[English](roadmap.md) · **Français**

# Feuille de route

Ce qui arrive et quand. Les exigences de la v1, de la v1.1 et de la v1.2 sont dans
[product.fr.md](product.fr.md) ; celles des versions suivantes sont ici. Les raisons de l'ordre
choisi sont dans [decisions.fr.md](decisions.fr.md). Ce qui a changé dans chaque version publiée :
[CHANGELOG.fr.md](../CHANGELOG.fr.md).

**Vision** : Hurbex est l'endroit unique où un joueur PC organise sa bibliothèque, retrouve ses
amis, gère ses launchers et obtient ses jeux depuis des sources alimentées par la communauté.

**Règles de cette feuille de route**

- Les dates sont des objectifs, pas des promesses : une version sort quand sa checklist est
  verte, jamais en sacrifiant les tests ou les budgets (mémoire, CPU, 60 images/s, premier écran
  en moins d'1 s).
- Un palier par mois environ ; chaque mois est découpé en étapes visibles (une étape = une
  session de travail = un commit).
- Chaque version garde tout ce qui marche déjà ; le module social reste optionnel
  (`HURBEX_WITH_SOCIAL`) : sans lui, Hurbex marche hors ligne.
- Chaque exigence a un identifiant (`F-XX-nn`), cité dans le code et les tests.

## Vue d'ensemble

| Objectif | Version | Thème | Priorité |
|---|---|---|---|
| 5 décembre 2026 | **v1.0** | Bêta publique : la bibliothèque | Critique |
| Décembre 2026 | **v1.0.x** | Suivi de la bêta, rapports d'erreurs | Critique |
| Fin janvier 2027 | **v1.1** | En ligne : comptes et amis | Haute |
| Février 2027 | **v1.2** | Wishlist, avec la meilleure offre légale | Haute |
| Mars 2027 | **v1.3** | Rejoindre un ami en jeu, émulateurs | Haute |
| Avril 2027 | **v1.4** | Consolidation (retours de la bêta) | Haute |
| Mai 2027 | **v1.5** | Gestionnaire de launchers | Moyenne |
| Juin → août 2027 | **v1.6** | Moteur d'acquisition (sources, téléchargement, installation) | Haute |
| Septembre → novembre 2027 | **v2.0** | Hurbex sur Linux et macOS | Haute |
| Décembre 2027 → | **v2.x** | Écosystème communautaire, application mobile | Progressive |

**Préparé dès maintenant** : aucun code Windows hors de `src/adapters/windows`, des autres
adaptateurs et des plateformes ; `src/core`, `src/services` et `src/ui/logic` n'incluent aucun
en-tête Windows. Chaque nouvelle fonction Windows passe par un port de `core`. Ainsi la v2.0
remplacera des adaptateurs au lieu de réécrire Hurbex.

---

## v1.0 — Bêta publique (5 décembre 2026)

Terminée dans le code (version 1.0.0, CI verte, installateur signé) ; restent le tag `v1.0.0` et
le site, le même jour.

La bibliothèque des jeux installés de 10 boutiques et des dossiers locaux, lancement direct,
launchers fermés automatiquement, badge de mise à jour, fiche et propriétés, sessions et récap,
copies des sauvegardes, recherche, collections, statistiques, profil local avec badges et image de
partage, export des données, notifications, paramètres (dont la taille de l'interface), anglais et
français, descriptions des jeux
traduites automatiquement entre l'anglais et le français (MyMemory, gardées pour tous et sur le
PC), sons, installateur Windows, mises à jour d'Hurbex.

**Critère de sortie** : un joueur installe Hurbex, ses jeux apparaissent et se lancent sans aide
technique — les scénarios de recette de [product.fr.md](product.fr.md#8-recette-v1), sur 3 PC
modestes.

## v1.0.x — Suivi de la bêta (décembre 2026)

De petites versions correctives (1.0.1, 1.0.2…), livrées par la mise à jour intégrée. Les
exigences F-RA-01 à 04 sont dans [product.fr.md](product.fr.md#613-rapports-et-aide). Le journal
local est fait ; « Signaler un problème » arrive en v1.1, le rapport de plantage (envoyé seulement
avec l'accord du joueur) et le guide du joueur en v1.4.

Chaque semaine, les retours de la bêta sont triés : bloquant → 1.0.x, le reste → v1.4. Tests
ciblés : chemins avec accents, espaces, caractères non latins, disques réseau.

- **1.0.1 — Manettes** (avancées depuis les fonctions futures, à la demande des joueurs) : toutes
  les manettes que SDL3 connaît (Xbox, PlayStation, Nintendo, la plupart des autres), plusieurs à
  la fois, sans DS4Windows ; navigation sur tous les écrans, le bouton PS / Guide ramène Hurbex
  au premier plan, raccourcis manette, les manettes et leur batterie dans l'en-tête. Hurbex ne lit
  les manettes que quand il est devant ou en attente ; il s'arrête pendant une partie.
  Aussi dans la 1.0.1 (sortie le 2026-12-15) : l'image du jeu sélectionné derrière l'accueil
  (choisie par jeu : bannière, jaquette, image à soi ou aucune), le panneau d'infos de l'accueil
  qui se masque, les jaquettes sans le nom du jeu, l'accueil revenu à 60 images/s sur le PC de
  référence ; la musique du menu est mise de côté.
- **1.0.2 — Correction** (sortie le 2026-12-15) : plus de cadres blancs autour des blocs de
  l'accueil après avoir utilisé une manette.
- **1.0.3 — Sauvegardes et nouveautés** (sortie le 2026-12-25) : les sauvegardes d'un jeu sont
  vraiment copiées après chaque session, et le récap le dit. Après une mise à jour, le premier
  démarrage montre une fois son numéro et ce qu'elle change (le journal des
  changements est livré avec l'application : ça marche aussi hors ligne). Une mise à jour repoussée
  avec « Plus tard » reste dans Paramètres › À propos, avec un bouton Installer.
- **1.0.4 — Corrections** (2027-01-01) : le chemin d'un jeu local ne part plus en ligne ; favoris,
  jeux masqués et ordre reviennent avec le jeu ; une partie coupée par un arrêt du PC est comptée ;
  double-clic, Échap et « Supprimer toutes mes données » depuis la démo corrigés ; l'échelle
  d'affichage de Windows est suivie.
- **Pont manette pour les jeux** (optionnel, dans une version ultérieure, à décider) : une manette PlayStation ou autre vue par les
  jeux comme une manette Xbox, sans DS4Windows, grâce à un pilote de manette virtuelle (ViGEmBus
  ou son successeur ; droits administrateur une fois, seulement si le joueur l'active). Jamais
  dans un jeu, jamais en contournant un anti-triche.
- Plus tard : un assistant pour les manettes que SDL3 ne connaît pas, un SDL3 plus léger.

**Critère de sortie** : aucun bug bloquant ouvert, budgets vérifiés sur 3 PC modestes.

---

## v1.1 — En ligne : comptes et amis (fin janvier 2027)

Connexion avec Discord ou avec un e-mail et un mot de passe, profil en ligne avec une photo
facultative, amis, retirer ou bloquer un joueur, présence « Joue à », chat, invitations, parties
prévues, bibliothèque d'un ami quand il la rend publique (F-AM-18), vue Étagère (désactivée pour l'instant), lien de
profil public, suppression du compte. Tout le local continue de marcher si le serveur est coupé.
Une politique de confidentialité est publiée avant.

Seuls le profil, la présence et ce que le joueur choisit de partager vont en ligne : la
bibliothèque et les sessions restent sur le PC, sans synchronisation (F-PL-08). Exigences :
[product.fr.md](product.fr.md) (sections 6.1, 6.8).

**Jouer en privé** : le joueur peut ne plus montrer à quoi il joue, pour tous ses jeux ou pour un
seul (F-AM-11, F-AM-12). Un jeu masqué est filtré sur le PC avant tout envoi : le serveur ne le
connaît jamais, les amis voient seulement « en ligne ».

**Fait, sur le PC seulement (rien n'est encore en ligne)** : connexion par e-mail et avec Discord,
profil et photo, demandes d'ami, lien d'invitation, retirer et bloquer, présence avec les jeux
masqués aux amis, page Amis et colonne de l'accueil, chat, groupes, invitations, parties prévues, page
de joueur publique, suppression du compte ; côté serveur (`server/`), la connexion en direct, la
présence, les messages et les groupes.

**Reste à faire, dans cet ordre (une étape à la fois)** :

1. **Messages et invitations sûrs** : supprimer son propre message ; un message écrit hors ligne n'est
   jamais perdu, un nouveau message est toujours signalé ; « Plus tard » n'est plus un refus, une
   invitation expire ; un joueur ne se retrouve pas dans un groupe avec quelqu'un qu'il a bloqué ;
   une taille maximale pour tout ce qu'un compte peut écrire.
2. **Serveur : amis et profils**, et moins de questions au serveur quand la connexion en direct marche.
3. **Suivi des parties fiable** : la mise en veille du PC ne compte plus comme du jeu, un jeu démarré
   par un petit programme est bien suivi, un jeu installé apparaît sans relancer Hurbex, une erreur de
   la base ne ferme plus Hurbex, une mise à jour n'arrive jamais pendant une partie.
4. **Fenêtre et accueil** : la croix réduit Hurbex près de l'horloge (F-NO-02, F-NO-03), l'accueil
   propose d'abord de reprendre le dernier jeu, aucun bloc vide ou trompeur (activité des amis, temps
   comparé, « Rejoindre »).
5. **Textes et aide** : « Signaler un problème » (F-RA-02), une politique de confidentialité exacte,
   un site qui ne promet que ce qui existe.
6. **Mise en ligne** du serveur et de la base, puis recette avec deux vrais comptes.
7. **Sortie de la 1.1**.

**Connexion en direct (avant la sortie de la 1.1)** : les essais entre joueurs utilisent un petit
serveur sur le PC du développeur, et Hurbex lui demande des nouvelles toutes les quelques secondes.
Le vrai serveur garde à la place un WebSocket ouvert : messages, présence et invitations arrivent
tout de suite, avec moins de trafic. Demander toutes les quelques secondes reste le secours quand la
connexion tombe. Le budget au repos tient (0 % de processeur, aucune image dessinée), et les règles
de sécurité des tables valent aussi pour ce que la connexion envoie.

**Critère de sortie** : deux joueurs créent un compte, s'ajoutent, se voient jouer, s'invitent et
consultent ce que l'autre partage ; tout le local marche serveur coupé.

---

## v1.2 — Wishlist (février 2027)

Les jeux dont le joueur a envie, avec la meilleure offre légale ; repoussée de la v1.1 pour que les
comptes et les amis sortent d'abord. Exigences : [product.fr.md](product.fr.md) (section 6.10,
F-WI-01 à 04).

**Étapes (une par session)** : 1. l'écran Wishlist et l'ajout d'un jeu par son nom · 2. la meilleure
offre légale (GG.deals, cité avec un lien) · 3. alertes de sortie et de promo, par jeu · 4. la wishlist
montrée aux amis, si le joueur le veut · 5. recette.

**Critère de sortie** : ajouter un jeu par son nom, voir sa meilleure offre légale et l'ouvrir,
recevoir une alerte quand il est en promo ; un ami ne voit la wishlist que si elle est partagée.

---

## v1.3 — Rejoindre un ami, émulateurs (mars 2027)

### Rejoindre un ami en jeu

Savoir en détail comment chaque jeu se joue (en ligne, en local, en coopération ; solo ou non est
arrivé en v1.1), et « Rejoindre » au niveau que chaque jeu et chaque boutique permettent : rejoindre la partie elle-même par les liens
officiels de Steam quand elle est rejoignable, sinon lancer le jeu et finir depuis sa propre liste
d'amis ; rien pour les jeux solo. Détails : [product.fr.md](product.fr.md#681-ce-que-veut-dire--rejoindre-)
(F-AM-06 à 08).

### Émulateurs

Les jeux joués par émulateur (Dolphin, RetroArch, PCSX2, DuckStation, PPSSPP…) apparaissent dans
la bibliothèque comme les autres.

| ID | Exigence |
|---|---|
| F-EM-01 | Les jeux émulés apparaissent dans la bibliothèque comme les autres (jaquette, fiche, temps de jeu, collections) |
| F-EM-02 | Le joueur choisit l'exécutable de chaque émulateur et ses dossiers de jeux par console |
| F-EM-03 | Jeux détectés par extension de fichier (.iso, .chd, .rvz, .nds, .gba, .m3u pour les jeux à plusieurs disques…), dossiers surveillés |
| F-EM-04 | Jouer lance l'émulateur avec le jeu en une seule action (par exemple `Dolphin.exe -b -e "{rom}"`, `retroarch.exe -L <cœur>.dll "{rom}"`), en plein écran si demandé ; le temps de jeu suit le processus de l'émulateur |
| F-EM-05 | Chaque émulateur est un profil de données (`assets/emulators/<nom>.json` : exécutable, modèle de commande, consoles, extensions, dossiers de sauvegarde) : ajouter un émulateur = ajouter un profil, sans nouveau code |
| F-EM-06 | Par jeu : un autre émulateur ou un autre cœur RetroArch, des arguments en plus |
| F-EM-07 | Étiquette de console sur la jaquette (« GameCube · Dolphin ») et infos du jeu pour la bonne console |
| F-EM-08 | Sauvegardes de l'émulateur (cartes mémoire, sauvegardes d'état) copiées comme celles des autres jeux |
| F-EM-09 | Hurbex ne fournit, ne télécharge, ne cherche et ne pointe vers aucune ROM, BIOS ou firmware — toujours |

Dans le code : une nouvelle plateforme, `src/platforms/emulators` (un `IPlatform`).

**Personnalisation** si le temps le permet (sinon v1.4) : thèmes choisis par le joueur, un profil
plus personnel.

**Critère de sortie** : rejoindre un ami sur un jeu Steam rejoignable ; lancer un jeu GameCube et
un jeu PS1 depuis la bibliothèque, avec le temps de jeu et la sauvegarde copiée.

---

## v1.4 — Consolidation (avril 2027)

Volontairement souple : **les priorités viennent des retours de la bêta et des v1.1
à v1.3**. On n'invente rien pour remplir le numéro. Pistes, triées en début de mois :

- **Bibliothèque** : filtres avancés (boutique, genre, mode de jeu, jamais joué), tri par date
  d'ajout et par genre, collections intelligentes (par règles), affichage personnalisable,
  meilleure correction des métadonnées.
- **Jeux trouvés hors des boutiques, tout seuls** (à approfondir d'abord) : Hurbex propose les jeux
  qu'il trouve sur le PC en dehors des boutiques, grâce aux traces laissées par les jeux eux-mêmes,
  lues sur le PC (UnityPlayer.dll et un dossier `*_Data`, `Engine\Binaries` d'Unreal, un `.pck`
  de Godot, `.itch.toml` d'itch.io, `goggame-*.info` de GOG), seulement aux endroits habituels
  (`C:\Games`, le premier niveau de chaque disque). Le joueur confirme chaque proposition. Jamais
  d'analyse du disque entier (budgets disque et processeur), jamais les noms des dossiers du PC
  envoyés en ligne (vie privée) : SteamGridDB ne fournit que les images ensuite.
- **Amis Steam et Epic** (F-AM-03, repoussés de la v1.1) : connexion sur la page de la boutique, puis
  recherche des amis qui utilisent déjà Hurbex ; les autres reçoivent le lien d'invitation, envoyé par
  le joueur. Steam d'abord (sa liste d'amis doit être publique), puis Epic (seulement les amis qui ont
  aussi accepté Hurbex).
- **Repoussé des versions d'avant** : FPS et affichage par-dessus le jeu (F-SE-05), statut Discord
  (F-NO-06), rapport de plantage et guide du joueur (F-RA-03, F-RA-04), comptes de boutique liés,
  Steam seul d'abord (F-LA-09), activité des amis et temps comparé (F-AM-15, F-AM-04).
- **Social** : statuts personnalisés, historique d'activité partagé selon les permissions,
  profils enrichis.
- **Connexion par e-mail renforcée** : double authentification, vérification des mots de passe
  ayant fuité.
- **Langues** : nouveaux fichiers `ui/i18n/<langue>.json`, ouverts aux contributions.
- **Expérience** : performances, transitions, navigation, corrections remontées.

**Critère de sortie** : retours de la bêta traités, aucune régression, budgets vérifiés,
nouveautés documentées.

---

## v1.5 — Gestionnaire de launchers (mai 2027)

Hurbex détecte déjà les jeux et gère déjà le démarrage et la fermeture des launchers. La v1.5
ajoute une **couche de gestion des launchers eux-mêmes**, dans **Paramètres › Launchers** (elle
prolonge la page Plateformes, F-LA-08).

| ID | Exigence |
|---|---|
| F-LM-01 | Launchers détectés : Steam, Epic, GOG Galaxy, Ubisoft Connect, EA app, Battle.net, Xbox, Riot, HoYoPlay, Rockstar ; état (installé, ouvert, au démarrage de Windows), version, dossier |
| F-LM-02 | Corriger le chemin d'un launcher installé ailleurs (Hurbex regarde ailleurs, il ne déplace rien) |
| F-LM-03 | Préférences par launcher : jamais au démarrage, fermer après le jeu ou le laisser ouvert, mode de lancement (exécutable direct ou commande officielle) |
| F-LM-04 | Paramètres de lancement du launcher (arguments officiels documentés, par exemple `-silent` pour Steam) |
| F-LM-05 | Mise à jour d'un launcher : Hurbex la signale quand le fournisseur le permet et la **délègue** à son mécanisme officiel ; il ne remplace jamais les fichiers d'un launcher |
| F-LM-06 | Mise à jour des jeux : distincte de celle du launcher, toujours faite par le launcher (badge « Mettre à jour », déjà en v1) |
| F-LM-07 | Mémoire utilisée par chaque launcher ouvert, et « Fermer » en un clic (jamais pendant un jeu) |

Dans le code : un service `src/services/launchers`, appuyé sur les `IPlatform` existants (chaque
plateforme sait déjà où est son launcher).

**Critère de sortie** : les launchers principaux sont détectés et gérés sans remplacer leurs
fonctions propriétaires ; les mises à jour sont déléguées aux fournisseurs.

---

## v1.6 — Moteur d'acquisition (juin → août 2027)

Hurbex ne se contente plus de référencer les jeux installés : il permet de les **obtenir et de
les installer** à partir de sources alimentées par la communauté, sur le modèle d'Hydra, en plus
simple et plus automatique. Hurbex n'héberge aucun fichier de jeu.

### Le principe

1. **Un jeu est listé de base** dans le Catalogue d'Hurbex (nom, jaquette, description, éditeur,
   éditions — d'après IGDB, comme la bibliothèque).
2. **Un lien de téléchargement direct peut y être ajouté** ; tout le monde peut ensuite
   télécharger le jeu depuis ce lien.
3. Les liens viennent de **sources** :
   - **sources de base**, ajoutées en amont par le projet ; une API (fonction serveur Supabase)
     les récupère régulièrement et les fusionne dans le Catalogue ;
   - **sources communautaires**, ajoutées par les joueurs (URL d'un manifeste JSON, format
     inspiré d'Hydra), ou un lien ajouté directement sur la fiche d'un jeu.
4. Le joueur choisit une source, confirme, et Hurbex fait le reste : téléchargement,
   vérification, extraction, analyse, installation, ajout à la bibliothèque.

### A. Catalogue

| ID | Exigence |
|---|---|
| F-CA-01 | Écran **Catalogue** : chercher un jeu non installé, voir sa fiche (infos, captures, éditions) |
| F-CA-02 | Sur la fiche : les liens disponibles, avec la source, la taille, la version, l'édition, la date, l'état |
| F-CA-03 | « Obtenir » quand au moins un lien existe ; sinon « Ajouter à ma wishlist » |
| F-CA-04 | Ajouter un lien direct sur la fiche d'un jeu (compte nécessaire) |

### B. Sources

| ID | Exigence |
|---|---|
| F-SO-01 | Sources de base intégrées, récupérées par l'API du projet (fonction serveur) |
| F-SO-02 | Ajouter une source par URL ou en important un manifeste JSON |
| F-SO-03 | Actualiser, désactiver, supprimer une source ; voir sa provenance, son historique, son état (disponible ou non) |
| F-SO-04 | Signaler une source ou un lien (cassé, faux, dangereux) |
| F-SO-05 | Format du manifeste versionné et validé strictement (schéma JSON) ; un manifeste invalide est refusé en entier |
| F-SO-06 | Retirer une source ne supprime jamais un jeu déjà installé |

### C. Reconnaissance des jeux

| ID | Exigence |
|---|---|
| F-MA-01 | Reconnaître un même jeu sous plusieurs noms (« The Witcher 3 », « The Witcher 3: Wild Hunt », « Witcher 3 Complete Edition ») d'après l'identifiant IGDB, le nom normalisé, l'éditeur, la plateforme |
| F-MA-02 | Distinguer les éditions et les versions d'un même jeu |
| F-MA-03 | Correspondance incertaine : proposée au joueur, qui valide ou corrige |

### D. Téléchargements

| ID | Exigence |
|---|---|
| F-DL-01 | HTTP/HTTPS direct (WinHTTP, déjà utilisé ; reprise par plages d'octets) |
| F-DL-02 | BitTorrent (liens magnet et fichiers .torrent) |
| F-DL-03 | Pause, reprise, file d'attente, limite de vitesse, nouvel essai automatique après une coupure |
| F-DL-04 | Tâches gardées dans SQLite : elles reprennent après un redémarrage ou un plantage |
| F-DL-05 | Pendant un jeu : téléchargements en pause ou ralentis (réglable), pour ne pas gêner le jeu |

### E. Archives

| ID | Exigence |
|---|---|
| F-AR-01 | Formats : ZIP, 7Z, TAR, GZ, archives en plusieurs parties |
| F-AR-02 | Détection du format, vérification de l'intégrité (empreinte SHA-256 quand la source la donne) |
| F-AR-03 | Espace disque vérifié avant ; fichiers temporaires nettoyés après |
| F-AR-04 | Extraction sûre : aucun fichier écrit hors du dossier cible (chemins `..`, absolus et liens refusés) |

### F. Analyse et installation

| ID | Exigence |
|---|---|
| F-IN-01 | Analyse du dossier : exécutables, installateur officiel éventuel, dépendances (DirectX, VC++), exécutables secondaires |
| F-IN-02 | Exécutable principal proposé ; le joueur peut corriger (comme F-PL-03) |
| F-IN-03 | Jeu avec installateur : lancé seulement après la confirmation du joueur, jamais en silence |
| F-IN-04 | Dossier final choisi par le joueur (par défaut `Jeux Hurbex`) ; jeu ajouté à la bibliothèque avec ses métadonnées, prêt à lancer |
| F-IN-05 | Désinstaller un jeu obtenu par Hurbex, avec une copie de sécurité de ses sauvegardes d'abord |

### Le parcours complet

```
Catalogue → choix d'une source → confirmation (source, destination, taille)
  → téléchargement (HTTP / BitTorrent) → vérification et extraction
  → analyse et installation → bibliothèque (prêt à jouer)
```

### Découpage en trois mois

| Mois | Étapes | Livré |
|---|---|---|
| Juin 2027 | Téléchargements (HTTP puis BitTorrent), persistance, écran Téléchargements | interne |
| Juillet 2027 | Format du manifeste, sources de base et API serveur, sources communautaires, Catalogue, reconnaissance des jeux | interne |
| Août 2027 | Archives, analyse, installation, parcours complet, signalement, recette | **v1.6 publique** |

### Code et bibliothèques (à confirmer à ce moment-là)

- Nouveaux modules : `src/services/acquisition` (sources, reconnaissance, parcours),
  `src/services/downloads`, `src/services/install`, `src/adapters/torrent`,
  `src/adapters/archive` ; côté serveur, les tables `sources`, `catalog_links`, `reports` (RLS)
  et une fonction `sources-sync`.
- HTTP : **WinHTTP**, déjà là (plutôt que libcurl : pas de doublon).
- BitTorrent : **libtorrent-rasterbar** (licence BSD) ; sa taille est à mesurer, l'installateur
  doit rester sous 25 Mo.
- Archives : **libarchive** (licence BSD) pour ZIP, 7Z, TAR et GZ ; le RAR en plusieurs parties
  est à vérifier (le décompresseur officiel n'est pas sous licence libre).

### Sécurité et confiance

- Une source communautaire est une donnée **non fiable** jusqu'à validation.
- Aucune exécution automatique de script venant d'une source ; confirmation avant toute
  installation.
- Empreintes et signatures vérifiées quand elles existent ; avertissement clair sinon.
- Extraction contrôlée (F-AR-04) ; fichiers téléchargés analysés par Windows Defender avant
  l'installation.
- Historique des opérations (quoi, d'où, quand).
- Une source ou un lien signalé peut être retiré ; une procédure de retrait est publiée pour les
  ayants droit.

**Critère de sortie** : un joueur choisit un jeu dans le Catalogue, le télécharge depuis une
source, et Hurbex l'extrait, le vérifie, l'installe et l'ajoute à la bibliothèque sans
manipulation manuelle ; un téléchargement coupé reprend après un redémarrage.

**À mettre à jour à ce moment-là** : le principe « Jeux installés uniquement » de
[product.fr.md](product.fr.md) (la Bibliothèque reste les jeux installés, le Catalogue montre les
jeux qu'on peut obtenir), le tableau « Jamais », `AGENTS.md`, [privacy.fr.md](privacy.fr.md) et
[legal.fr.md](legal.fr.md).

---

## v2.0 — Hurbex sur Linux et macOS (septembre → novembre 2027)

La même application, les mêmes écrans, le même compte et les mêmes amis sur Windows, Linux et
macOS. La version Windows ne perd rien et garde ses budgets.

### Ce qui change dans le code

| Partie | Windows (aujourd'hui) | Linux | macOS |
|---|---|---|---|
| Fenêtre et rendu (RmlUi) | Win32 + Direct3D 11 (gardé) | SDL3 + OpenGL ou Vulkan | SDL3 + Metal ou OpenGL |
| Réseau | WinHTTP | libcurl | libcurl (ou NSURLSession) |
| Images | WIC | bibliothèque portable (à choisir) | idem |
| Image de partage (texte, dessin) | Direct2D / DirectWrite | FreeType (déjà utilisé par RmlUi) | idem |
| Signature des mises à jour | CNG | OpenSSL ou libsodium | idem |
| Jeton de connexion | DPAPI | Secret Service (libsecret) | Trousseau (Keychain) |
| Icône de notification | Barre des tâches | StatusNotifierItem | Barre des menus |
| FPS et HUD | PresentMon (sans injection) | à étudier, sinon pas de FPS | à étudier, sinon pas de FPS |
| Son, SQLite, JSON, Discord | miniaudio, SQLite, yyjson | identiques | identiques |
| Compilateur | MSVC | GCC ou Clang | Apple Clang (Intel et Apple Silicon) |

La règle ne change pas : jamais d'injection dans un jeu, donc pas de FPS sur un système où on ne
peut pas le mesurer sans injection.

### Exigences

| ID | Exigence |
|---|---|
| F-OS-01 | Linux : Steam (natif et Proton), Heroic (Epic, GOG, Amazon), Lutris, Bottles, dossiers locaux |
| F-OS-02 | macOS : Steam, Epic, GOG Galaxy, Battle.net, dossiers locaux (applications `.app`) |
| F-OS-03 | Chaque boutique d'un système = un `IPlatform` dans `src/platforms/<nom>`, comme sur Windows |
| F-OS-04 | Même compte, mêmes amis, même présence « Joue à » sur les trois systèmes |
| F-OS-05 | Installation sans droits administrateur ; mises à jour d'Hurbex intégrées sur chaque système |

### Découpage en trois mois

| Mois | Étapes |
|---|---|
| Septembre 2027 | Compiler Hurbex avec Clang et GCC, CI sur les trois systèmes, ports manquants dans `core`, backend RmlUi SDL3 |
| Octobre 2027 | **Linux** : adaptateurs, plateformes (Steam, Heroic, Lutris), paquet AppImage ou Flatpak |
| Novembre 2027 | **macOS** : adaptateurs, plateformes, paquet `.dmg` signé et notarisé |

Linux passe avant macOS : plus de joueurs PC, le Steam Deck, une distribution gratuite.

**À décider à ce moment-là** : le compte Apple Developer (environ 99 $ par an, nécessaire pour
que macOS ouvre l'application sans alerte) ; l'acquisition (v1.6) sur Linux et macOS, où la
plupart des jeux Windows passent par Proton ou Wine ; un PC Linux et un Mac de référence pour les
budgets.

**Critère de sortie** : sur Linux et sur macOS, installer Hurbex, voir ses jeux installés, les
lancer, suivre le temps de jeu et retrouver ses amis, dans les mêmes budgets que sur Windows.

**À mettre à jour à ce moment-là** : `AGENTS.md` (« Windows 10/11 64-bit » et la pile), la ligne
« macOS et Linux » du tableau « Jamais » de [product.fr.md](product.fr.md),
[architecture.fr.md](architecture.fr.md), [development.fr.md](development.fr.md).

---

## v2.x — Écosystème Hurbex (à partir de décembre 2027)

Chaque bloc deviendra une version (v2.1, v2.2…), dans l'ordre choisi à ce moment-là.

- **Communauté des sources** : répertoire public des sources, pages de présentation,
  versionnement des manifestes, modération, historique des modifications, indicateur de
  fiabilité (liens qui marchent, signalements).
- **Hub communautaire** : profils publics personnalisables, bibliothèques et collections
  partageables, jeux favoris, avis et notes, recommandations de la communauté.
- **Statistiques avancées** : par semaine et par mois, bilan annuel, objectifs personnels,
  comparaison avec les amis (données partagées seulement).
- **Wishlist et recommandations** : jeux à surveiller, disponibilité (un lien arrive dans le
  Catalogue), recommandations selon les genres, notifications sous conditions.
- **Application mobile** (ci-dessous) : la bibliothèque, les statistiques, les amis et les téléchargements
  du PC, depuis le téléphone.
- **Sauvegardes cloud** (ci-dessous).
- **Autres** : mode TV (les manettes sont arrivées en 1.0.1), import de la bibliothèque, captures F12, images complètes
  (logo ; la bannière derrière l'accueil est arrivée en 1.0.1), dons.
- **Au-delà des jeux PC** (des pistes, pas des priorités) : bibliothèque de logiciels, médias.

### Application mobile

Hurbex sur le téléphone (Android et iPhone), avec le même compte : sa bibliothèque dans la poche, et son
PC à distance. Les jeux PC ne tournent pas sur le téléphone : un téléchargement lancé depuis le
téléphone se fait sur le PC.

| ID | Exigence |
|---|---|
| F-MO-01 | Toute la bibliothèque sur le téléphone : jaquettes, fiches, recherche, collections, favoris ; ce qu'on change sur le téléphone arrive sur le PC |
| F-MO-02 | Statistiques : temps de jeu, sessions, récaps, badges et niveau |
| F-MO-03 | Choisir un jeu dans le Catalogue (v1.6) et lancer son téléchargement sur le PC ; le suivre, le mettre en pause, le reprendre |
| F-MO-04 | PC éteint ou en veille : la demande attend et démarre quand Hurbex est de retour sur le PC |
| F-MO-05 | Amis : présence, chat, invitations, parties prévues, avec des notifications sur le téléphone |
| F-MO-06 | Wishlist et ses alertes de sortie et de promo |
| F-MO-07 | Lier un téléphone à un PC est facultatif, désactivé par défaut et confirmé sur le PC ; un téléphone perdu se délie depuis le PC ou depuis le compte |

**À décider à ce moment-là** :

- **Comment le téléphone voit la bibliothèque.** Aujourd'hui, la bibliothèque et les sessions restent sur
  le PC, sans synchronisation (F-PL-08). Soit une copie privée sur le serveur (lisible PC éteint, mais des
  données personnelles partent en ligne), soit une liaison directe avec le PC (rien de gardé en ligne,
  mais le PC doit être allumé).
- **La technique** : l'interface Windows (RmlUi) n'est pas faite pour les téléphones ; soit le `core` en
  C++ partagé sous une interface mobile, soit une application à part qui parle au même serveur.
- **La distribution** : Google Play (environ 25 $ une fois) et l'App Store (compte Apple Developer, environ
  99 $ par an, commun avec macOS). Leurs règles peuvent refuser la partie téléchargements (F-MO-03) : à
  vérifier avant de la coder.

**À mettre à jour à ce moment-là** : F-PL-08 dans [product.fr.md](product.fr.md),
[privacy.fr.md](privacy.fr.md), [legal.fr.md](legal.fr.md), [architecture.fr.md](architecture.fr.md),
`AGENTS.md`.

### Sauvegardes cloud

Seulement pour les jeux sans cloud de boutique (dossier local, émulateurs, boutiques sans
synchro), jamais pour les jeux déjà synchronisés par leur launcher :

| ID | Exigence |
|---|---|
| F-SC-01 | Facultatif, désactivé par défaut, demande un compte |
| F-SC-02 | Envoi après la copie locale de fin de session, seulement si la sauvegarde a changé (empreinte) ; fichiers compressés |
| F-SC-03 | Jamais pour un jeu déjà synchronisé par son launcher (Steam Cloud…) |
| F-SC-04 | Restauration avec copie de sécurité préalable ; en cas de conflit entre deux PC, le joueur choisit |
| F-SC-05 | Les 2 ou 3 dernières versions gardées par jeu, quota par joueur affiché |

Stockage : Supabase Storage (un dossier privé par joueur, règles d'accès), la base ne gardant que
l'index (jeu, date, taille, empreinte) ; derrière un port, pour pouvoir passer à Cloudflare R2 ou
Backblaze B2.

---

## Checklists de sortie

| Version | À cocher avant la sortie |
|---|---|
| v1.0 | Installation et lancement · détection fiable · bibliothèque stable · budgets sur 3 PC modestes |
| v1.0.x | Aucun bug bloquant |
| v1.1 | Authentification sûre · sessions · demandes d'ami · confidentialité · suppression du compte · messages limités et supprimables · essai avec deux vrais comptes · tout le local marche serveur coupé |
| v1.2 | Offres légales seulement, GG.deals cité · alertes testées · wishlist cachée aux amis si le joueur le choisit |
| v1.3 | Rejoindre testé sur Steam · deux émulateurs testés · aucune ROM fournie |
| v1.4 | Retours de la bêta traités · régressions corrigées · performances vérifiées · nouveautés documentées |
| v1.5 | Launchers détectés · intégrations testées · chemins gérés · mises à jour déléguées |
| v1.6 | Sources validées · téléchargements reprenables · extraction sûre · analyse des exécutables · ajout automatique · reprise après plantage · installateur < 25 Mo |
| v2.0 | Recette passée sur Linux et macOS · budgets mesurés sur les trois systèmes · Windows sans régression · installation sans droits administrateur |

## Principes qui guident toutes les décisions

1. **Centralisation** : un seul endroit pour sa bibliothèque.
2. **Interopérabilité** : travailler avec les launchers, pas les remplacer.
3. **Automatisation** : moins de manipulations manuelles.
4. **Communauté** : les joueurs enrichissent l'écosystème.
5. **Sécurité** : sources, fichiers et opérations contrôlés.
6. **Modularité** : chaque domaine a son module et ses interfaces, sans dépendre de l'interface
   graphique.
7. **Légèreté** : chaque version respecte les budgets.
