# Boîte à outils PocketBook - version 1.5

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
- **Vider les caches** : suppression du contenu de caches explicitement reconnus (Adobe, FBReader, CoolReader, DjVu, caches applicatifs `applications/*/cache` et `*/data/cache`). Le dossier `/mnt/ext1/system/cache` n'est plus vidé en entier : les métadonnées Legimi, l'état de lecture, les réglages, les livres et les documents sont conservés. Le parcours et la suppression utilisent une pile itérative bornée (profondeur 14, 20 000 entrées maximum) au lieu d'une récursion illimitée.
- **Réinitialiser** : réglages de lecture, bibliothèque, réseaux Wi-Fi, écran d'accueil, interface globale (`global.cfg`), ou toutes les catégories. Chaque opération sauvegarde d'abord les fichiers concernés.
- **Restaurer une sauvegarde** : remet en place la dernière sauvegarde non restaurée. Les fichiers remplacés sont conservés dans le dossier `replaced` de la sauvegarde.
- **Purger les sauvegardes** : supprime définitivement l'historique des sauvegardes.
- **Éclairage** : luminosité, lumière chaude, activation/désactivation, préréglages et ouverture des réglages système.
- **Wi-Fi et réseau** : état détaillé (SSID, interface, IP, masque, passerelle, DNS, MAC, signal, débit), connexion, déconnexion, accès aux informations système et écran **Réseaux connus**. Cet écran démarre le gestionnaire réseau si nécessaire, exporte les profils avec `GetNetList()` vers un fichier temporaire sous `pbtoolkit`, puis se rabat sur `network.cfg` et sa sauvegarde `.back`. Les champs `security` sont interprétés (0 = ouvert, 3 = WPA/WPA2 personnel) et un réseau protégé sans clé exportée n'est plus affiché comme ouvert. Les secrets présents dans `network.cfg`, sa sauvegarde, la configuration de la carte SD, les dossiers réseau et les fichiers `wpa_supplicant.conf` connus sont recherchés, fusionnés par SSID et déchiffrés lorsqu'ils sont disponibles ; sinon l'écran indique explicitement que le gestionnaire réseau ne fournit pas la clé. En cas d'échec, un diagnostic (code `GetNetList`, état du gestionnaire, présence du fichier, secrets fusionnés) est affiché.
- **Batterie** : niveau, état, santé, technologie, tension, courant, température, charge et énergie issus de `/sys/class/power_supply`, avec limite de charge réglable de 40 à 100 % (préréglages 60, 70, 80, 85, 90, 95 et 100 %, boutons -5/+5). Sur les contrôleurs qui exposent un seuil inscriptible (`charge_control_end_threshold`, `charge_stop_threshold` ou `stop_charge_threshold`), la limite est appliquée par le matériel. Sur la plateforme B300, le pilote AXP n'expose aucun seuil : la limite enregistrée dans `settings.cfg` déclenche une alerte lorsque la batterie atteint le seuil pendant la charge, renouvelée au maximum toutes les 15 minutes.
- **Terminal** : saisie de commandes via le clavier tactile système, exécution par `/bin/sh -c` avec capture de stdout et stderr, sortie défilante, boutons « Relancer » et « Effacer », commandes locales `cd`, `pwd`, `clear`, `help`, `exit`, conservation du dossier courant et délai maximal de 10 secondes par commande.
- **Gestionnaire de fichiers** : navigation dans le stockage interne et la carte SD, affichage des fichiers cachés, tri par nom/taille/date, création de dossier ou de fichier vide, menu d'actions unique (ouvrir, renommer, copier, déplacer, supprimer, informations), presse-papiers, informations détaillées avec taille réelle des dossiers, et aperçu texte ou hexadécimal. Les dossiers contenant uniquement des éléments cachés ne sont plus présentés comme vides. Le bouton Retour remonte d'un dossier avant de revenir à l'accueil.
- **Interface e-ink légère** : fond clair, contraste élevé, faibles aplats, rafraîchissements partiels et rafraîchissement complet périodique. Le **mode sombre** suit l'inversion d'écran du système : l'application déclare `APP_CAPABILITY_SUPPORT_SCREEN_INVERSION` et se redessine sur `EVT_SCREEN_INVERSION_MODE_CHANGED`. Le panneau de contrôle système s'ouvre en faisant glisser le doigt de haut en bas depuis l'en-tête.
- **Informations système** : modèle, firmware, noyau, batterie détaillée et limite de charge, éclairage, mémoire, stockage, carte SD, réseau, système et durée de fonctionnement exacte (jours, heures, minutes, secondes).
- **Capture d'écran**, **rafraîchissement complet de l'écran**, **journal horodaté**, **redémarrage**, **extinction** et **à propos**.

## Sauvegardes et journal

- Dossier de données : `/mnt/ext1/system/pbtoolkit/`
- Sauvegardes : `/mnt/ext1/system/pbtoolkit/backups/<date>/`
- Réglages : `/mnt/ext1/system/pbtoolkit/settings.cfg`
- Journal : `/mnt/ext1/system/pbtoolkit/pbtoolkit.log`

Avant chaque réinitialisation, les fichiers concernés sont déplacés dans une nouvelle sauvegarde avec un fichier `manifest.txt`. La restauration remet les fichiers en place et marque la sauvegarde comme restaurée. La purge supprime tout le dossier `backups` ; utilisez-la avec prudence.

## Précautions

- La réinitialisation de l'interface globale déplace `global.cfg` : langue, thème, clavier, menus et associations peuvent revenir aux valeurs par défaut. L'interface peut repasser en anglais après redémarrage.
- Les catégories de réinitialisation reposent sur des chemins connus des firmwares 6.x. Si aucun fichier n'est trouvé, l'application le signale sans rien modifier.
- Après une réinitialisation ou une restauration, redémarrez l'appareil pour appliquer les changements.
- Les signaux KILL sont immédiats et peuvent faire perdre des données non enregistrées dans le processus ciblé.
- Dans le gestionnaire de fichiers, la suppression est définitive et récursive pour les dossiers ; les opérations de copie/déplacement remplacent la destination après confirmation.
- Sur B300, la limite de charge est une alerte logicielle : le pilote de charge ne permet pas de couper automatiquement la charge sans root.
- Le terminal exécute les commandes avec les droits de l'utilisateur `reader`. Les commandes longues sont interrompues après 10 secondes ; les sorties dépassant 64 Ko sont tronquées.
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
