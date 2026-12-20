#include "app.h"

int screen = SCR_HOME;
int scroll_px = 0;
int task_tab = 0;

static int drag_down_x = 0, drag_down_y = 0, drag_last_x = 0, drag_last_y = 0, dragging = 0;

int max_scroll(void)
{
    int bottom = H - FH;
    if (screen == SCR_TASKS) {
        int top = tasks_list_top();
        int n = (task_tab == 0) ? app_count : proc_count;
        int rh = (task_tab == 0) ? tasks_row_h() : ROW_H;
        int h = top + n * rh + BASE - bottom;
        return h > 0 ? h : 0;
    }
    if (screen == SCR_RESET) {
        int top = HH + BASE / 2;
        int h = top + 8 * reset_row_h() - bottom;
        return h > 0 ? h : 0;
    }
    if (screen == SCR_BATTERY) {
        battery_layout();
        int top = bat_content_top;
        int h = top + content.height + BASE - bottom;
        return h > 0 ? h : 0;
    }
    if (screen == SCR_TERM) {
        terminal_layout();
        int h = term_content.height - (term_out_bottom - term_out_top);
        return h > 0 ? h : 0;
    }
    if (screen == SCR_FILES) return files_max_scroll();
    if (screen == SCR_NETS || screen == SCR_INFO || screen == SCR_LOG || screen == SCR_ABOUT || screen == SCR_FILE_VIEW) {
        int top = HH + BASE / 2;
        int h = top + content.height + BASE - bottom;
        return h > 0 ? h : 0;
    }
    return 0;
}

void clamp_scroll(void)
{
    int ms = max_scroll();
    if (scroll_px > ms) scroll_px = ms;
    if (scroll_px < 0) scroll_px = 0;
}

static int partial_count = 0;

void prepare_screen(void)
{
    if (screen == SCR_TASKS) {
        multitasking_ok = MultitaskingSupported();
        scan_tasks();
        scan_procs();
    } else if (screen == SCR_NETS) {
        build_known_nets();
    } else if (screen == SCR_INFO) {
        build_info();
    } else if (screen == SCR_BATTERY) {
        build_battery();
        battery_layout();
    } else if (screen == SCR_TERM) {
        terminal_init();
        terminal_layout();
    } else if (screen == SCR_FILES) {
        files_prepare();
    } else if (screen == SCR_FILE_VIEW) {
        build_file_view();
    } else if (screen == SCR_LOG) {
        build_log();
    } else if (screen == SCR_ABOUT) {
        build_about();
    }
}

static void display_update(int force_full)
{
    partial_count++;
    if (force_full || partial_count >= 16) {
        FullUpdate();
        partial_count = 0;
    } else {
        PartialUpdate(0, 0, W, H);
    }
}

static void display_update_region(int x, int y, int w, int h)
{
    partial_count++;
    if (partial_count >= 16) {
        FullUpdate();
        partial_count = 0;
        return;
    }
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x + w > W) w = W - x;
    if (y + h > H) h = H - y;
    if (w > 0 && h > 0) PartialUpdate(x, y, w, h);
}

void refresh_current(void)
{
    prepare_screen();
    clamp_scroll();
    draw_screen();
    display_update(0);
}

void refresh_full(void)
{
    prepare_screen();
    clamp_scroll();
    draw_screen();
    FullUpdate();
    partial_count = 0;
}

void go_home(void)
{
    screen = SCR_HOME;
    scroll_px = 0;
    dragging = 0;
    draw_screen();
    display_update(0);
}

void go_screen(int s)
{
    screen = s;
    scroll_px = 0;
    dragging = 0;
    if (s == SCR_TASKS) task_tab = 0;
    prepare_screen();
    clamp_scroll();
    draw_screen();
    display_update(0);
}

