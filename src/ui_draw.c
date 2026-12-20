#include "app.h"

typedef struct {
    int act;
    const char *title;
    const char *sub;
    int color;
} HomeDef;

static const HomeDef home_defs[HOME_ITEMS] = {
    { ACT_TASKS,   "Tâches et processus", "Applications ouvertes, mémoire et signaux", C_NAVY },
    { ACT_CACHE,   "Vider les caches", "Caches applicatifs et des lecteurs, sans données Legimi", C_TEAL },
    { ACT_RESET,   "Réinitialiser", "Réglages ciblés avec sauvegarde préalable", C_ORANGE },
    { ACT_LIGHT,   "Éclairage", "Luminosité et lumière chaude", C_ORANGE },
    { ACT_WIFI,    "Wi-Fi et réseau", "Connexion, adresse IP, DNS et signal", C_BLUE },
    { ACT_INFO,    "Informations système", "Appareil, mémoire, stockage et batterie", C_PURPLE },
    { ACT_BATTERY, "Batterie", "Limite de charge, alerte et détails avancés", C_GREEN },
    { ACT_TERM,    "Terminal", "Commandes shell simples avec le clavier tactile", C_NAVY2 },
    { ACT_FILES,   "Gestionnaire de fichiers", "Parcourir, prévisualiser, copier, renommer et supprimer", C_TEAL },
    { ACT_SHOT,    "Capture d'écran", "Enregistre l'écran dans le dossier screens", C_GREEN },
    { ACT_REFRESH, "Rafraîchir l'écran", "Rafraîchissement complet de l'affichage", C_NAVY2 },
    { ACT_LOG,     "Journal", "Historique horodaté des actions", C_NAVY2 },
    { ACT_REBOOT,  "Redémarrer", "Redémarrage complet de l'appareil", C_RED },
    { ACT_OFF,     "Éteindre", "Mise hors tension de l'appareil", C_RED },
    { ACT_ABOUT,   "À propos", "Fonctions, sauvegardes et précautions", C_PURPLE }
};

static const char *screen_titles[13] = {
    "Boîte à outils",
    "Tâches et processus",
    "Réinitialiser",
    "Éclairage",
    "Wi-Fi et réseau",
    "Réseaux Wi-Fi connus",
    "Informations système",
    "Journal",
    "À propos",
    "Batterie",
    "Terminal",
    "Gestionnaire de fichiers",
    "Aperçu du fichier"
};

static int status_cache_valid = 0;
static int status_ram_pct = -1;
static int status_storage_pct = -1;
static int status_battery_pct = -1;
static int status_wifi_on = -1;

static void status_refresh_values(void)
{
    long long mt = 0, ma = 0;
    if (get_meminfo(&mt, &ma) == 0 && mt > 0) {
        status_ram_pct = (int)((mt - ma) * 100 / mt);
    } else {
        status_ram_pct = -1;
    }
    long long st = 0, sf = 0;
    if (storage_info("/mnt/ext1", &st, &sf) == 0 && st > 0) {
        status_storage_pct = (int)((st - sf) * 100 / st);
    } else {
        status_storage_pct = -1;
    }
    int bp = GetBatteryPower();
    status_battery_pct = (bp >= 0) ? bp : -1;
    status_wifi_on = (GetNetState() == CONNECTED) ? 1 : 0;
    status_cache_valid = 1;
}

static void draw_header(void)
{
    FillArea(0, 0, W, HH, C_BG);
    FillArea(0, HH - 1, W, 1, C_RULE);
    int bh = BASE * 2;
    r_hb.x = M;
    r_hb.y = (HH - bh) / 2;
    r_hb.w = BACK_W;
    r_hb.h = bh;
    if (screen != SCR_HOME) {
        draw_button(&r_hb, "< Retour", C_NAVY2, C_INK, f_bold);
    }
    r_menu_btn.x = W - M - HB_W;
    r_menu_btn.y = r_hb.y;
    r_menu_btn.w = HB_W;
    r_menu_btn.h = bh;
    draw_button(&r_menu_btn, "Panneau", C_CARD2, C_INK, f_small);
    int tx = (screen == SCR_HOME) ? M : (M + BACK_W + M);
    int tw = r_menu_btn.x - M - tx;
    if (tw < BASE * 4) tw = BASE * 4;
    char title[128];
    fit_text(title, sizeof(title), screen_titles[screen], tw, f_h1);
    SetFont(f_h1, C_INK);
    DrawTextRect(tx, 0, tw, HH, title, ALIGN_LEFT | VALIGN_MIDDLE);
}

