#ifndef PBTOOLKIT_APP_H
#define PBTOOLKIT_APP_H

#include <limits.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <unistd.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/types.h>
#include <sys/utsname.h>
#include "inkview.h"

#define APP_TITLE "Boîte à outils"
#define APP_VERSION "1.5"
#define SYSDIR "/mnt/ext1/system"
#define CONFIGDIR SYSDIR "/config"
#define APP_DATA SYSDIR "/pbtoolkit"
#define BACKUP_DIR APP_DATA "/backups"
#define LOG_FILE APP_DATA "/pbtoolkit.log"
#define SETTINGS_FILE APP_DATA "/settings.cfg"
#define KNOWN_NETS_EXPORT APP_DATA "/known_nets.cfg"
#define MAX_PATHS 128
#define MAX_APPS 64
#define MAX_PROCS 300
#define MAX_LINES 700
#define LINE_LEN 240
#define MAX_KNOWN_NETS 24
#define NET_FIELDS_MAX 20
#define NET_FIELD_NAME 48
#define NET_FIELD_VALUE 256
#define HOME_ITEMS 15
#define TERM_LINE_LEN 150

#define C_BG 0xFFFFFF
#define C_INK 0x111111
#define C_MUTED 0x555555
#define C_CARD 0xFFFFFF
#define C_CARD2 0xFFFFFF
#define C_NAVY 0x111111
#define C_NAVY2 0x333333
#define C_BLUE 0x222222
#define C_GREEN 0x222222
#define C_ORANGE 0x333333
#define C_RED 0x000000
#define C_PURPLE 0x333333
#define C_TEAL 0x222222
#define C_WHITE 0xFFFFFF
#define C_RULE 0x9A9A9A
#define C_SOFT 0xF2F2F2

enum {
    SCR_HOME = 0,
    SCR_TASKS,
    SCR_RESET,
    SCR_LIGHT,
    SCR_WIFI,
    SCR_NETS,
    SCR_INFO,
    SCR_LOG,
    SCR_ABOUT,
    SCR_BATTERY,
    SCR_TERM,
    SCR_FILES,
    SCR_FILE_VIEW
};

enum {
    ACT_TASKS = 1,
    ACT_CACHE,
    ACT_RESET,
    ACT_LIGHT,
    ACT_WIFI,
    ACT_INFO,
    ACT_SHOT,
    ACT_REFRESH,
    ACT_LOG,
    ACT_REBOOT,
    ACT_OFF,
    ACT_ABOUT,
    ACT_BATTERY,
    ACT_TERM,
    ACT_FILES
};

enum {
    R_READING = 1,
    R_LIBRARY,
    R_WIFI,
    R_HOME,
    R_GLOBAL,
    R_ALL,
    R_RESTORE,
    R_PURGE
};

typedef struct { int x, y, w, h; } Rect;

typedef struct {
    int task;
    char title[160];
    char app[80];
    int nsub;
    int mainpid;
    int active;
    int iscur;
    unsigned int flags;
    long rss_kb;
    long cpu_ticks;
} AppRow;

typedef struct {
    int pid;
    int ppid;
    int pgrp;
    int uid;
    char name[64];
    char cmd[200];
    char state;
    long rss_kb;
    long cpu_ticks;
} ProcRow;

typedef struct {
    char text[LINE_LEN];
    unsigned char style;
} CLine;

typedef struct {
    CLine lines[MAX_LINES];
    int n;
    int line_h;
    int height;
    int small;
} Content;

typedef struct {
    char name[NET_FIELD_NAME];
    char value[NET_FIELD_VALUE];
    int secret;
} NetField;

typedef struct {
    int index;
    int field_count;
    NetField fields[NET_FIELDS_MAX];
} KnownNet;

typedef struct {
    int present;
    int capacity;
    char status[32];
    char health[32];
    char technology[32];
    int has_voltage;
    long voltage_uv;
    int has_current;
    long current_ua;
    int has_temp;
    long temp_dc;
    int has_charge_full;
    long charge_full_uah;
    int has_charge_now;
    long charge_now_uah;
    int has_energy_full;
    long energy_full_uwh;
    int has_energy_now;
    long energy_now_uwh;
    int has_charge_counter;
    long charge_counter_uah;
    int has_cycle_count;
    long cycle_count;
    char model[64];
    char manufacturer[64];
    char sysfs_name[64];
} BatteryInfo;

typedef struct {
    NET_STATE state;
    char ssid[128];
    char dev[64];
    char ip[32];
    char mask[32];
    char gw[32];
    char dns[160];
    char mac[32];
    int signal;
    int connected_secs;
    int speed;
} NetDetails;

