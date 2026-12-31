[English](CONTRIBUTING.md) · **Français**

# Contribuer à Hurbex

Merci de ton intérêt ! Hurbex est un launcher de jeux gratuit et open source (MIT) pour Windows.
Les signalements de bugs, les idées, le code, les traductions et les tests sont tous les bienvenus.

## Avant de commencer

- Lis [docs/product.fr.md](docs/product.fr.md) (ce que fait Hurbex, et ce qu'il ne fera jamais)
  et [docs/architecture.fr.md](docs/architecture.fr.md) (comment le code est organisé).
- Pour tout ce qui dépasse une petite correction, **ouvre d'abord une issue** pour en discuter :
  ça évite un travail qui ne pourrait pas être fusionné (par exemple une fonction prévue pour une
  version suivante, voir [docs/roadmap.fr.md](docs/roadmap.fr.md)).
- Sois bienveillant : voir le [code de conduite](CODE_OF_CONDUCT.fr.md).

## Installer et compiler

Tout est dans [docs/development.fr.md](docs/development.fr.md). En bref : lance
`scripts\setup.ps1` une fois, puis compile depuis la console ouverte par `scripts\dev.bat` :

```powershell
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
build\debug\src\app\hurbex.exe --demo
```

## Règles de code

- C++20, MSVC, avertissements traités comme des erreurs (`/W4 /WX`), style de `.clang-format`
  (appliqué à l'enregistrement dans VS Code).
- Pas de `new` / `delete` bruts : `std::unique_ptr`, `std::vector` et les conteneurs standard.
- Respecter les couches : `src/core` n'inclut rien de Windows, de RmlUi, de SQLite ni de Supabase ;
  les modules se parlent par événements ; les modèles de vue n'ont pas de logique métier.
- L'interface n'attend jamais le disque ni le réseau.
- Aucun texte en dur : chaque texte affiché va dans `ui/i18n/en.json` **et** `ui/i18n/fr.json`.
- Chaque son ou image ajouté a sa licence listée (`assets/sfx/LICENCES.md`, `assets/images/LICENCES.md`).
- Commentaires et documentation en anglais (avec la version française des documents).

### Où mettre quoi

| Je veux ajouter… | Dossier |
|---|---|
| un type du domaine, un événement, un port | `src/core` |
| de la logique (bibliothèque, sessions, sauvegardes…) | `src/services/<fonction>` |
| détecter / lancer les jeux d'une boutique | `src/platforms/<boutique>` |
| parler à Windows, SQLite, au réseau, au son | `src/adapters/<technique>` |
| une table en ligne, une règle d'accès ou une fonction serveur | `supabase/migrations`, `supabase/functions` |
| un écran | `ui/screens` + `ui/styles` + `src/ui` |
| un texte affiché | `ui/i18n/en.json` et `fr.json` |
| un son | `assets/sfx/<ui/launch/notify>` + `assets/sfx/LICENCES.md` |
| un test | `tests/` |

Recettes pas à pas (une boutique, un écran, un texte, un son, un réglage) :
[docs/development.fr.md](docs/development.fr.md#8-recettes).

## Tests

- Chaque correction vient avec un test qui échoue sans elle ; chaque nouvelle règle vient avec des tests.
- Utilise les faux de `tests/fakes/` : un test n'a besoin d'aucune vraie boutique, d'aucun vrai
  jeu ni d'Internet.
- `ctest --preset debug` doit être vert avant d'ouvrir une pull request. La CI compile aussi avec
  AddressSanitizer et lance clang-tidy.
- Pour un changement visible, vérifie-le à l'écran avec `hurbex.exe --demo` et ajoute une capture
  à la pull request.

## Commits et pull requests

- Un commit par étape qui marche, en anglais, au format `type: résumé`, par exemple
  `fix: show the game covers on the profile share card`.
  Types : `feat`, `fix`, `test`, `docs`, `refactor`, `build`, `chore`.
- Une pull request par sujet, assez petite pour être relue. Dis ce qui a changé, pourquoi, et
  comment tu l'as vérifié (tests, écran).
- Un changement de comportement ou d'organisation du code met à jour la documentation dans les
  **deux** langues (`docs/nom.md` et `docs/nom.fr.md`).

## Traductions

Les textes de l'interface sont dans `ui/i18n/`. Pour corriger une traduction, modifie le fichier
JSON. D'autres langues d'interface sont prévues après la v1.3 (voir la feuille de route) : ouvre
une issue pour t'organiser avant de commencer.

## Outils de code par IA

Chacun est libre d'utiliser les outils qu'il veut, y compris n'importe quelle IA, à deux
conditions : le résultat ne nuit pas au projet (il suit les règles ci-dessus, sa licence permet de
le publier sous MIT), et **tu es capable d'expliquer ce que tu proposes** — ce que ça fait,
pourquoi, et comment tu l'as vérifié. Une pull request dont l'auteur ne peut pas répondre aux
questions n'est pas fusionnée.

[AGENTS.md](AGENTS.md) donne aux outils d'IA les règles du projet (Claude Code le lit par
`CLAUDE.md`). Tu restes responsable du code que tu proposes : lis-le, compile-le, teste-le.

## Licence

En contribuant, tu acceptes que ta contribution soit publiée sous la [licence MIT](LICENSE) du projet.
