#include "app.h"

KnownNet known_nets[MAX_KNOWN_NETS];
int known_count = 0;
static char known_source[200];
static char known_diag[240];
static int known_secrets = 0;

static void cfg_trim_left(char **ps)
{
    char *s = *ps;
    while (*s == ' ' || *s == '\t') s++;
    *ps = s;
}

static void cfg_trim_right(char *s)
{
    int n = (int)strlen(s);
    while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\t' || s[n - 1] == '\r' || s[n - 1] == '\n')) s[--n] = 0;
}

static int known_index(const char *s, size_t len, int *out)
{
    if (len == 0 || len > 6) return -1;
    int v = 0;
    for (size_t i = 0; i < len; i++) {
        if (s[i] < '0' || s[i] > '9') return -1;
        v = v * 10 + (s[i] - '0');
    }
    if (v < 0 || v > 999) return -1;
    *out = v;
    return 0;
}

static int ends_with(const char *s, const char *suffix)
{
    size_t a = strlen(s), b = strlen(suffix);
    return a >= b && strcasecmp(s + a - b, suffix) == 0;
}

static int is_secret_field(const char *name)
{
    static const char *const exact[] = {
        "key", "psk", "pass", "passwd", "password", "passphrase", "pwd",
        "wpa_psk", "wep_key", "wep_key0", "psk0", "passw", "secret"
    };
    for (size_t i = 0; i < sizeof(exact) / sizeof(exact[0]); i++) {
        if (strcasecmp(name, exact[i]) == 0) return 1;
    }
    if (ends_with(name, "_password") || ends_with(name, "_passphrase") ||
        ends_with(name, "_wpa_psk") || ends_with(name, "_wep_key") ||
        ends_with(name, "_secret")) return 1;
    return 0;
}

static NetField *net_find_field(KnownNet *net, const char *name)
{
    if (!net) return NULL;
    for (int i = 0; i < net->field_count; i++) {
        if (!strcasecmp(net->fields[i].name, name)) return &net->fields[i];
    }
    return NULL;
}

static const char *net_field_value(const KnownNet *net, const char *name)
{
    if (!net) return NULL;
    for (int i = 0; i < net->field_count; i++) {
        if (!strcasecmp(net->fields[i].name, name)) return net->fields[i].value;
    }
    return NULL;
}

static int net_security(const KnownNet *net)
{
    const char *v = net_field_value(net, "security");
    if (!v) v = net_field_value(net, "security_type");
    if (!v) v = net_field_value(net, "encryption");
    if (!v) v = net_field_value(net, "enc");
    return (v && v[0]) ? atoi(v) : -1;
}

static const char *security_label(int v)
{
    switch (v) {
        case NO: return "Ouvert";
        case WEP: return "WEP";
        case WPAEAP: return "WPA Entreprise";
        case WPAPSK: return "WPA/WPA2 personnel";
        default: return NULL;
    }
}

static KnownNet *known_slot(int index)
{
    for (int i = 0; i < known_count; i++) {
        if (known_nets[i].index == index) return &known_nets[i];
    }
    if (known_count >= MAX_KNOWN_NETS) return NULL;
    KnownNet *n = &known_nets[known_count++];
    memset(n, 0, sizeof(*n));
    n->index = index;
    return n;
}

static void add_field(KnownNet *net, const char *name, const char *value)
{
    if (!net || net->field_count >= NET_FIELDS_MAX) return;
    for (int i = 0; i < net->field_count; i++) {
        if (strcmp(net->fields[i].name, name) == 0) {
            copy_str(net->fields[i].value, sizeof(net->fields[i].value), value);
            return;
        }
    }
    NetField *f = &net->fields[net->field_count++];
    copy_str(f->name, sizeof(f->name), name);
    copy_str(f->value, sizeof(f->value), value);
    f->secret = is_secret_field(name);
}