static void draw_footer(void)
{
    int y = H - FH;
    FillArea(0, y, W, FH, C_BG);
    FillArea(0, y, W, 1, C_RULE);
    const char *hint = "Touchez une action pour commencer";
    if (screen == SCR_TASKS) hint = "Glissez pour faire défiler - touchez une application ou un processus";
    else if (screen == SCR_RESET) hint = "Glissez si nécessaire - chaque réinitialisation crée une sauvegarde";
    else if (screen == SCR_LIGHT) hint = "Touchez une barre ou un bouton pour régler l'éclairage";
    else if (screen == SCR_WIFI) hint = "Touchez les boutons pour agir sur la connexion";
    else if (screen == SCR_BATTERY) hint = "Touchez un préréglage ou +/- pour régler la limite";
    else if (screen == SCR_TERM) hint = "Touchez la barre de commande ou OK pour saisir une commande";
    else if (screen == SCR_FILES) hint = "Touchez un élément pour ouvrir ses actions - utilisez la barre d'outils";
    else if (screen == SCR_FILE_VIEW) hint = "Glissez pour lire la suite - Retour revient aux fichiers";
    else if (screen == SCR_NETS || screen == SCR_INFO || screen == SCR_LOG || screen == SCR_ABOUT) hint = "Glissez vers le haut pour lire la suite";
    char fitted[160];
    fit_text(fitted, sizeof(fitted), hint, W - 2 * M, f_small);
    SetFont(f_small, C_MUTED);
    DrawTextRect(M, y, W - 2 * M, FH, fitted, ALIGN_CENTER | VALIGN_MIDDLE);
}

static void draw_status_cards(void)
{
    if (!status_cache_valid) status_refresh_values();
    int gap = BASE / 2;
    int cw = (W - 2 * M - 2 * gap) / 3;
    int y = status_y;
    int h = status_h;
    const char *labels[3] = { "MÉMOIRE", "STOCKAGE", "BATTERIE" };
    char vals[3][64];
    if (status_ram_pct >= 0) snprintf(vals[0], sizeof(vals[0]), "%d %% utilisés", status_ram_pct);
    else snprintf(vals[0], sizeof(vals[0]), "Indisponible");
    if (status_storage_pct >= 0) snprintf(vals[1], sizeof(vals[1]), "%d %% utilisés", status_storage_pct);
    else snprintf(vals[1], sizeof(vals[1]), "Indisponible");
    if (status_battery_pct >= 0) snprintf(vals[2], sizeof(vals[2]), "%d %% (%s)", status_battery_pct, IsCharging() ? "charge" : "batterie");
    else snprintf(vals[2], sizeof(vals[2]), "Indisponible");
    for (int i = 0; i < 3; i++) {
        int x = M + i * (cw + gap);
        FillArea(x, y, cw, h, C_BG);
        DrawRect(x, y, cw, h, C_RULE);
        SetFont(f_tiny, C_MUTED);
        DrawTextRect(x + BASE / 2, y + BASE / 3, cw - BASE, BASE * 3 / 2, labels[i], ALIGN_LEFT | VALIGN_MIDDLE);
        SetFont(f_bold, C_INK);
        char v[64];
        fit_text(v, sizeof(v), vals[i], cw - BASE, f_bold);
        DrawTextRect(x + BASE / 2, y + h / 2, cw - BASE, h / 2 - BASE / 3, v, ALIGN_LEFT | VALIGN_MIDDLE);
    }
}

