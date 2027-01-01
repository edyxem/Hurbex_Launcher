[English](privacy.md) · **Français**

# Politique de confidentialité

*Dernière mise à jour : 1er janvier 2027 — Hurbex v1.1.*

Hurbex est local d'abord : ta bibliothèque, ton temps de jeu et tes sauvegardes restent sur ton
PC, sauf si tu choisis de montrer les deux premiers à tes amis. Cette politique dit ce qui reste sur le PC, ce qui part en ligne, pourquoi, et quels sont tes
droits. Le même texte est dans le logiciel (Paramètres → À propos). Les mentions légales sont dans
[legal.fr.md](legal.fr.md).

## 1. Qui est responsable

Hurbex est édité par **edyxem**, développeur indépendant, projet personnel et gratuit.
Contact pour toute question sur tes données : **contact.hurbex@protonmail.com**.

Hurbex n'a ni publicité, ni pistage, ni statistiques d'utilisation, ni cookies. Le projet ne vend et
ne partage aucune donnée.

## 2. Seulement sur ton PC

Tout ce qui suit est dans `%LOCALAPPDATA%\Hurbex` et ne quitte pas le PC, sauf ce que tu choisis
toi-même de montrer à tes amis (partie 4). Personne d'autre que toi, pas même l'éditeur, n'y a accès.

