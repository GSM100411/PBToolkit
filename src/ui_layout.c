#include "app.h"

ifont *f_title, *f_h1, *f_big, *f_body, *f_bold, *f_small, *f_tiny, *f_mono;
int W, H, BASE, M, HH, FH, ROW_H, BACK_W, HB_W;
int home_row_h, home_cols, home_rows, home_grid_top, home_gap, home_item_w, status_y, status_h;
Rect r_hb, r_menu_btn, r_tab_apps, r_tab_procs;
Rect l_bright_bar, l_bright_presets[5], l_bright_adj[4], l_toggle;
Rect l_warm_bar, l_warm_presets[5], l_warm_adj[4], l_sys_btn;
int light_supported = 0, light_has_warm = 0;
Rect r_wifi_btn[6];
int wifi_info_y = 0, wifi_row_h = 0;

void recompute_layout(void)
{
    W = ScreenWidth();
    H = ScreenHeight();
    int mn = W < H ? W : H;
    BASE = mn / 46;
    if (BASE < 14) BASE = 14;
    M = BASE * 5 / 4;
    HH = BASE * 9 / 2;
    FH = BASE * 2;
    ROW_H = BASE * 7 / 2;
    BACK_W = BASE * 6;
    HB_W = BASE * 5;
    status_y = HH + BASE / 2;
    status_h = BASE * 3 + BASE / 2;
    home_gap = BASE / 2;
    int bottom = H - FH;
    home_grid_top = status_y + status_h + BASE / 2;
    home_cols = 2;
    home_rows = (HOME_ITEMS + home_cols - 1) / home_cols;
    int avail = bottom - home_grid_top - BASE / 2;
    home_row_h = avail / home_rows;
    if (home_row_h > BASE * 5) home_row_h = BASE * 5;
    if (home_row_h < BASE * 2) home_row_h = BASE * 2;
    home_item_w = (W - 2 * M - (home_cols - 1) * home_gap) / home_cols;
}

void close_fonts(void)
{
    if (f_title) { CloseFont(f_title); f_title = NULL; }
    if (f_h1) { CloseFont(f_h1); f_h1 = NULL; }
    if (f_big) { CloseFont(f_big); f_big = NULL; }
    if (f_body) { CloseFont(f_body); f_body = NULL; }
    if (f_bold) { CloseFont(f_bold); f_bold = NULL; }
    if (f_small) { CloseFont(f_small); f_small = NULL; }
    if (f_tiny) { CloseFont(f_tiny); f_tiny = NULL; }
    if (f_mono) { CloseFont(f_mono); f_mono = NULL; }
}

void init_fonts(void)
{
    close_fonts();
    f_title = OpenFont(DEFAULTFONTB, BASE * 3 / 2, 1);
    f_h1 = OpenFont(DEFAULTFONTB, BASE * 6 / 5, 1);
    f_big = OpenFont(DEFAULTFONTB, BASE * 2, 1);
    f_body = OpenFont(DEFAULTFONT, BASE, 1);
    f_bold = OpenFont(DEFAULTFONTB, BASE, 1);
    f_small = OpenFont(DEFAULTFONT, BASE * 4 / 5, 1);
    f_tiny = OpenFont(DEFAULTFONT, BASE * 7 / 10, 1);
    f_mono = OpenFont(DEFAULTFONTM, BASE * 4 / 5, 1);
}

void draw_button(const Rect *r, const char *label, int bg, int fg, const ifont *font)
{
    int accent = (bg == C_NAVY || bg == C_NAVY2 || bg == C_GREEN || bg == C_BLUE ||
                  bg == C_RED || bg == C_ORANGE || bg == C_TEAL || bg == C_PURPLE);
    FillArea(r->x, r->y, r->w, r->h, C_BG);
    DrawRect(r->x, r->y, r->w, r->h, accent ? C_INK : C_RULE);
    int sw = BASE / 6;
    if (sw < 3) sw = 3;
    if (accent) FillArea(r->x, r->y, sw, r->h, C_INK);
    SetFont(font, C_INK);
    DrawTextRect(r->x + sw / 2, r->y, r->w - sw / 2, r->h, label, ALIGN_CENTER | VALIGN_MIDDLE);
}