static int parse_config_file(const char *path)
{
    struct stat st;
    if (stat(path, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size <= 0 || st.st_size > 1024 * 1024) return -1;
    size_t size = (size_t)st.st_size;
    char *buf = (char *)malloc(size + 1);
    if (!buf) return -1;
    int n = read_file(path, buf, (int)size + 1);
    if (n <= 0) {
        free(buf);
        return -1;
    }
    buf[n] = 0;
    char *save = NULL;
    for (char *line = strtok_r(buf, "\r\n", &save); line; line = strtok_r(NULL, "\r\n", &save)) {
        char *p = line;
        cfg_trim_left(&p);
        if (*p == 0 || *p == '#' || *p == '!') continue;
        char *eq = strchr(p, '=');
        if (!eq) continue;
        *eq = 0;
        char *key = p;
        char *val = eq + 1;
        cfg_trim_right(key);
        cfg_trim_left(&val);
        cfg_trim_right(val);
        if (strncmp(key, "wifi.", 5) != 0) continue;
        char *dot = strchr(key + 5, '.');
        if (!dot) continue;
        int idx = -1;
        if (known_index(key + 5, (size_t)(dot - (key + 5)), &idx) != 0) continue;
        const char *fname = dot + 1;
        if (!*fname) continue;
        KnownNet *net = known_slot(idx);
        if (!net) continue;
        add_field(net, fname, val);
    }
    free(buf);
    return 0;
}

static int sort_known(const void *a, const void *b)
{
    const KnownNet *na = (const KnownNet *)a;
    const KnownNet *nb = (const KnownNet *)b;
    return na->index - nb->index;
}

static int value_printable(const char *s)
{
    if (!s || !s[0]) return 0;
    for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
        if (*p < 0x20 && *p != '\t') return 0;
    }
    return 1;
}

static void decode_config(const char *path)
{
    iconfig *cfg = OpenConfig(path, NULL);
    if (!cfg) return;
    for (int i = 0; i < known_count; i++) {
        KnownNet *net = &known_nets[i];
        for (int j = 0; j < net->field_count; j++) {
            NetField *f = &net->fields[j];
            char full[128];
            snprintf(full, sizeof(full), "wifi.%d.%.*s", net->index, (int)sizeof(f->name) - 1, f->name);
            const char *raw = f->value;
            const char *decoded = ReadString(cfg, full, raw);
            if (decoded && decoded[0] && decoded != raw) copy_str(f->value, sizeof(f->value), decoded);
            if (!f->secret) continue;
            const char *sec = ReadSecret(cfg, full, NULL);
            if (sec && sec[0] && value_printable(sec)) {
                copy_str(f->value, sizeof(f->value), sec);
            } else if (sec && sec[0] && !value_printable(f->value)) {
                copy_str(f->value, sizeof(f->value), sec);
            }
        }
    }
    CloseConfigNoSave(cfg);
}

static int try_config_path(const char *path, const char *label)
{
    if (parse_config_file(path) != 0 || known_count == 0) return 0;
    copy_str(known_source, sizeof(known_source), label);
    return 1;
}

typedef struct {
    int used;
    int index;
    char essid[128];
    int nfields;
    struct {
        char name[NET_FIELD_NAME];
        char value[NET_FIELD_VALUE];
    } fields[8];
} SecretCandidate;

static SecretCandidate secret_cands[MAX_KNOWN_NETS];

static SecretCandidate *secret_cand(int index)
{
    for (int i = 0; i < MAX_KNOWN_NETS; i++) {
        if (secret_cands[i].used && secret_cands[i].index == index) return &secret_cands[i];
    }
    for (int i = 0; i < MAX_KNOWN_NETS; i++) {
        if (!secret_cands[i].used) {
            memset(&secret_cands[i], 0, sizeof(secret_cands[i]));
            secret_cands[i].used = 1;
            secret_cands[i].index = index;
            return &secret_cands[i];
        }
    }
    return NULL;
}

static int merge_secret_fields(const char *path)
{
    FILE *fp = fopen(path, "r");
    if (!fp) return 0;
    memset(secret_cands, 0, sizeof(secret_cands));
    char line[2048];
    while (fgets(line, sizeof(line), fp)) {
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = 0;
        char *key = line;
        char *val = eq + 1;
        cfg_trim_left(&key);
        cfg_trim_right(key);
        cfg_trim_left(&val);
        cfg_trim_right(val);
        if (strncmp(key, "wifi.", 5) != 0) continue;
        char *dot = strchr(key + 5, '.');
        if (!dot) continue;
        int idx = -1;
        if (known_index(key + 5, (size_t)(dot - (key + 5)), &idx) != 0) continue;
        const char *fname = dot + 1;
        SecretCandidate *c = secret_cand(idx);
        if (!c) continue;
        if (!strcasecmp(fname, "essid") || !strcasecmp(fname, "ssid") || !strcasecmp(fname, "name")) {
            if (!c->essid[0]) copy_str(c->essid, sizeof(c->essid), val);
        } else if (is_secret_field(fname)) {
            if (c->nfields >= (int)(sizeof(c->fields) / sizeof(c->fields[0]))) continue;
            copy_str(c->fields[c->nfields].name, NET_FIELD_NAME, fname);
            copy_str(c->fields[c->nfields].value, NET_FIELD_VALUE, val);
            c->nfields++;
        }
    }
    fclose(fp);
    int merged = 0;
    for (int i = 0; i < MAX_KNOWN_NETS; i++) {
        SecretCandidate *c = &secret_cands[i];
        if (!c->used || c->nfields == 0) continue;
        KnownNet *net = NULL;
        for (int j = 0; j < known_count; j++) {
            if (known_nets[j].index == c->index) { net = &known_nets[j]; break; }
        }
        if (!net) continue;
        const char *nssid = net_field_value(net, "essid");
        if (!nssid) nssid = net_field_value(net, "ssid");
        if (!nssid) nssid = net_field_value(net, "name");
        if (c->essid[0] && nssid && nssid[0] && strcasecmp(c->essid, nssid) != 0) continue;
        for (int j = 0; j < c->nfields; j++) {
            NetField *ex = net_find_field(net, c->fields[j].name);
            if (ex && ex->value[0] && value_printable(ex->value)) continue;
            add_field(net, c->fields[j].name, c->fields[j].value);
            merged++;
        }
    }
    return merged;
}