static void draw_home(void)
{
    draw_status_cards();
    for (int i = 0; i < HOME_ITEMS; i++) {
        int row = i / home_cols;
        int col = i % home_cols;
        Rect r;
        r.x = M + col * (home_item_w + home_gap);
        r.y = home_grid_top + row * home_row_h;
        r.w = home_item_w;
        r.h = home_row_h - home_gap;
        draw_button(&r, "", C_CARD2, C_INK, f_bold);
        FillArea(r.x, r.y, BASE / 3 + 1, r.h, home_defs[i].color);
        char t[160], s[220];
        int tx = r.x + BASE;
        int tw = r.w - BASE - BASE / 2;
        fit_text(t, sizeof(t), home_defs[i].title, tw, f_bold);
        SetFont(f_bold, C_INK);
        if (r.h >= BASE * 3) {
            DrawTextRect(tx, r.y + BASE / 3, tw, BASE * 3 / 2, t, ALIGN_LEFT | VALIGN_MIDDLE);
            fit_text(s, sizeof(s), home_defs[i].sub, tw, f_small);
            SetFont(f_small, C_MUTED);
            DrawTextRect(tx, r.y + BASE / 3 + BASE * 3 / 2, tw, BASE * 3 / 2, s, ALIGN_LEFT | VALIGN_TOP);
        } else {
            DrawTextRect(tx, r.y, tw, r.h, t, ALIGN_LEFT | VALIGN_MIDDLE);
        }
    }
}

static void draw_content_view(const Content *c, int top)
{
    int bottom = H - FH;
    SetClip(0, top, W, bottom - top);
    if (c->n == 0) {
        SetFont(f_body, C_MUTED);
        DrawTextRect(M, top + BASE * 2, W - 2 * M, BASE * 4, "Aucun contenu.", ALIGN_CENTER | VALIGN_TOP);
    }
    int y = top - scroll_px;
    int lh = c->line_h;
    for (int i = 0; i < c->n; i++) {
        if (y > bottom) break;
        if (y + lh >= top - 2) {
            const ifont *ft = (c->lines[i].style == 1) ? f_bold : (c->small ? f_small : f_body);
            int fg = (c->lines[i].style == 1) ? C_BLUE : C_INK;
            SetFont(ft, fg);
            DrawTextRect(M, y, W - 2 * M, lh, c->lines[i].text, ALIGN_LEFT | VALIGN_TOP);
        }
        y += lh;
    }
    SetClip(0, 0, W, H);
}

static void draw_content_screen(void)
{
    draw_content_view(&content, HH + BASE / 2);
}

static const char *reset_titles[8] = {
    "Réglages de lecture",
    "Bibliothèque",
    "Réseaux Wi-Fi",
    "Écran d'accueil",
    "Interface globale",
    "Tout réinitialiser",
    "Restaurer une sauvegarde",
    "Purger les sauvegardes"
};

static const char *reset_subs[8] = {
    "Marges, polices et préférences des lecteurs",
    "Index, couvertures et données du gestionnaire de livres",
    "Réseaux mémorisés et configuration réseau système",
    "Disposition des icônes, widgets et dossiers",
    "Langue, thème, clavier et global.cfg (prudence)",
    "Les cinq catégories précédentes avec sauvegarde complète",
    "Remet en place les fichiers de la dernière sauvegarde",
    "Suppression définitive de l'historique des sauvegardes"
};

static const int reset_ids[8] = { R_READING, R_LIBRARY, R_WIFI, R_HOME, R_GLOBAL, R_ALL, R_RESTORE, R_PURGE };

