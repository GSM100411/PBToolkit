#include "app.h"

Rect r_bat_presets[7], r_bat_minus, r_bat_plus, r_bat_bar;
int bat_content_top = 0;
int bat_limit_pct = 80;
int bat_limit_hardware = 0;

static char battery_dir[PATH_MAX];
static char limit_path[PATH_MAX];
static int limit_write_failed = 0;

static void trim_ws(char *s)
{
    size_t n = strlen(s);
    while (n > 0 && (s[n - 1] == '\n' || s[n - 1] == '\r' || s[n - 1] == ' ' || s[n - 1] == '\t')) s[--n] = 0;
    char *p = s;
    while (*p == ' ' || *p == '\t') p++;
    if (p != s) memmove(s, p, strlen(p) + 1);
}

static int read_attr(const char *dir, const char *name, char *out, size_t n)
{
    char path[PATH_MAX];
    int r = snprintf(path, sizeof(path), "%s/%s", dir, name);
    if (r < 0 || r >= (int)sizeof(path)) return -1;
    int rc = read_file(path, out, (int)n);
    if (rc < 0) {
        out[0] = 0;
        return -1;
    }
    trim_ws(out);
    return out[0] ? 0 : -1;
}

static int read_attr_long(const char *dir, const char *name, long *val)
{
    char buf[64];
    if (read_attr(dir, name, buf, sizeof(buf)) != 0) return -1;
    char *end = NULL;
    long v = strtol(buf, &end, 10);
    if (end == buf) return -1;
    *val = v;
    return 0;
}

static int find_battery_dir(char *out, size_t n)
{
    const char *base = "/sys/class/power_supply";
    DIR *d = opendir(base);
    if (!d) return 0;
    char candidate[PATH_MAX];
    candidate[0] = 0;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (e->d_name[0] == '.') continue;
        char p[PATH_MAX];
        int r = snprintf(p, sizeof(p), "%s/%s", base, e->d_name);
        if (r < 0 || r >= (int)sizeof(p)) continue;
        char type[48], cap[48];
        if (read_attr(p, "type", type, sizeof(type)) == 0 && !strcasecmp(type, "Battery")) {
            copy_str(out, n, p);
            closedir(d);
            return 1;
        }
        if (!candidate[0] && read_attr(p, "capacity", cap, sizeof(cap)) == 0) copy_str(candidate, sizeof(candidate), p);
    }
    closedir(d);
    if (candidate[0]) {
        copy_str(out, n, candidate);
        return 1;
    }
    return 0;
}