void scroll_by(int dy)
{
    int old = scroll_px;
    scroll_px += dy;
    clamp_scroll();
    if (scroll_px != old) {
        draw_screen();
        int x = 0, y = 0, w = W, h = H;
        if (screen == SCR_TASKS) {
            y = tasks_list_top();
            h = H - FH - y;
        } else if (screen == SCR_RESET) {
            y = HH + BASE / 2;
            h = H - FH - y;
        } else if (screen == SCR_BATTERY) {
            y = bat_content_top;
            h = H - FH - y;
        } else if (screen == SCR_TERM) {
            y = term_out_top;
            h = term_out_bottom - term_out_top;
        } else if (screen == SCR_FILES) {
            y = HH;
            h = H - FH - y;
        } else if (screen == SCR_NETS || screen == SCR_INFO || screen == SCR_LOG || screen == SCR_ABOUT || screen == SCR_FILE_VIEW) {
            y = HH + BASE / 2;
            h = H - FH - y;
        }
        display_update_region(x, y, w, h);
    }
}

void scroll_page(int dir)
{
    int step = (H - FH - HH - BASE * 4);
    if (step < BASE * 6) step = BASE * 6;
    scroll_by(dir * step);
}

static void home_action(int act)
{
    switch (act) {
        case ACT_TASKS: go_screen(SCR_TASKS); break;
        case ACT_CACHE: act_clear_cache(); break;
        case ACT_RESET: go_screen(SCR_RESET); break;
        case ACT_LIGHT: go_screen(SCR_LIGHT); break;
        case ACT_WIFI: go_screen(SCR_WIFI); break;
        case ACT_INFO: go_screen(SCR_INFO); break;
        case ACT_SHOT: act_screenshot(); break;
        case ACT_REFRESH: act_refresh(); break;
        case ACT_LOG: go_screen(SCR_LOG); break;
        case ACT_REBOOT:
            if (confirm_dialog("Redémarrer", "Redémarrer complètement l'appareil ?\n\nLes applications ouvertes seront fermées et les réglages récents seront appliqués.", "Redémarrer")) do_reboot();
            else { screen = SCR_HOME; refresh_current(); }
            break;
        case ACT_OFF:
            if (confirm_dialog("Éteindre", "Éteindre complètement l'appareil ?\n\nVous devrez rallumer avec le bouton d'alimentation.", "Éteindre")) do_poweroff();
            else { screen = SCR_HOME; refresh_current(); }
            break;
        case ACT_ABOUT: go_screen(SCR_ABOUT); break;
        case ACT_BATTERY: go_screen(SCR_BATTERY); break;
        case ACT_TERM: go_screen(SCR_TERM); break;
        case ACT_FILES: go_screen(SCR_FILES); break;
        default: break;
    }
}

static int task_alive(int task)
{
    int ids[256];
    int n = GetTaskList(ids, 256);
    for (int i = 0; i < n; i++) if (ids[i] == task) return 1;
    return kill(-task, 0) == 0 || kill(task, 0) == 0;
}

static void show_app_details(int idx)
{
    AppRow *a = &apps[idx];
    char msg[1024];
    char mem[32], cpu[32];
    fmt_bytes(a->rss_kb * 1024LL, mem, sizeof(mem));
    fmt_cpu(a->cpu_ticks, cpu, sizeof(cpu));
    snprintf(msg, sizeof(msg), "Titre : %s\nApplication : %s\nIdentifiant de tâche : %d\nProcessus principal : %d\nSous-tâches : %d\nMémoire résidente : %s\nTemps processeur : %s\nÉtat : %s\nDrapeaux : 0x%08x",
             a->title[0] ? a->title : "-", a->app[0] ? a->app : "-", a->task, a->mainpid, a->nsub, mem, cpu,
             a->iscur ? "application actuelle" : (a->active ? "active" : "en arrière-plan"), a->flags);
    DialogSynchro(ICON_INFORMATION | DEF_BUTTON1, "Détails de l'application", msg, "OK", NULL, NULL);
}

