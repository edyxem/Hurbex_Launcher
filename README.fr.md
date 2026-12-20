<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/brand/hurbex-logo-white.png">
    <img src="docs/brand/hurbex-logo-black.png" alt="Hurbex" width="380">
  </picture>
</p>

<p align="center">
  <b>Tous tes jeux installés au même endroit. Lancés en un clic, sans les launchers de leurs boutiques.</b><br>
  Un launcher de jeux gratuit et open source pour Windows 10 et 11 — léger, local d'abord, fait en C++.
</p>

<p align="center">
  <a href="README.md">English</a> · <b>Français</b>
</p>

<p align="center">
  <img src="docs/images/fr/home.jpg" alt="L'accueil d'Hurbex : un carrousel 3D de jaquettes, le résumé du jeu choisi à gauche" width="900">
</p>

## Pourquoi Hurbex

Un joueur PC a aujourd'hui Steam, Epic, Battle.net, EA, Ubisoft, Riot, HoYoPlay… Chacun a sa
fenêtre, démarre avec Windows et prend de la mémoire en arrière-plan, et les jeux sont éparpillés
entre tous. Hurbex les réunit :

- **Trouve tout seul tes jeux installés** — sans compte ni connexion : Steam, Epic Games, GOG,
  Ubisoft Connect, EA app, Battle.net, Xbox, Riot Client, HoYoPlay, Rockstar Games Launcher, et
  tes propres dossiers de jeux.
- **Les lance directement**, sans afficher la fenêtre de leur boutique, et referme les launchers
  inutiles une fois la partie finie.
- **Se fait oublier** : aucune image dessinée quand rien ne bouge, et Hurbex se met en veille
  (presque plus de mémoire, GPU libéré) pendant que tu joues.
- **Rend ta bibliothèque belle** : jaquettes, bannières et descriptions de sources officielles,
  l'image du jeu sélectionné derrière l'accueil, carrousel 3D ou grille, collections, favoris.
- **Se souvient de tes jeux** : temps de jeu, sessions, notes « Où j'en étais », statistiques, un
  profil avec niveaux et badges, et une image à partager.
- **Protège tes sauvegardes** : une copie après chaque session, et une copie de sécurité avant
  toute restauration.
- **Se joue depuis le canapé** : les manettes Xbox, PlayStation, Nintendo et la plupart des autres
  pilotent Hurbex, sans DS4Windows ; le bouton PS / Guide le ramène au premier plan.
- **Marche hors ligne** : tout est gardé sur ton PC.

<table>
  <tr>
    <td width="50%"><img src="docs/images/fr/game.jpg" alt="La fiche d'un jeu : jaquette, temps de jeu, description, bouton Jouer"></td>
    <td width="50%"><img src="docs/images/fr/session.jpg" alt="L'écran de lancement : la jaquette du jeu au-dessus de son nom, sur un fond de sa couleur"></td>
  </tr>
  <tr>
    <td align="center">Chaque jeu a sa fiche : temps de jeu, sessions, propriétés, sauvegardes.</td>
    <td align="center">Le lancement : la jaquette, les couleurs du jeu, puis Hurbex se met en veille.</td>
  </tr>
  <tr>
    <td colspan="2"><img src="docs/images/fr/profile.jpg" alt="Le profil : niveau, temps de jeu, bannière du jeu le plus joué, vitrine"></td>
  </tr>
  <tr>
    <td colspan="2" align="center">Ton profil : niveau, badges, la bannière de ton jeu le plus joué, et une image à partager.</td>
  </tr>
</table>

## Les promesses d'Hurbex

- **Jamais** d'injection dans un jeu, jamais de contournement d'anti-triche, de connexion ou de protection.
- **Jamais** de mot de passe de boutique demandé : les connexions se font seulement sur les pages officielles.
- **Jamais** les jeux possédés mais non installés.
- **Ni pistage, ni publicité.** Ce qui part en ligne et pourquoi : [vie privée](docs/privacy.fr.md).

## Télécharger

**[Télécharger cette version d'Hurbex pour Windows](https://github.com/Lamine10x/Hurbex_Launcher/releases/latest)** :
sur la page des versions, prends le fichier qui finit par `-setup.exe` et lance-le.

- Windows 10 ou 11, 64 bits ; une puce graphique Direct3D 11 (tout PC de moins de dix ans).
- S'installe pour ton compte Windows seulement, **sans droits administrateur**. La désinstallation
  garde ta bibliothèque, ton temps de jeu et tes copies de sauvegarde.
- L'installateur n'est pas encore signé : Windows SmartScreen peut afficher un avertissement
  (« Informations complémentaires », puis « Exécuter quand même »).
- Hurbex te prévient quand une nouvelle version sort, et ne l'installe que si tu le veux.

## Documentation

| Je veux… | Lire |
|---|---|
| Savoir tout ce que fait Hurbex, et ce qu'il ne fera jamais | [Produit](docs/product.fr.md) |
| Voir ce qui arrive ensuite (amis, rejoindre un ami en jeu, émulateurs…) | [Feuille de route](docs/roadmap.fr.md) |
| Comprendre pourquoi les choses sont faites ainsi | [Décisions](docs/decisions.fr.md) |
| Comprendre comment le code est organisé | [Architecture](docs/architecture.fr.md) |
| Compiler, tester et mesurer Hurbex | [Guide de développement](docs/development.fr.md) |
| Suivre l'identité visuelle | [Design](docs/design.fr.md) |
| Savoir ce qui reste sur mon PC et ce qui part en ligne | [Politique de confidentialité](docs/privacy.fr.md) |
| Savoir qui édite Hurbex, sa licence et ses crédits | [Mentions légales](docs/legal.fr.md) |
| Voir ce qui change à chaque version | [Journal des changements](CHANGELOG.fr.md) |

## Le compiler soi-même

```powershell
powershell -ExecutionPolicy Bypass -File scripts\setup.ps1   # les outils, une fois
# puis, dans la console ouverte par scripts\dev.bat :
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
build\debug\src\app\hurbex.exe --demo                        # 50 faux jeux pour découvrir
```

C++20, CMake et Ninja, vcpkg, RmlUi (interface proche du HTML/CSS) avec Direct3D 11, SQLite.
Chaque étape est expliquée dans le [guide de développement](docs/development.fr.md).

## Contribuer

Signalements de bugs, idées, code, traductions et tests sont les bienvenus. Commence par
[CONTRIBUTING.fr.md](CONTRIBUTING.fr.md) ; merci de respecter le [code de conduite](CODE_OF_CONDUCT.fr.md).
Un problème de sécurité ? Voir [SECURITY.fr.md](SECURITY.fr.md) et le signaler en privé.

## Licence et crédits

Hurbex est un logiciel libre sous [licence MIT](LICENSE).

- Polices : Anybody, Rubik et Oxanium (SIL Open Font License), dans `assets/fonts`.
- Sons d'interface : Kenney et Lokif (CC0) et ceux d'Hurbex, listés dans `assets/sfx/LICENCES.md`.
- Musique du menu (mise de côté pour l'instant, pas jouée) : « Horizon Menu » de Touré Lamine (MIT, avec le projet), dans `assets/music/LICENCES.md`.
- Infos et images des jeux : la boutique Steam, IGDB et SteamGridDB, par leurs API officielles.
- Le moteur d'interface RmlUi (MIT) et son backend officiel Win32 / DirectX 11.

Hurbex n'est affilié à aucune des boutiques qu'il prend en charge ; leurs noms et logos
appartiennent à leurs propriétaires.
