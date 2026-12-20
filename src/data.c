#include "app.h"

AppRow apps[MAX_APPS];
int app_count = 0;
ProcRow procs[MAX_PROCS];
int proc_count = 0;
int multitasking_ok = 1;

static int parse_proc_stat(int pid, ProcRow *r, int page_kb)
{
    char path[64], buf[4096];
    snprintf(path, sizeof(path), "/proc/%d/stat", pid);
    if (read_file(path, buf, sizeof(buf)) <= 0) return -1;
    char *lp = strchr(buf, '(');
    char *rp = strrchr(buf, ')');
    if (!lp || !rp || rp <= lp) return -1;
    int nlen = (int)(rp - lp - 1);
    if (nlen > (int)sizeof(r->name) - 1) nlen = (int)sizeof(r->name) - 1;
    memcpy(r->name, lp + 1, (size_t)nlen);
    r->name[nlen] = 0;
    char *p = rp + 1;
    while (*p == ' ') p++;
    char *save = NULL;
    char *tok = strtok_r(p, " ", &save);
    int idx = 0;
    char state = '?';
    int ppid = 0, pgrp = 0;
    unsigned long ut = 0, st = 0;
    long rss_pages = 0;
    while (tok && idx <= 21) {
        if (idx == 0) state = tok[0];
        else if (idx == 1) ppid = atoi(tok);
        else if (idx == 2) pgrp = atoi(tok);
        else if (idx == 11) ut = strtoul(tok, NULL, 10);
        else if (idx == 12) st = strtoul(tok, NULL, 10);
        else if (idx == 21) rss_pages = atol(tok);
        idx++;
        tok = strtok_r(NULL, " ", &save);
    }
    if (idx < 22) return -1;
    r->pid = pid;
    r->ppid = ppid;
    r->pgrp = pgrp;
    r->state = state;
    r->cpu_ticks = (long)(ut + st);
    r->rss_kb = rss_pages * page_kb;
    if (r->rss_kb < 0) r->rss_kb = 0;
    snprintf(path, sizeof(path), "/proc/%d/status", pid);
    if (read_file(path, buf, sizeof(buf)) > 0) {
        char *u = strstr(buf, "Uid:");
        if (u) sscanf(u + 4, "%d", &r->uid);
    }
    snprintf(path, sizeof(path), "/proc/%d/cmdline", pid);
    int n = read_file(path, buf, sizeof(buf));
    if (n > 0) {
        for (int i = 0; i < n; i++) if (buf[i] == 0) buf[i] = ' ';
        buf[n] = 0;
        while (n > 0 && buf[n - 1] == ' ') buf[--n] = 0;
        copy_str(r->cmd, sizeof(r->cmd), buf);
    } else {
        r->cmd[0] = 0;
    }
    return 0;
}

static int proc_cmp(const void *a, const void *b)
{
    const ProcRow *pa = (const ProcRow *)a;
    const ProcRow *pb = (const ProcRow *)b;
    if (pa->rss_kb != pb->rss_kb) return pa->rss_kb < pb->rss_kb ? 1 : -1;
    return pa->pid - pb->pid;
}

void scan_procs(void)
{
    proc_count = 0;
    DIR *d = opendir("/proc");
    if (!d) return;
    long page = sysconf(_SC_PAGESIZE);
    int page_kb = page > 0 ? (int)(page / 1024) : 4;
    int self = (int)getpid();
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (e->d_name[0] < '0' || e->d_name[0] > '9') continue;
        int pid = atoi(e->d_name);
        if (pid <= 1) continue;
        if (proc_count >= MAX_PROCS) break;
        ProcRow r;
        memset(&r, 0, sizeof(r));
        if (parse_proc_stat(pid, &r, page_kb) != 0) continue;
        if (r.cmd[0] == 0 && r.uid == 0) continue;
        if (r.pid == self) {
            char tmp[200];
            snprintf(tmp, sizeof(tmp), "%s (cette application)", r.cmd[0] ? r.cmd : r.name);
            copy_str(r.cmd, sizeof(r.cmd), tmp);
        }
        procs[proc_count++] = r;
    }
    closedir(d);
    qsort(procs, (size_t)proc_count, sizeof(ProcRow), proc_cmp);
}

static int app_cmp(const void *a, const void *b)
{
    const AppRow *pa = (const AppRow *)a;
    const AppRow *pb = (const AppRow *)b;
    if (pa->active != pb->active) return pb->active - pa->active;
    if (pa->iscur != pb->iscur) return pb->iscur - pa->iscur;
    if (pa->rss_kb != pb->rss_kb) return pa->rss_kb < pb->rss_kb ? 1 : -1;
    return strcasecmp(pa->title, pb->title);
}