static void draw_reset(void)
{
    int y = HH + BASE / 2;
    int rh = reset_row_h();
    for (int i = 0; i < 8; i++) {
        int ry = y + i * rh - scroll_px;
        if (ry + rh < HH || ry > H - FH) continue;
        Rect r;
        r.x = M; r.y = ry; r.w = W - 2 * M; r.h = rh - BASE / 3;
        FillArea(r.x, r.y, r.w, r.h, C_BG);
        DrawRect(r.x, r.y, r.w, r.h, C_RULE);
        FillArea(r.x, r.y, BASE / 4 + 1, r.h, C_INK);
        SetFont(f_bold, C_INK);
        char title[64];
        if (reset_ids[i] == R_RESTORE) {
            int cnt = count_backups();
            snprintf(title, sizeof(title), "%s (%d)", reset_titles[i], cnt);
        } else {
            copy_str(title, sizeof(title), reset_titles[i]);
        }
        int tx = r.x + BASE;
        int tw = r.w - BASE - BASE * 2;
        DrawTextRect(tx, r.y + BASE / 4, tw, rh / 2, title, ALIGN_LEFT | VALIGN_MIDDLE);
        if (rh >= BASE * 3) {
            char sub[256];
            fit_text(sub, sizeof(sub), reset_subs[i], tw, f_small);
            SetFont(f_small, C_MUTED);
            DrawTextRect(tx, r.y + rh / 2, tw, rh / 2 - BASE / 4, sub, ALIGN_LEFT | VALIGN_MIDDLE);
        }
        SetFont(f_big, C_MUTED);
        DrawTextRect(r.x + r.w - BASE * 2, r.y, BASE * 2 - BASE / 3, r.h, ">", ALIGN_CENTER | VALIGN_MIDDLE);
    }
}

