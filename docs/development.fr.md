[English](development.md) · **Français**

# Guide de développement

Tout ce qu'il faut pour compiler, lancer, tester et mesurer Hurbex, plus des recettes pas à pas
pour les changements les plus courants. Organisation du code : [architecture.fr.md](architecture.fr.md).
Proposer un changement : [CONTRIBUTING.fr.md](../CONTRIBUTING.fr.md).

## 1. Ce qu'il faut

- Windows 10 ou 11, 64 bits.
- Environ 15 Go libres sur le disque : le compilateur C++ prend environ 8 Go, les bibliothèques
  et un dossier de compilation quelques Go de plus. Un disque plein se traduit par des erreurs
  étranges (voir [Problèmes courants](#7-problèmes-courants)).
- Une connexion Internet pour la première compilation (vcpkg télécharge les bibliothèques).

## 2. Installer les outils (une fois)

```powershell
powershell -ExecutionPolicy Bypass -File scripts\setup.ps1
```

Le script utilise `winget` (fourni avec Windows) et installe Git, CMake, Ninja, VS Code et ses
extensions C++, les **Build Tools for Visual Studio** (compilateur MSVC, « Développement Desktop
en C++ »), et **vcpkg** dans `C:\dev\vcpkg` (il règle aussi la variable utilisateur `VCPKG_ROOT`).
Il ne touche jamais au projet. Ferme puis rouvre le terminal ensuite.

## 3. Compiler et lancer

### La console de compilation

Compile toujours depuis la console ouverte par **`scripts\dev.bat`** (double-clic). Elle charge
le compilateur 64 bits, règle `VCPKG_ROOT` sur `C:\dev\vcpkg` et ouvre le dossier du projet.

> N'utilise pas « Developer Command Prompt / PowerShell for Visual Studio » : elle règle
> `VCPKG_ROOT` sur la copie de vcpkg fournie avec Visual Studio, trop ancienne pour ce projet
> (erreur `Operation REMOVE_DUPLICATES not recognized`).

### Commandes

```powershell
cmake --preset debug            # la 1re fois : 10 à 30 min, vcpkg compile les bibliothèques
cmake --build --preset debug
ctest --preset debug
build\debug\src\app\hurbex.exe --demo
```

| Preset | Usage |
|---|---|
| `debug` | Le travail de tous les jours |
| `debug-asan` | Debug avec AddressSanitizer (erreurs de mémoire) ; aussi lancé par la CI |
| `release` | Version optimisée avec LTO, sans tests : pour le benchmark et l'installateur |

Les options CMake sont dans `CMakeLists.txt` : `HURBEX_BUILD_TESTS` (activée),
`HURBEX_WITH_SOCIAL` (activée depuis la v1.1 ; un dossier de compilation plus ancien garde son ancienne valeur :
ajouter `-DHURBEX_WITH_SOCIAL=ON` une fois), `HURBEX_ASAN`, `HURBEX_LTO`.

### Lancer Hurbex

| Ligne de commande | Effet |
|---|---|
| `hurbex.exe` | Ta vraie bibliothèque (`%LOCALAPPDATA%\Hurbex\hurbex.db`) |
| `hurbex.exe --demo` | 50 faux jeux et un an de fausses sessions, dans un `demo.db` séparé : ta vraie bibliothèque n'est jamais touchée. Pour vérifier les écrans |
| `hurbex.exe --windowed` | S'ouvre dans une fenêtre normale de 1280 × 800 au lieu du plein écran |
| `hurbex.exe --demo --bench` | Mode benchmark (voir section 5) |
| `hurbex.exe --demo --preview-update` | La fenêtre des nouveautés avec sa page de compte, et l'offre d'une version qui n'existe pas (en-tête, Paramètres › À propos) ; Installer échoue, c'est voulu |
| `hurbex.exe --demo --friends=100` | La démo avec autant d'amis (1000 au plus), certains avec un nom très long : pour vérifier que les écrans des amis tiennent |

Touches de débogage (versions debug) : **F8** recharge les styles (modifie un fichier `.rcss` et
vois le résultat sans relancer), **F9** affiche le nombre d'images dessinées (vérifie le rendu à
la demande), **F11** fait tourner le réglage d'animations, **F7** fait comme si les jeux en cours
étaient terminés (les jeux de démo ne se terminent jamais).

## 4. Tests

```powershell
ctest --preset debug
```

- Catch2, un fichier par sujet dans `tests/` (`test_steam.cpp`, `test_saves.cpp`…), inscrit dans
  `tests/CMakeLists.txt`.
- `tests/fakes/` contient les faux : `FakeSystem`, `FakeNetwork`, `FakePlatform`,
  `MemoryStorage`, `TempDir`… Un test n'a jamais besoin d'une vraie boutique, d'un vrai jeu ni
  d'Internet.
- Les fichiers qui finissent par `_windows.cpp` utilisent de vraies parties de Windows (WIC, un
  vrai fichier SQLite, le registre en lecture seule) ; ils sont dans la section `WIN32` de
  `tests/CMakeLists.txt`.
- Chaque correction vient avec un test qui échoue sans elle.

**CI** (`.github/workflows/build.yml`) : à chaque envoi, Windows compile `debug` et `debug-asan`,
lance les tests et clang-tidy. Style du code : `.clang-format` (appliqué par VS Code à
l'enregistrement) ; les avertissements sont des erreurs (`/W4 /WX`).

## 5. Benchmark (les budgets)

```powershell
cmake --preset release
cmake --build --preset release
powershell -ExecutionPolicy Bypass -File bench\run.ps1 -Preset release
```

Environ 55 secondes, sans toucher la souris ni le clavier. Il mesure la première image, les images
par seconde pendant que le carrousel bouge, puis le CPU, les images et la mémoire au repos, et les
compare aux budgets. Les résultats vont dans `bench/results/<date>_<heure>.csv` (non commités).
Détails et chiffres de référence : [bench/README.md](../bench/README.md).

## 6. Installateur

Il faut [Inno Setup](https://jrsoftware.org/isinfo.php) 6.3 ou plus récent (gratuit).

```powershell
powershell -ExecutionPolicy Bypass -File scripts\make_installer.ps1
```

Il compile la version optimisée et crée `build\installer\Hurbex-<version>-setup.exe` (environ
5 Mo). Hurbex s'installe pour l'utilisateur seul, sans droits administrateur, dans
`%LOCALAPPDATA%\Programs\Hurbex`. La désinstallation garde les données du joueur
(`%LOCALAPPDATA%\Hurbex`). L'installateur n'est pas encore signé : Windows SmartScreen affiche un
avertissement (« Informations complémentaires », puis « Exécuter quand même »).

### Publier une version

Les versions sont publiées par GitHub Actions (`.github/workflows/release.yml`), jamais depuis un PC.

1. Une seule fois : dans le dépôt GitHub, **Settings → Secrets and variables → Actions → New
   repository secret**, nommé `HURBEX_UPDATE_KEY`, avec toute la clé privée de mise à jour (un texte
   PEM qui commence par `-----BEGIN EC PRIVATE KEY-----`). Sa moitié publique est dans
   `src/app/UpdateKey.h`. Garde une copie de la clé privée en lieu sûr (un gestionnaire de mots de
   passe) et ne la commite jamais : sans elle, les Hurbex installés ne peuvent plus accepter de
   nouvelle version.
   Facultatif : un second secret, `DISCORD_WEBHOOK`, avec l'adresse d'un webhook du serveur Discord
   (paramètres du salon → Intégrations → Webhooks). Qui a cette adresse peut écrire dans le salon :
   ne la commite jamais.
2. Change la version dans `CMakeLists.txt` : `project(Hurbex VERSION 1.0.0 ...)`.
3. Dans `CHANGELOG.md` et `CHANGELOG.fr.md`, renomme le titre « Unreleased » / « Pas encore
   publié » en `## 1.0.0 — 2026-12-05`. Le texte sous ce titre dans `CHANGELOG.md` devient les notes
   de la version. Après la mise à jour, Hurbex montre les nouveautés, sans la partie « Corrigé » :
   une version qui ne fait que corriger n'ouvre pas la fenêtre. Écris pour les joueurs. Un test échoue si une version n'a pas de notes, ou pas
   le même nombre dans les deux langues.
4. Commite, puis pousse une étiquette (tag) avec la même version :

```powershell
git tag v1.0.0
git push origin main v1.0.0
```

Le workflow vérifie que l'étiquette correspond à la version, lance les tests, construit
l'installateur, le signe (`Hurbex-1.0.0-setup.exe.sig`, ECDSA P-256 sur SHA-256) et crée la version
GitHub avec les deux fichiers. Il poste ensuite un court message sur Discord, si `DISCORD_WEBHOOK`
existe. On le suit dans l'onglet **Actions** du dépôt.

Côté joueur, quand le réglage « Rechercher les mises à jour » est activé, Hurbex demande à GitHub
la dernière version une fois au démarrage (`src/services/update`) et la propose dans l'en-tête. Il
ne la télécharge que si le joueur clique sur Installer, refuse tant qu'un jeu tourne, vérifie la
signature avec `UpdateKey.h`, puis lance l'installateur en silence et se ferme ; l'installateur
ouvre la nouvelle version.

Une nouvelle paire de clés, si un jour il en faut une (les 65 derniers octets de
`hurbex-update-public.der` vont alors dans `UpdateKey.h`, et seules les versions compilées avec elle pourront installer les suivantes) :

```powershell
openssl ecparam -name prime256v1 -genkey -noout -out hurbex-update-private.pem
openssl ec -in hurbex-update-private.pem -pubout -outform DER -out hurbex-update-public.der
```

## 7. Problèmes courants

| Symptôme | Cause et solution |
|---|---|
| `Operation REMOVE_DUPLICATES not recognized` pendant `cmake --preset` | Mauvaise console : utilise `scripts\dev.bat` |
| `No space left on device`, `LNK1140`, une compilation qui s'arrête sans raison | Le disque est plein : libère de la place, supprime `build\debug\src\app\hurbex.pdb` et `.ilk`, recompile |
| Un plantage juste après la modification d'un en-tête, ou du code qui ne semble pas recompilé | Ninja a perdu le suivi des en-têtes. Cause : un MSVC en français écrit « Remarque : inclusion du fichier » avec une espace insécable, écrite dans la page de codes de la console ; Ninja ne la reconnaît qu'en UTF-8. `dev.bat` passe maintenant la console en UTF-8 (`chcp 65001`). Console ouverte autrement : tape d'abord `chcp 65001`. Puis recompile tout une fois : `cmake --build --preset debug --clean-first` |
| La première compilation est très longue | Normal : vcpkg compile chaque bibliothèque une fois, puis les réutilise |
| `Could not resolve hostname` pendant que vcpkg compile une bibliothèque | Une coupure réseau pendant que vcpkg télécharge un outil d'aide. Supprime le fichier `.part` qu'il nomme dans `C:\dev\vcpkg\downloads` et relance la commande |
| Une manette ne fait rien, ou tu veux voir ce que SDL lit | Compile la sonde une fois : `cmake --preset release -B build/probe -DHURBEX_BUILD_TOOLS=ON` puis `cmake --build build/probe --target gamepad_probe`. Lance `build\probe\tools\gamepad_probe.exe --mode=poll` : elle affiche chaque manette (nom, famille, noms des boutons, batterie) et chaque bouton ; Ctrl+C affiche la mémoire et le CPU utilisés |

## 8. Recettes

### Ajouter une boutique (plateforme)

1. Crée `src/platforms/<nom>/` avec une classe qui implémente `IPlatform`
   (`src/core/include/hurbex/core/ports/IPlatform.h`). Copie une boutique proche : `gog/` pour
   une boutique dans le registre, `epic/` pour des fichiers manifestes, `common/ExecutablePlatform`
   pour lancer un .exe.
2. Ne détecte que les jeux **installés**, à partir des fichiers locaux de la boutique (registre,
   manifestes). Ne demande jamais de mot de passe, n'utilise jamais le réseau pour la détection.
3. Ajoute la plateforme à `PlatformId` et sa clé à `toKey` (`src/core/include/hurbex/core/Types.h`).
4. Inscris-la dans `src/app/Composition.cpp`.
5. Ajoute `tests/test_<nom>.cpp` avec des fichiers d'exemple (faux dossiers ou faux registre via
   `FakeSystem`) : détection, commande de lancement, repli.
6. Ajoute son nom dans `ui/i18n/en.json` et `fr.json` s'il est affiché.

### Ajouter un écran

1. `ui/screens/<écran>.rml` (structure) et `ui/styles/<écran>.rcss` (apparence).
2. Un modèle de vue `src/ui/<Ecran>ViewModel.h/.cpp` : données et actions reliées par la liaison
   de données de RmlUi, sans logique métier (il appelle les services).
3. Les règles pures (comptes, choix, mise en forme) dans `src/ui/logic/` avec un test.
4. Tous les textes par `ui/i18n` (recette suivante).
5. Vérifie-le en `--demo`, avec F8 pour ajuster les styles.

### Ajouter un texte affiché

Ajoute la même clé dans `ui/i18n/en.json` et `ui/i18n/fr.json`, puis utilise la clé dans le
fichier RML (ou par le `Translator` en C++). N'écris jamais un texte affiché directement dans le code.

> Astuce RmlUi : dans les expressions de liaison de données, `size` est un mot réservé (`.size`
> est la longueur d'une liste). Choisis un autre nom de variable.

### Ajouter un son

Mets le fichier dans `assets/sfx/ui`, `launch` ou `notify` (`.wav` ou `.ogg`, court, mono) et
ajoute une ligne dans `assets/sfx/LICENCES.md` avec sa source, son auteur et sa licence (CC0 de
préférence). Un son sans ligne de licence n'est pas accepté.

### Ajouter un réglage

Enregistre-le par les réglages d'`IStorage` (une clé texte courte comme `ui.size`), expose-le dans
`SettingsViewModel`, ajoute ses textes dans les deux langues, et mets sa règle pure dans
`src/ui/logic` avec un test (exemple : `InterfaceSize`).

### Partie en ligne (Supabase)

Le dossier `supabase/` contient les migrations SQL (chaque table avec Row Level Security) et les
Edge Functions qui gardent les clés d'API. `supabase/tests/run.ps1` teste les règles avec plusieurs
joueurs sur un serveur local jetable. Installation et commandes :
[supabase/README.md](../supabase/README.md). Sans projet, `assets/online.json` peut rester vide :
Hurbex marche alors entièrement hors ligne.

**Essayer les amis sur un seul PC** (version debug ; il faut PostgreSQL et Node.js). Démarre le
serveur d'essai, puis un Hurbex par joueur, chacun avec ses données dans
`%LOCALAPPDATA%\Hurbex\trials\<nom>` :

```powershell
powershell -ExecutionPolicy Bypass -File supabase/tests/run.ps1 -Serve 54400
build\debug\src\app\hurbex.exe --demo --try-online=http://127.0.0.1:54400 --try-folder=aya
build\debug\src\app\hurbex.exe --demo --try-online=http://127.0.0.1:54400 --try-folder=bob
```

Avec la connexion en direct aussi (un ami qui arrive, joue, part ou écrit est vu tout de suite), lance le
serveur de Hurbex dans une autre console (`cd server`, `npm install` une fois, `npm run trial`), et
ajoute `--try-live=http://127.0.0.1:54401` à chaque Hurbex.

Crée un compte dans chacun (n'importe quelle adresse, un mot de passe de 8 caractères), choisis un
pseudo, ajoute l'autre. Rien ne sort du PC. Ces trois options n'existent pas dans la version publiée.

Un lien d'invitation, comme un clic l'ouvrirait (l'installateur déclare `hurbex://` à Windows ; ta
propre compilation n'est pas déclarée) : `build\debug\src\app\hurbex.exe --try-folder=bob --link
"hurbex://invite/<code>"` pendant que le Hurbex de bob est ouvert. `--link` se met en dernier.

La connexion Discord : aucun navigateur ne s'ouvre pendant un essai, l'adresse de la page est écrite
dans `discord.txt` du dossier d'essai. Demande-la avec `&trial_user=<pseudo Discord>` au bout, et donne
le `Location` de la réponse à `--link`. Sans `trial_user`, Discord refuse.
