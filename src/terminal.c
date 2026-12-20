#include "app.h"
#include <sys/wait.h>
#include <poll.h>

Rect r_term_input, r_term_rerun, r_term_clear;
int term_out_top = 0, term_out_bottom = 0;
Content term_content;

static int term_initialized = 0;
static char term_cmd[512];
static char term_kbd_buf[512];

static int term_utf8_len(unsigned char ch)
{
    if (ch < 0x80) return 1;
    if ((ch & 0xE0) == 0xC0) return 2;
    if ((ch & 0xF0) == 0xE0) return 3;
    if ((ch & 0xF8) == 0xF0) return 4;
    return 1;
}

static void term_update_height(void)
{
    term_content.height = term_content.n * term_content.line_h;
}

static void term_emit(const char *text, int style)
{
    Content *c = &term_content;
    if (c->n >= MAX_LINES) {
        int drop = MAX_LINES / 5;
        memmove(&c->lines[0], &c->lines[drop], (size_t)(c->n - drop) * sizeof(CLine));
        c->n -= drop;
    }
    copy_str(c->lines[c->n].text, LINE_LEN, text ? text : "");
    c->lines[c->n].style = (unsigned char)style;
    c->n++;
    term_update_height();
}

static void term_add_wrapped(const char *text, int style)
{
    if (!text) return;
    const char *p = text;
    while (*p) {
        const char *nl = strchr(p, '\n');
        int len = nl ? (int)(nl - p) : (int)strlen(p);
        if (len == 0) {
            term_emit("", style);
        } else {
            char cur[LINE_LEN];
            int clen = 0;
            cur[0] = 0;
            const char *q = p;
            const char *end = p + len;
            SetFont(f_mono, C_INK);
            int maxw = W - 2 * M;
            while (q < end) {
                unsigned char ch = (unsigned char)*q;
                if (ch == '\r') { q++; continue; }
                if (ch == '\t') ch = ' ';
                int cl = term_utf8_len(ch);
                if (q + cl > end) cl = (int)(end - q);
                char cand[LINE_LEN];
                if (clen + cl >= LINE_LEN - 1) {
                    term_emit(cur, style);
                    clen = 0;
                    cur[0] = 0;
                }
                memcpy(cand, cur, (size_t)clen);
                if (cl == 1) cand[clen] = (char)ch;
                else memcpy(cand + clen, q, (size_t)cl);
                cand[clen + cl] = 0;
                if (clen > 0 && StringWidth(cand) > maxw) {
                    term_emit(cur, style);
                    clen = 0;
                    cur[0] = 0;
                    continue;
                }
                memcpy(cur, cand, (size_t)(clen + cl));
                clen += cl;
                cur[clen] = 0;
                q += cl;
            }
            if (clen > 0) term_emit(cur, style);
        }
        if (!nl) break;
        p = nl + 1;
        if (*p == 0) break;
    }
}

static void term_scroll_to_end(void)
{
    int avail = term_out_bottom - term_out_top;
    int ms = term_content.height - avail;
    if (ms < 0) ms = 0;
    scroll_px = ms;
}

void terminal_init(void)
{
    if (term_initialized) return;
    term_initialized = 1;
    term_cmd[0] = 0;
    term_kbd_buf[0] = 0;
    term_content.n = 0;
    term_content.height = 0;
    term_content.small = 1;
    term_content.line_h = BASE * 6 / 5;
    term_add_wrapped("Terminal PBToolkit", 1);
    term_add_wrapped("Commandes exécutées avec l'utilisateur reader, sans root. Dossier courant conservé entre les commandes. Délai maximal : 10 secondes.", 0);
    term_add_wrapped("Touchez la barre de commande ci-dessous ou appuyez sur OK pour saisir une commande.", 0);
}

void terminal_layout(void)
{
    int lh = BASE * 6 / 5;
    if (lh < 12) lh = 12;
    if (term_content.line_h != lh) {
        term_content.line_h = lh;
        term_update_height();
    }
    term_content.small = 1;
    int gap = BASE / 2;
    int bar_h = BASE * 2 + BASE / 3;
    int bw = BASE * 7;
    if (bw > (W - 2 * M) / 3) bw = (W - 2 * M) / 3;
    int by = H - FH - bar_h - BASE / 2;
    r_term_clear.x = W - M - bw;
    r_term_clear.y = by;
    r_term_clear.w = bw;
    r_term_clear.h = bar_h;
    r_term_rerun.x = r_term_clear.x - gap - bw;
    r_term_rerun.y = by;
    r_term_rerun.w = bw;
    r_term_rerun.h = bar_h;
    r_term_input.x = M;
    r_term_input.y = by;
    r_term_input.w = r_term_rerun.x - gap - M;
    if (r_term_input.w < BASE * 6) r_term_input.w = BASE * 6;
    r_term_input.h = bar_h;
    term_out_top = HH + BASE / 2;
    term_out_bottom = by - BASE / 2;
    if (term_out_bottom < term_out_top + lh) term_out_bottom = term_out_top + lh;
}