static void draw_tasks(void)
{
    int th = tasks_tab_h();
    int ty = HH + BASE / 3;
    int tw = (W - 2 * M - BASE / 2) / 2;
    r_tab_apps.x = M; r_tab_apps.y = ty; r_tab_apps.w = tw; r_tab_apps.h = th;
    r_tab_procs.x = M + tw + BASE / 2; r_tab_procs.y = ty; r_tab_procs.w = tw; r_tab_procs.h = th;
    draw_button(&r_tab_apps, "Applications", task_tab == 0 ? C_NAVY : C_CARD, task_tab == 0 ? C_WHITE : C_INK, f_bold);
    draw_button(&r_tab_procs, "Processus", task_tab == 1 ? C_NAVY : C_CARD, task_tab == 1 ? C_WHITE : C_INK, f_bold);
    int sy = HH + th + BASE / 3;
    char line[256];
    long long mt = 0, ma = 0;
    get_meminfo(&mt, &ma);
    char used[64], tot[64];
    fmt_bytes((mt - ma) * 1024LL, used, sizeof(used));
    fmt_bytes(mt * 1024LL, tot, sizeof(tot));
    if (task_tab == 0) {
        snprintf(line, sizeof(line), "%d application(s) - RAM %s / %s", app_count, used, tot);
    } else {
        snprintf(line, sizeof(line), "%d processus - RAM %s / %s", proc_count, used, tot);
    }
    SetFont(f_small, C_MUTED);
    DrawTextRect(M, sy, W - 2 * M, BASE * 2, line, ALIGN_LEFT | VALIGN_MIDDLE);
    int top = tasks_list_top();
    int bottom = H - FH;
    SetClip(0, top, W, bottom - top);
    if (task_tab == 0) {
        int rh = tasks_row_h();
        if (app_count == 0) {
            SetFont(f_body, C_MUTED);
            DrawTextRect(M, top + BASE * 2, W - 2 * M, BASE * 4, "Aucune application ouverte. Le gestionnaire multitâche n'est peut-être pas disponible sur ce firmware.", ALIGN_LEFT | VALIGN_TOP);
        }
        for (int i = 0; i < app_count; i++) {
            int ry = top + i * rh - scroll_px;
            if (ry + rh < top || ry > bottom) continue;
            AppRow *a = &apps[i];
            FillArea(M, ry + 2, W - 2 * M, rh - BASE / 2, C_BG);
            DrawLine(M, ry + rh - 2, W - M, ry + rh - 2, C_RULE);
            int accent = a->iscur ? C_INK : (a->active ? C_NAVY : C_RULE);
            FillArea(M, ry + 2, BASE / 5 + 1, rh - BASE / 2, accent);
            char title[200];
            fit_text(title, sizeof(title), a->title[0] ? a->title : (a->app[0] ? a->app : "Application"), W - 2 * M - BASE * 4, f_bold);
            SetFont(f_bold, C_INK);
            DrawTextRect(M + BASE, ry, W - 2 * M - BASE * 2, rh / 2 + BASE / 4, title, ALIGN_LEFT | VALIGN_MIDDLE);
            char mem[32], cpu[32], info[256];
            fmt_bytes(a->rss_kb * 1024LL, mem, sizeof(mem));
            fmt_cpu(a->cpu_ticks, cpu, sizeof(cpu));
            if (a->iscur) {
                snprintf(info, sizeof(info), "Actuelle - PID %d - %d sous-tâche(s) - %s - CPU %s", a->mainpid, a->nsub, mem, cpu);
            } else {
                snprintf(info, sizeof(info), "PID %d - %d sous-tâche(s) - %s - CPU %s", a->mainpid, a->nsub, mem, cpu);
            }
            fit_text(title, sizeof(title), info, W - 2 * M - BASE * 4, f_small);
            SetFont(f_small, C_MUTED);
            DrawTextRect(M + BASE, ry + rh / 2, W - 2 * M - BASE * 2, rh / 2 - BASE / 4, title, ALIGN_LEFT | VALIGN_MIDDLE);
            SetFont(f_big, C_MUTED);
            DrawTextRect(M + W - 2 * M - BASE * 2, ry, BASE * 2 - BASE / 2, rh - BASE / 2, ">", ALIGN_CENTER | VALIGN_MIDDLE);
        }
    } else {
        int rh = ROW_H;
        if (proc_count == 0) {
            SetFont(f_body, C_MUTED);
            DrawTextRect(M, top + BASE * 2, W - 2 * M, BASE * 4, "Aucun processus lisible.", ALIGN_LEFT | VALIGN_TOP);
        }
        for (int i = 0; i < proc_count; i++) {
            int ry = top + i * rh - scroll_px;
            if (ry + rh < top || ry > bottom) continue;
            ProcRow *p = &procs[i];
            FillArea(M, ry, W - 2 * M, rh - 2, C_BG);
            DrawLine(M, ry + rh - 2, W - M, ry + rh - 2, C_RULE);
            int accent = (p->uid == 0) ? C_NAVY : C_RULE;
            if (p->pid == getpid()) accent = C_INK;
            if (p->state == 'Z') accent = C_INK;
            FillArea(M, ry, BASE / 5 + 1, rh - 2, accent);
            char n[128];
            snprintf(n, sizeof(n), "%s", p->name[0] ? p->name : "?");
            fit_text(n, sizeof(n), n, W - 2 * M - BASE * 3, f_bold);
            SetFont(f_bold, C_INK);
            DrawTextRect(M + BASE, ry, W - 2 * M - BASE * 2, rh / 2, n, ALIGN_LEFT | VALIGN_MIDDLE);
            char mem[32], cpu[32], info[300];
            fmt_bytes(p->rss_kb * 1024LL, mem, sizeof(mem));
            fmt_cpu(p->cpu_ticks, cpu, sizeof(cpu));
            snprintf(info, sizeof(info), "PID %d - PPID %d - utilisateur %d - %s - CPU %s", p->pid, p->ppid, p->uid, mem, cpu);
            fit_text(n, sizeof(n), info, W - 2 * M - BASE * 3, f_small);
            SetFont(f_small, C_MUTED);
            DrawTextRect(M + BASE, ry + rh / 2, W - 2 * M - BASE * 2, rh / 2 - 2, n, ALIGN_LEFT | VALIGN_MIDDLE);
            SetFont(f_big, C_MUTED);
            DrawTextRect(W - M - BASE * 2, ry, BASE * 2 - BASE / 2, rh - 2, ">", ALIGN_CENTER | VALIGN_MIDDLE);
        }
    }
    SetClip(0, 0, W, H);
}

static void draw_bar(const Rect *r, int value, int color)
{
    FillArea(r->x, r->y, r->w, r->h, C_BG);
    DrawRect(r->x, r->y, r->w, r->h, C_RULE);
    int v = clamp_i(value, 0, 100);
    int fw = r->w * v / 100;
    if (fw > 0) FillArea(r->x, r->y, fw, r->h, C_INK);
    char pct[32];
    snprintf(pct, sizeof(pct), "%d %%", v);
    SetFont(f_small, v > 50 ? C_WHITE : C_INK);
    DrawTextRect(r->x + BASE / 2, r->y, r->w - BASE, r->h, pct, ALIGN_RIGHT | VALIGN_MIDDLE);
}