static void close_app_index(int idx)
{
    AppRow *a = &apps[idx];
    int task = a->task;
    char title[200], msg[512];
    copy_str(title, sizeof(title), a->title[0] ? a->title : (a->app[0] ? a->app : "Application"));
    int is_self = (task == GetCurrentTask()) || a->iscur;
    if (is_self) {
        snprintf(msg, sizeof(msg), "Fermer l'application actuelle « %s » ?\n\nIl s'agit de l'application que vous utilisez actuellement. Sa fermeture peut faire quitter cette interface.", title);
    } else {
        snprintf(msg, sizeof(msg), "Fermer l'application « %s » ?\n\nSes modifications non enregistrées pourraient être perdues.", title);
    }
    if (!confirm_dialog("Fermer l'application", msg, "Fermer")) { refresh_current(); return; }
    log_line("Fermeture de l'application %s (tâche %d)", title, task);
    draw_busy("Fermeture en cours...", title);
    CloseTask(task, 0, 1);
    usleep(500000);
    if (is_self) {
        if (task_alive(task)) CloseApp();
        return;
    }
    if (task_alive(task)) {
        kill(-task, SIGTERM);
        kill(task, SIGTERM);
        usleep(400000);
    }
    int alive = task_alive(task);
    if (alive) {
        log_line("La tâche %d est toujours présente après fermeture", task);
        DialogSynchro(ICON_WARNING | DEF_BUTTON1, "Fermeture", "L'application n'a pas pu être fermée par le système. Le signal d'arrêt a été envoyé au processus.", "OK", NULL, NULL);
    } else {
        log_line("Application %s fermée", title);
    }
    refresh_current();
}

static void handle_app_tap(int idx)
{
    AppRow *a = &apps[idx];
    char title[200], msg[512], mem[32], cpu[32];
    copy_str(title, sizeof(title), a->title[0] ? a->title : (a->app[0] ? a->app : "Application"));
    fmt_bytes(a->rss_kb * 1024LL, mem, sizeof(mem));
    fmt_cpu(a->cpu_ticks, cpu, sizeof(cpu));
    snprintf(msg, sizeof(msg), "%s\n\nIdentifiant : %d - processus : %d\nSous-tâches : %d - mémoire : %s - processeur : %s\nÉtat : %s", title, a->task, a->mainpid, a->nsub, mem, cpu, a->iscur ? "application actuelle" : (a->active ? "active" : "en arrière-plan"));
    if (a->iscur) {
        int r = DialogSynchro(ICON_QUESTION, "Application actuelle", msg, "Détails", "Fermer", "Annuler");
        if (r == 1) show_app_details(idx);
        else if (r == 2) close_app_index(idx);
    } else {
        int r = DialogSynchro(ICON_QUESTION, a->active ? "Application active" : "Application en arrière-plan", msg, "Activer", "Fermer", "Détails");
        if (r == 1) {
            int rc = SetActiveTask(a->task, 0);
            log_line("Activation de %s (tâche %d) : code %d", title, a->task, rc);
            if (rc < 0) Message(ICON_WARNING, "Activation", "Impossible d'activer cette application.", 1200);
            refresh_current();
        } else if (r == 2) {
            close_app_index(idx);
        } else if (r == 3) {
            show_app_details(idx);
        }
    }
}

static void handle_proc_tap(int idx)
{
    ProcRow *p = &procs[idx];
    char msg[700], mem[32], cpu[32];
    fmt_bytes(p->rss_kb * 1024LL, mem, sizeof(mem));
    fmt_cpu(p->cpu_ticks, cpu, sizeof(cpu));
    snprintf(msg, sizeof(msg), "%s\n\nPID : %d - PPID : %d - groupe : %d\nUtilisateur : %d - état : %c\nMémoire : %s - processeur : %s\nCommande :\n%s", p->name[0] ? p->name : "?", p->pid, p->ppid, p->pgrp, p->uid, p->state ? p->state : '?', mem, cpu, p->cmd[0] ? p->cmd : "-");
    if (p->pid <= 1) {
        DialogSynchro(ICON_WARNING | DEF_BUTTON1, "Processus système", "Ce processus est le processus d'initialisation du système. Aucun signal ne peut lui être envoyé depuis cette application.", "OK", NULL, NULL);
        return;
    }
    if (p->pid == getpid()) {
        DialogSynchro(ICON_WARNING | DEF_BUTTON1, "Application actuelle", "Ce processus correspond à l'interface de la boîte à outils elle-même. Aucun signal ne lui sera envoyé.", "OK", NULL, NULL);
        return;
    }
    int r = DialogSynchro(ICON_QUESTION, p->name[0] ? p->name : "Processus", msg, "Arrêter (TERM)", "Forcer (KILL)", "Détails");
    if (r == 1) {
        int rc = kill(p->pid, SIGTERM);
        log_line("Signal SIGTERM au processus %d (%s) : %d", p->pid, p->name, rc);
        if (rc != 0) {
            char err[256];
            snprintf(err, sizeof(err), "Impossible d'envoyer SIGTERM au processus %d : %s", p->pid, strerror(errno));
            DialogSynchro(ICON_ERROR | DEF_BUTTON1, "Processus", err, "OK", NULL, NULL);
        } else {
            usleep(300000);
            Message(ICON_INFORMATION, "Processus", "Signal d'arrêt envoyé.", 900);
        }
        refresh_current();
    } else if (r == 2) {
        char q[512];
        snprintf(q, sizeof(q), "Envoyer SIGKILL au processus %d (%s) ?\n\nCette action est brutale et immédiate. Les données non enregistrées de ce processus seront perdues.", p->pid, p->name);
        if (confirm_dialog("Forcer l'arrêt", q, "Envoyer SIGKILL")) {
            int rc = kill(p->pid, SIGKILL);
            log_line("Signal SIGKILL au processus %d (%s) : %d", p->pid, p->name, rc);
            usleep(200000);
            refresh_current();
        } else {
            refresh_current();
        }
    } else if (r == 3) {
        DialogSynchro(ICON_INFORMATION | DEF_BUTTON1, "Détails du processus", msg, "OK", NULL, NULL);
        refresh_current();
    }
}

