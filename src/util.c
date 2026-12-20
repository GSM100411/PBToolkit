#include "app.h"

int min_i(int a, int b) { return a < b ? a : b; }
int max_i(int a, int b) { return a > b ? a : b; }
int clamp_i(int v, int lo, int hi) { if (v < lo) return lo; if (v > hi) return hi; return v; }
int rect_hit(const Rect *r, int x, int y) { return x >= r->x && y >= r->y && x < r->x + r->w && y < r->y + r->h; }

void copy_str(char *dst, size_t n, const char *src)
{
    if (!dst || n == 0) return;
    if (!src) src = "";
    snprintf(dst, n, "%s", src);
}

const char *safe_str(const char *s)
{
    return (s && s[0]) ? s : "(inconnu)";
}

void fmt_bytes(long long b, char *out, size_t n)
{
    if (b < 0) b = 0;
    if (b >= (1024LL * 1024LL * 1024LL)) {
        snprintf(out, n, "%.1f Go", (double)b / (1024.0 * 1024.0 * 1024.0));
    } else if (b >= (1024LL * 1024LL)) {
        snprintf(out, n, "%.0f Mo", (double)b / (1024.0 * 1024.0));
    } else if (b >= 1024LL) {
        snprintf(out, n, "%.0f Ko", (double)b / 1024.0);
    } else {
        snprintf(out, n, "%lld o", b);
    }
    for (char *p = out; *p; p++) if (*p == '.') *p = ',';
}

void fmt_duration(long secs, char *out, size_t n)
{
    if (secs < 0) secs = 0;
    long d = secs / 86400;
    long h = (secs % 86400) / 3600;
    long m = (secs % 3600) / 60;
    long s = secs % 60;
    if (d > 0) snprintf(out, n, "%ld j %ld h %ld min %ld s", d, h, m, s);
    else if (h > 0) snprintf(out, n, "%ld h %ld min %ld s", h, m, s);
    else if (m > 0) snprintf(out, n, "%ld min %ld s", m, s);
    else snprintf(out, n, "%ld s", s);
}

void fmt_cpu(long ticks, char *out, size_t n)
{
    long hz = sysconf(_SC_CLK_TCK);
    if (hz <= 0) hz = 100;
    snprintf(out, n, "%.1f s", (double)ticks / (double)hz);
    for (char *p = out; *p; p++) if (*p == '.') *p = ',';
}

int read_file(const char *path, char *buf, int max)
{
    int fd = open(path, O_RDONLY);
    if (fd < 0) return -1;
    int n = 0;
    while (n < max - 1) {
        ssize_t r = read(fd, buf + n, (size_t)(max - 1 - n));
        if (r <= 0) break;
        n += (int)r;
    }
    close(fd);
    buf[n] = 0;
    return n;
}

int read_tail(const char *path, char *buf, int max, int tailbytes)
{
    int fd = open(path, O_RDONLY);
    if (fd < 0) return -1;
    off_t sz = lseek(fd, 0, SEEK_END);
    if (sz < 0) { close(fd); return -1; }
    off_t start = sz > tailbytes ? sz - tailbytes : 0;
    if (lseek(fd, start, SEEK_SET) < 0) { close(fd); return -1; }
    int n = 0;
    while (n < max - 1) {
        ssize_t r = read(fd, buf + n, (size_t)(max - 1 - n));
        if (r <= 0) break;
        n += (int)r;
    }
    close(fd);
    buf[n] = 0;
    if (start > 0) {
        char *nl = strchr(buf, '\n');
        if (nl) memmove(buf, nl + 1, strlen(nl + 1) + 1);
    }
    return n;
}

int path_exists(const char *path)
{
    struct stat st;
    return lstat(path, &st) == 0;
}

int mkdir_p(const char *path)
{
    char tmp[PATH_MAX];
    size_t len = strlen(path);
    if (len == 0 || len >= sizeof(tmp)) return -1;
    memcpy(tmp, path, len + 1);
    for (char *p = tmp + 1; *p; p++) {
        if (*p == '/') {
            *p = 0;
            mkdir(tmp, 0755);
            *p = '/';
        }
    }
    if (mkdir(tmp, 0755) != 0 && errno != EEXIST) return -1;
    return 0;
}

static void parent_of(const char *path, char *out, size_t n)
{
    char tmp[PATH_MAX];
    copy_str(tmp, sizeof(tmp), path);
    char *slash = strrchr(tmp, '/');
    if (!slash) { copy_str(out, n, "."); return; }
    if (slash == tmp) { copy_str(out, n, "/"); return; }
    *slash = 0;
    copy_str(out, n, tmp);
}

