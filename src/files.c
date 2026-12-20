#include "app.h"

#define FILES_MAX 512
#define FILE_NAME_MAX 256

typedef struct {
    char name[FILE_NAME_MAX];
    int is_dir;
    int is_link;
    long long size;
    time_t mtime;
    mode_t mode;
} FileEntry;

static FileEntry entries[FILES_MAX];
static int entry_count = 0;
static char cwd[PATH_MAX];
static char clipboard[PATH_MAX];
static int clipboard_move = 0;
static int show_hidden = 0;
static int sort_mode = 0;
static int files_ready = 0;
static char files_error[256];
static char preview_path[PATH_MAX];

static Rect r_files_parent, r_files_sort, r_files_hidden, r_files_paste, r_files_new;
static int files_list_top = 0, files_row_h = 0;

static void files_join(const char *dir, const char *name, char *out, size_t n)
{
    if (!dir || !dir[0]) dir = "/";
    if (dir[strlen(dir) - 1] == '/') snprintf(out, n, "%s%s", dir, name);
    else snprintf(out, n, "%s/%s", dir, name);
}

static const char *files_base(const char *path)
{
    const char *s = strrchr(path, '/');
    return s ? s + 1 : path;
}

static int files_count_children(const char *path)
{
    DIR *d = opendir(path);
    if (!d) return -1;
    int n = 0;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        n++;
    }
    closedir(d);
    return n;
}

static int files_hidden_count(void)
{
    DIR *d = opendir(cwd);
    if (!d) return 0;
    int n = 0;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        if (e->d_name[0] == '.') n++;
    }
    closedir(d);
    return n;
}

static void files_mode(mode_t mode, char out[11])
{
    out[0] = S_ISDIR(mode) ? 'd' : (S_ISLNK(mode) ? 'l' : (S_ISREG(mode) ? '-' : '?'));
    static const char *const rwx = "rwxrwxrwx";
    for (int i = 0; i < 9; i++) out[i + 1] = (mode & (1 << (8 - i))) ? rwx[i] : '-';
    out[10] = 0;
}

static int files_cmp(const void *a, const void *b)
{
    const FileEntry *fa = (const FileEntry *)a;
    const FileEntry *fb = (const FileEntry *)b;
    if (fa->is_dir != fb->is_dir) return fb->is_dir - fa->is_dir;
    if (sort_mode == 1 && fa->size != fb->size) return fa->size < fb->size ? 1 : -1;
    if (sort_mode == 2 && fa->mtime != fb->mtime) return fa->mtime < fb->mtime ? 1 : -1;
    return strcasecmp(fa->name, fb->name);
}

static void files_load(void)
{
    if (!files_ready) {
        files_ready = 1;
        copy_str(cwd, sizeof(cwd), path_exists("/mnt/ext1") ? "/mnt/ext1" : "/");
    }
    entry_count = 0;
    files_error[0] = 0;
    DIR *d = opendir(cwd);
    if (!d && strcmp(cwd, "/mnt/ext1") != 0) {
        copy_str(cwd, sizeof(cwd), "/mnt/ext1");
        d = opendir(cwd);
    }
    if (!d) {
        snprintf(files_error, sizeof(files_error), "Impossible d'ouvrir %s : %s", cwd, strerror(errno));
        return;
    }
    struct dirent *e;
    while ((e = readdir(d)) != NULL && entry_count < FILES_MAX) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        if (e->d_name[0] == '.' && !show_hidden) continue;
        char p[PATH_MAX];
        files_join(cwd, e->d_name, p, sizeof(p));
        struct stat ls, st;
        if (lstat(p, &ls) != 0) continue;
        int follow_ok = (stat(p, &st) == 0);
        if (!follow_ok) st = ls;
        FileEntry *f = &entries[entry_count++];
        memset(f, 0, sizeof(*f));
        copy_str(f->name, sizeof(f->name), e->d_name);
        f->is_dir = S_ISDIR(st.st_mode);
        f->is_link = S_ISLNK(ls.st_mode);
        f->size = S_ISREG(st.st_mode) ? (long long)st.st_size : 0;
        f->mtime = st.st_mtime;
        f->mode = ls.st_mode;
    }
    closedir(d);
    if (entry_count > 1) qsort(entries, (size_t)entry_count, sizeof(FileEntry), files_cmp);
}