static void handle_tasks_tap(int x, int y)
{
    if (rect_hit(&r_tab_apps, x, y)) {
        if (task_tab != 0) {
            task_tab = 0;
            scroll_px = 0;
            refresh_current();
        }
        return;
    }
    if (rect_hit(&r_tab_procs, x, y)) {
        if (task_tab != 1) {
            task_tab = 1;
            scroll_px = 0;
            refresh_current();
        }
        return;
    }
    int top = tasks_list_top();
    if (y < top) return;
    int sy = y + scroll_px;
    int idx;
    if (task_tab == 0) {
        int rh = tasks_row_h();
        idx = (sy - top) / rh;
        if (sy - top < 0 || idx < 0 || idx >= app_count) return;
        handle_app_tap(idx);
    } else {
        int rh = ROW_H;
        idx = (sy - top) / rh;
        if (sy - top < 0 || idx < 0 || idx >= proc_count) return;
        handle_proc_tap(idx);
    }
}

static const int reset_ids_tap[8] = { R_READING, R_LIBRARY, R_WIFI, R_HOME, R_GLOBAL, R_ALL, R_RESTORE, R_PURGE };

static void handle_reset_tap(int x, int y)
{
    int top = HH + BASE / 2;
    int rh = reset_row_h();
    int sy = y + scroll_px;
    if (sy < top) return;
    int idx = (sy - top) / rh;
    if (idx < 0 || idx >= 8) return;
    if (x < M || x > W - M) return;
    int id = reset_ids_tap[idx];
    if (id == R_RESTORE) restore_last_action();
    else if (id == R_PURGE) purge_backups_action();
    else confirm_and_reset(id);
}

static void handle_bar_tap(const Rect *bar, int x, int y, int warm)
{
    if (!rect_hit(bar, x, y)) return;
    int v = (x - bar->x) * 100 / (bar->w > 0 ? bar->w : 1);
    v = clamp_i(v, 0, 100);
    if (warm) {
        fl_set_warm(v);
        log_line("Lumière chaude réglée à %d %%", v);
    } else {
        fl_set_bright(v);
        log_line("Luminosité réglée à %d %%", v);
    }
    refresh_current();
}