int battery_read_info(BatteryInfo *b)
{
    if (!b) return -1;
    memset(b, 0, sizeof(*b));
    int found = find_battery_dir(battery_dir, sizeof(battery_dir));
    if (!found) {
        b->present = 1;
        int p = GetBatteryPower();
        b->capacity = p < 0 ? 0 : p;
        copy_str(b->status, sizeof(b->status), IsCharging() ? "Charging" : "Discharging");
        return -1;
    }
    const char *slash = strrchr(battery_dir, '/');
    copy_str(b->sysfs_name, sizeof(b->sysfs_name), slash ? slash + 1 : battery_dir);
    b->present = 1;
    long v;
    read_attr(battery_dir, "status", b->status, sizeof(b->status));
    read_attr(battery_dir, "health", b->health, sizeof(b->health));
    read_attr(battery_dir, "technology", b->technology, sizeof(b->technology));
    read_attr(battery_dir, "model_name", b->model, sizeof(b->model));
    read_attr(battery_dir, "manufacturer", b->manufacturer, sizeof(b->manufacturer));
    if (read_attr_long(battery_dir, "capacity", &v) == 0) b->capacity = clamp_i((int)v, 0, 100);
    else b->capacity = GetBatteryPower();
    if (!b->status[0]) copy_str(b->status, sizeof(b->status), IsCharging() ? "Charging" : "Discharging");
    if (read_attr_long(battery_dir, "voltage_now", &v) == 0) { b->has_voltage = 1; b->voltage_uv = v; }
    if (read_attr_long(battery_dir, "current_now", &v) == 0) { b->has_current = 1; b->current_ua = v; }
    if (read_attr_long(battery_dir, "temp", &v) == 0) { b->has_temp = 1; b->temp_dc = v; }
    if (read_attr_long(battery_dir, "charge_full", &v) == 0) { b->has_charge_full = 1; b->charge_full_uah = v; }
    else if (read_attr_long(battery_dir, "charge_full_design", &v) == 0) { b->has_charge_full = 1; b->charge_full_uah = v; }
    if (read_attr_long(battery_dir, "charge_now", &v) == 0) { b->has_charge_now = 1; b->charge_now_uah = v; }
    if (read_attr_long(battery_dir, "energy_full", &v) == 0) { b->has_energy_full = 1; b->energy_full_uwh = v; }
    else if (read_attr_long(battery_dir, "energy_full_design", &v) == 0) { b->has_energy_full = 1; b->energy_full_uwh = v; }
    if (read_attr_long(battery_dir, "energy_now", &v) == 0) { b->has_energy_now = 1; b->energy_now_uwh = v; }
    if (read_attr_long(battery_dir, "charge_counter", &v) == 0) { b->has_charge_counter = 1; b->charge_counter_uah = v; }
    if (read_attr_long(battery_dir, "cycle_count", &v) == 0) { b->has_cycle_count = 1; b->cycle_count = v; }
    if (b->capacity < 0) {
        if (b->has_charge_now && b->has_charge_full && b->charge_full_uah > 0) {
            b->capacity = (int)(b->charge_now_uah * 100 / b->charge_full_uah);
        } else if (b->has_energy_now && b->has_energy_full && b->energy_full_uwh > 0) {
            b->capacity = (int)(b->energy_now_uwh * 100 / b->energy_full_uwh);
        } else {
            b->capacity = GetBatteryPower();
        }
    }
    b->capacity = clamp_i(b->capacity, 0, 100);
    if (!b->present) b->present = 1;
    return 0;
}

const char *battery_status_label(const char *status)
{
    if (!status) return "Inconnu";
    if (!strcasecmp(status, "Charging")) return "En charge";
    if (!strcasecmp(status, "Discharging")) return "Sur batterie";
    if (!strcasecmp(status, "Full")) return "Chargée";
    if (!strcasecmp(status, "Not charging")) return "Non en charge";
    if (!strcasecmp(status, "Unknown")) return "Inconnu";
    return status;
}

void battery_scan_limit(void)
{
    limit_path[0] = 0;
    limit_write_failed = 0;
    bat_limit_hardware = 0;
    if (!find_battery_dir(battery_dir, sizeof(battery_dir))) return;
    static const char *const names[] = {
        "charge_control_end_threshold",
        "charge_stop_threshold",
        "stop_charge_threshold"
    };
    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
        char p[PATH_MAX];
        int r = snprintf(p, sizeof(p), "%s/%s", battery_dir, names[i]);
        if (r < 0 || r >= (int)sizeof(p)) continue;
        if (access(p, R_OK | W_OK) == 0) {
            copy_str(limit_path, sizeof(limit_path), p);
            bat_limit_hardware = 1;
            return;
        }
    }
}

static void save_battery_settings(void)
{
    mkdir_p(APP_DATA);
    char tmp[PATH_MAX];
    snprintf(tmp, sizeof(tmp), "%s.tmp", SETTINGS_FILE);
    FILE *f = fopen(tmp, "w");
    if (!f) return;
    fprintf(f, "battery_limit=%d\n", bat_limit_pct);
    fclose(f);
    rename(tmp, SETTINGS_FILE);
}

void battery_load_settings(void)
{
    bat_limit_pct = 80;
    FILE *f = fopen(SETTINGS_FILE, "r");
    if (!f) return;
    char line[256];
    while (fgets(line, sizeof(line), f)) {
        int v = 0;
        if (sscanf(line, "battery_limit=%d", &v) == 1) bat_limit_pct = clamp_i(v, 40, 100);
    }
    fclose(f);
}

void battery_apply_limit(void)
{
    if (!limit_path[0] || limit_write_failed) {
        bat_limit_hardware = 0;
        return;
    }
    int fd = open(limit_path, O_WRONLY);
    if (fd < 0) {
        bat_limit_hardware = 0;
        return;
    }
    char val[16];
    int n = snprintf(val, sizeof(val), "%d\n", bat_limit_pct);
    ssize_t w = write(fd, val, (size_t)n);
    close(fd);
    if (w != n) {
        limit_write_failed = 1;
        bat_limit_hardware = 0;
        log_line("Écriture du seuil de charge impossible dans %s", limit_path);
        return;
    }
    bat_limit_hardware = 1;
}