void files_prepare(void)
{
    files_load();
}

static void files_layout(void);

int files_max_scroll(void)
{
    files_layout();
    int bottom = H - FH;
    int h = files_list_top + entry_count * files_row_h + BASE / 2 - bottom;
    return h > 0 ? h : 0;
}

static void files_layout(void)
{
    int y = HH + BASE / 2;
    y += BASE * 2 + BASE / 2;
    int gap = BASE / 3;
    int bw = (W - 2 * M - 4 * gap) / 5;
    int bh = BASE * 2;
    Rect *buttons[5] = { &r_files_parent, &r_files_sort, &r_files_hidden, &r_files_paste, &r_files_new };
    for (int i = 0; i < 5; i++) {
        buttons[i]->x = M + i * (bw + gap);
        buttons[i]->y = y;
        buttons[i]->w = bw;
        buttons[i]->h = bh;
    }
    files_list_top = y + bh + BASE / 2;
    files_row_h = BASE * 7 / 2;
}

void files_draw(void)
{
    files_layout();
    int y0 = HH + BASE / 2;
    char pathbuf[PATH_MAX + 32];
    snprintf(pathbuf, sizeof(pathbuf), "%s", cwd);
    char fitted[PATH_MAX + 32];
    fit_text(fitted, sizeof(fitted), pathbuf, W - 2 * M, f_bold);
    SetFont(f_bold, C_INK);
    DrawTextRect(M, y0, W - 2 * M, BASE * 2, fitted, ALIGN_LEFT | VALIGN_MIDDLE);
    draw_button(&r_files_parent, "Parent", C_NAVY2, C_INK, f_small);
    draw_button(&r_files_sort, sort_mode == 0 ? "Tri : nom" : (sort_mode == 1 ? "Tri : taille" : "Tri : date"), C_CARD2, C_INK, f_small);
    draw_button(&r_files_hidden, show_hidden ? "Cachés : oui" : "Cachés : non", show_hidden ? C_NAVY : C_CARD2, C_INK, f_small);
    draw_button(&r_files_paste, "Coller", clipboard[0] ? C_NAVY2 : C_CARD, C_INK, f_small);
    draw_button(&r_files_new, "Nouveau", C_CARD2, C_INK, f_small);
    int top = files_list_top;
    int bottom = H - FH;
    SetClip(0, top, W, bottom - top);
    if (files_error[0]) {
        SetFont(f_body, C_MUTED);
        DrawTextRect(M, top + BASE, W - 2 * M, BASE * 6, files_error, ALIGN_LEFT | VALIGN_TOP);
    } else if (entry_count == 0) {
        int hidden = files_hidden_count();
        char empty[300];
        if (hidden > 0) snprintf(empty, sizeof(empty), "Aucun élément visible. %d élément(s) caché(s) : activez « Cachés » pour les afficher.", hidden);
        else copy_str(empty, sizeof(empty), "Dossier vide.");
        SetFont(f_body, C_MUTED);
        DrawTextRect(M, top + BASE, W - 2 * M, BASE * 6, empty, ALIGN_LEFT | VALIGN_TOP);
    }
    for (int i = 0; i < entry_count; i++) {
        FileEntry *f = &entries[i];
        int ry = top + i * files_row_h - scroll_px;
        if (ry + files_row_h < top || ry > bottom) continue;
        FillArea(M, ry + 2, W - 2 * M, files_row_h - BASE / 2, C_BG);
        DrawLine(M, ry + files_row_h - 3, W - M, ry + files_row_h - 3, C_RULE);
        FillArea(M, ry + 2, BASE / 5 + 1, files_row_h - BASE / 2, f->is_dir ? C_INK : C_RULE);
        char name[FILE_NAME_MAX + 8];
        snprintf(name, sizeof(name), "%s%s", f->name, f->is_dir ? "/" : "");
        char shown[FILE_NAME_MAX + 8];
        fit_text(shown, sizeof(shown), name, W - 2 * M - BASE * 3, f_bold);
        SetFont(f_bold, C_INK);
        DrawTextRect(M + BASE, ry, W - 2 * M - BASE * 2, files_row_h / 2 + BASE / 4, shown, ALIGN_LEFT | VALIGN_MIDDLE);
        char date[64], size[64], detail[300], mode[11];
        struct tm tm;
        localtime_r(&f->mtime, &tm);
        strftime(date, sizeof(date), "%d/%m/%Y %H:%M", &tm);
        fmt_bytes(f->size, size, sizeof(size));
        files_mode(f->mode, mode);
        if (f->is_dir) snprintf(detail, sizeof(detail), "Dossier - %s - %s%s", date, mode, f->name[0] == '.' ? " - caché" : "");
        else snprintf(detail, sizeof(detail), "%s%s - %s - %s%s", f->is_link ? "Lien - " : "", size, date, mode, f->name[0] == '.' ? " - caché" : "");
        char dfit[300];
        fit_text(dfit, sizeof(dfit), detail, W - 2 * M - BASE * 3, f_small);
        SetFont(f_small, C_MUTED);
        DrawTextRect(M + BASE, ry + files_row_h / 2, W - 2 * M - BASE * 2, files_row_h / 2 - BASE / 4, dfit, ALIGN_LEFT | VALIGN_MIDDLE);
        SetFont(f_big, C_MUTED);
        DrawTextRect(W - M - BASE * 2, ry, BASE * 2 - BASE / 2, files_row_h - BASE / 2, ">", ALIGN_CENTER | VALIGN_MIDDLE);
    }
    SetClip(0, 0, W, H);
}

