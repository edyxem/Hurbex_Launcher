[English](architecture.md) · **Français**

# Architecture

Comment le code d'Hurbex est organisé, et pourquoi. Pour le compiler et le lancer, voir
[development.fr.md](development.fr.md).

## 1. Vue d'ensemble

Hurbex est un seul programme Windows natif (C++20), avec un seul processus et aucune DLL à lui.
L'interface est écrite en RML/RCSS (des fichiers proches du HTML/CSS) et dessinée par RmlUi avec
Direct3D 11. Une image n'est dessinée que quand quelque chose bouge : quand rien ne change, Hurbex
n'utilise pas du tout le processeur.

Le code suit une organisation en couches « ports et adaptateurs » : un cœur pur au centre ; tout
ce qui touche Windows, le disque, le réseau ou une boutique s'y branche par une interface (un
*port*).

```
                        src/app  (crée et relie tout)
                           │
   ui/ (RML, RCSS, i18n) ──┤── src/ui  (un modèle de vue par écran, MVVM)
                           │
                        src/services  (bibliothèque, lancement, sessions, sauvegardes, métadonnées…)
                           │
                        src/core  (types du domaine, événements, bus d'événements, ports)
                           ▲
           implémenté par  │
        src/platforms/*  (un dossier par boutique)    src/adapters/*  (Windows, SQLite, HTTP, images, son)
```

### Les règles qui gardent le code maintenable

1. **Les dépendances descendent seulement** : ui → services → core. `core` n'inclut rien de
   Windows, de RmlUi, de SQLite ni de Supabase. Chaque module est sa propre bibliothèque CMake,
   avec ses en-têtes publics dans `<module>/include/hurbex/...` : un `#include` interdit ne
   compile pas.
2. **Une boutique = un module** qui implémente `IPlatform` (`detect`, `launch`, `needsUpdate`,
   `launcherProcess`, `closeLauncher`). Elle est inscrite dans `src/app/Composition.cpp` ; le
   reste du code ne connaît jamais son nom.
3. **Les modules se parlent par événements**, pas en s'appelant : `JeuDetecte`, `JeuRetire`,
   `MiseAJourRequise`, `PartieCommencee`, `PartieTerminee`, `SauvegardeCopiee`, `LauncherFerme`,
   `ConnexionChangee`. Le récap et les sauvegardes écoutent tous les deux la fin d'une partie, et
   aucun ne connaît l'autre.
4. **L'interface n'a pas de logique métier** : chaque écran est une Vue (`ui/screens/*.rml` +
   `ui/styles/*.rcss`), un modèle de vue dans `src/ui` (données + actions, reliés par la liaison
   de données de RmlUi), et le Modèle (services et cœur). Les petites règles pures de l'interface
   sont dans `src/ui/logic`, testées sans RmlUi.
5. **L'interface n'attend jamais** le disque ou le réseau : ce travail tourne sur d'autres fils,
   et `UiDispatcher` ramène les résultats sur le fil de l'interface.
6. **Un module optionnel peut manquer** : sans le module social (option CMake
   `HURBEX_WITH_SOCIAL`, v1.1), Hurbex compile et marche entièrement hors ligne.
7. **Chaque module est testé avec des faux** (faux dossiers de boutique, fausse base, faux
   réseau) : les tests tournent sans vrai jeu ni vraie boutique.

## 2. Carte des dossiers

### Racine du dépôt