static void handle_light_tap(int x, int y)
{
    light_layout();
    if (!light_supported) return;
    handle_bar_tap(&l_bright_bar, x, y, 0);
    static const int preset_vals[5] = { 0, 25, 50, 75, 100 };
    for (int i = 0; i < 5; i++) {
        if (rect_hit(&l_bright_presets[i], x, y)) {
            fl_set_bright(preset_vals[i]);
            log_line("Luminosité préréglée à %d %%", preset_vals[i]);
            refresh_current();
            return;
        }
    }
    static const int adj_vals[4] = { -10, -1, 1, 10 };
    for (int i = 0; i < 4; i++) {
        if (rect_hit(&l_bright_adj[i], x, y)) {
            int v = clamp_i(fl_bright() + adj_vals[i], 0, 100);
            fl_set_bright(v);
            log_line("Luminosité ajustée à %d %%", v);
            refresh_current();
            return;
        }
    }
    if (rect_hit(&l_toggle, x, y)) {
        fl_toggle();
        log_line("Éclairage %s", fl_enabled() ? "activé" : "désactivé");
        refresh_current();
        return;
    }
    if (light_has_warm) {
        handle_bar_tap(&l_warm_bar, x, y, 1);
        for (int i = 0; i < 5; i++) {
            if (rect_hit(&l_warm_presets[i], x, y)) {
                fl_set_warm(preset_vals[i]);
                log_line("Lumière chaude préréglée à %d %%", preset_vals[i]);
                refresh_current();
                return;
            }
        }
        for (int i = 0; i < 4; i++) {
            if (rect_hit(&l_warm_adj[i], x, y)) {
                int v = clamp_i(fl_warm() + adj_vals[i], 0, 100);
                fl_set_warm(v);
                log_line("Lumière chaude ajustée à %d %%", v);
                refresh_current();
                return;
            }
        }
    }
    if (rect_hit(&l_sys_btn, x, y)) {
        OpenFrontLightConfig();
        refresh_current();
    }
}

static void handle_wifi_tap(int x, int y)
{
    wifi_layout();
    if (rect_hit(&r_wifi_btn[0], x, y)) {
        wifi_connect_action();
    } else if (rect_hit(&r_wifi_btn[1], x, y)) {
        if (confirm_dialog("Wi-Fi", "Se déconnecter du réseau Wi-Fi et désactiver le Wi-Fi ?", "Déconnecter")) wifi_disconnect_action();
        else refresh_current();
    } else if (rect_hit(&r_wifi_btn[2], x, y)) {
        OpenNetworkInfo();
        refresh_current();
    } else if (rect_hit(&r_wifi_btn[3], x, y)) {
        go_screen(SCR_NETS);
    } else if (rect_hit(&r_wifi_btn[4], x, y)) {
        refresh_current();
    } else if (rect_hit(&r_wifi_btn[5], x, y)) {
        SendGlobalRequest(REQ_NETWORK);
        usleep(300000);
        refresh_current();
    }
}

static int home_defs_act(int i);

static void open_control_panel(void)
{
    control_panel cp;
    memset(&cp, 0, sizeof(cp));
    log_line("Ouverture du panneau de contrôle système");
    OpenControlPanel(&cp);
}

static void go_back(void)
{
    if (screen == SCR_FILE_VIEW) {
        go_screen(SCR_FILES);
        return;
    }
    if (screen == SCR_FILES && files_go_parent()) {
        refresh_current();
        return;
    }
    go_home();
}

static void handle_home_tap(int x, int y)
{
    for (int i = 0; i < HOME_ITEMS; i++) {
        int row = i / home_cols;
        int col = i % home_cols;
        Rect r;
        r.x = M + col * (home_item_w + home_gap);
        r.y = home_grid_top + row * home_row_h;
        r.w = home_item_w;
        r.h = home_row_h - home_gap;
        if (rect_hit(&r, x, y)) {
            home_action(home_defs_act(i));
            return;
        }
    }
}

static int home_defs_act(int i)
{
    static const int acts[HOME_ITEMS] = { ACT_TASKS, ACT_CACHE, ACT_RESET, ACT_LIGHT, ACT_WIFI, ACT_INFO, ACT_BATTERY, ACT_TERM, ACT_FILES, ACT_SHOT, ACT_REFRESH, ACT_LOG, ACT_REBOOT, ACT_OFF, ACT_ABOUT };
    if (i < 0 || i >= HOME_ITEMS) return 0;
    return acts[i];
}

void handle_tap(int x, int y)
{
    if (x < 0 || x > W || y < 0 || y > H) return;
    if (rect_hit(&r_menu_btn, x, y)) { open_control_panel(); return; }
    if (screen != SCR_HOME && rect_hit(&r_hb, x, y)) { go_back(); return; }
    switch (screen) {
        case SCR_HOME:
            handle_home_tap(x, y);
            break;
        case SCR_TASKS:
            handle_tasks_tap(x, y);
            break;
        case SCR_RESET:
            handle_reset_tap(x, y);
            break;
        case SCR_LIGHT:
            handle_light_tap(x, y);
            break;
        case SCR_WIFI:
            handle_wifi_tap(x, y);
            break;
        case SCR_BATTERY:
            battery_handle_tap(x, y);
            break;
        case SCR_TERM:
            terminal_handle_tap(x, y);
            break;
        case SCR_FILES:
            files_handle_tap(x, y);
            break;
        case SCR_NETS:
        case SCR_INFO:
        case SCR_LOG:
        case SCR_ABOUT:
        case SCR_FILE_VIEW:
            if (max_scroll() <= 0) break;
            if (y > H / 2) scroll_page(1);
            else scroll_page(-1);
            break;
        default: break;
    }
}

