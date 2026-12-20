#include "app.h"

void info_dialog(const char *title, const char *text)
{
    DialogSynchro(ICON_INFORMATION | DEF_BUTTON1, title, text, "OK", NULL, NULL);
}

int confirm_dialog(const char *title, const char *text, const char *ok_label)
{
    return DialogSynchro(ICON_QUESTION | DEF_BUTTON1, title, text, "Annuler", ok_label, NULL) == 2;
}

static char cache_dirs[64][PATH_MAX];
static char reset_paths[MAX_PATHS][PATH_MAX];

void do_reboot(void)
{
    log_line("Redémarrage demandé");
    draw_busy("Redémarrage en cours...", "L'appareil va redémarrer.");
    sync();
    long r = iv_ipc_request(MSG_REBOOT, 1, NULL, 0, 0);
    log_line("iv_ipc_request(MSG_REBOOT) = %ld", r);
    if (r == MSG_OK) {
        log_line("Redémarrage accepté par le système");
        sleep(10);
        log_line("Redémarrage toujours en attente");
        screen = SCR_HOME;
        go_home();
        return;
    }
    log_line("Échec du redémarrage (IPC=%ld)", r);
    char msg[256];
    snprintf(msg, sizeof(msg), "Le système a refusé la demande de redémarrage (code IPC : %ld).\n\nUtilisez le bouton d'alimentation ou redémarrez depuis les réglages système.", r);
    DialogSynchro(ICON_ERROR | DEF_BUTTON1, "Redémarrage", msg, "OK", NULL, NULL);
    screen = SCR_HOME;
    go_home();
}

void do_poweroff(void)
{
    log_line("Extinction demandée");
    draw_busy("Extinction en cours...", "L'appareil va s'éteindre.");
    sync();
    PowerOff();
    sleep(3);
    log_line("Extinction toujours en attente");
    screen = SCR_HOME;
    go_home();
}

void act_clear_cache(void)
{
    char (*dirs)[PATH_MAX] = cache_dirs;
    int nd = collect_cache_dirs(dirs, 64);
    ShowHourglass();
    long long size = 0;
    for (int i = 0; i < nd; i++) size += dir_size(dirs[i]);
    HideHourglass();
    char sz[64], msg[512];
    fmt_bytes(size, sz, sizeof(sz));
    if (nd == 0) {
        info_dialog("Vider les caches", "Aucun dossier de cache trouvé.");
        refresh_current();
        return;
    }
    snprintf(msg, sizeof(msg), "Caches applicatifs et caches des lecteurs\n\nTaille détectée : %s\n%d dossier(s) concerné(s).\n\nSeuls des dossiers de cache explicitement reconnus sont vidés (Adobe, FBReader, CoolReader, DjVu, caches applicatifs). Le dossier système complet, les métadonnées Legimi, l'état de lecture, les réglages, les livres et les documents sont conservés.\n\nVoulez-vous continuer ?", sz, nd);
    if (!confirm_dialog("Vider les caches", msg, "Vider")) {
        refresh_current();
        return;
    }
    draw_busy("Vidage du cache...", "Suppression des fichiers de cache.");
    ShowHourglass();
    sync();
    long long freed = 0;
    int errs = 0;
    for (int i = 0; i < nd; i++) {
        log_line("Nettoyage du cache : %s", dirs[i]);
        freed += dir_delete_contents(dirs[i], &errs);
    }
    sync();
    HideHourglass();
    char fz[64];
    fmt_bytes(freed, fz, sizeof(fz));
    log_line("Cache vidé : %s libérés, %d dossier(s), %d erreur(s)", fz, nd, errs);
    char res[512];
    snprintf(res, sizeof(res), "Espace libéré : %s\nDossiers traités : %d\nErreurs : %d\n\nLes caches seront reconstruits automatiquement si nécessaire.", fz, nd, errs);
    info_dialog("Caches vidés", res);
    screen = SCR_HOME;
    refresh_current();
}