| Chemin | Contenu |
|---|---|
| `src/` | Tout le code C++, un module CMake par dossier (détail plus bas) |
| `ui/` | La Vue : `screens/*.rml`, `styles/*.rcss`, `i18n/en.json` et `fr.json` (tous les textes affichés) |
| `assets/` | Livré avec l'appli : `fonts/`, `icons/`, `images/`, `sfx/` (chacun avec ses licences), `online.json` (adresse publique et clé anon de Supabase) |
| `tests/` | Tests Catch2, un fichier par sujet, et `fakes/` |
| `supabase/` | Partie en ligne : migrations SQL (avec Row Level Security) et Edge Functions |
| `third_party/rmlui_backends/` | Le backend officiel RmlUi 6.3 Win32 + DX11, copié (MIT), avec quelques changements Hurbex listés dans son README |
| `cmake/` | `HurbexModule.cmake` (`hurbex_module()` crée un module), `HurbexWarnings.cmake` (/W4 /WX, ASan) |
| `scripts/` | `setup.ps1` (outils), `dev.bat` (console de compilation), `make_installer.ps1`, générateurs Python de l'icône, des sons, des icônes et des images pré-dessinées |
| `installer/` | Script Inno Setup (`hurbex.iss`) |
| `bench/` | Le banc de mesure des budgets (`run.ps1`, voir son README) |
| `.github/` | CI : compilation, tests, AddressSanitizer et clang-tidy sous Windows |
| `.vscode/` | Réglages, tâches et débogueur conseillés pour VS Code |

### `src/core` — le domaine (ne dépend de rien)