int tasks_tab_h(void) { return BASE * 2 + BASE / 2; }
int tasks_list_top(void) { return HH + tasks_tab_h() + BASE / 3 + BASE * 2; }

int tasks_row_h(void) { return BASE * 4; }

int reset_row_h(void)
{
    int top = HH + BASE / 2;
    int bottom = H - FH;
    int rh = (bottom - top - BASE / 2) / 8;
    if (rh > BASE * 4 + 8) rh = BASE * 4 + 8;
    if (rh < BASE * 3 + BASE / 2) rh = BASE * 3 + BASE / 2;
    return rh;
}

void wifi_layout(void)
{
    wifi_info_y = HH + BASE / 2 + BASE * 3;
    wifi_row_h = BASE * 6 / 5;
    int btn_y = wifi_info_y + 8 * wifi_row_h + BASE / 2;
    int gap = BASE / 2;
    int bh = BASE * 2 + BASE / 3;
    int bw = (W - 2 * M - gap) / 2;
    for (int i = 0; i < 6; i++) {
        int row = i / 2;
        int col = i % 2;
        r_wifi_btn[i].x = M + col * (bw + gap);
        r_wifi_btn[i].y = btn_y + row * (bh + gap);
        r_wifi_btn[i].w = bw;
        r_wifi_btn[i].h = bh;
    }
}

void light_layout(void)
{
    memset(&l_bright_bar, 0, sizeof(l_bright_bar));
    memset(&l_toggle, 0, sizeof(l_toggle));
    memset(&l_warm_bar, 0, sizeof(l_warm_bar));
    memset(&l_sys_btn, 0, sizeof(l_sys_btn));
    light_supported = (GetFrontlightState() != INT_MIN) ? 1 : 0;
    if (!light_supported) { light_has_warm = 0; return; }
    light_has_warm = (GetFrontlightColor() >= 0) ? 1 : 0;
    int gap = BASE / 2;
    int y = HH + BASE / 2;
    y += BASE * 2 + gap;
    y += BASE * 2 + gap;
    y += BASE * 2 + BASE / 3;
    l_bright_bar.x = M; l_bright_bar.y = y; l_bright_bar.w = W - 2 * M; l_bright_bar.h = BASE;
    y += BASE + BASE * 2 / 3;
    int pw = (W - 2 * M - 4 * gap) / 5;
    for (int i = 0; i < 5; i++) {
        l_bright_presets[i].x = M + i * (pw + gap);
        l_bright_presets[i].y = y;
        l_bright_presets[i].w = pw;
        l_bright_presets[i].h = BASE * 2;
    }
    y += BASE * 2 + gap;
    int aw = (W - 2 * M - 3 * gap) / 4;
    for (int i = 0; i < 4; i++) {
        l_bright_adj[i].x = M + i * (aw + gap);
        l_bright_adj[i].y = y;
        l_bright_adj[i].w = aw;
        l_bright_adj[i].h = BASE * 2;
    }
    y += BASE * 2 + gap;
    l_toggle.x = M; l_toggle.y = y; l_toggle.w = W - 2 * M; l_toggle.h = BASE * 2;
    y += BASE * 2 + BASE;
    if (light_has_warm) {
        y += BASE * 2 + gap;
        y += BASE * 2 + BASE / 3;
        l_warm_bar.x = M; l_warm_bar.y = y; l_warm_bar.w = W - 2 * M; l_warm_bar.h = BASE;
        y += BASE + BASE * 2 / 3;
        for (int i = 0; i < 5; i++) {
            l_warm_presets[i].x = M + i * (pw + gap);
            l_warm_presets[i].y = y;
            l_warm_presets[i].w = pw;
            l_warm_presets[i].h = BASE * 2;
        }
        y += BASE * 2 + gap;
        for (int i = 0; i < 4; i++) {
            l_warm_adj[i].x = M + i * (aw + gap);
            l_warm_adj[i].y = y;
            l_warm_adj[i].w = aw;
            l_warm_adj[i].h = BASE * 2;
        }
        y += BASE * 2 + gap;
    }
    l_sys_btn.x = M; l_sys_btn.y = y; l_sys_btn.w = W - 2 * M; l_sys_btn.h = BASE * 2 + BASE / 3;
}