static int probe_secrets_from_config(const char *path)
{
    iconfig *cfg = OpenConfig(path, NULL);
    if (!cfg) return 0;
    static const char *const names[] = {
        "key", "psk", "password", "passphrase", "wep_key", "wep_key0", "wpa_psk"
    };
    int found = 0;
    for (int i = 0; i < known_count; i++) {
        KnownNet *net = &known_nets[i];
        for (size_t j = 0; j < sizeof(names) / sizeof(names[0]); j++) {
            NetField *ex = net_find_field(net, names[j]);
            if (ex && ex->value[0] && value_printable(ex->value)) continue;
            char full[128];
            snprintf(full, sizeof(full), "wifi.%d.%s", net->index, names[j]);
            const char *sec = ReadSecret(cfg, full, NULL);
            if (sec && sec[0] && value_printable(sec)) {
                add_field(net, names[j], sec);
                found++;
            }
        }
    }
    CloseConfigNoSave(cfg);
    return found;
}

static void unquote_value(char *s)
{
    cfg_trim_left(&s);
    cfg_trim_right(s);
    if (s[0] != '"') return;
    char *p = s + 1;
    char *q = strrchr(p, '"');
    if (q) *q = 0;
    memmove(s, p, strlen(p) + 1);
}

static int merge_wpa_file(const char *path)
{
    FILE *fp = fopen(path, "r");
    if (!fp) return 0;
    int in_net = 0;
    int merged = 0;
    char ssid[128], psk[256];
    ssid[0] = psk[0] = 0;
    char line[2048];
    while (fgets(line, sizeof(line), fp)) {
        char *p = line;
        cfg_trim_left(&p);
        cfg_trim_right(p);
        if (!*p || *p == '#') continue;
        if (!strncmp(p, "network={", 9)) {
            in_net = 1;
            ssid[0] = psk[0] = 0;
            continue;
        }
        if (in_net && p[0] == '}') {
            if (ssid[0] && psk[0]) {
                for (int i = 0; i < known_count; i++) {
                    KnownNet *net = &known_nets[i];
                    const char *ns = net_field_value(net, "essid");
                    if (!ns) ns = net_field_value(net, "ssid");
                    if (!ns || strcasecmp(ns, ssid) != 0) continue;
                    NetField *ex = net_find_field(net, "psk");
                    if (ex && ex->value[0] && value_printable(ex->value)) continue;
                    add_field(net, "psk", psk);
                    merged++;
                }
            }
            in_net = 0;
            continue;
        }
        if (!in_net) continue;
        char *eq = strchr(p, '=');
        if (!eq) continue;
        *eq = 0;
        char *key = p;
        char *val = eq + 1;
        cfg_trim_right(key);
        unquote_value(val);
        if (!strcasecmp(key, "ssid")) copy_str(ssid, sizeof(ssid), val);
        else if (!strcasecmp(key, "psk") && val[0]) {
            int hex = (strlen(val) == 64);
            for (const char *q = val; hex && *q; q++) {
                if (!strchr("0123456789abcdefABCDEF", *q)) hex = 0;
            }
            if (hex) snprintf(psk, sizeof(psk), "(PSK haché) %s", val);
            else copy_str(psk, sizeof(psk), val);
        }
    }
    fclose(fp);
    return merged;
}

