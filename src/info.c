#include "app.h"

Content content;

void build_info(void)
{
    content_begin(&content, 0, BASE * 3 / 2);
    content_add(&content, "APPAREIL", 1);
    content_line(&content, "Modèle : %s", safe_str(GetDeviceModel()));
    content_line(&content, "Type matériel : %s", safe_str(GetHardwareType()));
    content_line(&content, "Numéro de série : %s", safe_str(GetSerialNumber()));
    content_line(&content, "Firmware : %s", safe_str(GetSoftwareVersion()));
    struct utsname un;
    if (uname(&un) == 0) content_line(&content, "Noyau : %s %s (%s)", un.sysname, un.release, un.machine);
    content_add(&content, "\n", 0);
    content_add(&content, "ÉCRAN", 1);
    content_line(&content, "Résolution : %d x %d px", W, H);
    const char *orient = "Portrait";
    switch (GetOrientation()) {
        case 1: orient = "Paysage (90)"; break;
        case 2: orient = "Paysage (270)"; break;
        case 3: orient = "Portrait (180)"; break;
        default: break;
    }
    content_line(&content, "Orientation : %s", orient);
    content_add(&content, "\n", 0);
    content_add(&content, "ALIMENTATION", 1);
    BatteryInfo bi;
    int brc = battery_read_info(&bi);
    int bpct = (brc == 0) ? bi.capacity : GetBatteryPower();
    if (bpct < 0) bpct = 0;
    content_line(&content, "Batterie : %d %% (%s)", bpct, IsCharging() ? "en charge" : "sur batterie");
    if (brc == 0) {
        content_line(&content, "État batterie : %s", battery_status_label(bi.status));
        if (bi.health[0]) content_line(&content, "Santé : %s - technologie : %s", bi.health, bi.technology[0] ? bi.technology : "inconnue");
        if (bi.has_voltage) content_line(&content, "Tension : %ld,%02ld V", bi.voltage_uv / 1000000, ((bi.voltage_uv < 0 ? -bi.voltage_uv : bi.voltage_uv) % 1000000) / 10000);
        if (bi.has_temp) content_line(&content, "Température : %ld,%ld °C", bi.temp_dc / 10, (bi.temp_dc < 0 ? -bi.temp_dc : bi.temp_dc) % 10);
    }
    if (bat_limit_pct >= 100) content_line(&content, "Limite de charge : désactivée");
    else content_line(&content, "Limite de charge : %d %% (%s)", bat_limit_pct, bat_limit_hardware ? "appliquée par le matériel" : "alerte logicielle");
    int fl = GetFrontlightState();
    if (fl != INT_MIN) {
        if (GetFrontlightColor() >= 0) {
            content_line(&content, "Éclairage : %d %% - lumière chaude %d %% (%s)", fl_bright(), fl_warm(), fl_enabled() ? "activé" : "désactivé");
        } else {
            content_line(&content, "Éclairage : %d %% (%s)", fl_bright(), fl_enabled() ? "activé" : "désactivé");
        }
    } else {
        content_line(&content, "Éclairage : non pris en charge");
    }
    content_add(&content, "\n", 0);
    content_add(&content, "MÉMOIRE ET STOCKAGE", 1);
    long long mt = 0, ma = 0;
    char b1[64], b2[64], b3[64];
    if (get_meminfo(&mt, &ma) == 0) {
        fmt_bytes((mt - ma) * 1024LL, b1, sizeof(b1));
        fmt_bytes(mt * 1024LL, b2, sizeof(b2));
        fmt_bytes(ma * 1024LL, b3, sizeof(b3));
        content_line(&content, "RAM : %s utilisés sur %s (libre : %s)", b1, b2, b3);
    } else {
        content_line(&content, "RAM : indisponible");
    }
    long long st = 0, sf = 0;
    if (storage_info("/mnt/ext1", &st, &sf) == 0) {
        fmt_bytes(sf, b1, sizeof(b1));
        fmt_bytes(st, b2, sizeof(b2));
        content_line(&content, "Stockage interne : %s libres sur %s", b1, b2);
    }
    if (IsSDinserted() && storage_info("/mnt/ext2", &st, &sf) == 0) {
        fmt_bytes(sf, b1, sizeof(b1));
        fmt_bytes(st, b2, sizeof(b2));
        content_line(&content, "Carte SD : %s libres sur %s", b1, b2);
    } else {
        content_line(&content, "Carte SD : non insérée");
    }
    content_add(&content, "\n", 0);
    content_add(&content, "RÉSEAU", 1);
    NetDetails nd;
    get_net_details(&nd);
    content_line(&content, "État : %s", net_state_label(nd.state));
    content_line(&content, "Réseau : %s", nd.ssid[0] ? nd.ssid : "-");
    content_line(&content, "Adresse IP : %s", nd.ip[0] ? nd.ip : "-");
    content_line(&content, "Passerelle : %s", nd.gw[0] ? nd.gw : "-");
    content_line(&content, "DNS : %s", nd.dns[0] ? nd.dns : "-");
    content_line(&content, "Adresse MAC : %s", nd.mac[0] ? nd.mac : "-");
    if (nd.signal >= 0) content_line(&content, "Signal : %d / 5", nd.signal);
    content_add(&content, "\n", 0);
    content_add(&content, "SYSTÈME", 1);
    content_line(&content, "Utilisateur : uid %d", (int)getuid());
    content_line(&content, "Processus : PID %d", (int)getpid());
    int ntasks = 0;
    if (MultitaskingSupported()) {
        int ids[64];
        int n = GetTaskList(ids, 64);
        if (n > 0) ntasks = n;
    }
    content_line(&content, "Tâches ouvertes : %d", ntasks);
    double up = 0;
    char ubuf[128];
    if (read_file("/proc/uptime", ubuf, sizeof(ubuf)) > 0 && sscanf(ubuf, "%lf", &up) == 1) {
        fmt_duration((long)(up + 0.5), b1, sizeof(b1));
        content_line(&content, "Temps de fonctionnement : %s", b1);
    } else {
        content_line(&content, "Temps de fonctionnement : indisponible");
    }
    time_t now = time(NULL);
    struct tm tm;
    localtime_r(&now, &tm);
    char dt[64];
    strftime(dt, sizeof(dt), "%d/%m/%Y %H:%M", &tm);
    content_line(&content, "Date : %s", dt);
}