void terminal_refresh(void)
{
    terminal_layout();
    term_update_height();
}

static void terminal_trim(char *s)
{
    char *p = s;
    while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
    if (p != s) memmove(s, p, strlen(p) + 1);
    size_t n = strlen(s);
    while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\t' || s[n - 1] == '\n' || s[n - 1] == '\r')) s[--n] = 0;
}

static void terminal_clear_output(void)
{
    term_content.n = 0;
    term_update_height();
    scroll_px = 0;
}

static void terminal_execute_internal(const char *raw)
{
    char cmd[512];
    copy_str(cmd, sizeof(cmd), raw ? raw : "");
    terminal_trim(cmd);
    if (!cmd[0]) return;
    copy_str(term_cmd, sizeof(term_cmd), cmd);
    if (!strcmp(cmd, "clear")) {
        terminal_clear_output();
        return;
    }
    char echo[560];
    snprintf(echo, sizeof(echo), "$ %s", cmd);
    term_add_wrapped(echo, 1);
    if (!strcmp(cmd, "help")) {
        term_add_wrapped("Commandes locales : cd [dossier], pwd, clear, help, exit.", 0);
        term_add_wrapped("Tout le reste est exécuté par /bin/sh -c (ls, cat, ps, df, uname, etc.).", 0);
        term_scroll_to_end();
        return;
    }
    if (!strcmp(cmd, "exit") || !strcmp(cmd, "quit")) {
        term_add_wrapped("Utilisez le bouton Retour pour quitter le terminal.", 0);
        term_scroll_to_end();
        return;
    }
    if (!strcmp(cmd, "pwd")) {
        char cwd[PATH_MAX];
        if (getcwd(cwd, sizeof(cwd))) term_add_wrapped(cwd, 0);
        else term_add_wrapped(strerror(errno), 0);
        term_scroll_to_end();
        return;
    }
    int simple_cd = !strcmp(cmd, "cd");
    if (!simple_cd && !strncmp(cmd, "cd ", 3)) {
        simple_cd = (strpbrk(cmd + 3, ";&|<>`$()\"'") == NULL);
    }
    if (simple_cd) {
        char target[512];
        char *arg = cmd + 2;
        while (*arg == ' ' || *arg == '\t') arg++;
        if (!*arg) {
            const char *home = getenv("HOME");
            copy_str(target, sizeof(target), (home && home[0]) ? home : "/mnt/ext1");
        } else if (arg[0] == '~' && (arg[1] == 0 || arg[1] == '/')) {
            const char *home = getenv("HOME");
            if (!home || !home[0]) home = "/mnt/ext1";
            snprintf(target, sizeof(target), "%s%s", home, arg + 1);
        } else {
            copy_str(target, sizeof(target), arg);
        }
        if (chdir(target) != 0) {
            char err[512];
            snprintf(err, sizeof(err), "cd: %s: %s", target, strerror(errno));
            term_add_wrapped(err, 0);
        }
        term_scroll_to_end();
        return;
    }
    int pfd[2];
    if (pipe(pfd) != 0) {
        term_add_wrapped("Impossible de créer le tube de sortie.", 0);
        term_scroll_to_end();
        return;
    }
    pid_t pid = fork();
    if (pid < 0) {
        close(pfd[0]);
        close(pfd[1]);
        term_add_wrapped("Impossible de lancer la commande.", 0);
        term_scroll_to_end();
        return;
    }
    if (pid == 0) {
        close(pfd[0]);
        dup2(pfd[1], STDOUT_FILENO);
        dup2(pfd[1], STDERR_FILENO);
        close(pfd[1]);
        setpgid(0, 0);
        execl("/bin/sh", "sh", "-c", cmd, (char *)NULL);
        _exit(127);
    }
    close(pfd[1]);
    fcntl(pfd[0], F_SETFL, O_NONBLOCK);
    size_t cap = 65536;
    char *out = (char *)malloc(cap);
    size_t outlen = 0;
    int truncated = 0;
    int child_done = 0;
    int status = 0;
    int timedout = 0;
    time_t deadline = time(NULL) + 10;
    while (!child_done) {
        time_t now = time(NULL);
        if (now >= deadline) {
            kill(-pid, SIGKILL);
            kill(pid, SIGKILL);
            timedout = 1;
            deadline = now + 2;
        }
        struct pollfd p;
        p.fd = pfd[0];
        p.events = POLLIN;
        p.revents = 0;
        int pr = poll(&p, 1, 100);
        if (pr > 0 && (p.revents & (POLLIN | POLLHUP | POLLERR | POLLNVAL))) {
            char buf[4096];
            for (;;) {
                ssize_t r = read(pfd[0], buf, sizeof(buf));
                if (r > 0) {
                    if (out && outlen + (size_t)r < cap) {
                        memcpy(out + outlen, buf, (size_t)r);
                        outlen += (size_t)r;
                    } else {
                        truncated = 1;
                    }
                } else {
                    break;
                }
            }
        }
        pid_t w = waitpid(pid, &status, WNOHANG);
        if (w == pid) child_done = 1;
        else if (w < 0) child_done = 1;
    }
    if (out) {
        char buf[4096];
        for (;;) {
            ssize_t r = read(pfd[0], buf, sizeof(buf));
            if (r > 0) {
                if (outlen + (size_t)r < cap) {
                    memcpy(out + outlen, buf, (size_t)r);
                    outlen += (size_t)r;
                } else {
                    truncated = 1;
                }
            } else {
                break;
            }
        }
        out[outlen] = 0;
        if (outlen > 0) {
            for (size_t i = 0; i < outlen; i++) if (out[i] == '\0') out[i] = ' ';
            term_add_wrapped(out, 0);
        }
        free(out);
    }
    close(pfd[0]);
    if (timedout) term_add_wrapped("[Délai de 10 secondes dépassé : commande interrompue]", 1);
    else if (WIFEXITED(status)) {
        int code = WEXITSTATUS(status);
        if (code != 0) {
            char msg[64];
            snprintf(msg, sizeof(msg), "[code de sortie %d]", code);
            term_add_wrapped(msg, 1);
        }
    } else if (WIFSIGNALED(status)) {
        char msg[64];
        snprintf(msg, sizeof(msg), "[terminée par le signal %d]", WTERMSIG(status));
        term_add_wrapped(msg, 1);
    }
    if (truncated) term_add_wrapped("[Sortie tronquée à 64 Ko]", 1);
    term_scroll_to_end();
}