static void draw_light(void)
{
    light_layout();
    int y = HH + BASE / 2;
    SetFont(f_h1, C_INK);
    DrawTextRect(M, y, W - 2 * M, BASE * 2, "Éclairage de l'écran", ALIGN_LEFT | VALIGN_MIDDLE);
    y += BASE * 2 + BASE / 2;
    if (!light_supported) {
        SetFont(f_body, C_MUTED);
        DrawTextRect(M, y + BASE, W - 2 * M, BASE * 6, "Le rétroéclairage n'est pas disponible ou n'est pas pris en charge sur cet appareil.", ALIGN_LEFT | VALIGN_TOP);
        return;
    }
    char line[160];
    if (light_has_warm) snprintf(line, sizeof(line), "Lumière froide : %d %% - lumière chaude : %d %%", fl_bright(), fl_warm());
    else snprintf(line, sizeof(line), "Luminosité : %d %%", fl_bright());
    SetFont(f_body, C_MUTED);
    DrawTextRect(M, y, W - 2 * M, BASE * 2, line, ALIGN_LEFT | VALIGN_MIDDLE);
    y += BASE * 2 + BASE / 2;
    SetFont(f_bold, C_INK);
    int bw = W - 2 * M;
    DrawTextRect(M, y, bw, BASE * 2, light_has_warm ? "Lumière froide" : "Luminosité", ALIGN_LEFT | VALIGN_MIDDLE);
    draw_bar(&l_bright_bar, fl_bright(), light_has_warm ? C_BLUE : C_ORANGE);
    char sbuf[16];
    for (int i = 0; i < 5; i++) {
        snprintf(sbuf, sizeof(sbuf), "%d", i * 25);
        draw_button(&l_bright_presets[i], sbuf, C_CARD2, C_INK, f_bold);
    }
    static const char *adj_labels[4] = { "-10", "-1", "+1", "+10" };
    for (int i = 0; i < 4; i++) draw_button(&l_bright_adj[i], adj_labels[i], C_NAVY2, C_WHITE, f_bold);
    draw_button(&l_toggle, fl_enabled() ? "Éclairage activé - toucher pour désactiver" : "Éclairage désactivé - toucher pour activer",
                fl_enabled() ? C_GREEN : C_MUTED, C_WHITE, f_bold);
    if (light_has_warm) {
        SetFont(f_bold, C_INK);
        DrawTextRect(M, l_warm_bar.y - BASE * 2 - BASE / 3, bw, BASE * 2, "Lumière chaude", ALIGN_LEFT | VALIGN_MIDDLE);
        draw_bar(&l_warm_bar, fl_warm(), C_ORANGE);
        for (int i = 0; i < 5; i++) {
            int val = i * 25;
            snprintf(sbuf, sizeof(sbuf), "%d", val);
            draw_button(&l_warm_presets[i], sbuf, C_CARD2, C_INK, f_bold);
        }
        for (int i = 0; i < 4; i++) draw_button(&l_warm_adj[i], adj_labels[i], C_NAVY2, C_WHITE, f_bold);
    }
    draw_button(&l_sys_btn, "Réglages système d'éclairage", C_NAVY2, C_WHITE, f_bold);
}

static void wifi_row(int y, const char *label, const char *value, int color)
{
    int rh = wifi_row_h;
    SetFont(f_small, C_MUTED);
    DrawTextRect(M, y, W * 2 / 5, rh, label, ALIGN_LEFT | VALIGN_MIDDLE);
    char v[200];
    fit_text(v, sizeof(v), value && value[0] ? value : "-", W - M - (M + W * 2 / 5), f_bold);
    SetFont(f_bold, color);
    DrawTextRect(M + W * 2 / 5, y, W - M - (M + W * 2 / 5), rh, v, ALIGN_RIGHT | VALIGN_MIDDLE);
}