void build_about(void)
{
    content_begin(&content, 0, BASE * 3 / 2);
    content_add(&content, APP_TITLE " - version " APP_VERSION, 1);
    content_add(&content, "Application native InkView conçue pour les liseuses PocketBook récentes, notamment l'InkPad Color 3 (modèle 743K3, plateforme B300).", 0);
    content_add(&content, "\n", 0);
    content_add(&content, "FONCTIONS", 1);
    content_add(&content, "- Gestionnaire de tâches avancé : applications ouvertes, mémoire, activation, fermeture et processus système avec signaux TERM/KILL.", 0);
    content_add(&content, "- Vidage sûr des caches applicatifs et des lecteurs, sans supprimer les métadonnées Legimi, l'état de lecture, les réglages ni les livres.", 0);
    content_add(&content, "- Réinitialisations ciblées : réglages de lecture, bibliothèque, Wi-Fi, écran d'accueil et interface globale.", 0);
    content_add(&content, "- Éclairage : luminosité et lumière chaude, activation et désactivation.", 0);
    content_add(&content, "- Wi-Fi : état, adresse IP, passerelle, DNS, MAC, signal et détail des réseaux connus via le gestionnaire réseau et le fichier de configuration. Les réseaux protégés ne sont plus présentés à tort comme ouverts, et les secrets disponibles dans network.cfg sont fusionnés par SSID.", 0);
    content_add(&content, "- Batterie : niveau, santé, tension, courant, température, charge et énergie, avec limite de charge réglable. Si le contrôleur n'expose pas de seuil modifiable, une alerte logicielle prévient lorsque la limite est atteinte.", 0);
    content_add(&content, "- Terminal intégré : saisie de commandes avec le clavier tactile, sortie stdout/stderr, dossier courant conservé, délai maximal de 10 secondes par commande.", 0);
    content_add(&content, "- Gestionnaire de fichiers : navigation, fichiers cachés, tri, création, renommage, copie, déplacement, suppression, presse-papiers, informations détaillées et aperçu texte ou hexadécimal.", 0);
    content_add(&content, "- Informations système détaillées (dont la durée exacte de fonctionnement en jours, heures, minutes et secondes), capture d'écran, rafraîchissement complet de l'écran et journal des actions.", 0);
    content_add(&content, "\n", 0);
    content_add(&content, "SAUVEGARDES ET SÉCURITÉ", 1);
    content_add(&content, "Avant chaque réinitialisation, les fichiers concernés sont déplacés dans une sauvegarde située dans :", 0);
    content_add(&content, BACKUP_DIR, 0);
    content_add(&content, "Chaque sauvegarde contient un manifeste et peut être restaurée depuis l'écran « Réinitialiser ». Les fichiers remplacés lors d'une restauration sont conservés dans le dossier « replaced ».", 0);
    content_add(&content, "Aucun livre, document ou dossier personnel n'est supprimé par les réinitialisations ciblées. La réinitialisation de l'interface globale (global.cfg) peut remettre la langue, le thème, le clavier et l'apparence aux valeurs par défaut.", 0);
    content_add(&content, "\n", 0);
    content_add(&content, "UTILISATION", 1);
    content_add(&content, "- Touchez une action sur l'écran d'accueil.", 0);
    content_add(&content, "- Faites glisser votre doigt vers le haut ou le bas pour faire défiler les listes et les textes.", 0);
    content_add(&content, "- Le bouton « < Retour » ou le bouton Retour de l'appareil revient à l'écran d'accueil. Appuyez à nouveau dessus depuis l'accueil pour quitter l'application.", 0);
    content_add(&content, "- Dans le gestionnaire de tâches, touchez une application pour l'activer ou la fermer ; touchez un processus pour lui envoyer un signal.", 0);
    content_add(&content, "- Dans le gestionnaire de fichiers, touchez un élément pour ouvrir ses actions ; utilisez la barre d'outils pour le tri, les fichiers cachés, le presse-papiers et la création d'éléments.", 0);
    content_add(&content, "- Sur l'écran Éclairage, les boutons -10, -1, +1 et +10 ajustent la valeur ; les boutons 0 à 100 sont des préréglages. Vous pouvez aussi toucher la barre de réglage.", 0);
    content_add(&content, "- Sur l'écran Wi-Fi et réseau, le bouton « Réseaux connus » affiche les profils enregistrés et déchiffre leurs mots de passe pour cet appareil. Ne partagez pas cet écran.", 0);
    content_add(&content, "- Sur l'écran Batterie, touchez un préréglage (60 à 100 %) ou les boutons -5/+5 pour régler la limite de charge.", 0);
    content_add(&content, "- Sur l'écran Terminal, touchez la barre de commande ou appuyez sur OK. « Relancer » répète la dernière commande et « Effacer » vide la sortie.", 0);
    content_add(&content, "- Après une réinitialisation ou une restauration, redémarrez l'appareil pour appliquer les changements.", 0);
    content_add(&content, "\n", 0);
    content_add(&content, "LIMITES ET PRÉCAUTIONS", 1);
    content_add(&content, "L'application s'exécute avec les droits de l'utilisateur « reader » : elle ne modifie pas les fichiers système protégés et ne nécessite aucun accès root. Le redémarrage et l'extinction passent par les API système InkView.", 0);
    content_add(&content, "Certaines catégories de réinitialisation reposent sur des chemins de fichiers connus des firmwares 6.x. Si une catégorie ne trouve aucun fichier, elle le signale sans rien modifier. Vérifiez toujours le contenu de la sauvegarde avant de purger les sauvegardes.", 0);
    content_add(&content, "Les captures d'écran sont enregistrées par le système dans le dossier « screens » du stockage interne. L'interface privilégie un rendu e-ink clair, à fort contraste et à faible encrage, avec des rafraîchissements partiels et un rafraîchissement complet périodique pour limiter le marquage.", 0);
    content_add(&content, "\n", 0);
    content_add(&content, "JOURNAL", 1);
    content_add(&content, "Toutes les actions importantes (réinitialisations, cache, tâches, signaux, Wi-Fi, redémarrage) sont horodatées dans :", 0);
    content_add(&content, LOG_FILE, 0);
}

void build_log(void)
{
    content_begin(&content, 1, BASE * 6 / 5);
    char *buf = (char *)malloc(20000);
    if (!buf) {
        content_add(&content, "Mémoire insuffisante.", 0);
        return;
    }
    int n = read_tail(LOG_FILE, buf, 20000, 14000);
    if (n <= 0 || buf[0] == 0) {
        content_add(&content, "Aucune action enregistrée pour le moment.", 0);
    } else {
        content_add(&content, buf, 0);
    }
    free(buf);
}
