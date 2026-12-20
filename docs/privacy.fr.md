[English](privacy.md) · **Français**

# Politique de confidentialité

*Dernière mise à jour : 29 novembre 2026 — Hurbex v1.0.*

Hurbex est local d'abord : ta bibliothèque, ton temps de jeu et tes sauvegardes restent sur ton
PC. Cette politique dit ce qui reste sur le PC, ce qui part en ligne, pourquoi, et quels sont tes
droits. Le même texte est dans le logiciel (Paramètres → À propos). Les mentions légales sont dans
[legal.fr.md](legal.fr.md).

## 1. Qui est responsable

Hurbex est édité par **edyxem**, développeur indépendant, projet personnel et gratuit.
Contact pour toute question sur tes données : **contact.hurbex@protonmail.com**.

Hurbex n'a ni publicité, ni pistage, ni statistiques d'utilisation, ni cookies. Le projet ne vend et
ne partage aucune donnée.

## 2. Seulement sur ton PC

Tout ce qui suit est dans `%LOCALAPPDATA%\Hurbex` et ne quitte jamais le PC. Personne d'autre que
toi, pas même l'éditeur, n'y a accès.

| Quoi | Où |
|---|---|
| Ta bibliothèque : jeux installés, favoris, jeux masqués, collections, ordre des cartes | `hurbex.db` (SQLite) |
| Temps de jeu, sessions, FPS, notes (« Où j'en étais »), badges, XP, réglages, widgets d'actualités, flux personnalisés, favoris de sites et actions sur les articles | `hurbex.db` |
| Titres, sources, dates, URL des miniatures fournies par les flux et liens des articles en cache | `hurbex.db` |
| Jaquettes et bannières téléchargées ou choisies par toi | `covers\` |
| Miniatures d'actualités en cache | `news\images\` |
| Copies des sauvegardes de tes jeux | `saves\` |
| Mises à jour d'Hurbex téléchargées | `updates\` |

Pour détecter tes jeux, Hurbex **lit** les fichiers locaux et les entrées du registre de tes
boutiques. Il ne les modifie jamais, sauf les entrées de démarrage Windows d'un launcher, et
seulement quand tu le demandes.

Tu peux exporter toutes tes données en JSON et CSV (Paramètres), et les effacer en supprimant le
dossier `%LOCALAPPDATA%\Hurbex`. La désinstallation garde ce dossier, pour qu'une réinstallation
retrouve ta bibliothèque.

## 3. Ce qui part en ligne, pourquoi, et comment l'arrêter

### Infos des jeux et jaquettes (désactivable)

Quand le réglage **« Récupérer jaquettes et infos sur Internet »** est activé, Hurbex demande à la
fonction serveur du projet (hébergée par Supabase dans l'Union européenne), une fois par jeu, son
nom, sa description, ses genres, sa jaquette et sa bannière. La demande contient seulement :

- le nom du jeu, sa boutique et son identifiant dans la boutique (par exemple `steam` et `570`) ;
- la langue de l'interface (`en` ou `fr`).

Elle ne contient aucun compte, aucun identifiant de toi ou de ton PC, et rien sur ton temps de jeu.
La fonction serveur interroge la boutique Steam, IGDB et SteamGridDB ; quand la description n'est
pas dans ta langue, elle la fait traduire par MyMemory. Ces services reçoivent la demande du
serveur, pas la tienne : ils ne voient ni ton adresse IP, ni rien sur toi. Les traductions des
descriptions (des textes publics) sont gardées sur le serveur pour tous les joueurs. Hurbex
télécharge ensuite les images depuis leurs hébergeurs (Steam, IGDB, SteamGridDB). Les réponses
sont gardées sur ton PC : chaque jeu n'est demandé qu'une fois.

**Pourquoi** : afficher ta bibliothèque avec ses images et ses descriptions, le service que tu
demandes en activant ce réglage. **Pour l'arrêter** : désactive le réglage ; sans connexion non
plus, Hurbex ne fait aucune demande.

### v1 — écrans d'actualités (à la demande)

La rubrique « À la une » de l'Accueil lit ses articles en cache local. Hurbex demande les flux
RSS/Atom publics uniquement quand tu ouvres Alertes ou la page À la une. Les requêtes n'envoient ni
compte, ni bibliothèque de jeux, ni identifiant du joueur. Hurbex garde les titres, noms des
médias, dates, catégories, liens HTTPS et URL de miniatures fournis par les flux ; les descriptions
et le texte intégral des articles sont ignorés. Les miniatures des flux sont téléchargées et mises
en cache localement. Les flux personnalisés, favoris de sites, préférences des widgets et actions
Enregistrer/Lire/Pas intéressé restent dans la base locale. Hurbex n'extrait pas le contenu des
sites. Les hébergeurs de flux et d'images voient ton adresse IP comme pour toute requête web ;
ouvrir un article ou un favori t'envoie sur le site dans ton navigateur système.

### Actualités des jeux dans la vue Rangée (désactivable)

Quand tu t'arrêtes sur un jeu Steam dans la vue Rangée, et que **« Récupérer jaquettes et infos sur
Internet »** est activé, Hurbex demande à l'API publique d'actualités de Steam (`api.steampowered.com`,
ISteamNews) les deux dernières annonces de ce jeu. La requête ne contient que le numéro Steam du
jeu (par exemple `208650`) : aucun compte, aucun identifiant de toi, rien sur ton temps de jeu.
Steam voit ton adresse IP, comme pour toute requête web. Hurbex garde les titres, dates et liens
pendant qu'il tourne ; en ouvrir un t'envoie sur Steam dans ton navigateur.

**Pourquoi** : te montrer les nouveautés du jeu choisi. **Pour l'arrêter** : désactive le réglage.

Tes **captures** affichées dans le même hub (captures Steam, captures de la Xbox Game Bar) sont lues
sur ton PC seulement ; de petites copies sont gardées dans le dossier `captures` d'Hurbex, et rien
à leur sujet ne part en ligne.

### Mises à jour d'Hurbex (désactivable)

Quand le réglage **« Rechercher les mises à jour »** est activé (il l'est par défaut), Hurbex demande
à GitHub, une fois au démarrage, quelle est la dernière version d'Hurbex (la page publique des
versions du projet). La demande ne contient rien sur toi, tes jeux ou ton PC. Une nouvelle version
est seulement affichée dans l'en-tête : Hurbex ne la télécharge depuis GitHub que si tu cliques
sur Installer, vérifie qu'elle est signée par le projet, puis l'installe. Jamais pendant une partie.

**Pourquoi** : te proposer les corrections et les nouveautés. **Pour l'arrêter** : désactive le
réglage.

### Ton adresse IP

Comme pour toute requête web, les serveurs que contacte ton PC (Supabase, GitHub, les hébergeurs
d'images) voient ton adresse IP. Ils peuvent la garder un court moment dans leurs journaux
techniques, selon leurs propres règles ; le projet ne s'en sert pas et ne la relie à rien.

La fonction serveur du projet compte combien de nouvelles fiches de jeux une même adresse demande
en une heure, pour que personne ne puisse épuiser ses quotas. Elle ne garde qu'une empreinte de
l'adresse (SHA-256, d'où l'on ne peut pas retrouver l'adresse), effacée au bout d'un jour, et ne la
relie à rien d'autre.

## 4. Plus tard : compte et amis (v1.1, facultatif)

Rien de ceci n'existe en v1.0. Cette politique sera mise à jour avant la v1.1, et Hurbex te le dira.
Ce qui est prévu, seulement si tu te connectes :

- **Connexion Discord** (OAuth2, sur la page de Discord dans ton navigateur) : ton identifiant, ton
  pseudo et ton avatar Discord, et la liste de tes serveurs Discord (pour suggérer des amis). Hurbex
  ne voit jamais ton mot de passe Discord.
- **Connexion par e-mail** : ton e-mail et ton mot de passe ne partent que vers Supabase Auth.
  Supabase garde ton e-mail et une empreinte du mot de passe, jamais le mot de passe lui-même.
- **Données en ligne** (Supabase, dans l'UE) : ton profil, tes amitiés, le jeu auquel tu joues
  (seulement si tu le partages), tes messages et invitations. Un joueur ne lit que ses données et
  ce que ses amis partagent.
- Tu pourras supprimer ton compte et ses données en ligne en un clic.

## 5. Ce qu'Hurbex ne fait jamais

- Demander ou garder un mot de passe de boutique.
- Lire ou envoyer la liste des jeux que tu possèdes sans les avoir installés.
- Injecter quoi que ce soit dans un jeu, ou contourner un anti-triche, une connexion ou une protection.
- Vendre, partager ou analyser tes données pour de la publicité.
- Mettre une clé secrète dans l'appli : les clés d'API restent sur le serveur.

## 6. Tes droits

Tu as le droit de savoir quelles données te concernent, de les recevoir, de les corriger, de les
effacer et de t'opposer à leur traitement. Pour les données de ton PC, tu le fais toi-même : export
dans les Paramètres, effacement en supprimant le dossier. Pour le reste, écris à
**contact.hurbex@protonmail.com** ; une réponse est donnée sous un mois.

Hurbex est édité depuis la Côte d'Ivoire : la loi ivoirienne n° 2013-450 relative à la protection
des données à caractère personnel s'applique, et tu peux saisir l'**ARTCI** (Autorité de
Régulation des Télécommunications/TIC de Côte d'Ivoire). Si tu vis dans l'Union européenne, le
RGPD te protège aussi, et tu peux saisir l'autorité de ton pays (en France, la CNIL).

## 7. Changements

Si cette politique change, la date en haut change, et le journal des changements d'Hurbex le dit.
Tout changement qui enverrait de nouvelles données en ligne sera désactivé tant que tu ne l'auras
pas accepté.