void perform_reset(int id)
{
    char (*paths)[PATH_MAX] = reset_paths;
    int n = 0;
    collect_reset_paths(id, paths, &n);
    if (n == 0) {
        log_line("Réinitialisation %d : aucun fichier trouvé", id);
        info_dialog("Réinitialisation", "Aucun fichier de réglages trouvé pour cette catégorie.\n\nSelon la version du firmware, les fichiers peuvent porter d'autres noms ou se trouver ailleurs.");
        clamp_scroll();
        refresh_current();
        return;
    }
    const char *reason = "réinitialisation";
    switch (id) {
        case R_READING: reason = "réglages de lecture"; break;
        case R_LIBRARY: reason = "bibliothèque"; break;
        case R_WIFI: reason = "réseaux Wi-Fi"; break;
        case R_HOME: reason = "écran d'accueil"; break;
        case R_GLOBAL: reason = "interface globale"; break;
        case R_ALL: reason = "toutes catégories"; break;
        default: break;
    }
    draw_busy("Sauvegarde en cours...", "Les fichiers concernés sont déplacés.");
    char bdir[PATH_MAX];
    ShowHourglass();
    int moved = make_backup(reason, paths, n, bdir, sizeof(bdir));
    HideHourglass();
    if (moved < 0) {
        log_line("Échec sauvegarde pour %s", reason);
        info_dialog("Erreur", "Impossible de créer la sauvegarde. Aucune modification n'a été effectuée.");
        clamp_scroll();
        refresh_current();
        return;
    }
    if (moved == 0) {
        log_line("Réinitialisation %s : aucun fichier déplacé", reason);
        info_dialog("Réinitialisation", "Aucun fichier n'a pu être réinitialisé (peut-être déjà réinitialisé).");
        clamp_scroll();
        refresh_current();
        return;
    }
    const char *bname = strrchr(bdir, '/');
    bname = bname ? bname + 1 : bdir;
    log_line("Réinitialisation %s : %d élément(s) sauvegardé(s) dans %s", reason, moved, bname);
    char text[1024];
    snprintf(text, sizeof(text), "Réinitialisation effectuée : %d élément(s).\n\nSauvegarde créée : %s\n\nRedémarrez l'appareil pour appliquer les changements.", moved, bname);
    int r = DialogSynchro(ICON_INFORMATION | DEF_BUTTON1, "Réinitialisation", text, "Plus tard", "Redémarrer", NULL);
    if (r == 2) {
        do_reboot();
        return;
    }
    clamp_scroll();
    refresh_current();
}

void confirm_and_reset(int id)
{
    char title[128], text[1400], label[64];
    copy_str(label, sizeof(label), "Réinitialiser");
    switch (id) {
        case R_READING:
            copy_str(title, sizeof(title), "Réinitialiser les réglages de lecture");
            copy_str(text, sizeof(text), "Les réglages de lecture (marges, interlignes, préférences des lecteurs) seront déplacés vers une sauvegarde.\n\nVos livres et vos documents ne sont pas supprimés.");
            break;
        case R_LIBRARY:
            copy_str(title, sizeof(title), "Réinitialiser la bibliothèque");
            copy_str(text, sizeof(text), "L'index de la bibliothèque, les couvertures en cache et les données du gestionnaire de livres seront reconstruits au prochain démarrage.\n\nAucun fichier de livre n'est supprimé.");
            break;
        case R_WIFI:
            copy_str(title, sizeof(title), "Oublier les réseaux Wi-Fi");
            copy_str(text, sizeof(text), "Les réseaux Wi-Fi mémorisés et la configuration réseau du système seront effacés.\n\nVous devrez vous reconnecter à votre réseau. Les réglages d'autres applications ne sont pas touchés.");
            break;
        case R_HOME:
            copy_str(title, sizeof(title), "Réinitialiser l'écran d'accueil");
            copy_str(text, sizeof(text), "La disposition de l'écran d'accueil (icônes, widgets, dossiers) reviendra à l'état par défaut.\n\nVos applications et vos livres restent installés.");
            break;
        case R_GLOBAL:
            copy_str(title, sizeof(title), "Réinitialiser l'interface globale");
            copy_str(text, sizeof(text), "Attention : cette opération déplace le fichier global.cfg.\n\nElle réinitialise l'apparence, la langue, le thème, le clavier, les menus, les associations de fichiers et d'autres réglages globaux. L'interface peut repasser en anglais après redémarrage.\n\nUne sauvegarde est créée et pourra être restaurée. Utilisez cette option avec prudence.");
            copy_str(label, sizeof(label), "Continuer");
            break;
        case R_ALL:
            copy_str(title, sizeof(title), "Tout réinitialiser");
            copy_str(text, sizeof(text), "Attention : les cinq catégories seront réinitialisées en une fois :\n- réglages de lecture\n- bibliothèque\n- réseaux Wi-Fi\n- écran d'accueil\n- interface globale (global.cfg)\n\nUne sauvegarde complète est créée avant l'opération. Un redémarrage est recommandé pour appliquer les changements.");
            copy_str(label, sizeof(label), "Tout réinitialiser");
            break;
        default:
            return;
    }
    if (confirm_dialog(title, text, label)) perform_reset(id);
    else refresh_current();
}

void restore_last_action(void)
{
    char bdir[PATH_MAX];
    if (!find_latest_backup(bdir, sizeof(bdir))) {
        info_dialog("Sauvegardes", "Aucune sauvegarde disponible.");
        refresh_current();
        return;
    }
    const char *bname = strrchr(bdir, '/');
    bname = bname ? bname + 1 : bdir;
    char msg[512];
    snprintf(msg, sizeof(msg), "Restaurer la sauvegarde la plus récente ?\n\nSauvegarde : %s\n\nLes fichiers actuels correspondants seront remplacés par ceux de la sauvegarde. Les fichiers remplacés seront conservés dans le dossier de sauvegarde.\n\nUn redémarrage est recommandé.", bname);
    if (!confirm_dialog("Restaurer la sauvegarde", msg, "Restaurer")) {
        refresh_current();
        return;
    }
    draw_busy("Restauration en cours...", "Les fichiers sauvegardés sont remis en place.");
    ShowHourglass();
    int failed = 0;
    int restored = restore_backup(bdir, &failed);
    HideHourglass();
    log_line("Restauration de %s : %d restauré(s), %d échec(s)", bname, restored, failed);
    char text[1024];
    if (restored < 0) {
        info_dialog("Restauration", "Impossible de lire le manifeste de la sauvegarde.");
        clamp_scroll();
        refresh_current();
        return;
    }
    snprintf(text, sizeof(text), "Restauration terminée : %d élément(s) restauré(s), %d échec(s).\n\nRedémarrez l'appareil pour appliquer les réglages restaurés.", restored, failed);
    int icon = (failed > 0) ? (ICON_WARNING | DEF_BUTTON1) : (ICON_INFORMATION | DEF_BUTTON1);
    int r = DialogSynchro(icon, "Restauration", text, "Plus tard", "Redémarrer", NULL);
    if (r == 2) {
        do_reboot();
        return;
    }
    clamp_scroll();
    refresh_current();
}