| Fichier | Rôle |
|---|---|
| `Types.h` | `GameId`, `PlatformId` (les boutiques + Demo), `toKey`, `makeGameId` |
| `Game.h`, `Session.h`, `SaveCopy.h`, `Collection.h`, `Notification.h` | Types du domaine : un jeu installé, une session, une copie de sauvegarde, une collection, une notification |
| `Events.h`, `EventBus.h` | Tous les événements entre modules ; publication / abonnement sûrs entre fils |
| `PlatformRegistry.h` | Le registre des boutiques |
| `Utf8Path.h` | Chemins avec accents lus dans le registre ou le JSON |
| `ports/` | Les interfaces que le monde extérieur implémente : `IPlatform`, `IStorage`, `ISystem` (dont l'état facultatif de la batterie), `INetwork`, `IFolderWatcher`, `IStartupEntries`, `ICoverImages`, `IShareCard`, `IFilePicker`, `ISignatureCheck` |

### `src/services` — la logique

| Dossier | Contenu |
|---|---|
| `library/` | `LibraryService` (réunit toutes les boutiques, garde les choix du joueur), `LibraryQuery` (tris, saut par lettre, recherche sans casse ni accents), `GameSettings`, `CoverService` (jaquettes et bannières, téléchargées ou choisies par le joueur, et la teinte de chaque jaquette, `CoverTint`) |
| `launch/` | `LaunchService` (lancement, repli automatique « ouvrir le launcher », ne ferme jamais un launcher pendant un jeu) et `GameProcessTracker` (retrouve le jeu démarré par sa boutique, suit les relances) |
| `sessions/` | `SessionService` (chaque session, temps total), `PlayStats` (statistiques), `Progress` (XP, niveaux, badges) |
| `saves/` | `SaveService` : copie, restauration avec copie de sécurité obligatoire, garder 5/10/20 copies |
| `metadata/` | `MetadataService` : nom, description, genres, jaquette et bannière par la fonction Supabase, en cache local (marche hors ligne une fois récupéré) |
| `news/` | `NewsService` : actualités récentes des flux RSS/Atom publics de médias, gardées en cache local et disponibles hors ligne |
| `notifications/` | `NotificationService` |
| `startup/` | `LauncherStartupService` : launchers lancés avec Windows, désactivés ou réactivés seulement sur demande |
| `export/` | `DataExport` : les données du joueur en JSON et CSV |
| `update/` | `UpdateService` : demande à GitHub la dernière version, compare les versions, télécharge l'installateur et vérifie sa signature avant de le lancer |
| `gamepad/` | `GamepadService` : les boutons des manettes deviennent des actions (répétition quand on maintient, disposition Nintendo), copies de DS4Windows cachées, batterie faible, seulement le bouton PS / Guide quand Hurbex est derrière |
| `social/` | `SocialService` (v1.1, module optionnel) |

### `src/platforms` — une boutique par dossier

Toutes ne détectent que les jeux **installés**, à partir des fichiers locaux de la boutique.

| Dossier | Détection | Lancement (repli : ouvrir le launcher) |
|---|---|---|
| `common/` | `UninstallRegistry` (liste « Applications et fonctionnalités » de Windows) | `ExecutablePlatform` : lance un .exe, ferme poliment le launcher |
| `steam/` | `libraryfolders.vdf` + `appmanifest_*.acf` ; badge de mise à jour d'après l'état du manifeste | `steam://rungameid/…` |
| `epic/` | Manifestes `*.item` dans ProgramData | `com.epicgames.launcher://…?action=launch&silent=true` |
| `gog/` | Registre `GOG.com\Games\<id>` (DLC ignorés) | Le .exe du jeu avec ses paramètres |
| `ubisoft/` | Registre `Ubisoft\Launcher\Installs\<id>` | `uplay://launch/<id>/0` |
| `ea/` | Applications et fonctionnalités (Electronic Arts) + `installerdata.xml` | Le .exe du jeu |
| `battlenet/` | Applications et fonctionnalités (Blizzard) → code produit | `Battle.net.exe --exec="launch <code>"` |
| `riot/` | Fichiers de `ProgramData\Riot Games` | `RiotClientServices.exe --launch-product=…` |
| `hoyoplay/` | Registre (HoYoPlay) | Le .exe du jeu |
| `rockstar/` | Registre `Rockstar Games\<titre>` | Le .exe du jeu |
| `xbox/` | `.GamingRoot` + `MicrosoftGame.config` + paquets installés | `shell:AppsFolder\<AUMID>` |
| `local/` | Sous-dossiers des dossiers choisis par le joueur, le plus gros .exe | Le .exe |
| `demo/` | 50 faux jeux (`--demo`) | Rien |

### `src/adapters` — les accès techniques

| Dossier | Contenu |
|---|---|
| `sqlite/` | `SqliteStorage` (`IStorage`) : schéma versionné avec migrations, mode WAL |
| `windows/` | `WindowsSystem` (`ISystem` : processus, registre, liens, état de la batterie, lancement en administrateur quand Windows l'exige), `AppPaths`, `SingleInstance`, `ProcessWatcher`, `FolderWatcher`, `StartupEntries`, `TrayIcon`, `FilePicker`, `ProcessStats`, `EcdsaSignatureCheck` (`ISignatureCheck` : signatures des mises à jour, ECDSA P-256 avec CNG) |
| `http/` | `WinHttpNetwork` (`INetwork`) : HTTPS sur un fil dédié, avec le TLS de Windows |
| `rss/` | `XmlRssParser` (`INewsFeedParser`) : parsing RSS/Atom borné avec XmlLite ; les descriptions et le corps des articles sont ignorés |
| `images/` | `WicImageDecoder` et `WicCoverImages` (jaquettes et fonds d'écran 1920 × 1080, WIC), `ShareCardRenderer` (image de partage, Direct2D + DirectWrite) |
| `audio/` | `SoundPlayer` (miniaudio, sons préchargés) |
| `video/` | `MfVideoPlayer` (`IVideoPlayer` : la vidéo d'intro, moteur multimédia de Media Foundation, fourni par Windows ; images copiées dans des bitmaps WIC pour `ElementVideo`) |
| `gamepad_sdl/` | `SdlGamepads` (`IGamepads`) : la partie manettes de SDL3 sur son propre fil, le seul module qui inclut SDL |
| `presentmon/`, `discord/` | `FpsMonitor` (FPS sans injection) et `DiscordPresence` (statut Discord) : prévus, squelettes pour l'instant |

### `src/ui` et `src/app`

| Chemin | Contenu |
|---|---|
| `src/ui/*ViewModel` | Un modèle de vue par écran : Home, Game, Session, Stats, Store, Actu Geek, Profile, Settings, Platforms, Welcome, Notifications, Palette (recherche), Nav (en-tête et état du système) |
| `src/ui/Translator`, `TranslatingSystemInterface` | Chargent `ui/i18n/<langue>.json` et traduisent tous les textes des écrans |
| `src/ui/logic/` | Règles pures, testées : couleurs, niveau d'animation, taille de l'interface, filtres, déplacement des cartes, menus, cas difficiles… |
| `src/app/main.cpp` | Ouvre la fenêtre, charge les polices et les traductions, fait tourner la boucle de rendu à la demande |
| `src/app/Composition.cpp` | Crée chaque module et inscrit les boutiques |
| `src/app/UiDispatcher`, `BackgroundQueue`, `FrameScheduler`, `WindowSleep`, `Bench` | Résultats ramenés au fil de l'interface, travail en arrière-plan, quand dessiner une image, veille pendant un jeu, mode benchmark |

## 3. Les données

Presque tout vit sur le PC du joueur ; le serveur ne garde que ce qui doit être partagé avec les amis.

| | SQLite (local) | Supabase (en ligne) |
|---|---|---|
| Où | `%LOCALAPPDATA%\Hurbex\hurbex.db` (mode démo : `demo.db`) | Postgres, offre gratuite, région UE |
| Quand | v1 | v1 : seulement les fonctions serveur (elles gardent les clés d'API) ; v1.1 : comptes et social |
| Contenu | Les jeux et les choix du joueur (favori, masqué, ordre), sessions, temps de jeu, FPS, copies de sauvegarde, notes, collections, réglages et préférences de thèmes, cache des infos des jeux et des titres d'actualité | Profils, amitiés, présence, messages, invitations, parties prévues, wishlist |
| Code | `src/adapters/sqlite` (implémente `IStorage`) | `supabase/migrations`, `supabase/functions`, `src/services/social` |
| Sécurité | Fichier local, mode WAL | Row Level Security sur chaque table : un joueur ne lit que ses données et ce que ses amis partagent |
| Hors ligne | Tout marche | Le social revient tout seul |

À côté de la base, `%LOCALAPPDATA%\Hurbex` contient `covers/` (jaquettes et bannières téléchargées
ou choisies), `wallpapers/` (l'image convertie du fond de l'Accueil) et `saves/` (copies des
sauvegardes des jeux).

**Clés.** Les clés d'API secrètes (SteamGridDB, IGDB/Twitch, GG.deals) sont des secrets Supabase,
jamais dans le dépôt ni dans l'appli. L'appli ne contient que l'adresse publique de Supabase et
la clé « anon » (`assets/online.json`) ; un fichier vide garde Hurbex entièrement hors ligne.

## 4. D'où viennent les données (aucun scraping)

| Donnée | Source |
|---|---|
| Jeux installés, dossiers, exécutables, mises à jour requises | Les fichiers locaux de chaque boutique |
| Nom, description, genres | API de la boutique Steam (texte officiel, en français aussi, sans clé) ; IGDB en secours — par la fonction `metadata` |
| Jaquettes et bannières | SteamGridDB (« grids » et « heroes »), par la fonction `metadata` |
| Prix et promos (v1.1) | GG.deals, cité avec un lien, par la fonction `deals` |
| Titres d'actualités | Flux RSS/Atom publics de médias et de chaînes YouTube, ainsi que les flux ajoutés par le joueur |
| Emplacement des sauvegardes | Le dossier indiqué par le joueur ; le manifeste communautaire de Ludusavi est prévu |
| Compte (v1.1) | Supabase Auth : Discord OAuth2, ou e-mail et mot de passe |
| Amis Discord (v1.1) | Discord, par la connexion Discord |
| Temps de jeu, sessions, FPS | Mesurés par Hurbex |

Les fiches et jaquettes sont gardées en cache ; le journal de l'Accueil lit les titres en cache au
démarrage. Les flux RSS/Atom sont actualisés à l'ouverture d'Alertes ou de la page À la une. Les
miniatures fournies par les flux sont converties en fichiers TGA locaux par WIC sur un fil de
travail. Les flux personnalisés, favoris de sites, préférences des widgets et actions sur les
articles restent dans la base locale. Le texte des articles n'est pas copié ; les favoris de sites
s'ouvrent dans le navigateur système sans extraction des pages.

## 5. Dépendances

Bibliothèques C++, installées par vcpkg à la première compilation (versions figées par
`builtin-baseline` dans `vcpkg.json`, triplet statique `x64-windows-static` : tout dans un seul .exe) :

| Bibliothèque | Rôle | Licence |
|---|---|---|
| RmlUi (+ FreeType) | Interface (proche du HTML/CSS), animations, liaison de données | MIT (FreeType : FTL) |
| SQLite | Base locale | Domaine public |
| yyjson | JSON | MIT |
| miniaudio | Sons d'interface | Domaine public / MIT-0 |
| stb | Chargement d'images du backend RmlUi ; décodage Vorbis | Domaine public / MIT |
| SDL3 (manettes seulement) | Manettes : boutons, sticks, batterie, des centaines de modèles | zlib |
| Catch2 | Tests | BSL-1.0 |

Fournis par Windows (rien à livrer) : Win32, Direct3D 11 / DXGI, WinHTTP, XmlLite, WIC, Direct2D
et DirectWrite, CNG (signatures des mises à jour), ETW. Prévu : PresentMon (FPS, MIT).

Autres fichiers livrés : polices Anybody, Rubik et Oxanium (SIL OFL 1.1, `assets/fonts`), sons
(CC0 et MIT, listés dans `assets/sfx/LICENCES.md`), icônes et images dessinées pour Hurbex (MIT).

Une nouvelle bibliothèque n'est ajoutée qu'après avoir expliqué pourquoi, sa licence et sa taille.

## 6. La performance dès la conception

- **Rendu à la demande** : la boucle attend un événement Windows et ne dessine que si une
  animation tourne ou si une donnée a changé.
- **Effets pré-dessinés** : le fond d'ambiance est la jaquette réduite puis agrandie (un flou
  gratuit) ; le verre des cartes est une image pré-dessinée au lieu de dégradés sur chaque carte ;
  pas de MSAA.
- **Fond fixe de l'Accueil** : une image est convertie une fois en 1920 × 1080 et affichée sous
  le voile existant. Aucun décodeur vidéo ni animation continue en arrière-plan.
- **Widgets Actualités** : le journal de l'Accueil affiche le cache local ; les requêtes RSS/Atom,
  lectures du cache et conversions WIC de miniatures tournent hors du fil UI. Les miniatures sont
  limitées en taille, les préférences restent locales et les titres en cache sont disponibles hors ligne.
- **Veille pendant un jeu** : la fenêtre est cachée, le rendu s'arrête, la mémoire est rendue à
  Windows ; tout revient du cache disque après la partie.
- **Taille de l'interface** : unités dp, multipliées par l'échelle de Windows et par le réglage
  de taille du joueur (`src/ui/logic/InterfaceSize.cpp`, `third_party/rmlui_backends`).

Les budgets sont vérifiés par le benchmark (`bench/`), voir [development.fr.md](development.fr.md).

## 7. Prêt pour la suite

- **Émulateurs (v1.2)** : une nouvelle plateforme, `src/platforms/emulators`, avec un profil de
  données par émulateur dans `assets/emulators/<nom>.json` : ajouter un émulateur = ajouter un
  profil, sans nouveau code.
- **Sauvegardes cloud** : par-dessus `SaveService`, le stockage derrière un port (Supabase
  Storage d'abord, Cloudflare R2 ou Backblaze B2 possibles plus tard).
- **Traduction des descriptions** : une fonction Supabase, le résultat gardé dans le cache local.

Détails dans [roadmap.fr.md](roadmap.fr.md).