static void terminal_run_and_refresh(const char *raw)
{
    ShowHourglass();
    terminal_execute_internal(raw);
    HideHourglass();
    refresh_current();
}

static void terminal_kbd_cb(char *text)
{
    if (!text || !text[0]) return;
    if (text != term_kbd_buf) copy_str(term_kbd_buf, sizeof(term_kbd_buf), text);
    else term_kbd_buf[sizeof(term_kbd_buf) - 1] = 0;
    terminal_trim(term_kbd_buf);
    if (!term_kbd_buf[0]) return;
    ShowHourglass();
    terminal_execute_internal(term_kbd_buf);
    HideHourglass();
}

void terminal_enter(void)
{
    terminal_layout();
    term_kbd_buf[0] = 0;
    OpenKeyboard("Commande shell", term_kbd_buf, (int)sizeof(term_kbd_buf) - 1, KBD_NORMAL, terminal_kbd_cb);
}

void terminal_handle_tap(int x, int y)
{
    terminal_layout();
    if (rect_hit(&r_term_input, x, y)) {
        terminal_enter();
    } else if (rect_hit(&r_term_rerun, x, y)) {
        if (term_cmd[0]) terminal_run_and_refresh(term_cmd);
        else Message(ICON_INFORMATION, "Terminal", "Aucune commande à relancer.", 1200);
    } else if (rect_hit(&r_term_clear, x, y)) {
        terminal_clear_output();
        term_cmd[0] = 0;
        refresh_current();
    } else if (y >= term_out_top && y <= term_out_bottom && max_scroll() > 0) {
        if (y > (term_out_top + term_out_bottom) / 2) scroll_page(1);
        else scroll_page(-1);
    }
}

void terminal_scroll_by(int dy)
{
    scroll_by(dy);
}

void terminal_draw(void)
{
    terminal_layout();
    int top = term_out_top;
    int bottom = term_out_bottom;
    SetClip(0, top, W, bottom - top);
    int y = top - scroll_px;
    int lh = term_content.line_h;
    for (int i = 0; i < term_content.n; i++) {
        if (y > bottom) break;
        if (y + lh >= top - 2) {
            SetFont(f_mono, term_content.lines[i].style == 1 ? C_BLUE : C_INK);
            DrawTextRect(M, y, W - 2 * M, lh, term_content.lines[i].text, ALIGN_LEFT | VALIGN_TOP);
        }
        y += lh;
    }
    SetClip(0, 0, W, H);
    FillArea(r_term_input.x, r_term_input.y, r_term_input.w, r_term_input.h, C_BG);
    DrawRect(r_term_input.x, r_term_input.y, r_term_input.w, r_term_input.h, C_RULE);
    char line[560];
    if (term_kbd_buf[0]) snprintf(line, sizeof(line), "$ %s", term_kbd_buf);
    else copy_str(line, sizeof(line), "$ Saisir une commande...");
    char fitted[560];
    fit_text(fitted, sizeof(fitted), line, r_term_input.w - BASE, term_kbd_buf[0] ? f_mono : f_small);
    SetFont(term_kbd_buf[0] ? f_mono : f_small, term_kbd_buf[0] ? C_INK : C_MUTED);
    DrawTextRect(r_term_input.x + BASE / 2, r_term_input.y, r_term_input.w - BASE, r_term_input.h, fitted, ALIGN_LEFT | VALIGN_MIDDLE);
    draw_button(&r_term_rerun, "Relancer", term_cmd[0] ? C_NAVY2 : C_CARD, C_INK, f_small);
    draw_button(&r_term_clear, "Effacer", C_CARD, C_INK, f_small);
}