int handle_key(int key)
{
    if (key == IV_KEY_BACK || key == IV_KEY_HOME) {
        if (screen != SCR_HOME) {
            go_back();
            return 1;
        }
        CloseApp();
        return 1;
    }
    if (screen == SCR_TERM && key == IV_KEY_OK) {
        terminal_enter();
        return 1;
    }
    if (key == IV_KEY_UP || key == IV_KEY_PREV || key == IV_KEY_PREV2) {
        scroll_page(-1);
        return 1;
    }
    if (key == IV_KEY_DOWN || key == IV_KEY_NEXT || key == IV_KEY_NEXT2) {
        scroll_page(1);
        return 1;
    }
    if (key == IV_KEY_LEFT) {
        if (screen == SCR_TASKS && task_tab != 0) {
            task_tab = 0;
            scroll_px = 0;
            refresh_current();
        }
        return 1;
    }
    if (key == IV_KEY_RIGHT) {
        if (screen == SCR_TASKS && task_tab != 1) {
            task_tab = 1;
            scroll_px = 0;
            refresh_current();
        }
        return 1;
    }
    return 0;
}

static int main_handler(int type, int par1, int par2)
{
    switch (type) {
        case EVT_INIT:
            recompute_layout();
            init_fonts();
            IvSetAppCapability(IvGetAppCapability() | APP_CAPABILITY_SUPPORT_SCREEN_INVERSION);
            log_line("Mode sombre système : %s", IvGetScreenModeInversion() ? "activé" : "désactivé");
            battery_load_settings();
            battery_scan_limit();
            battery_start_monitor();
            terminal_init();
            screen = SCR_HOME;
            scroll_px = 0;
            break;
        case EVT_SHOW:
            prepare_screen();
            clamp_scroll();
            draw_screen();
            FullUpdate();
            partial_count = 0;
            return 1;
        case EVT_POINTERDOWN:
            drag_down_x = par1;
            drag_down_y = par2;
            drag_last_x = par1;
            drag_last_y = par2;
            dragging = 0;
            break;
        case EVT_POINTERMOVE:
        case EVT_POINTERDRAG:
            drag_last_x = par1;
            drag_last_y = par2;
            if (drag_last_y - drag_down_y > BASE * 2 || drag_down_y - drag_last_y > BASE * 2) dragging = 1;
            break;
        case EVT_POINTERUP:
            if (dragging) {
                int end_y = par2 > drag_last_y ? par2 : drag_last_y;
                int dy = end_y - drag_down_y;
                dragging = 0;
                if (drag_down_y <= H / 4 && dy > BASE * 4) {
                    open_control_panel();
                    return 1;
                }
                scroll_by(-dy);
            } else {
                handle_tap(par1, par2);
            }
            break;
        case EVT_POINTERCANCEL:
            dragging = 0;
            break;
        case EVT_KEYPRESS:
            return handle_key(par1);
        case EVT_SCREEN_INVERSION_MODE_CHANGED:
            prepare_screen();
            clamp_scroll();
            draw_screen();
            FullUpdate();
            partial_count = 0;
            log_line("Mode sombre système : %s", IvGetScreenModeInversion() ? "activé" : "désactivé");
            return 1;
        case EVT_ORIENTATION:
            recompute_layout();
            init_fonts();
            prepare_screen();
            clamp_scroll();
            draw_screen();
            FullUpdate();
            partial_count = 0;
            return 1;
        case EVT_FOREGROUND:
            prepare_screen();
            draw_screen();
            display_update(0);
            return 1;
        case EVT_EXIT:
            ClearTimer(battery_timer_tick);
            close_fonts();
            break;
        default:
            break;
    }
    return 0;
}

int run_app(void)
{
    InkViewMain(main_handler);
    return 0;
}