static void draw_wifi(void)
{
    wifi_layout();
    NetDetails nd;
    get_net_details(&nd);
    int y = HH + BASE / 2;
    int rh = wifi_row_h;
    SetFont(f_bold, net_state_color(nd.state));
    DrawTextRect(M, y, W - 2 * M - BASE * 9, rh, net_state_label(nd.state), ALIGN_LEFT | VALIGN_MIDDLE);
    if (nd.connected_secs > 0) {
        char d[64];
        fmt_duration(nd.connected_secs, d, sizeof(d));
        char c[96];
        snprintf(c, sizeof(c), "connecté depuis %s", d);
        SetFont(f_small, C_MUTED);
        DrawTextRect(M + (W - 2 * M) / 2, y, (W - 2 * M) / 2, rh, c, ALIGN_RIGHT | VALIGN_MIDDLE);
    }
    y = wifi_info_y;
    char ip[64];
    if (nd.ip[0] && nd.mask[0]) snprintf(ip, sizeof(ip), "%s / %s", nd.ip, nd.mask);
    else copy_str(ip, sizeof(ip), nd.ip);
    wifi_row(y, "Réseau (SSID)", nd.ssid, C_INK); y += rh;
    wifi_row(y, "Interface", nd.dev, C_INK); y += rh;
    wifi_row(y, "Adresse IP", ip, C_INK); y += rh;
    wifi_row(y, "Passerelle", nd.gw, C_INK); y += rh;
    wifi_row(y, "Serveurs DNS", nd.dns, C_INK); y += rh;
    char sg[32];
    if (nd.signal >= 0) snprintf(sg, sizeof(sg), "%d / 5", nd.signal);
    else snprintf(sg, sizeof(sg), "inconnu");
    wifi_row(y, "Signal", sg, nd.signal >= 3 ? C_GREEN : (nd.signal >= 1 ? C_ORANGE : C_MUTED)); y += rh;
    wifi_row(y, "Adresse MAC", nd.mac, C_INK); y += rh;
    char sp[64];
    if (nd.speed > 0) snprintf(sp, sizeof(sp), "%d Ko/s", nd.speed);
    else snprintf(sp, sizeof(sp), "-");
    wifi_row(y, "Débit", sp, C_INK);
    static const char *labels[6] = {
        "Se connecter", "Se déconnecter", "Infos réseau", "Réseaux connus", "Actualiser", "Réglages réseau"
    };
    int colors[6] = { C_NAVY, C_CARD, C_NAVY2, C_NAVY2, C_CARD, C_CARD };
    for (int i = 0; i < 6; i++) draw_button(&r_wifi_btn[i], labels[i], colors[i], C_INK, f_bold);
}

void draw_busy(const char *title, const char *sub)
{
    FillArea(0, 0, W, H, C_WHITE);
    SetFont(f_title, C_INK);
    DrawTextRect(M, H / 2 - BASE * 6, W - 2 * M, BASE * 5, title, ALIGN_CENTER | VALIGN_MIDDLE);
    SetFont(f_body, C_MUTED);
    DrawTextRect(M, H / 2 + BASE, W - 2 * M, BASE * 5, sub, ALIGN_CENTER | VALIGN_TOP);
    PartialUpdate(0, 0, W, H);
}

void draw_screen(void)
{
    ClearScreen();
    if (screen == SCR_HOME) {
        status_cache_valid = 0;
    }
    draw_header();
    switch (screen) {
        case SCR_HOME: draw_home(); break;
        case SCR_TASKS: draw_tasks(); break;
        case SCR_RESET: draw_reset(); break;
        case SCR_LIGHT: draw_light(); break;
        case SCR_WIFI: draw_wifi(); break;
        case SCR_BATTERY: battery_draw(); break;
        case SCR_TERM: terminal_draw(); break;
        case SCR_FILES: files_draw(); break;
        case SCR_FILE_VIEW:
            draw_content_screen();
            break;
        case SCR_NETS:
        case SCR_INFO:
        case SCR_LOG:
        case SCR_ABOUT:
            draw_content_screen();
            break;
        default: break;
    }
    draw_footer();
}