static int try_secret_file(const char *path, const char *skip)
{
    if (!path || !path[0] || (skip && !strcmp(path, skip))) return 0;
    struct stat st;
    if (stat(path, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size <= 0 || st.st_size > 1024 * 1024) return 0;
    int m = merge_secret_fields(path);
    int w = merge_wpa_file(path);
    int pr = probe_secrets_from_config(path);
    if (m + pr > 0) decode_config(path);
    return m + w + pr;
}

static int try_secret_dir(const char *dir, const char *skip)
{
    DIR *d = opendir(dir);
    if (!d) return 0;
    int total = 0;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (e->d_name[0] == '.') continue;
        char p[PATH_MAX];
        snprintf(p, sizeof(p), "%s/%s", dir, e->d_name);
        total += try_secret_file(p, skip);
    }
    closedir(d);
    return total;
}

static int merge_secret_sources(const char *chosen)
{
    static const char *const candidates[] = {
        NETWORKCONFIGFILE,
        "/mnt/ext2/system/config/network.cfg",
        NETWORKCONFIGFILE ".back",
        CONFIGDIR "/wifi.cfg",
        CONFIGDIR "/wpa_supplicant.conf",
        SYSDIR "/wpa_supplicant.conf",
        "/var/etc/wpa_supplicant.conf",
        "/etc/wpa_supplicant.conf",
        "/tmp/wpa_supplicant.conf",
        "/mnt/ext1/wpa_supplicant.conf",
        "/mnt/ext2/wpa_supplicant.conf"
    };
    int total = 0;
    for (size_t i = 0; i < sizeof(candidates) / sizeof(candidates[0]); i++) {
        total += try_secret_file(candidates[i], chosen);
    }
    total += try_secret_dir(CONFIGDIR "/network", chosen);
    total += try_secret_dir("/mnt/ext2/system/config/network", chosen);
    return total;
}

void scan_known_nets(void)
{
    memset(known_nets, 0, sizeof(known_nets));
    known_count = 0;
    known_source[0] = 0;
    known_diag[0] = 0;
    known_secrets = 0;
    const char *path = NULL;
    mkdir_p(APP_DATA);
    int mgr = NetMgrStatus();
    if (mgr <= 0) mgr = NetMgr(1);
    unlink(KNOWN_NETS_EXPORT);
    int rc = GetNetList(KNOWN_NETS_EXPORT);
    if (rc == NET_OK && try_config_path(KNOWN_NETS_EXPORT, "export du gestionnaire réseau (GetNetList)")) {
        path = KNOWN_NETS_EXPORT;
    } else if (try_config_path(NETWORKCONFIGFILE, "fichier de configuration réseau")) {
        path = NETWORKCONFIGFILE;
    } else if (try_config_path(NETWORKCONFIGFILE ".back", "sauvegarde de la configuration réseau")) {
        path = NETWORKCONFIGFILE ".back";
    }
    int merged_secrets = 0;
    if (path) {
        if (known_count > 1) qsort(known_nets, (size_t)known_count, sizeof(KnownNet), sort_known);
        decode_config(path);
        merged_secrets = merge_secret_sources(path);
        snprintf(known_diag, sizeof(known_diag), "Source : %s | GetNetList=%d | gestionnaire=%d | secrets=%d", path, rc, mgr, merged_secrets);
    } else {
        snprintf(known_diag, sizeof(known_diag), "GetNetList=%d, gestionnaire=%d, %s %s", rc, mgr,
                 NETWORKCONFIGFILE, path_exists(NETWORKCONFIGFILE) ? "présent mais sans profil wifi.N.* lisible" : "absent");
    }
    known_secrets = merged_secrets;
    unlink(KNOWN_NETS_EXPORT);
    log_line("Réseaux connus : %d trouvé(s). %s", known_count, known_diag);
}