static void files_navigate(const char *target)
{
    char resolved[PATH_MAX];
    if (!realpath(target, resolved)) {
        Message(ICON_WARNING, "Dossier", "Impossible d'ouvrir ce dossier.", 1500);
        return;
    }
    copy_str(cwd, sizeof(cwd), resolved);
    scroll_px = 0;
    files_load();
}

int files_go_parent(void)
{
    if (!strcmp(cwd, "/")) return 0;
    char target[PATH_MAX];
    snprintf(target, sizeof(target), "%s/..", cwd);
    char resolved[PATH_MAX];
    if (!realpath(target, resolved)) return 0;
    copy_str(cwd, sizeof(cwd), resolved);
    scroll_px = 0;
    files_load();
    return 1;
}

static int files_valid_name(const char *s)
{
    if (!s || !s[0] || !strcmp(s, ".") || !strcmp(s, "..")) return 0;
    if (strchr(s, '/')) return 0;
    return 1;
}

static char op_path[PATH_MAX];
static int op_kind = 0;
static char kb_buf[FILE_NAME_MAX];

static void files_kbd_cb(char *text)
{
    if (!text || !text[0]) return;
    char name[FILE_NAME_MAX];
    copy_str(name, sizeof(name), text);
    char *p = name;
    while (*p == ' ') p++;
    if (p != name) memmove(name, p, strlen(p) + 1);
    size_t n = strlen(name);
    while (n > 0 && name[n - 1] == ' ') name[--n] = 0;
    if (!files_valid_name(name)) {
        Message(ICON_WARNING, "Nom invalide", "Le nom ne doit pas être vide ni contenir « / ».", 1800);
        return;
    }
    if (op_kind == 0) {
        char dst[PATH_MAX];
        char dir[PATH_MAX];
        copy_str(dir, sizeof(dir), op_path);
        char *slash = strrchr(dir, '/');
        if (slash && slash != dir) *slash = 0;
        else if (slash) dir[1] = 0;
        files_join(dir, name, dst, sizeof(dst));
        if (path_exists(dst)) {
            Message(ICON_WARNING, "Renommer", "Un élément porte déjà ce nom.", 1800);
            return;
        }
        if (rename(op_path, dst) != 0) {
            char err[300];
            snprintf(err, sizeof(err), "Renommage impossible : %s", strerror(errno));
            Message(ICON_ERROR, "Renommer", err, 2200);
        }
    } else if (op_kind == 1) {
        char dst[PATH_MAX];
        files_join(cwd, name, dst, sizeof(dst));
        if (mkdir(dst, 0755) != 0) {
            char err[300];
            snprintf(err, sizeof(err), "Création impossible : %s", strerror(errno));
            Message(ICON_ERROR, "Nouveau dossier", err, 2200);
        }
    } else if (op_kind == 2) {
        char dst[PATH_MAX];
        files_join(cwd, name, dst, sizeof(dst));
        int fd = open(dst, O_WRONLY | O_CREAT | O_EXCL, 0644);
        if (fd < 0) {
            char err[300];
            snprintf(err, sizeof(err), "Création impossible : %s", strerror(errno));
            Message(ICON_ERROR, "Nouveau fichier", err, 2200);
        } else close(fd);
    }
}

