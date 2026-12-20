#include "app.h"

static int add_cache_dir(char dirs[][PATH_MAX], int *n, int max, const char *path)
{
    if (!path || !path[0] || *n >= max) return 0;
    struct stat st;
    if (lstat(path, &st) != 0 || !S_ISDIR(st.st_mode)) return 0;
    if (strncmp(path, APP_DATA, strlen(APP_DATA)) == 0) return 0;
    for (int i = 0; i < *n; i++) if (!strcmp(dirs[i], path)) return 0;
    copy_str(dirs[*n], PATH_MAX, path);
    (*n)++;
    return 1;
}

int collect_cache_dirs(char dirs[][PATH_MAX], int max)
{
    int n = 0;
    static const char *const safe_cache[] = {
        "adobe", "fbreader", "coolreader", "djviewer", "djview",
        "browser", "webkit", "thumbnails", "covers"
    };
    static const char *const cache_roots[] = {
        SYSDIR "/cache",
        "/mnt/ext2/system/cache"
    };
    for (size_t ri = 0; ri < sizeof(cache_roots) / sizeof(cache_roots[0]); ri++) {
        for (size_t si = 0; si < sizeof(safe_cache) / sizeof(safe_cache[0]); si++) {
            char c[PATH_MAX];
            snprintf(c, sizeof(c), "%s/%s", cache_roots[ri], safe_cache[si]);
            add_cache_dir(dirs, &n, max, c);
        }
    }
    const char *parents[] = {
        "/mnt/ext1/applications",
        "/mnt/ext2/applications",
        SYSDIR
    };
    for (size_t pi = 0; pi < sizeof(parents) / sizeof(parents[0]); pi++) {
        DIR *d = opendir(parents[pi]);
        if (!d) continue;
        struct dirent *e;
        while ((e = readdir(d)) != NULL) {
            if (e->d_name[0] == '.') continue;
            char p[PATH_MAX];
            snprintf(p, sizeof(p), "%s/%s", parents[pi], e->d_name);
            struct stat st;
            if (lstat(p, &st) != 0 || !S_ISDIR(st.st_mode)) continue;
            if (strncmp(p, APP_DATA, strlen(APP_DATA)) == 0) continue;
            char c[PATH_MAX];
            snprintf(c, sizeof(c), "%s/cache", p);
            add_cache_dir(dirs, &n, max, c);
            snprintf(c, sizeof(c), "%s/data/cache", p);
            add_cache_dir(dirs, &n, max, c);
        }
        closedir(d);
    }
    return n;
}

static int add_reset_path(char paths[][PATH_MAX], int *n, int max, const char *p)
{
    if (*n >= max) return 0;
    for (int i = 0; i < *n; i++) if (!strcmp(paths[i], p)) return 0;
    if (!path_exists(p)) return 0;
    copy_str(paths[*n], PATH_MAX, p);
    (*n)++;
    return 1;
}

static void add_config_matches(char paths[][PATH_MAX], int *n, int max, const char *const *subs, int nsubs)
{
    DIR *d = opendir(CONFIGDIR);
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (e->d_name[0] == '.') continue;
        char full[PATH_MAX];
        snprintf(full, sizeof(full), "%s/%s", CONFIGDIR, e->d_name);
        struct stat st;
        if (stat(full, &st) != 0 || S_ISDIR(st.st_mode)) continue;
        char lower[256];
        copy_str(lower, sizeof(lower), e->d_name);
        for (char *q = lower; *q; q++) if (*q >= 'A' && *q <= 'Z') *q = (char)(*q - 'A' + 'a');
        int match = 0;
        for (int i = 0; i < nsubs; i++) {
            if (strstr(lower, subs[i])) { match = 1; break; }
        }
        if (match) add_reset_path(paths, n, max, full);
    }
    closedir(d);
}

void collect_reset_paths(int id, char paths[][PATH_MAX], int *n)
{
    *n = 0;
    static const char *const read_subs[] = {
        "reader", "fbreader", "coolreader", "pdf", "adobe", "epub", "mobi", "djvu", "djview", "lit"
    };
    static const char *const net_subs[] = { "network", "wifi", "wpa", "netagent" };
    if (id == R_READING || id == R_ALL) {
        add_reset_path(paths, n, MAX_PATHS, SYSDIR "/reader");
        add_config_matches(paths, n, MAX_PATHS, read_subs, (int)(sizeof(read_subs) / sizeof(read_subs[0])));
    }
    if (id == R_LIBRARY || id == R_ALL) {
        add_reset_path(paths, n, MAX_PATHS, SYSDIR "/explorer-3");
    }
    if (id == R_WIFI || id == R_ALL) {
        add_reset_path(paths, n, MAX_PATHS, CONFIGDIR "/network.cfg");
        add_reset_path(paths, n, MAX_PATHS, CONFIGDIR "/network");
        add_config_matches(paths, n, MAX_PATHS, net_subs, (int)(sizeof(net_subs) / sizeof(net_subs[0])));
    }
    if (id == R_HOME || id == R_ALL) {
        add_reset_path(paths, n, MAX_PATHS, CONFIGDIR "/desktop");
        add_reset_path(paths, n, MAX_PATHS, CONFIGDIR "/desktop.cfg");
    }
    if (id == R_GLOBAL || id == R_ALL) {
        add_reset_path(paths, n, MAX_PATHS, CONFIGDIR "/global.cfg");
    }
}