static const char *field_label(const char *name, char *buf, size_t n)
{
    if (!strcasecmp(name, "essid") || !strcasecmp(name, "ssid")) return "Réseau (SSID)";
    if (!strcasecmp(name, "name") || !strcasecmp(name, "profile")) return "Nom du profil";
    if (!strcasecmp(name, "security") || !strcasecmp(name, "security_type") ||
        !strcasecmp(name, "encryption") || !strcasecmp(name, "enc")) return "Sécurité";
    if (!strcasecmp(name, "auth") || !strcasecmp(name, "auth_alg")) return "Authentification";
    if (!strcasecmp(name, "key_mgmt")) return "Gestion des clés";
    if (is_secret_field(name)) return "Mot de passe";
    if (!strcasecmp(name, "ip") || !strcasecmp(name, "ipaddr") || !strcasecmp(name, "ip_addr")) return "Adresse IP";
    if (!strcasecmp(name, "mask") || !strcasecmp(name, "netmask")) return "Masque";
    if (!strcasecmp(name, "gw") || !strcasecmp(name, "gateway")) return "Passerelle";
    if (!strcasecmp(name, "dns") || !strcasecmp(name, "dns1")) return "DNS 1";
    if (!strcasecmp(name, "dns2")) return "DNS 2";
    if (!strcasecmp(name, "dhcp")) return "DHCP";
    if (!strcasecmp(name, "proxy")) return "Proxy";
    if (!strcasecmp(name, "port")) return "Port";
    if (!strcasecmp(name, "priority")) return "Priorité";
    if (!strcasecmp(name, "hidden")) return "Réseau masqué";
    if (!strcasecmp(name, "mode")) return "Mode de connexion";
    if (!strcasecmp(name, "bssid")) return "BSSID";
    if (!strcasecmp(name, "channel")) return "Canal";
    snprintf(buf, n, "Champ %s", name);
    return buf;
}

static void format_field_value(const NetField *f, char *out, size_t n)
{
    if (!strcasecmp(f->name, "security") || !strcasecmp(f->name, "security_type") ||
        !strcasecmp(f->name, "encryption") || !strcasecmp(f->name, "enc")) {
        int v = atoi(f->value);
        const char *lbl = security_label(v);
        if (lbl) snprintf(out, n, "%s (%d)", lbl, v);
        else snprintf(out, n, "%s", f->value);
        return;
    }
    if (!strcasecmp(f->name, "hidden")) {
        snprintf(out, n, "%s", (f->value[0] == '1') ? "Oui" : "Non");
        return;
    }
    copy_str(out, n, f->value);
}

void build_known_nets(void)
{
    scan_known_nets();
    content_begin(&content, 0, BASE * 3 / 2);
    content_add(&content, "RÉSEAUX WI-FI CONNUS", 1);
    if (known_source[0]) content_line(&content, "Source : %s", known_source);
    else content_line(&content, "Configuration : %s", NETWORKCONFIGFILE);
    if (known_count > 0) {
        if (known_secrets > 0) content_line(&content, "Secrets récupérés hors export : %d.", known_secrets);
        else content_add(&content, "Aucun secret supplémentaire récupéré : le gestionnaire réseau n'exporte pas les clés et network.cfg n'est pas lisible.", 0);
    }
    content_add(&content, "Les mots de passe disponibles sont déchiffrés uniquement pour cet appareil. Ne partagez pas cet écran.", 0);
    if (known_count == 0) {
        content_add(&content, "\nAucun réseau Wi-Fi connu n'a été trouvé.", 0);
        content_line(&content, "Diagnostic : %s", known_diag);
        content_add(&content, "\nAstuce : activez le Wi-Fi, connectez-vous une fois à un réseau, puis rouvrez cet écran. L'application interroge d'abord le gestionnaire réseau du système, puis le fichier network.cfg.", 0);
        return;
    }
    content_line(&content, "%d réseau(x) mémorisé(s).", known_count);
    for (int i = 0; i < known_count; i++) {
        KnownNet *net = &known_nets[i];
        content_add(&content, "\n", 0);
        char head[96];
        snprintf(head, sizeof(head), "RÉSEAU CONNU %d - wifi.%d", i + 1, net->index);
        content_add(&content, head, 1);
        int has_secret = 0;
        for (int j = 0; j < net->field_count; j++) {
            NetField *f = &net->fields[j];
            if (f->secret && f->value[0]) has_secret = 1;
            char lbuf[96];
            const char *label = field_label(f->name, lbuf, sizeof(lbuf));
            char vbuf[NET_FIELD_VALUE];
            format_field_value(f, vbuf, sizeof(vbuf));
            const char *val = vbuf;
            if (f->secret && (!val[0] || !value_printable(val))) val = "(indisponible)";
            else if (!val[0]) val = "(vide)";
            char line[512];
            snprintf(line, sizeof(line), "%s : %s", label, val);
            content_add(&content, line, 0);
        }
        if (!has_secret) {
            int sec = net_security(net);
            if (sec == NO) content_add(&content, "Mot de passe : aucun (réseau ouvert)", 0);
            else if (sec > 0) content_add(&content, "Mot de passe : non fourni par le gestionnaire réseau (réseau protégé)", 0);
            else content_add(&content, "Mot de passe : non disponible", 0);
        }
    }
}