static void files_prompt_rename(const char *path)
{
    copy_str(op_path, sizeof(op_path), path);
    op_kind = 0;
    copy_str(kb_buf, sizeof(kb_buf), files_base(path));
    OpenKeyboard("Renommer", kb_buf, (int)sizeof(kb_buf) - 1, KBD_NORMAL, files_kbd_cb);
}

static void files_prompt_new(int kind)
{
    op_kind = kind;
    copy_str(kb_buf, sizeof(kb_buf), kind == 1 ? "Nouveau dossier" : "nouveau.txt");
    OpenKeyboard(kind == 1 ? "Nouveau dossier" : "Nouveau fichier", kb_buf, (int)sizeof(kb_buf) - 1, KBD_NORMAL, files_kbd_cb);
}

static void files_show_info(const char *path)
{
    struct stat st, ls;
    if (lstat(path, &ls) != 0 || stat(path, &st) != 0) {
        Message(ICON_ERROR, "Informations", "Impossible de lire cet élément.", 1600);
        return;
    }
    char mode[11], size[64], date[64], acc[64];
    files_mode(ls.st_mode, mode);
    if (S_ISDIR(st.st_mode)) {
        ShowHourglass();
        long long ds = dir_size(path);
        HideHourglass();
        fmt_bytes(ds, size, sizeof(size));
    } else {
        fmt_bytes((long long)st.st_size, size, sizeof(size));
    }
    struct tm tm;
    localtime_r(&st.st_mtime, &tm);
    strftime(date, sizeof(date), "%d/%m/%Y %H:%M", &tm);
    localtime_r(&st.st_atime, &tm);
    strftime(acc, sizeof(acc), "%d/%m/%Y %H:%M", &tm);
    char type[128];
    if (S_ISDIR(st.st_mode)) {
        int children = files_count_children(path);
        if (children >= 0) snprintf(type, sizeof(type), "dossier (%d élément(s) immédiat(s))", children);
        else copy_str(type, sizeof(type), "dossier");
    } else {
        copy_str(type, sizeof(type), S_ISREG(st.st_mode) ? "fichier" : "autre");
    }
    char msg[1400];
    snprintf(msg, sizeof(msg), "Nom : %s\nChemin : %s\nType : %s\nTaille : %s\nDroits : %s\nPropriétaire : uid %d, gid %d\nModifié : %s\nConsulté : %s",
             files_base(path), path, type, size, mode, (int)st.st_uid, (int)st.st_gid, date, acc);
    if (S_ISLNK(ls.st_mode)) {
        char target[PATH_MAX];
        ssize_t n = readlink(path, target, sizeof(target) - 1);
        if (n > 0) {
            target[n] = 0;
            size_t l = strlen(msg);
            snprintf(msg + l, sizeof(msg) - l, "\nLien vers : %s", target);
        }
    }
    DialogSynchro(ICON_INFORMATION | DEF_BUTTON1, "Informations", msg, "OK", NULL, NULL);
}