int battery_set_limit(int pct, int *hardware_applied)
{
    pct = clamp_i(pct, 40, 100);
    bat_limit_pct = pct;
    int hw = 0;
    if (limit_path[0] && !limit_write_failed) {
        int fd = open(limit_path, O_WRONLY);
        if (fd >= 0) {
            char val[16];
            int n = snprintf(val, sizeof(val), "%d\n", pct);
            ssize_t w = write(fd, val, (size_t)n);
            close(fd);
            if (w == n) hw = 1;
            else {
                limit_write_failed = 1;
                log_line("Échec d'écriture du seuil de charge dans %s", limit_path);
            }
        }
    }
    bat_limit_hardware = hw;
    save_battery_settings();
    if (hardware_applied) *hardware_applied = hw;
    log_line("Limite de charge réglée à %d %% (%s)", pct, hw ? "matériel" : "alerte logicielle");
    return 0;
}

static void battery_draw_bar(void)
{
    const Rect *r = &r_bat_bar;
    FillArea(r->x, r->y, r->w, r->h, C_BG);
    DrawRect(r->x, r->y, r->w, r->h, C_RULE);
    int cap = clamp_i(GetBatteryPower(), 0, 100);
    BatteryInfo bi;
    if (battery_read_info(&bi) == 0) cap = bi.capacity;
    int fw = r->w * cap / 100;
    if (fw > 0) FillArea(r->x, r->y, fw, r->h, C_INK);
    if (bat_limit_pct > 0 && bat_limit_pct < 100) {
        int lx = r->x + r->w * bat_limit_pct / 100;
        FillArea(lx - 1, r->y - BASE / 3, 3, r->h + BASE * 2 / 3, C_RED);
    }
    char pct[32];
    snprintf(pct, sizeof(pct), "%d %%", cap);
    SetFont(f_small, cap > 50 ? C_WHITE : C_INK);
    DrawTextRect(r->x + BASE / 2, r->y, r->w - BASE, r->h, pct, ALIGN_RIGHT | VALIGN_MIDDLE);
}

void battery_layout(void)
{
    int top = HH + BASE / 2;
    int y = top + BASE * 2 + BASE / 2;
    r_bat_bar.x = M;
    r_bat_bar.y = y;
    r_bat_bar.w = W - 2 * M;
    r_bat_bar.h = BASE;
    y += BASE + BASE / 3 + BASE * 2 + BASE / 3;
    int gap = BASE / 3;
    int bw = (W - 2 * M - 6 * gap) / 7;
    for (int i = 0; i < 7; i++) {
        r_bat_presets[i].x = M + i * (bw + gap);
        r_bat_presets[i].y = y;
        r_bat_presets[i].w = bw;
        r_bat_presets[i].h = BASE * 2;
    }
    y += BASE * 2 + BASE / 2;
    int aw = (W - 2 * M - gap) / 2;
    r_bat_minus.x = M;
    r_bat_minus.y = y;
    r_bat_minus.w = aw;
    r_bat_minus.h = BASE * 2;
    r_bat_plus.x = M + aw + gap;
    r_bat_plus.y = y;
    r_bat_plus.w = aw;
    r_bat_plus.h = BASE * 2;
    bat_content_top = y + BASE * 2 + BASE / 2;
}

