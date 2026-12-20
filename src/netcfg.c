#include "app.h"

KnownNet known_nets[MAX_KNOWN_NETS];
int known_count = 0;
static char known_source[200];
static char known_diag[240];

static void cfg_trim_left(char **ps)
{
    char *s = *ps;
    while (*s == ' ' || *s == '\t') s++;
    *ps = s;
}

static void cfg_trim_right(char *s)
{
    int n = (int)strlen(s);
    while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\t' || s[n - 1] == '\r')) s[--n] = 0;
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

void scan_known_nets(void)
{
    memset(known_nets, 0, sizeof(known_nets));
    known_count = 0;
    known_source[0] = 0;
    known_diag[0] = 0;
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
    if (path) {
        if (known_count > 1) qsort(known_nets, (size_t)known_count, sizeof(KnownNet), sort_known);
        decode_config(path);
        snprintf(known_diag, sizeof(known_diag), "Source : %s | GetNetList=%d | gestionnaire=%d", path, rc, mgr);
    } else {
        snprintf(known_diag, sizeof(known_diag), "GetNetList=%d, gestionnaire=%d, %s %s", rc, mgr,
                 NETWORKCONFIGFILE, path_exists(NETWORKCONFIGFILE) ? "présent mais sans profil wifi.N.* lisible" : "absent");
    }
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
    if (!strcasecmp(name, "bssid")) return "BSSID";
    if (!strcasecmp(name, "channel")) return "Canal";
    snprintf(buf, n, "Champ %s", name);
    return buf;
}

void build_known_nets(void)
{
    scan_known_nets();
    content_begin(&content, 0, BASE * 3 / 2);
    content_add(&content, "RÉSEAUX WI-FI CONNUS", 1);
    if (known_source[0]) content_line(&content, "Source : %s", known_source);
    else content_line(&content, "Configuration : %s", NETWORKCONFIGFILE);
    content_add(&content, "Les mots de passe sont déchiffrés uniquement pour cet appareil. Ne partagez pas cet écran.", 0);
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
            const char *val = f->value;
            if (f->secret && (!val[0] || !value_printable(val))) val = "(indisponible)";
            else if (!val[0]) val = "(vide)";
            char line[512];
            snprintf(line, sizeof(line), "%s : %s", label, val);
            content_add(&content, line, 0);
        }
        if (!has_secret) content_add(&content, "Mot de passe : aucun (réseau ouvert ou non enregistré)", 0);
    }
}