void scan_tasks(void)
{
    scan_procs();
    app_count = 0;
    multitasking_ok = MultitaskingSupported() ? 1 : 0;
    if (!multitasking_ok) return;
    int ids[64];
    int n = GetTaskList(ids, 64);
    if (n < 0) n = 0;
    if (n > 64) n = 64;
    int active_t = -1, active_s = -1;
    GetActiveTask(&active_t, &active_s);
    int cur = GetCurrentTask();
    for (int i = 0; i < n && app_count < MAX_APPS; i++) {
        int id = ids[i];
        taskinfo *ti = GetTaskInfo(id);
        if (!ti) continue;
        AppRow *a = &apps[app_count];
        memset(a, 0, sizeof(*a));
        a->task = id;
        a->flags = ti->flags;
        a->mainpid = (int)ti->mainpid;
        a->nsub = ti->nsubtasks;
        a->active = (id == active_t) ? 1 : 0;
        a->iscur = (id == cur) ? 1 : 0;
        char appname[80];
        copy_str(appname, sizeof(appname), ti->appname ? ti->appname : "");
        copy_str(a->app, sizeof(a->app), appname);
        char title[160];
        title[0] = 0;
        if (ti->nsubtasks > 0 && ti->subtasks && ti->subtasks[0].name && ti->subtasks[0].name[0]) {
            copy_str(title, sizeof(title), ti->subtasks[0].name);
        }
        if (!title[0]) copy_str(title, sizeof(title), appname[0] ? appname : "(sans nom)");
        copy_str(a->title, sizeof(a->title), title);
        for (int j = 0; j < proc_count; j++) {
            if (procs[j].pgrp == id) {
                a->rss_kb += procs[j].rss_kb;
                a->cpu_ticks += procs[j].cpu_ticks;
            }
        }
        if (a->rss_kb == 0 && a->mainpid > 0) {
            for (int j = 0; j < proc_count; j++) {
                if (procs[j].pid == a->mainpid) {
                    a->rss_kb = procs[j].rss_kb;
                    a->cpu_ticks = procs[j].cpu_ticks;
                    break;
                }
            }
        }
        app_count++;
    }
    qsort(apps, (size_t)app_count, sizeof(AppRow), app_cmp);
}

void get_net_details(NetDetails *nd)
{
    memset(nd, 0, sizeof(*nd));
    nd->state = GetNetState();
    nd->signal = GetNetSignalQuality();
    iv_netinfo *ni = NetInfo();
    network_interface ifc;
    const network_interface *ifp = NULL;
    if (ni) {
        copy_str(nd->ssid, sizeof(nd->ssid), ni->name);
        copy_str(nd->dev, sizeof(nd->dev), ni->device);
        nd->connected_secs = ni->atime;
        nd->speed = ni->speed;
        if (ni->device[0]) {
            memset(&ifc, 0, sizeof(ifc));
            strncpy(ifc.intr, ni->device, sizeof(ifc.intr) - 1);
            ifp = &ifc;
        }
    }
    network_interface_info *ii = GetNetInfo(ifp);
    if (ii) {
        copy_str(nd->ip, sizeof(nd->ip), ii->ip_addr.addr);
        copy_str(nd->mask, sizeof(nd->mask), ii->mask.addr);
        copy_str(nd->mac, sizeof(nd->mac), ii->hw_addr.hw_addr);
        free(ii);
    }
    network_interface *gw = GetNetGateway(ifp);
    if (gw) {
        copy_str(nd->gw, sizeof(nd->gw), gw->addr);
        free(gw);
    }
    network_interface_array *dns = GetNetDNS();
    if (dns) {
        char buf[160];
        buf[0] = 0;
        for (unsigned int i = 0; i < dns->count && i < 3; i++) {
            if (buf[0]) strncat(buf, ", ", sizeof(buf) - strlen(buf) - 1);
            strncat(buf, dns->net_int[i].addr, sizeof(buf) - strlen(buf) - 1);
        }
        copy_str(nd->dns, sizeof(nd->dns), buf);
        free(dns);
    }
    if (!nd->mac[0]) {
        char *mac = GetHwAddress();
        if (mac) copy_str(nd->mac, sizeof(nd->mac), mac);
    }
}

const char *net_state_label(NET_STATE s)
{
    switch (s) {
        case CONNECTED: return "Connecté";
        case CONNECTING: return "Connexion en cours...";
        case DISCONNECTED: return "Déconnecté";
        default: return "État inconnu";
    }
}

int net_state_color(NET_STATE s)
{
    switch (s) {
        case CONNECTED: return C_GREEN;
        case CONNECTING: return C_ORANGE;
        case DISCONNECTED: return C_RED;
        default: return C_MUTED;
    }
}

int fl_bright(void)
{
    int v = GetFrontlightState();
    if (v < 0) return 0;
    return clamp_i(v, 0, 100);
}

int fl_enabled(void)
{
    return GetFrontlightEnabled() ? 1 : 0;
}

int fl_warm(void)
{
    int v = GetFrontlightColor();
    if (v < 0) return 0;
    return clamp_i(v, 0, 100);
}

void fl_set_bright(int v)
{
    v = clamp_i(v, 0, 100);
    if (v > 0) SetFrontlightEnabled(1);
    SetFrontlightState(v);
    if (v == 0) SetFrontlightEnabled(0);
}

void fl_toggle(void)
{
    if (fl_enabled()) {
        SetFrontlightEnabled(0);
    } else {
        if (fl_bright() == 0) SetFrontlightState(30);
        SetFrontlightEnabled(1);
    }
}

void fl_set_warm(int v)
{
    v = clamp_i(v, 0, 100);
    if (!fl_enabled()) {
        if (fl_bright() == 0) SetFrontlightState(30);
        SetFrontlightEnabled(1);
    }
    SetFrontlightColor(v);
}