extern ifont *f_title, *f_h1, *f_big, *f_body, *f_bold, *f_small, *f_tiny, *f_mono;
extern int W, H, BASE, M, HH, FH, ROW_H, BACK_W, HB_W;
extern int home_row_h, home_cols, home_rows, home_grid_top, home_gap, home_item_w, status_y, status_h;
extern Rect r_hb, r_menu_btn, r_tab_apps, r_tab_procs;
extern Rect l_bright_bar, l_bright_presets[5], l_bright_adj[4], l_toggle;
extern Rect l_warm_bar, l_warm_presets[5], l_warm_adj[4], l_sys_btn;
extern int light_supported, light_has_warm;
extern Rect r_wifi_btn[6];
extern int wifi_info_y, wifi_row_h;
extern Rect r_bat_presets[7], r_bat_minus, r_bat_plus, r_bat_bar;
extern int bat_content_top;
extern int bat_limit_pct, bat_limit_hardware;
extern Rect r_term_input, r_term_rerun, r_term_clear;
extern int term_out_top, term_out_bottom;
extern Content term_content;
extern int screen;
extern int scroll_px;
extern int task_tab;
extern int multitasking_ok;
extern Content content;
extern AppRow apps[MAX_APPS];
extern int app_count;
extern ProcRow procs[MAX_PROCS];
extern int proc_count;
extern KnownNet known_nets[MAX_KNOWN_NETS];
extern int known_count;

int min_i(int a, int b);
int max_i(int a, int b);
int clamp_i(int v, int lo, int hi);
int rect_hit(const Rect *r, int x, int y);
void copy_str(char *dst, size_t n, const char *src);
const char *safe_str(const char *s);
void fmt_bytes(long long b, char *out, size_t n);
void fmt_duration(long secs, char *out, size_t n);
void fmt_cpu(long ticks, char *out, size_t n);
int read_file(const char *path, char *buf, int max);
int read_tail(const char *path, char *buf, int max, int tailbytes);
int path_exists(const char *path);
int mkdir_p(const char *path);
int remove_recursive(const char *path);
int move_path(const char *src, const char *dst);
int copy_path(const char *src, const char *dst);
long long dir_size(const char *path);
long long dir_delete_contents(const char *path, int *errs);
void log_line(const char *fmt, ...);
void content_begin(Content *c, int small, int line_h);
void content_add(Content *c, const char *text, int style);
void content_line(Content *c, const char *fmt, ...);
void fit_text(char *dst, size_t dsz, const char *src, int maxw, const ifont *font);
int get_meminfo(long long *total_kb, long long *avail_kb);
int storage_info(const char *path, long long *total, long long *freep);
void scan_procs(void);
void scan_tasks(void);
int collect_cache_dirs(char dirs[][PATH_MAX], int max);
void collect_reset_paths(int id, char paths[][PATH_MAX], int *n);
int make_backup(const char *reason, char paths[][PATH_MAX], int n, char *out_dir, size_t out_sz);
int find_latest_backup(char *out, size_t out_sz);
int count_backups(void);
int restore_backup(const char *bdir, int *failed);
void get_net_details(NetDetails *nd);
void scan_known_nets(void);
void build_known_nets(void);
int battery_read_info(BatteryInfo *b);
void battery_scan_limit(void);
void battery_load_settings(void);
int battery_set_limit(int pct, int *hardware_applied);
void battery_apply_limit(void);
void battery_start_monitor(void);
void battery_timer_tick(void);
void files_prepare(void);
void files_draw(void);
void files_handle_tap(int x, int y);
int files_max_scroll(void);
int files_go_parent(void);
void build_file_view(void);
void build_battery(void);
void battery_layout(void);
void battery_draw(void);
void battery_handle_tap(int x, int y);
const char *battery_status_label(const char *status);
void terminal_init(void);
void terminal_layout(void);
void terminal_refresh(void);
void terminal_handle_tap(int x, int y);
void terminal_scroll_by(int dy);
void terminal_draw(void);
void terminal_enter(void);
void scroll_by(int dy);
void scroll_page(int dir);
const char *net_state_label(NET_STATE s);
int net_state_color(NET_STATE s);
int fl_bright(void);
int fl_enabled(void);
int fl_warm(void);
void fl_set_bright(int v);
void fl_toggle(void);
void fl_set_warm(int v);
void build_info(void);
void build_about(void);
void build_log(void);

void recompute_layout(void);
void close_fonts(void);
void init_fonts(void);
void draw_button(const Rect *r, const char *label, int bg, int fg, const ifont *font);
void light_layout(void);
void wifi_layout(void);
int tasks_tab_h(void);
int tasks_list_top(void);
int tasks_row_h(void);
int reset_row_h(void);
void draw_screen(void);
void draw_busy(const char *title, const char *sub);
void refresh_current(void);
void refresh_full(void);
void prepare_screen(void);
void go_home(void);
void go_screen(int s);
int max_scroll(void);
void clamp_scroll(void);
void handle_tap(int x, int y);
int handle_key(int key);
int run_app(void);

void info_dialog(const char *title, const char *text);
int confirm_dialog(const char *title, const char *text, const char *ok_label);
void do_reboot(void);
void do_poweroff(void);
void act_clear_cache(void);
void perform_reset(int id);
void confirm_and_reset(int id);
void restore_last_action(void);
void purge_backups_action(void);
void act_screenshot(void);
void act_refresh(void);
void wifi_connect_action(void);
void wifi_disconnect_action(void);

#endif