void purge_backups_action(void)
{
    int cnt = count_backups();
    if (cnt == 0) {
        info_dialog("Sauvegardes", "Aucune sauvegarde à supprimer.");
        refresh_current();
        return;
    }
    ShowHourglass();
    long long sz = dir_size(BACKUP_DIR);
    HideHourglass();
    char s[64], msg[512];
    fmt_bytes(sz, s, sizeof(s));
    snprintf(msg, sizeof(msg), "Supprimer définitivement toutes les sauvegardes ?\n\n%d sauvegarde(s) - %s\n\nCette action est irréversible et empêchera de restaurer les réinitialisations passées.", cnt, s);
    if (!confirm_dialog("Purger les sauvegardes", msg, "Supprimer")) {
        refresh_current();
        return;
    }
    draw_busy("Suppression des sauvegardes...", "Nettoyage du dossier de sauvegarde.");
    ShowHourglass();
    remove_recursive(BACKUP_DIR);
    mkdir_p(BACKUP_DIR);
    HideHourglass();
    log_line("Sauvegardes purgées : %d sauvegarde(s), %s", cnt, s);
    char res[256];
    snprintf(res, sizeof(res), "%d sauvegarde(s) supprimée(s) (%s libérés).", cnt, s);
    info_dialog("Sauvegardes", res);
    clamp_scroll();
    refresh_current();
}

static time_t scan_bmp_dir(const char *dir, char *best, size_t bsz, time_t min_mtime)
{
    DIR *d = opendir(dir);
    if (!d) return 0;
    time_t newest = 0;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        size_t len = strlen(e->d_name);
        if (len < 5) continue;
        if (strcasecmp(e->d_name + len - 4, ".bmp") != 0) continue;
        char p[PATH_MAX];
        snprintf(p, sizeof(p), "%s/%s", dir, e->d_name);
        struct stat st;
        if (stat(p, &st) != 0) continue;
        if (st.st_mtime < min_mtime) continue;
        if (st.st_mtime >= newest) {
            newest = st.st_mtime;
            if (best && bsz) copy_str(best, bsz, p);
        }
    }
    closedir(d);
    return newest;
}

void act_screenshot(void)
{
    time_t before = time(NULL);
    int r = SendGlobalRequest(REQ_SCREENSHOT);
    usleep(900000);
    char best[PATH_MAX];
    best[0] = 0;
    time_t t1 = scan_bmp_dir("/mnt/ext1/screens", best, sizeof(best), before - 2);
    char best2[PATH_MAX];
    best2[0] = 0;
    time_t t2 = scan_bmp_dir("/mnt/ext2/screens", best2, sizeof(best2), before - 2);
    if (t2 > t1) copy_str(best, sizeof(best), best2);
    log_line("Capture d'écran : %s (requête=%d)", best[0] ? best : "aucun nouveau fichier", r);
    char text[PATH_MAX + 256];
    if (best[0]) snprintf(text, sizeof(text), "Capture enregistrée :\n\n%s\n\nVous pouvez la retrouver dans le dossier « screens » du stockage interne.", best);
    else snprintf(text, sizeof(text), "La capture a été demandée (code %d), mais aucun nouveau fichier n'a été trouvé dans les dossiers screens.\n\nVérifiez le dossier /mnt/ext1/screens.", r);
    info_dialog("Capture d'écran", text);
    refresh_current();
}

void act_refresh(void)
{
    refresh_full();
    Message(ICON_INFORMATION, "Écran", "Écran rafraîchi.", 900);
}

void wifi_connect_action(void)
{
    WiFiPower(1);
    int rc = NetConnect(NULL);
    log_line("Connexion Wi-Fi : code %d", rc);
    if (rc != NET_OK) {
        NetErrorMessage(rc);
    } else {
        Message(ICON_INFORMATION, "Wi-Fi", "Connexion établie.", 1200);
    }
    refresh_current();
}

void wifi_disconnect_action(void)
{
    ShowHourglass();
    NetDisconnect();
    system("/ebrmain/bin/netagent net off >/dev/null 2>&1");
    WiFiPower(0);
    HideHourglass();
    log_line("Déconnexion Wi-Fi demandée");
    refresh_current();
}