static void files_paste_action(void)
{
    if (!clipboard[0]) {
        Message(ICON_INFORMATION, "Coller", "Le presse-papiers est vide.", 1400);
        return;
    }
    char dst[PATH_MAX];
    files_join(cwd, files_base(clipboard), dst, sizeof(dst));
    if (!strcmp(clipboard, dst)) {
        Message(ICON_INFORMATION, "Coller", "La source et la destination sont identiques.", 1600);
        return;
    }
    size_t sl = strlen(clipboard);
    if (!strncmp(dst, clipboard, sl) && dst[sl] == '/') {
        Message(ICON_WARNING, "Coller", "Impossible de copier un dossier dans lui-même.", 1800);
        return;
    }
    if (path_exists(dst)) {
        char q[600];
        snprintf(q, sizeof(q), "« %s » existe déjà dans ce dossier.\n\nLe remplacer définitivement ?", files_base(dst));
        if (!confirm_dialog("Coller", q, "Remplacer")) return;
        remove_recursive(dst);
    }
    ShowHourglass();
    int rc = clipboard_move ? move_path(clipboard, dst) : copy_path(clipboard, dst);
    HideHourglass();
    if (rc == 0) {
        if (clipboard_move) clipboard[0] = 0;
        files_load();
        refresh_current();
    } else {
        Message(ICON_ERROR, "Coller", "L'opération a échoué.", 2000);
    }
}

static void files_open_item(const char *path, int is_dir)
{
    if (is_dir) {
        files_navigate(path);
        refresh_current();
        return;
    }
    copy_str(preview_path, sizeof(preview_path), path);
    go_screen(SCR_FILE_VIEW);
}

enum {
    FA_OPEN = 1,
    FA_RENAME,
    FA_COPY,
    FA_MOVE,
    FA_DELETE,
    FA_INFO
};

static imenu files_action_menu[] = {
    { ITEM_ACTIVE, FA_OPEN,   "Ouvrir / aperçu", NULL },
    { ITEM_ACTIVE, FA_RENAME, "Renommer",        NULL },
    { ITEM_ACTIVE, FA_COPY,   "Copier",          NULL },
    { ITEM_ACTIVE, FA_MOVE,   "Déplacer",        NULL },
    { ITEM_ACTIVE, FA_DELETE, "Supprimer",       NULL },
    { ITEM_ACTIVE, FA_INFO,   "Informations",    NULL },
    { 0, 0, NULL, NULL }
};

static char files_action_path[PATH_MAX];
static int files_action_is_dir = 0;

static void files_action_handler(int index)
{
    if (index < 0) return;
    if (index == FA_OPEN) {
        files_open_item(files_action_path, files_action_is_dir);
    } else if (index == FA_RENAME) {
        files_prompt_rename(files_action_path);
    } else if (index == FA_COPY || index == FA_MOVE) {
        copy_str(clipboard, sizeof(clipboard), files_action_path);
        clipboard_move = (index == FA_MOVE);
        Message(ICON_INFORMATION, index == FA_COPY ? "Copier" : "Déplacer",
                index == FA_COPY ? "Élément copié dans le presse-papiers." : "Élément prêt à être déplacé.", 1400);
    } else if (index == FA_DELETE) {
        char q[700];
        snprintf(q, sizeof(q), "Supprimer définitivement :\n\n%s\n\nCette action est irréversible.", files_action_path);
        if (confirm_dialog("Supprimer", q, "Supprimer")) {
            ShowHourglass();
            int rc = remove_recursive(files_action_path);
            HideHourglass();
            if (rc == 0) refresh_current();
            else Message(ICON_ERROR, "Supprimer", "Suppression impossible.", 1800);
        }
    } else if (index == FA_INFO) {
        files_show_info(files_action_path);
    }
}