int make_backup(const char *reason, char paths[][PATH_MAX], int n, char *out_dir, size_t out_sz)
{
    mkdir_p(APP_DATA);
    mkdir_p(BACKUP_DIR);
    time_t t = time(NULL);
    struct tm tm;
    localtime_r(&t, &tm);
    char base[64];
    strftime(base, sizeof(base), "%Y%m%d-%H%M%S", &tm);
    char bdir[PATH_MAX];
    snprintf(bdir, sizeof(bdir), "%s/%s", BACKUP_DIR, base);
    int suffix = 2;
    while (path_exists(bdir)) {
        snprintf(bdir, sizeof(bdir), "%s/%s-%d", BACKUP_DIR, base, suffix++);
    }
    if (mkdir_p(bdir) != 0) return -1;
    char mpath[PATH_MAX];
    snprintf(mpath, sizeof(mpath), "%s/manifest.txt", bdir);
    FILE *mf = fopen(mpath, "w");
    if (!mf) return -1;
    fprintf(mf, "# PBToolkit backup\n# raison: %s\n# date: %ld\n", reason, (long)t);
    int moved = 0;
    for (int i = 0; i < n; i++) {
        if (!path_exists(paths[i])) {
            fprintf(mf, "M %s\n", paths[i]);
            continue;
        }
        char dst[PATH_MAX];
        snprintf(dst, sizeof(dst), "%s%s", bdir, paths[i]);
        if (move_path(paths[i], dst) == 0) {
            moved++;
            fprintf(mf, "P %s\n", paths[i]);
        } else {
            fprintf(mf, "E %s\n", paths[i]);
        }
    }
    fprintf(mf, "# moved: %d\n", moved);
    fclose(mf);
    if (moved == 0) {
        remove_recursive(bdir);
        if (out_dir && out_sz) out_dir[0] = 0;
        return 0;
    }
    if (out_dir && out_sz) copy_str(out_dir, out_sz, bdir);
    return moved;
}

static int backup_is_restored(const char *bdir)
{
    char p[PATH_MAX];
    snprintf(p, sizeof(p), "%s/RESTORED", bdir);
    return path_exists(p);
}

int find_latest_backup(char *out, size_t out_sz)
{
    DIR *d = opendir(BACKUP_DIR);
    if (!d) return 0;
    char best[256];
    best[0] = 0;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (e->d_name[0] == '.') continue;
        char p[PATH_MAX];
        snprintf(p, sizeof(p), "%s/%s", BACKUP_DIR, e->d_name);
        struct stat st;
        if (stat(p, &st) != 0 || !S_ISDIR(st.st_mode)) continue;
        if (backup_is_restored(p)) continue;
        if (strcmp(e->d_name, best) > 0) copy_str(best, sizeof(best), e->d_name);
    }
    closedir(d);
    if (!best[0]) return 0;
    snprintf(out, out_sz, "%s/%s", BACKUP_DIR, best);
    return 1;
}

int count_backups(void)
{
    DIR *d = opendir(BACKUP_DIR);
    if (!d) return 0;
    int count = 0;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (e->d_name[0] == '.') continue;
        char p[PATH_MAX];
        snprintf(p, sizeof(p), "%s/%s", BACKUP_DIR, e->d_name);
        struct stat st;
        if (stat(p, &st) == 0 && S_ISDIR(st.st_mode) && !backup_is_restored(p)) count++;
    }
    closedir(d);
    return count;
}

int restore_backup(const char *bdir, int *failed)
{
    *failed = 0;
    char mpath[PATH_MAX];
    snprintf(mpath, sizeof(mpath), "%s/manifest.txt", bdir);
    FILE *mf = fopen(mpath, "r");
    if (!mf) return -1;
    char line[PATH_MAX + 32];
    int restored = 0;
    while (fgets(line, sizeof(line), mf)) {
        if (strncmp(line, "P ", 2) != 0) continue;
        char *orig = line + 2;
        size_t len = strlen(orig);
        while (len > 0 && (orig[len - 1] == '\n' || orig[len - 1] == '\r')) orig[--len] = 0;
        if (!orig[0]) continue;
        char src[PATH_MAX];
        snprintf(src, sizeof(src), "%s%s", bdir, orig);
        if (!path_exists(src)) { (*failed)++; continue; }
        if (path_exists(orig)) {
            char repl[PATH_MAX];
            snprintf(repl, sizeof(repl), "%s/replaced%s", bdir, orig);
            if (move_path(orig, repl) != 0) { (*failed)++; continue; }
        }
        if (move_path(src, orig) == 0) restored++;
        else (*failed)++;
    }
    fclose(mf);
    char mark[PATH_MAX];
    snprintf(mark, sizeof(mark), "%s/RESTORED", bdir);
    FILE *rf = fopen(mark, "w");
    if (rf) {
        time_t t = time(NULL);
        fprintf(rf, "%ld restored=%d failed=%d\n", (long)t, restored, *failed);
        fclose(rf);
    }
    return restored;
}