void build_battery(void)
{
    BatteryInfo b;
    int rc = battery_read_info(&b);
    content_begin(&content, 0, BASE * 3 / 2);
    content_add(&content, "DÉTAILS DE LA BATTERIE", 1);
    content_line(&content, "État : %s (%s)", battery_status_label(b.status), IsCharging() ? "charge détectée" : "sur batterie");
    content_line(&content, "Niveau : %d %%", b.capacity);
    if (rc != 0) {
        content_add(&content, "Les informations détaillées du noyau ne sont pas accessibles sur cet appareil. Le niveau et l'état proviennent des API InkView.", 0);
    } else {
        if (b.sysfs_name[0]) content_line(&content, "Interface noyau : %s", b.sysfs_name);
        if (b.health[0]) content_line(&content, "Santé : %s", b.health);
        if (b.technology[0]) content_line(&content, "Technologie : %s", b.technology);
        if (b.model[0]) content_line(&content, "Modèle : %s", b.model);
        if (b.manufacturer[0]) content_line(&content, "Fabricant : %s", b.manufacturer);
        if (b.has_voltage) {
            long mv = b.voltage_uv / 1000;
            long av = mv < 0 ? -mv : mv;
            content_line(&content, "Tension : %s%ld,%02ld V", b.voltage_uv < 0 ? "-" : "", av / 1000, (av % 1000) / 10);
        }
        if (b.has_current) content_line(&content, "Courant : %ld mA", b.current_ua / 1000);
        if (b.has_temp) {
            long t = b.temp_dc;
            long at = t < 0 ? -t : t;
            content_line(&content, "Température : %s%ld,%ld °C", t < 0 ? "-" : "", at / 10, at % 10);
        }
        if (b.has_charge_full) content_line(&content, "Charge de conception : %ld mAh", b.charge_full_uah / 1000);
        if (b.has_charge_now) content_line(&content, "Charge actuelle : %ld mAh", b.charge_now_uah / 1000);
        if (b.has_charge_counter) content_line(&content, "Compteur de charge : %ld mAh", b.charge_counter_uah / 1000);
        if (b.has_energy_full) content_line(&content, "Énergie de conception : %ld mWh", b.energy_full_uwh / 1000);
        if (b.has_energy_now) content_line(&content, "Énergie actuelle : %ld mWh", b.energy_now_uwh / 1000);
        if (b.has_cycle_count) content_line(&content, "Cycles : %ld", b.cycle_count);
    }
    content_add(&content, "\nLIMITE DE CHARGE", 1);
    if (bat_limit_pct >= 100) content_line(&content, "Limite : désactivée (charge complète à 100 %%)");
    else content_line(&content, "Limite enregistrée : %d %%", bat_limit_pct);
    if (bat_limit_hardware) {
        content_add(&content, "Le seuil est appliqué directement par le contrôleur de charge via son interface système. La charge s'arrête à la limite choisie et reprend si le niveau redescend.", 0);
    } else {
        content_add(&content, "Ce contrôleur de charge n'expose aucun seuil modifiable sans root. La limite est donc une alerte : l'application surveille la batterie et affiche un message dès que le niveau atteint le seuil pendant la charge. Débranchez alors le chargeur pour éviter de rester à 100 %.", 0);
    }
    content_add(&content, "\nPour préserver la batterie, évitez les décharges complètes répétées et les charges prolongées à 100 %. La limite de 80 % est un bon compromis.", 0);
}

static void battery_draw_line(const char *text, int style, int y)
{
    const ifont *ft = (style == 1) ? f_bold : f_body;
    int fg = (style == 1) ? C_BLUE : C_INK;
    SetFont(ft, fg);
    DrawTextRect(M, y, W - 2 * M, content.line_h, text, ALIGN_LEFT | VALIGN_TOP);
}