static void files_item_menu(int idx)
{
    if (idx < 0 || idx >= entry_count) return;
    FileEntry *f = &entries[idx];
    files_join(cwd, f->name, files_action_path, sizeof(files_action_path));
    files_action_is_dir = f->is_dir;
    OpenMenu(files_action_menu, 0, -1, -1, files_action_handler);
}

void files_handle_tap(int x, int y)
{
    files_layout();
    if (rect_hit(&r_files_parent, x, y)) {
        if (files_go_parent()) refresh_current();
        return;
    }
    if (rect_hit(&r_files_sort, x, y)) {
        sort_mode = (sort_mode + 1) % 3;
        files_load();
        refresh_current();
        return;
    }
    if (rect_hit(&r_files_hidden, x, y)) {
        show_hidden = !show_hidden;
        files_load();
        refresh_current();
        return;
    }
    if (rect_hit(&r_files_paste, x, y)) {
        files_paste_action();
        return;
    }
    if (rect_hit(&r_files_new, x, y)) {
        int r = DialogSynchro(ICON_QUESTION, "Nouveau", "Créer dans ce dossier :", "Dossier", "Fichier vide", "Annuler");
        if (r == 1) files_prompt_new(1);
        else if (r == 2) files_prompt_new(2);
        return;
    }
    if (y < files_list_top || y >= H - FH) return;
    int idx = (y + scroll_px - files_list_top) / files_row_h;
    if (idx >= 0 && idx < entry_count) files_item_menu(idx);
}

void build_file_view(void)
{
    content_begin(&content, 1, BASE * 6 / 5);
    if (!preview_path[0]) {
        content_add(&content, "Aucun fichier sélectionné.", 0);
        return;
    }
    content_add(&content, preview_path, 1);
    struct stat st;
    if (stat(preview_path, &st) != 0) {
        content_line(&content, "Impossible d'ouvrir le fichier : %s", strerror(errno));
        return;
    }
    char size[64], date[64];
    fmt_bytes((long long)st.st_size, size, sizeof(size));
    struct tm tm;
    localtime_r(&st.st_mtime, &tm);
    strftime(date, sizeof(date), "%d/%m/%Y %H:%M", &tm);
    content_line(&content, "%s - modifié le %s", size, date);
    if (!S_ISREG(st.st_mode)) {
        content_add(&content, "Cet élément n'est pas un fichier ordinaire.", 0);
        return;
    }
    int cap = 131073;
    char *buf = (char *)malloc((size_t)cap);
    if (!buf) {
        content_add(&content, "Mémoire insuffisante.", 0);
        return;
    }
    int n = read_file(preview_path, buf, cap);
    if (n < 0) {
        content_line(&content, "Lecture impossible : %s", strerror(errno));
        free(buf);
        return;
    }
    int binary = 0;
    for (int i = 0; i < n; i++) {
        unsigned char c = (unsigned char)buf[i];
        if (c == 0 || (c < 0x09) || (c > 0x0d && c < 0x20)) { binary = 1; break; }
    }
    if (binary) {
        content_add(&content, "Fichier binaire : aperçu hexadécimal.", 0);
        int limit = n < 16 * 160 ? n : 16 * 160;
        for (int off = 0; off < limit; off += 16) {
            char line[160];
            int p = snprintf(line, sizeof(line), "%08x  ", off);
            for (int j = 0; j < 16 && off + j < limit; j++) {
                p += snprintf(line + p, sizeof(line) - (size_t)p, "%02x ", (unsigned char)buf[off + j]);
                if (j == 7) p += snprintf(line + p, sizeof(line) - (size_t)p, " ");
            }
            content_add(&content, line, 0);
        }
    } else {
        content_add(&content, buf, 0);
    }
    if (n >= cap - 1) content_add(&content, "\n[Aperçu tronqué à 128 Ko]", 0);
    free(buf);
}