| Quoi | Où |
|---|---|
| Ta bibliothèque : jeux installés, favoris, jeux masqués, collections, ordre des cartes | `hurbex.db` (SQLite) |
| Temps de jeu, sessions, FPS, notes (« Où j'en étais »), badges, XP, réglages, notifications | `hurbex.db` |
| Jaquettes et bannières téléchargées ou choisies par toi | `covers\` |
| Copies des sauvegardes de tes jeux | `saves\` |
| Copie de secours de la bibliothèque, faite une fois par jour | `hurbex.db.bak` |
| Journal technique : ce que Hurbex a fait et ce qui a échoué, sans le nom d'un jeu, d'un ami ni ton e-mail | `hurbex.log` |
| Mises à jour d'Hurbex téléchargées | `updates\` |

Pour détecter tes jeux, Hurbex **lit** les fichiers locaux et les entrées du registre de tes
boutiques. Il ne les modifie jamais, sauf les entrées de démarrage Windows d'un launcher, et
seulement quand tu le demandes.

Pour compter le temps d'un jeu lancé sans Hurbex, il regarde, quand une fenêtre passe au premier
plan, si son programme est l'un de tes jeux installés. Rien sur tes autres programmes n'est gardé ni
envoyé. Cela se désactive (Paramètres → Jeu et performances).

Tu peux exporter toutes tes données en JSON et CSV (Paramètres), et les effacer avec « Supprimer
toutes mes données » (Paramètres) ou en supprimant le dossier `%LOCALAPPDATA%\Hurbex`. La désinstallation garde ce dossier, pour qu'une réinstallation
retrouve ta bibliothèque.

## 3. Ce qui part en ligne, pourquoi, et comment l'arrêter

### Infos des jeux et jaquettes (désactivable)

Quand le réglage **« Récupérer jaquettes et infos sur Internet »** est activé, Hurbex demande à la
fonction serveur du projet (hébergée par Supabase dans l'Union européenne), une fois par jeu, son
nom, sa description, ses genres, sa jaquette et sa bannière. La demande contient seulement :

- le nom du jeu, sa boutique et son identifiant dans la boutique (par exemple `steam` et `570`) ;
- la langue de l'interface (`en` ou `fr`).

Un jeu ajouté depuis un dossier n'a pas de boutique : seul son nom est envoyé. Jusqu'à la version
1.0.3, le chemin de son programme était envoyé comme identifiant, par erreur ; depuis la 1.0.4, il
ne quitte plus ton PC.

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
techniques, selon leurs propres règles ; le projet ne la relie à rien.

La fonction serveur du projet compte combien de nouvelles fiches de jeux une même adresse demande
en une heure, pour que personne ne puisse épuiser ses quotas. Elle garde une empreinte de
l'adresse, pas l'adresse elle-même, effacée au bout d'un jour, et ne la relie à rien d'autre.

## 4. Compte, amis et groupes (version 1.1, facultatif)

Hurbex marche sans compte. Rien de cette partie n'existe tant que tu n'en crées pas un toi-même, et
tes notes et tes sauvegardes restent sur ton PC même avec un compte. Ta bibliothèque et ton temps de
jeu aussi, sauf si tu les rends publics toi-même (Paramètres → Compte) : les deux sont privés au départ.

| Quoi | Qui peut le voir |
|---|---|
| Connexion par e-mail : ton e-mail, et une empreinte de ton mot de passe. Le mot de passe lui-même n'est jamais gardé, ni par Hurbex ni par le serveur | Personne d'autre |
| Connexion Discord : ce que la page de Discord t'annonce avant que tu acceptes (ton identifiant, ton pseudo, ton avatar et ton e-mail). Hurbex ne voit jamais ton mot de passe Discord. Ton pseudo et ta photo sont d'abord repris de Discord ; tu peux changer les deux | Personne d'autre ne voit ton identifiant Discord ni ton e-mail. Ton pseudo et ta photo : voir plus bas |
| Photo (facultative) : une petite copie (256 px) sans les informations cachées du fichier (lieu, appareil) | Tes amis et les membres de tes groupes. La retirer l'efface du serveur |
| Profil : pseudo, courte bio, couleur, niveau | Tes amis et les joueurs avec qui une demande est en cours. Les autres ne te trouvent qu'en tapant ton pseudo exact |
| Amitiés et demandes | Les deux joueurs |
| Le jeu auquel tu joues, depuis quand | Tes amis, et seulement tant que tu le partages. Un jeu que tu masques à tes amis n'est jamais envoyé |
| Ta bibliothèque, seulement si tu la rends publique : le nom de tes jeux installés, jamais ceux que tu as masqués ou cachés à tes amis | Tes amis (et ta page de joueur, si tu l'actives). De retour en privé : effacée du serveur |
| Tes infos, seulement si tu les rends publiques : niveau, temps de jeu total, nombre de badges | Tes amis (et ta page de joueur, si tu l'actives). De retour en privé : effacées du serveur |
| Ta page de joueur (`hurbex.games/profil`), seulement si tu l'actives : ton pseudo, et ta bibliothèque et tes infos si elles sont publiques. Jamais ta photo | Toute personne qui a le lien, même sans compte. La désactiver ferme ce lien pour toujours |
| Messages et invitations, parties prévues | Les joueurs concernés ; dans un groupe, ses membres |
| Les joueurs que tu as bloqués | Toi seul. Hurbex ne le leur dit pas |
| Contre les abus : combien de messages, de demandes ou d'invitations tu as envoyés dans la dernière minute, heure ou journée. Des nombres seulement, ni les textes ni les destinataires | Personne |

- **Où** : chez Supabase, dans l'Union européenne. Le serveur contrôle chaque lecture : un joueur ne
  reçoit que ses données et ce que ses amis partagent.
- **Les messages** voyagent chiffrés, mais pas de bout en bout : le serveur les garde lisibles,
  l'éditeur pourrait donc techniquement y accéder. Ils ne servent à rien d'autre qu'à être montrés
  aux joueurs concernés. N'y mets ni mot de passe, ni numéro de carte bancaire.
- **Supprimer un message** : clique sur un des tiens, puis « Supprimer pour tous ». Son texte est
  effacé du serveur tout de suite, et de l'écran des autres dès que leur Hurbex l'apprend. Pendant 30
  jours, le serveur garde son numéro, sans le texte, pour prévenir les PC qui étaient éteints.
- **Combien de temps** : jusqu'à ce que tu les supprimes ou que tu supprimes ton compte. Supprimer
  un compte supprime tout de suite son profil, sa photo, ses amitiés, ses messages (aussi chez ceux
  qui les ont reçus), ses invitations, ses parties prévues, ses blocages et ces nombres.
- **Supprimer ton compte** : Paramètres → Compte → « Supprimer mon compte ». Ce qui est sur ton PC ne
  change pas. L'autorisation que tu as donnée à Hurbex chez Discord se retire dans les réglages de
  Discord. Sans accès à Hurbex, écris à **contact.hurbex@protonmail.com** depuis l'adresse e-mail du compte.
- **Sur ton PC** : la connexion est gardée dans `account.dat`, chiffré par Windows pour ta session
  seulement. Te déconnecter l'efface. Un message écrit sans connexion attend dans la base d'Hurbex,
  sur ton PC, jusqu'à son envoi, même si tu te déconnectes entre-temps.

**Pourquoi** : te donner le compte et les amis que tu demandes en t'inscrivant. **Pour l'arrêter** :
déconnecte-toi, ou supprime le compte.

### Notifications

Elles sont faites sur ton PC. Une notification de Windows montre qui t'écrit ou t'invite, jamais le
texte du message. Elles se désactivent (Paramètres → Animations et sons).

## 5. Ce qu'Hurbex ne fait jamais

- Demander ou garder un mot de passe de boutique.
- Lire ou envoyer la liste des jeux que tu possèdes sans les avoir installés.
- Injecter quoi que ce soit dans un jeu, ou contourner un anti-triche, une connexion ou une protection.
- Vendre, partager ou analyser tes données pour de la publicité.
- Mettre une clé secrète dans l'appli : les clés d'API restent sur le serveur.

## 6. Tes droits

Tu as le droit de savoir quelles données te concernent, de les recevoir, de les corriger, de les
effacer et de t'opposer à leur traitement. Pour les données de ton PC, tu le fais toi-même : export
dans les Paramètres, effacement en supprimant le dossier. Ton compte se supprime dans Paramètres →
Compte. Pour le reste, écris à
**contact.hurbex@protonmail.com** ; une réponse est donnée sous un mois.

Hurbex est édité depuis la Côte d'Ivoire : la loi ivoirienne n° 2013-450 relative à la protection
des données à caractère personnel s'applique, et tu peux saisir l'**ARTCI** (Autorité de
Régulation des Télécommunications/TIC de Côte d'Ivoire). Si tu vis dans l'Union européenne, le
RGPD te protège aussi, et tu peux saisir l'autorité de ton pays (en France, la CNIL).

## 7. Changements

Si cette politique change, la date en haut change, et le journal des changements d'Hurbex le dit.
Tout changement qui enverrait de nouvelles données en ligne sera désactivé tant que tu ne l'auras
pas accepté.