static int copy_file_raw(const char *src, const char *dst)
{
    struct stat st;
    if (stat(src, &st) != 0) return -1;
    int in = open(src, O_RDONLY);
    if (in < 0) return -1;
    int out = open(dst, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (out < 0) { close(in); return -1; }
    char buf[8192];
    int ok = 0;
    for (;;) {
        ssize_t r = read(in, buf, sizeof(buf));
        if (r < 0) { ok = -1; break; }
        if (r == 0) break;
        char *p = buf;
        ssize_t left = r;
        while (left > 0) {
            ssize_t w = write(out, p, (size_t)left);
            if (w <= 0) { ok = -1; break; }
            p += w; left -= w;
        }
        if (ok) break;
    }
    close(in);
    close(out);
    if (ok == 0) chmod(dst, st.st_mode & 0777);
    return ok;
}

static int copy_recursive(const char *src, const char *dst)
{
    struct stat st;
    if (lstat(src, &st) != 0) return -1;
    if (S_ISDIR(st.st_mode)) {
        if (mkdir_p(dst) != 0) return -1;
        DIR *d = opendir(src);
        if (!d) return -1;
        struct dirent *e;
        int rc = 0;
        while ((e = readdir(d)) != NULL) {
            if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
            char s2[PATH_MAX], d2[PATH_MAX];
            snprintf(s2, sizeof(s2), "%s/%s", src, e->d_name);
            snprintf(d2, sizeof(d2), "%s/%s", dst, e->d_name);
            if (copy_recursive(s2, d2) != 0) rc = -1;
        }
        closedir(d);
        return rc;
    }
    if (S_ISREG(st.st_mode)) return copy_file_raw(src, dst);
    return -1;
}

#define WALK_STACK_MAX 256
#define WALK_DIRS_MAX 256
#define WALK_MAX_DEPTH 14
#define WALK_MAX_ENTRIES 20000

typedef struct {
    char path[PATH_MAX];
    int depth;
} WalkItem;

static WalkItem walk_stack[WALK_STACK_MAX];
static char walk_dirs[WALK_DIRS_MAX][PATH_MAX];

static int walk_push(int *top, const char *path, int depth)
{
    if (*top >= WALK_STACK_MAX || !path || !path[0]) return -1;
    copy_str(walk_stack[*top].path, PATH_MAX, path);
    walk_stack[*top].depth = depth;
    (*top)++;
    return 0;
}

int remove_recursive(const char *path)
{
    struct stat st;
    if (lstat(path, &st) != 0) return errno == ENOENT ? 0 : -1;
    if (S_ISDIR(st.st_mode)) {
        int errs = 0;
        dir_delete_contents(path, &errs);
        if (rmdir(path) != 0 && errno != ENOENT) return -1;
        return 0;
    }
    return unlink(path);
}

int copy_path(const char *src, const char *dst)
{
    return copy_recursive(src, dst);
}

int move_path(const char *src, const char *dst)
{
    char par[PATH_MAX];
    parent_of(dst, par, sizeof(par));
    mkdir_p(par);
    if (rename(src, dst) == 0) return 0;
    if (copy_recursive(src, dst) == 0) {
        remove_recursive(src);
        return 0;
    }
    return -1;
}

long long dir_size(const char *path)
{
    if (!path || !path[0] || strlen(path) >= PATH_MAX) return 0;
    int top = 0;
    long long total = 0;
    int visited = 0;
    walk_push(&top, path, 0);
    while (top > 0) {
        WalkItem it = walk_stack[--top];
        if (++visited > WALK_MAX_ENTRIES) break;
        struct stat st;
        if (lstat(it.path, &st) != 0) continue;
        if (!S_ISDIR(st.st_mode)) {
            if (S_ISREG(st.st_mode)) total += (long long)st.st_size;
            continue;
        }
        if (it.depth >= WALK_MAX_DEPTH) continue;
        DIR *d = opendir(it.path);
        if (!d) continue;
        struct dirent *e;
        while ((e = readdir(d)) != NULL) {
            if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
            char child[PATH_MAX];
            int n = snprintf(child, sizeof(child), "%s/%s", it.path, e->d_name);
            if (n < 0 || n >= (int)sizeof(child)) continue;
            walk_push(&top, child, it.depth + 1);
        }
        closedir(d);
    }
    return total;
}

long long dir_delete_contents(const char *path, int *errs)
{
    if (!path || !path[0] || strlen(path) >= PATH_MAX) {
        if (errs) (*errs)++;
        return 0;
    }
    int top = 0;
    int nd = 0;
    int visited = 0;
    long long total = 0;
    if (walk_push(&top, path, 0) != 0) {
        if (errs) (*errs)++;
        return 0;
    }
    while (top > 0) {
        WalkItem it = walk_stack[--top];
        if (++visited > WALK_MAX_ENTRIES) {
            if (errs) (*errs)++;
            continue;
        }
        struct stat st;
        if (lstat(it.path, &st) != 0) {
            if (errno != ENOENT && errs) (*errs)++;
            continue;
        }
        if (S_ISDIR(st.st_mode)) {
            if (it.depth >= WALK_MAX_DEPTH) {
                if (errs) (*errs)++;
                continue;
            }
            if (it.depth > 0) {
                if (nd < WALK_DIRS_MAX) copy_str(walk_dirs[nd++], PATH_MAX, it.path);
                else if (errs) (*errs)++;
            }
            DIR *d = opendir(it.path);
            if (!d) {
                if (errs) (*errs)++;
                continue;
            }
            struct dirent *e;
            while ((e = readdir(d)) != NULL) {
                if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
                char child[PATH_MAX];
                int n = snprintf(child, sizeof(child), "%s/%s", it.path, e->d_name);
                if (n < 0 || n >= (int)sizeof(child)) {
                    if (errs) (*errs)++;
                    continue;
                }
                if (walk_push(&top, child, it.depth + 1) != 0 && errs) (*errs)++;
            }
            closedir(d);
        } else {
            long long sz = S_ISREG(st.st_mode) ? (long long)st.st_size : 0;
            if (unlink(it.path) == 0) total += sz;
            else if (errno != ENOENT && errs) (*errs)++;
        }
    }
    for (int i = nd - 1; i >= 0; i--) {
        if (rmdir(walk_dirs[i]) != 0 && errno != ENOENT && errs) (*errs)++;
    }
    return total;
}

void log_line(const char *fmt, ...)
{
    mkdir_p(APP_DATA);
    struct stat st;
    if (stat(LOG_FILE, &st) == 0 && st.st_size > 200 * 1024) {
        rename(LOG_FILE, LOG_FILE ".old");
    }
    FILE *f = fopen(LOG_FILE, "a");
    if (!f) return;
    time_t t = time(NULL);
    struct tm tm;
    localtime_r(&t, &tm);
    char ts[32];
    strftime(ts, sizeof(ts), "%Y-%m-%d %H:%M:%S", &tm);
    fprintf(f, "[%s] ", ts);
    va_list ap;
    va_start(ap, fmt);
    vfprintf(f, fmt, ap);
    va_end(ap);
    fputc('\n', f);
    fclose(f);
}

static void content_emit(Content *c, const char *text, int style)
{
    if (c->n >= MAX_LINES) return;
    copy_str(c->lines[c->n].text, LINE_LEN, text);
    c->lines[c->n].style = (unsigned char)style;
    c->n++;
    c->height = c->n * c->line_h;
}

static void content_set_font(Content *c, int style)
{
    if (style == 1) SetFont(f_bold, C_BLUE);
    else if (c->small) SetFont(f_small, C_INK);
    else SetFont(f_body, C_INK);
}

static int utf8_char_len(unsigned char ch)
{
    if (ch < 0x80) return 1;
    if ((ch & 0xE0) == 0xC0) return 2;
    if ((ch & 0xF0) == 0xE0) return 3;
    if ((ch & 0xF8) == 0xF0) return 4;
    return 1;
}

static void content_wrap(Content *c, const char *text, int len, int style)
{
    char tmp[1400];
    if (len >= (int)sizeof(tmp)) len = (int)sizeof(tmp) - 1;
    memcpy(tmp, text, (size_t)len);
    tmp[len] = 0;
    int maxw = W - 2 * M;
    content_set_font(c, style);
    char line[LINE_LEN];
    line[0] = 0;
    char *p = tmp;
    while (*p) {
        while (*p == ' ' || *p == '\t') p++;
        if (!*p) break;
        char *q = p;
        while (*q && *q != ' ' && *q != '\t') q++;
        int wlen = (int)(q - p);
        char word[LINE_LEN];
        if (wlen >= LINE_LEN) wlen = LINE_LEN - 1;
        memcpy(word, p, (size_t)wlen);
        word[wlen] = 0;
        p = q;
        char cand[LINE_LEN];
        if (line[0]) snprintf(cand, sizeof(cand), "%s %s", line, word);
        else snprintf(cand, sizeof(cand), "%s", word);
        if (StringWidth(cand) <= maxw) {
            copy_str(line, sizeof(line), cand);
            continue;
        }
        if (line[0]) {
            content_emit(c, line, style);
            line[0] = 0;
        }
        if (StringWidth(word) <= maxw) {
            copy_str(line, sizeof(line), word);
            continue;
        }
        char part[LINE_LEN];
        int plen = 0;
        part[0] = 0;
        const char *u = word;
        while (*u) {
            int cl = utf8_char_len((unsigned char)*u);
            int blen = 0;
            while (blen < cl && u[blen]) blen++;
            if (plen + blen >= LINE_LEN - 1) {
                content_emit(c, part, style);
                plen = 0;
                part[0] = 0;
            }
            memcpy(part + plen, u, (size_t)blen);
            plen += blen;
            part[plen] = 0;
            if (StringWidth(part) > maxw && plen > blen) {
                plen -= blen;
                part[plen] = 0;
                content_emit(c, part, style);
                memcpy(part, u, (size_t)blen);
                plen = blen;
                part[plen] = 0;
            }
            u += blen;
        }
        if (plen) copy_str(line, sizeof(line), part);
    }
    if (line[0]) content_emit(c, line, style);
}

void content_begin(Content *c, int small, int line_h)
{
    c->n = 0;
    c->height = 0;
    c->small = small;
    c->line_h = line_h;
}

void content_add(Content *c, const char *text, int style)
{
    if (!text) return;
    const char *p = text;
    for (;;) {
        const char *nl = strchr(p, '\n');
        int len = nl ? (int)(nl - p) : (int)strlen(p);
        if (len == 0) content_emit(c, "", style);
        else content_wrap(c, p, len, style);
        if (!nl) break;
        p = nl + 1;
        if (*p == 0) break;
    }
}

void content_line(Content *c, const char *fmt, ...)
{
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    content_add(c, buf, 0);
}

void fit_text(char *dst, size_t dsz, const char *src, int maxw, const ifont *font)
{
    if (!dst || dsz == 0) return;
    if (!src) src = "";
    SetFont(font, C_INK);
    if (StringWidth(src) <= maxw) {
        copy_str(dst, dsz, src);
        return;
    }
    char tmp[512];
    copy_str(tmp, sizeof(tmp), src);
    size_t len = strlen(tmp);
    const char *ell = "...";
    int ew = StringWidth(ell);
    while (len > 0) {
        if (StringWidth(tmp) + ew <= maxw) break;
        do {
            len--;
        } while (len > 0 && (((unsigned char)tmp[len] & 0xC0) == 0x80));
        tmp[len] = 0;
    }
    snprintf(dst, dsz, "%s%s", tmp, ell);
}

int get_meminfo(long long *total_kb, long long *avail_kb)
{
    char buf[4096];
    if (read_file("/proc/meminfo", buf, sizeof(buf)) <= 0) return -1;
    long long total = -1, avail = -1, memfree = -1, buffers = 0, cached = 0;
    char *p = buf;
    while (p && *p) {
        char *nl = strchr(p, '\n');
        if (nl) *nl = 0;
        long long v = 0;
        if (sscanf(p, "MemTotal: %lld kB", &v) == 1) total = v;
        else if (sscanf(p, "MemAvailable: %lld kB", &v) == 1) avail = v;
        else if (sscanf(p, "MemFree: %lld kB", &v) == 1) memfree = v;
        else if (sscanf(p, "Buffers: %lld kB", &v) == 1) buffers = v;
        else if (sscanf(p, "Cached: %lld kB", &v) == 1) cached = v;
        if (!nl) break;
        p = nl + 1;
    }
    if (total <= 0) return -1;
    if (avail < 0) avail = memfree + buffers + cached;
    if (avail < 0) avail = 0;
    if (avail > total) avail = total;
    *total_kb = total;
    *avail_kb = avail;
    return 0;
}

int storage_info(const char *path, long long *total, long long *freep)
{
    struct statvfs vfs;
    if (statvfs(path, &vfs) != 0) return -1;
    *total = (long long)vfs.f_blocks * (long long)vfs.f_frsize;
    *freep = (long long)vfs.f_bavail * (long long)vfs.f_frsize;
    return 0;
}
