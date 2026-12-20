# Boîte à outils PocketBook - version 1.1

Application native InkView pour liseuses PocketBook récentes, conçue et testée pour l'InkPad Color 3 (modèle 743K3, plateforme B300, firmware 6.8+).

## Fichiers livrés

- `PBToolkit.app` : exécutable ARM compilé pour la plateforme B300.
- `src/` : code source C complet.
- `Makefile` : compilation avec Zig et le SDK InkView 6.8.

## Installation

1. Copier `PBToolkit.app` dans le dossier `/mnt/ext1/applications/` de la liseuse, par exemple via un câble USB.
2. Débrancher proprement la liseuse puis la redémarrer si l'application n'apparaît pas immédiatement dans la liste des applications.
3. Ouvrir « Boîte à outils ».

L'application s'exécute avec les droits de l'utilisateur `reader` et ne nécessite ni root ni modification du firmware.

## Fonctions

- **Tâches et processus** : applications ouvertes, mémoire résidente, temps processeur, activation, fermeture, liste des processus et envoi des signaux TERM ou KILL.
- **Vider les caches** : suppression du contenu des dossiers de cache système et applicatifs uniquement. Les fichiers temporaires actifs de la liseuse, les réglages, les livres et les documents sont conservés.
- **Réinitialiser** : réglages de lecture, bibliothèque, réseaux Wi-Fi, écran d'accueil, interface globale (`global.cfg`), ou toutes les catégories. Chaque opération sauvegarde d'abord les fichiers concernés.
- **Restaurer une sauvegarde** : remet en place la dernière sauvegarde non restaurée. Les fichiers remplacés sont conservés dans le dossier `replaced` de la sauvegarde.
- **Purger les sauvegardes** : supprime définitivement l'historique des sauvegardes.
- **Éclairage** : luminosité, lumière chaude, activation/désactivation, préréglages et ouverture des réglages système.
- **Wi-Fi et réseau** : état détaillé (SSID, interface, IP, masque, passerelle, DNS, MAC, signal, débit), connexion, déconnexion, accès aux informations système et écran **Réseaux connus** affichant les profils mémorisés et leurs mots de passe déchiffrés sur l'appareil.
- **Interface e-ink légère** : fond clair, contraste élevé, faibles aplats, rafraîchissements partiels et rafraîchissement complet périodique.
- **Informations système** : modèle, firmware, noyau, batterie, éclairage, mémoire, stockage, carte SD, réseau, système et durée de fonctionnement exacte (jours, heures, minutes, secondes).
- **Capture d'écran**, **rafraîchissement complet de l'écran**, **journal horodaté**, **redémarrage**, **extinction** et **à propos**.

## Sauvegardes et journal

- Dossier de données : `/mnt/ext1/system/pbtoolkit/`
- Sauvegardes : `/mnt/ext1/system/pbtoolkit/backups/<date>/`
- Journal : `/mnt/ext1/system/pbtoolkit/pbtoolkit.log`

Avant chaque réinitialisation, les fichiers concernés sont déplacés dans une nouvelle sauvegarde avec un fichier `manifest.txt`. La restauration remet les fichiers en place et marque la sauvegarde comme restaurée. La purge supprime tout le dossier `backups` ; utilisez-la avec prudence.

## Précautions

- La réinitialisation de l'interface globale déplace `global.cfg` : langue, thème, clavier, menus et associations peuvent revenir aux valeurs par défaut. L'interface peut repasser en anglais après redémarrage.
- Les catégories de réinitialisation reposent sur des chemins connus des firmwares 6.x. Si aucun fichier n'est trouvé, l'application le signale sans rien modifier.
- Après une réinitialisation ou une restauration, redémarrez l'appareil pour appliquer les changements.
- Les signaux KILL sont immédiats et peuvent faire perdre des données non enregistrées dans le processus ciblé.
- Le redémarrage et l'extinction utilisent les API système InkView (`iv_ipc_request` et `PowerOff`). Le code de succès IPC (`MSG_OK`) est traité comme une demande acceptée, sans faux message d'échec ; en cas de refus, un message l'indique.
- L'écran « Réseaux connus » déchiffre les mots de passe Wi-Fi de l'appareil courant : il est sensible, ne le partagez pas.

## Compilation

Prérequis : Python 3 avec Zig (`python3 -m ziglang`) et le dépôt du SDK à l'emplacement `../pb-libinkview` par rapport au dossier du projet.

```sh
make
```

Pour nettoyer :

```sh
make clean
```

La cible utilisée est `arm-linux-gnueabi.2.23`, avec le SDK 6.8/B300, les drapeaux `-fsigned-char -D_GNU_SOURCE -DPB_SDK_VERSION=608` et l'édition de liens avec `libinkview.so`.