void battery_draw(void)
{
    battery_layout();
    BatteryInfo b;
    int rc = battery_read_info(&b);
    int cap = (rc == 0) ? b.capacity : GetBatteryPower();
    if (cap < 0) cap = 0;
    int top = HH + BASE / 2;
    char line[160];
    snprintf(line, sizeof(line), "%d %% - %s", cap, battery_status_label(b.status));
    SetFont(f_h1, C_INK);
    DrawTextRect(M, top, W - 2 * M, BASE * 2, line, ALIGN_LEFT | VALIGN_MIDDLE);
    if (IsCharging()) {
        SetFont(f_small, C_MUTED);
        DrawTextRect(M, top, W - 2 * M, BASE * 2, "chargeur branché", ALIGN_RIGHT | VALIGN_MIDDLE);
    }
    battery_draw_bar();
    int ly = r_bat_bar.y + r_bat_bar.h + BASE / 3;
    char lim[180];
    if (bat_limit_pct >= 100) copy_str(lim, sizeof(lim), "Limite de charge : désactivée (100 %)");
    else if (bat_limit_hardware) snprintf(lim, sizeof(lim), "Limite de charge : %d %% (appliquée par le matériel)", bat_limit_pct);
    else snprintf(lim, sizeof(lim), "Limite de charge : %d %% (alerte logicielle : arrêt matériel indisponible)", bat_limit_pct);
    fit_text(line, sizeof(line), lim, W - 2 * M, f_bold);
    SetFont(f_bold, C_INK);
    DrawTextRect(M, ly, W - 2 * M, BASE * 2, line, ALIGN_LEFT | VALIGN_MIDDLE);
    static const int presets[7] = { 60, 70, 80, 85, 90, 95, 100 };
    char lbl[16];
    for (int i = 0; i < 7; i++) {
        snprintf(lbl, sizeof(lbl), "%d", presets[i]);
        int sel = (bat_limit_pct == presets[i]);
        draw_button(&r_bat_presets[i], lbl, sel ? C_NAVY : C_CARD2, C_INK, f_bold);
    }
    char adj[64];
    snprintf(adj, sizeof(adj), "- 5 %% (vers %d %%)", clamp_i(bat_limit_pct - 5, 40, 100));
    draw_button(&r_bat_minus, adj, C_NAVY2, C_INK, f_bold);
    snprintf(adj, sizeof(adj), "+ 5 %% (vers %d %%)", clamp_i(bat_limit_pct + 5, 40, 100));
    draw_button(&r_bat_plus, adj, C_NAVY2, C_INK, f_bold);
    int ctop = bat_content_top;
    int bottom = H - FH;
    SetClip(0, ctop, W, bottom - ctop);
    if (content.n == 0) {
        SetFont(f_body, C_MUTED);
        DrawTextRect(M, ctop + BASE * 2, W - 2 * M, BASE * 4, "Aucun détail disponible.", ALIGN_LEFT | VALIGN_TOP);
    }
    int y = ctop - scroll_px;
    for (int i = 0; i < content.n; i++) {
        if (y > bottom) break;
        if (y + content.line_h >= ctop - 2) battery_draw_line(content.lines[i].text, content.lines[i].style, y);
        y += content.line_h;
    }
    SetClip(0, 0, W, H);
}

void battery_handle_tap(int x, int y)
{
    battery_layout();
    static const int presets[7] = { 60, 70, 80, 85, 90, 95, 100 };
    int changed = 0;
    for (int i = 0; i < 7; i++) {
        if (rect_hit(&r_bat_presets[i], x, y)) {
            battery_set_limit(presets[i], NULL);
            changed = 1;
            break;
        }
    }
    if (!changed && rect_hit(&r_bat_minus, x, y)) {
        battery_set_limit(bat_limit_pct - 5, NULL);
        changed = 1;
    }
    if (!changed && rect_hit(&r_bat_plus, x, y)) {
        battery_set_limit(bat_limit_pct + 5, NULL);
        changed = 1;
    }
    if (changed) {
        scroll_px = 0;
        refresh_current();
    }
}

void battery_timer_tick(void)
{
    static int was_over = 0;
    static time_t last_alert_at = 0;
    BatteryInfo b;
    int rc = battery_read_info(&b);
    int cap = (rc == 0) ? b.capacity : GetBatteryPower();
    int charging = IsCharging() || (b.status[0] && !strcasecmp(b.status, "Charging"));
    if (bat_limit_pct > 0 && bat_limit_pct < 100 && charging && cap >= bat_limit_pct) {
        time_t now = time(NULL);
        if (!was_over || now - last_alert_at >= 900) {
            char msg[220];
            snprintf(msg, sizeof(msg), "Batterie à %d %% : la limite de %d %% est atteinte. Débranchez le chargeur.", cap, bat_limit_pct);
            log_line("Alerte batterie : %d %% (limite %d %%)", cap, bat_limit_pct);
            Message(ICON_WARNING, "Limite de charge", msg, 2500);
            last_alert_at = now;
        }
        was_over = 1;
    } else {
        was_over = 0;
        if (!charging) last_alert_at = 0;
    }
    SetWeakTimer("pbtoolkit-battery", battery_timer_tick, 60000);
}

void battery_start_monitor(void)
{
    battery_apply_limit();
    SetWeakTimer("pbtoolkit-battery", battery_timer_tick, 60000);
}
