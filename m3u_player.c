/* 极简 m3u 播放器 - Win32 C 版
   编译: tcc -o m3u_player.exe m3u_player.c
   全部 UI 自绘，图标运行时生成，零外部资源文件
*/
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <math.h>
#include <stdarg.h>

#ifndef CP_ACP
#define CP_ACP 0
#endif
#ifndef CP_UTF8
#define CP_UTF8 65001
#endif
#ifndef MB_ERR_INVALID_CHARS
#define MB_ERR_INVALID_CHARS 0x00000008
#endif
int WINAPI MultiByteToWideChar(UINT, DWORD, const char *, int, wchar_t *, int);
int WINAPI WideCharToMultiByte(UINT, DWORD, const wchar_t *, int, char *, int, const char *, int *);

#define ID_SRC 1001
#define ID_CAT 1003
#define ID_CON 1004
#define ID_STATUS 1005
#define ID_CATLIST 1006
#define ID_CHANLIST 1007
#define ID_MPV 1008
#define ID_UA 1009
#define ID_REF 1010
#define ID_SID 1011
#define ID_SUB 1012
#define ID_LOG 1013
#define ID_SEARCH 1014
#define ID_COPY 2001
#define ID_COPYNAME 2002
#define ID_SRC_EDIT 2003
#define ID_SRC_DEL  2004
#define ID_FAV  2005
#define GRP_FAV (-2)   /* 固定「收藏」分类的 group_sel 哨兵值 */
#define ID_NAME_EDIT 3001
#define ID_NAME_OK   3002
#define ID_NAME_CANCEL 3003
#define ID_NAME_LBL1 3004
#define ID_NAME_LBL2 3005
#define ID_NAME_PREVIEW 3006
#define WM_APP_STATUS (WM_APP + 1)
#define WM_APP_LOG (WM_APP + 2)
#define WM_APP_LOADRESULT (WM_APP + 4)
#define WM_APP_PLAYSTART (WM_APP + 5)   /* mpv 已开始出画：频道三角 → 播放中图标 */
#define WM_APP_PLAYEND   (WM_APP + 6)   /* mpv 退出：清除播放状态（wp=退出码） */
#define RECONNECT_TIMER_ID 2            /* 直播流中断后延迟重连的定时器 */
#define MAX_RECONNECT 3                 /* 直播流最多连续重连次数 */
#define RECONNECT_MIN_PLAY_MS 15000     /* 至少播放这么久才 EOF 才算「中断」；短于此是分段流正常结束，不重连 */

#define MPV_URL "https://github.com/mpv-player/mpv/releases/download/v0.42.0/mpv-v0.42.0-x86_64-pc-windows-msvc.zip"
#define UA_STR "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/126.0.0.0 Safari/537.36"

/* ---- 主题配色（集中样式表：改这一组即可整体换肤）----
   当前为「苹果拉丝铝合金 / 金属银白」：银灰渐变 + 细密横向拉丝，
   钢蓝作克制强调色，文字为石墨灰；TV 图标是唯一的高饱和点缀。
   想换回亮蓝：把 C_ACCENT* 四个改成 #0A84FF 系、C_HEADER 改深色即可。 */
#define C_BG        RGB(0xE8,0xEA,0xEE)
#define C_HEADER    RGB(0xD4,0xD8,0xE0)
#define C_HEADER_BTN RGB(0xBC,0xC2,0xCC)
#define C_ACCENT    RGB(0x5B,0x7C,0xA6)
#define C_ACCENT_D  RGB(0x3A,0x59,0x82)
#define C_ACCENT_L  RGB(0x8B,0xA7,0xC8)
#define C_ACCENT_XL RGB(0xC7,0xD5,0xE7)
#define C_WHITE     RGB(0xFF,0xFF,0xFF)
#define C_TEXT      RGB(0x2B,0x2F,0x37)
#define C_MUTED     RGB(0x72,0x78,0x84)
#define C_BORDER    RGB(0xCB,0xD0,0xD9)
#define C_STRIPE    RGB(0xEF,0xF1,0xF4)
#define C_HOVER     RGB(0xDB,0xE3,0xEE)
/* 金属渐变端点与高光/阴影线 */
#define C_METAL_TOP RGB(0xFC,0xFD,0xFF)
#define C_METAL_MID RGB(0xE0,0xE4,0xEB)
#define C_METAL_BOT RGB(0xC0,0xC6,0xD0)
#define C_METAL_HI  RGB(0xFF,0xFF,0xFF)
#define C_METAL_SH  RGB(0xA3,0xAA,0xB6)
#define C_METAL_DK  RGB(0x7E,0x86,0x93)
/* LED 显示屏：熄灭的墨绿屏底、未点亮像素点、扫描线、荧光字 */
#define C_LED_BG    RGB(0x09,0x14,0x12)
#define C_LED_HOVER RGB(0x11,0x22,0x1D)
#define C_LED_SEL   RGB(0x1C,0x3C,0x32)
#define C_LED_GRID  RGB(0x16,0x28,0x23)
#define C_LED_LINE  RGB(0x05,0x0B,0x0A)
#define C_LED_GREEN RGB(0x67,0xF5,0xB6)   /* 频道屏：荧光青绿 */
#define C_LED_AMBER RGB(0xFF,0xCA,0x66)   /* 类别屏：荧光琥珀 */
#define C_LED_DIMG  RGB(0x1E,0x63,0x49)
#define C_LED_DIMA  RGB(0x6B,0x4A,0x18)
#define C_LED_GRAY  RGB(0x80,0x86,0x8E)   /* 播放失败频道：灰色字 */
#define C_LED_DIMGR RGB(0x31,0x34,0x38)   /* 播放失败频道：暗灰光晕 */
#define C_LED_HI    RGB(0xE6,0xFF,0xF2)
#define C_LED_BEZEL RGB(0x86,0x8E,0x99)
#define HEADER_H    32
#define ROW_H       26
#define ROW1_Y      (HEADER_H + 4)
#define STATUS_Y    (HEADER_H + 32)
#define SEARCH_Y    (HEADER_H + 52)
#define LIST_TOP    (HEADER_H + 78)
#define DOCK_EDGE   6
#define DOCK_TRIG   3
#define TIMER_ID    1
/* 空状态说明：无节目单时仅显示这两行，不显示任何子控件 */
#define HINT_TEXT   L"请通过粘贴(Ctrl-V)直播源m3u链接或文件地址。\n\n" \
                    L"Please paste (Ctrl-V) an m3u playlist URL or a local file path."

#ifndef EM_SETCUEBANNER
#define EM_SETCUEBANNER 0x1501
#endif
#ifndef EC_LEFTMARGIN
#define EC_LEFTMARGIN 1
#endif
#ifndef EC_RIGHTMARGIN
#define EC_RIGHTMARGIN 2
#endif

#ifndef LBS_HASSTRINGS
#define LBS_HASSTRINGS 0x40
#endif
#ifndef ODT_LISTBOX
#define ODT_LISTBOX 2
#endif
#ifndef ODT_BUTTON
#define ODT_BUTTON 4
#endif
#ifndef ODS_SELECTED
#define ODS_SELECTED 0x0001
#endif
#ifndef DT_NOPREFIX
#define DT_NOPREFIX 0x800
#endif
#ifndef DT_END_ELLIPSIS
#define DT_END_ELLIPSIS 0x8000
#endif
#ifndef DT_NOCLIP
#define DT_NOCLIP 0x100
#endif
#ifndef LB_GETITEMRECT
#define LB_GETITEMRECT 0x0198
#endif
/* 走马灯：循环串之间的间隔（纯 ASCII，避免字体缺字） */
#define MQ_SEP      L"   |   "
#define MQ_STEP     2       /* 每个 60ms tick 滚动 2px ≈ 33px/s */
#define MQ_HOLD_IN  10      /* 悬停后先停顿 0.6s 再滚 */
#define MQ_HOLD_END 14      /* 滚完一圈停顿 0.84s */
#ifndef CB_GETDROPPEDSTATE
#define CB_GETDROPPEDSTATE 0x0157
#endif
#ifndef ICON_BIG
#define ICON_BIG 1
#endif
#ifndef ICON_SMALL
#define ICON_SMALL 0
#endif
#ifndef FW_BOLD
#define FW_BOLD 700
#endif
#ifndef DEFAULT_CHARSET
#define DEFAULT_CHARSET 1
#endif
#ifndef CLEARTYPE_QUALITY
#define CLEARTYPE_QUALITY 5
#endif

typedef struct {
    wchar_t *name;
    wchar_t *url;
    int group;
    int failed;   /* 播放失败后置 1，频道名显示灰色；播放成功自动清零 */
    int fav;      /* 1=已收藏 */
} Channel;

static HWND hMain, hSrc, hCatBtn, hConBtn, hStatus;
static HWND hCatList, hChanList, hSearch, hMpv, hMpvLbl;
static HWND hUa, hRef, hSid, hSub, hLog;
static HWND hUaLbl, hRefLbl, hSidLbl;
static HFONT g_font = NULL, g_font_bold = NULL, g_font_led = NULL;
static HBRUSH g_brBg, g_brHeader, g_brWhite, g_brAccent, g_brStripe, g_brHover, g_brBorder;
static HBRUSH g_brLed, g_brLedHover, g_brLedSel, g_brLedSolid, g_brLedLine;
static HBITMAP g_bmLed[3];
static HICON g_iconBig = NULL, g_iconSmall = NULL;
static HBITMAP g_bmLogo = NULL;
static int dock_shown = 0, dock_x = 0, dock_ready = 0;
static int hover_btn = 0, hover_cat = -1, hover_chan = -1, menu_open = 0, hover_close = 0, hover_clear = 0;
/* Ctrl+V 热键按需注册状态：只在停靠栏显示且焦点不在本应用输入框时生效 */
static int hotkey_on = 0;
/* 走马灯：当前 hover 行 + 滚动相位；mq_span=0 表示该行文本未超出，无需滚动 */
static HWND mq_hwnd = NULL;
static int  mq_item = -1, mq_span = 0, mq_phase = 0, mq_hold = 0;
static Channel *chs = NULL;
static int nch = 0, capch = 0;
static wchar_t **groups = NULL;
static int ngroup = 0, capgroup = 0;
static int group_sel = 0;
/* 收藏：按频道 URL 持久化（m3u_favorites.txt），换源/重启仍保留 */
static wchar_t **favs = NULL;
static int nfav = 0, capfav = 0;
static int *visible = NULL;
static int nvisible = 0, capvis = 0;
static int show_cat = 1, console_on = 0;
static int has_content = 0;  /* 是否已加载内容 */
/* 空状态下是否保留源地址栏（有历史/曾加载失败）：让用户无需说明页即可换源重试 */
static int src_bar_needed = 0;
static wchar_t filter[256] = L"";
static int user_width = 0, auto_width = 0, setting_pos = 0;
static HANDLE mpv_proc = NULL, mpv_pipe = NULL;
static HANDLE mpv_ipc = NULL;                 /* mpv 命名管道 IPC 客户端（暂停/恢复控制） */
static wchar_t mpv_ipc_name[256] = L"";
/* 频道行图标状态：0=普通三角 1=起播中(spinner) 2=播放中(均衡器) 3=已暂停(双竖条) */
static int play_idx = -1, play_state = 0, play_spin_phase = 0;
static unsigned play_seq = 0;   /* 每次点频道递增，用于丢弃旧 mpv 的迟到消息 */
static DWORD last_toggle_tick = 0;   /* 最近一次暂停/恢复时刻，抑制双击重复触发 */
/* 直播流中断自动重连：仅对「确实开始过播放后异常提前退出」生效，避免点播播完/主动切台误触 */
static int reconnect_count = 0;      /* 当前频道的连续重连次数 */
static int reconnect_idx = -1;       /* 正在重连的频道索引（-1 表示无） */
static DWORD play_began_tick = 0;    /* 本次 mpv 真正开始出画的时刻，用于判断是否异常提前退出 */
static WNDPROC orig_chan_proc = NULL;
static wchar_t base_url[1024] = L"";
/* 历史源：名称 + 地址（文件里按「名称\t地址」存储，旧格式无名称时按地址推导） */
static wchar_t history[50][1024];
static wchar_t hist_names[50][128];
static int nhistory = 0;
/* 上次成功加载的源：持久化在 m3u_history.txt 首行的 #last= 标记里，不单独开文件 */
static wchar_t last_src[2048] = L"";
/* 当前已成功加载的源：下拉重复选择时不再重新加载 */
static wchar_t loaded_src[2048] = L"";
/* 命名弹窗期间要摘掉全局 Ctrl+V 热键，否则在输入框里粘贴会被主窗口再截一次 */
static int modal_name_dlg = 0;
static char appdir[MAX_PATH];

/* ---------- 小工具 ---------- */
static void *xmalloc(size_t n) { void *p = malloc(n); if (!p) ExitProcess(1); return p; }
static void *xrealloc(void *p, size_t n) { void *q = realloc(p, n); if (!q) ExitProcess(1); return q; }
static wchar_t *dupw(const wchar_t *s) {
    int n = (int)wcslen(s) + 1;
    wchar_t *p = (wchar_t *)xmalloc(n * sizeof(wchar_t));
    memcpy(p, s, n * sizeof(wchar_t));
    return p;
}
static wchar_t *u8(const char *s) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, NULL, 0);
    wchar_t *p = (wchar_t *)xmalloc((n + 1) * sizeof(wchar_t));
    MultiByteToWideChar(CP_UTF8, 0, s, -1, p, n);
    return p;
}
static char *w2u8(const wchar_t *s) {
    int n = WideCharToMultiByte(CP_UTF8, 0, s, -1, NULL, 0, NULL, NULL);
    char *p = (char *)xmalloc(n + 1);
    WideCharToMultiByte(CP_UTF8, 0, s, -1, p, n, NULL, NULL);
    return p;
}
static void get_text(HWND h, wchar_t *buf, int cap) { GetWindowTextW(h, buf, cap); }
static void set_text(HWND h, const wchar_t *s) {
    SetWindowTextW(h, s);
    /* 空状态下状态栏是隐藏控件，文案变化后需重画父窗口中的反馈行 */
    if (!has_content && h == hStatus && hMain) InvalidateRect(hMain, NULL, FALSE);
}
/* 去掉 ComboBox 自动全选产生的亮蓝高亮块，保持银白主题干净 */
static void clear_src_sel(void) {
    wchar_t t[2048]; get_text(hSrc, t, 2048);
    int n = (int)wcslen(t);
    SendMessageW(hSrc, CB_SETEDITSEL, 0, MAKELPARAM(n, n));
}
/* 只重绘某频道行的图标小条带（不闪整屏） */
static void invalidate_play_icon_row(int idx) {
    if (!hChanList || idx < 0) return;
    for (int i = 0; i < nvisible; i++) if (visible[i] == idx) {
        RECT ir;
        if (SendMessageW(hChanList, LB_GETITEMRECT, i, (LPARAM)&ir) != LB_ERR) {
            RECT strip = {ir.left + 4, ir.top, ir.left + 21, ir.bottom};
            InvalidateRect(hChanList, &strip, FALSE);
        }
        break;
    }
}
/* 频道播放失败/恢复时重绘整行：文字颜色不局限于左侧图标小条带 */
static void invalidate_channel_row(int idx) {
    if (!hChanList || idx < 0) return;
    for (int i = 0; i < nvisible; i++) if (visible[i] == idx) {
        RECT ir;
        if (SendMessageW(hChanList, LB_GETITEMRECT, i, (LPARAM)&ir) != LB_ERR)
            InvalidateRect(hChanList, &ir, FALSE);
        break;
    }
}
/* 更新单个频道的失败态；只在状态变化后触发重绘 */
static void set_channel_failed(int idx, int failed) {
    if (idx < 0 || idx >= nch || chs[idx].failed == failed) return;
    chs[idx].failed = failed;
    invalidate_channel_row(idx);
}
/* 设置当前频道的图标状态：普通三角 → 起播 spinner → 播放中均衡器 */
static void set_play_icon(int idx, int state) {
    invalidate_play_icon_row(play_idx);
    play_idx = idx;
    play_state = state;
    play_spin_phase = 0;
    invalidate_play_icon_row(idx);
}
static int is_ws(wchar_t c) { return c == L' ' || c == L'\t' || c == L'\r' || c == L'\n'; }
static wchar_t *trim(wchar_t *s) {
    while (is_ws(*s)) s++;
    wchar_t *e = s + wcslen(s);
    while (e > s && is_ws(e[-1])) e--;
    *e = 0;
    return s;
}
static wchar_t *next_line(wchar_t **p) {
    if (!*p || !**p) return NULL;
    wchar_t *s = *p, *e = wcschr(s, L'\n');
    if (e) { *e = 0; *p = e + 1; } else *p = s + wcslen(s);
    return trim(s);
}
static int has_scheme(const wchar_t *s) { return wcsstr(s, L"://") != NULL; }
/* 忽略大小写的子串查找（错误行收集与 m3u 校验共用） */
static int wcsicmp_prefix(const wchar_t *s, const wchar_t *pre) {
    for (; *pre; s++, pre++)
        if (towlower((wint_t)*s) != towlower((wint_t)*pre)) return 0;
    return 1;
}
static wchar_t *wcsistr(const wchar_t *hay, const wchar_t *needle) {
    for (; *hay; hay++)
        if (wcsicmp_prefix(hay, needle)) return (wchar_t *)hay;
    return NULL;
}
static int looks_like_html(const wchar_t *s) {
    static const wchar_t *tags[] = {L"<!doctype", L"<html", L"<head", L"<body",
                                    L"<script", L"<iframe", L"<meta", NULL};
    for (int i = 0; tags[i]; i++)
        if (wcsistr(s, tags[i])) return 1;
    return 0;
}
static int file_exists_w(const wchar_t *p) { return GetFileAttributesW(p) != INVALID_FILE_ATTRIBUTES; }
static wchar_t w_lower(wchar_t c) { return (c >= L'A' && c <= L'Z') ? c + 32 : c; }
/* 大小写不敏感的子串匹配：英文忽略大小写，中文按原字符比较 */
static int match_i(const wchar_t *hay, const wchar_t *needle) {
    if (!needle || !*needle) return 1;
    for (const wchar_t *h = hay; *h; h++) {
        const wchar_t *a = h, *b = needle;
        while (*a && *b && w_lower(*a) == w_lower(*b)) { a++; b++; }
        if (!*b) return 1;
    }
    return 0;
}
static void init_appdir(void) {
    GetModuleFileNameA(NULL, appdir, MAX_PATH);
    char *slash = strrchr(appdir, '\\');
    if (slash) slash[1] = 0;
}
static void path_join(char *out, const char *name) { sprintf(out, "%s%s", appdir, name); }

/* ---------- 右键诊断日志：写入 exe 同目录 m3u_dbg.log，用于确认消息是否到达 ---------- */
static void dbglog(const char *fmt, ...) {
    char path[MAX_PATH], line[1024];
    va_list ap;
    FILE *f;
    path_join(path, "m3u_dbg.log");
    f = fopen(path, "a");
    if (!f) return;
    va_start(ap, fmt);
    vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);
    fprintf(f, "%s\n", line);
    fclose(f);
}

/* ---------- TV 图标：像素级绘制，超采样抗锯齿 ---------- */
static int in_rr(float x, float y, float x0, float y0, float x1, float y1, float r) {
    if (x < x0 || x > x1 || y < y0 || y > y1) return 0;
    float cx = 0, cy = 0; int corner = 0;
    if (x < x0 + r && y < y0 + r)      { cx = x0 + r; cy = y0 + r; corner = 1; }
    else if (x > x1 - r && y < y0 + r) { cx = x1 - r; cy = y0 + r; corner = 1; }
    else if (x < x0 + r && y > y1 - r) { cx = x0 + r; cy = y1 - r; corner = 1; }
    else if (x > x1 - r && y > y1 - r) { cx = x1 - r; cy = y1 - r; corner = 1; }
    if (corner) { float dx = x - cx, dy = y - cy; return dx * dx + dy * dy <= r * r; }
    return 1;
}
static int near_seg(float x, float y, float ax, float ay, float bx, float by, float w) {
    float dx = bx - ax, dy = by - ay;
    float t = ((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy);
    if (t < 0) t = 0; if (t > 1) t = 1;
    float px = ax + t * dx - x, py = ay + t * dy - y;
    return px * px + py * py <= w * w;
}
/* 返回该采样点的颜色；hit=0 表示透明 */
static void tv_sample(float fx, float fy, int *R, int *G, int *B, int *hit) {
    *hit = 0; *R = *G = *B = 0;
    /* 机身：橙红→紫的斜向渐变圆角矩形 */
    if (in_rr(fx, fy, 0.05f, 0.13f, 0.95f, 0.85f, 0.16f)) {
        float t = 0.62f * fx + 0.38f * fy;
        int r = (int)(0xFF + (0x9B - 0xFF) * t);
        int g = (int)(0x6B + (0x5B - 0x6B) * t);
        int b = (int)(0x4A + (0xF0 - 0x4A) * t);
        *R = r; *G = g; *B = b; *hit = 1;
        /* 左上高光斜带 */
        float d = fx - fy * 0.55f - 0.02f;
        if (d > -0.055f && d < 0.055f) {
            *R = (int)(r + (255 - r) * 0.35f);
            *G = (int)(g + (255 - g) * 0.35f);
            *B = (int)(b + (255 - b) * 0.35f);
        }
        /* 屏幕 */
        if (in_rr(fx, fy, 0.14f, 0.25f, 0.86f, 0.68f, 0.07f)) {
            *R = 0x1B; *G = 0x1F; *B = 0x35;
            /* 测试卡彩条 */
            if (fy > 0.29f && fy < 0.64f && fx > 0.17f && fx < 0.83f) {
                int k = (int)((fx - 0.17f) / 0.165f);
                if (k > 3) k = 3;
                static const int cr[4] = {0xFF,0xFF,0x4A,0x4D};
                static const int cg[4] = {0x59,0xCE,0xDE,0xB4};
                static const int cb[4] = {0x59,0x4D,0x80,0xFF};
                float sh = 1.0f - (fy - 0.29f) * 0.5f;
                *R = (int)(cr[k] * sh); *G = (int)(cg[k] * sh); *B = (int)(cb[k] * sh);
            }
            /* 屏幕玻璃反光 */
            if (fx - fy * 0.9f > 0.12f && fx - fy * 0.9f < 0.20f && fx < 0.55f) {
                *R = (int)(*R + (255 - *R) * 0.30f);
                *G = (int)(*G + (255 - *G) * 0.30f);
                *B = (int)(*B + (255 - *B) * 0.30f);
            }
        }
        /* 右下角电源指示 */
        if ((fx - 0.82f) * (fx - 0.82f) + (fy - 0.765f) * (fy - 0.765f) < 0.0016f) {
            *R = 0x8F; *G = 0xFF; *B = 0xB0;
        }
    }
    /* 天线（线段 + 端点圆点） */
    if (near_seg(fx, fy, 0.50f, 0.24f, 0.22f, 0.035f, 0.022f) ||
        near_seg(fx, fy, 0.50f, 0.24f, 0.78f, 0.035f, 0.022f)) {
        *R = 0xFF; *G = 0xD1; *B = 0x66; *hit = 1;
    }
    if ((fx - 0.22f) * (fx - 0.22f) + (fy - 0.035f) * (fy - 0.035f) < 0.0016f ||
        (fx - 0.78f) * (fx - 0.78f) + (fy - 0.035f) * (fy - 0.035f) < 0.0016f) {
        *R = 0xFF; *G = 0xE3; *B = 0x8A; *hit = 1;
    }
    /* 支架与底座 */
    if (in_rr(fx, fy, 0.44f, 0.82f, 0.56f, 0.92f, 0.02f) ||
        in_rr(fx, fy, 0.29f, 0.90f, 0.71f, 0.97f, 0.025f)) {
        *R = 0x3A; *G = 0x3F; *B = 0x5C; *hit = 1;
    }
}
/* 生成 32bpp top-down DIB；opaque=1 时用 bg 填底（用于界面徽标） */
static HBITMAP tv_bitmap(int size, int opaque, COLORREF bg) {
    BITMAPINFO bi; memset(&bi, 0, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = size;
    bi.bmiHeader.biHeight = -size;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    void *bits = NULL;
    HDC sdc = GetDC(NULL);
    HBITMAP bm = CreateDIBSection(sdc, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    ReleaseDC(NULL, sdc);
    if (!bm || !bits) return bm;
    int bgr = GetRValue(bg), bgg = GetGValue(bg), bgb = GetBValue(bg);
    unsigned char *p = (unsigned char *)bits;
    const int SS = 3;
    for (int y = 0; y < size; y++) {
        for (int x = 0; x < size; x++) {
            long R = 0, G = 0, B = 0; int N = 0;
            for (int sy = 0; sy < SS; sy++) {
                for (int sx = 0; sx < SS; sx++) {
                    float fx = (float)(x + (sx + 0.5f) / SS) / size;
                    float fy = (float)(y + (sy + 0.5f) / SS) / size;
                    int r, g, b, hit;
                    tv_sample(fx, fy, &r, &g, &b, &hit);
                    if (hit) { R += r; G += g; B += b; N++; }
                }
            }
            int tot = SS * SS;
            unsigned char *q = p + (y * size + x) * 4;
            if (opaque) {
                int rr = N ? (int)(R / N) : 0, gg = N ? (int)(G / N) : 0, bb = N ? (int)(B / N) : 0;
                q[0] = (unsigned char)((bb * N + bgb * (tot - N)) / tot);
                q[1] = (unsigned char)((gg * N + bgg * (tot - N)) / tot);
                q[2] = (unsigned char)((rr * N + bgr * (tot - N)) / tot);
                q[3] = 255;
            } else {
                q[0] = (unsigned char)(N ? B / N : 0);
                q[1] = (unsigned char)(N ? G / N : 0);
                q[2] = (unsigned char)(N ? R / N : 0);
                q[3] = (unsigned char)(255 * N / tot);
            }
        }
    }
    return bm;
}
static HICON make_tv_icon(int size) {
    HBITMAP color = tv_bitmap(size, 0, 0);
    if (!color) return NULL;
    unsigned char mb[32 * 32 / 8]; memset(mb, 0, sizeof(mb));
    HBITMAP mask = CreateBitmap(size, size, 1, 1, mb);
    ICONINFO ii; memset(&ii, 0, sizeof(ii));
    ii.fIcon = TRUE; ii.hbmMask = mask; ii.hbmColor = color;
    HICON ic = CreateIconIndirect(&ii);
    DeleteObject(color); DeleteObject(mask);
    return ic;
}
static int clamp255(int v) { return v < 0 ? 0 : (v > 255 ? 255 : v); }
/* 生成 LED 点阵屏底纹：6x6 图元含未点亮像素点 + 扫描线，做成图案画刷可一次铺满 */
static HBRUSH make_led_brush(COLORREF base, int boost, HBITMAP *keep) {
    HDC sdc = GetDC(NULL);
    HDC mdc = CreateCompatibleDC(sdc);
    HBITMAP bm = CreateCompatibleBitmap(sdc, 6, 6);
    HGDIOBJ ob = SelectObject(mdc, bm);
    int r = GetRValue(base), g = GetGValue(base), b = GetBValue(base);
    for (int y = 0; y < 6; y++) for (int x = 0; x < 6; x++) {
        int rr = r, gg = g, bb = b;
        if (y == 3) { rr -= 5; gg -= 5; bb -= 4; }          /* 扫描线 */
        else if (y == 0) { rr += 2; gg += 2; bb += 2; }
        if (x % 3 == 0 && y % 3 == 0) {                     /* 未点亮的 LED 点 */
            rr += boost; gg += boost; bb += boost;
        }
        SetPixelV(mdc, x, y, RGB(clamp255(rr), clamp255(gg), clamp255(bb)));
    }
    SelectObject(mdc, ob); DeleteDC(mdc); ReleaseDC(NULL, sdc);
    *keep = bm;
    return CreatePatternBrush(bm);
}
static void init_theme(void) {
    g_font = CreateFontW(-12, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET,
        0, 0, CLEARTYPE_QUALITY, 0, L"Microsoft YaHei UI");
    g_font_bold = CreateFontW(-13, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET,
        0, 0, CLEARTYPE_QUALITY, 0, L"Microsoft YaHei UI");
    if (!g_font) g_font = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
    if (!g_font_bold) g_font_bold = g_font;
    g_brBg      = CreateSolidBrush(C_BG);
    g_brHeader  = CreateSolidBrush(C_METAL_MID);
    g_brWhite   = CreateSolidBrush(C_WHITE);
    g_brAccent  = CreateSolidBrush(C_ACCENT);
    g_brStripe  = CreateSolidBrush(C_STRIPE);
    g_brHover   = CreateSolidBrush(C_HOVER);
    g_brBorder  = CreateSolidBrush(C_BORDER);
    g_font_led  = CreateFontW(-12, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET,
        0, 0, CLEARTYPE_QUALITY, 0, L"Consolas");
    if (!g_font_led) g_font_led = g_font_bold;
    g_brLed       = make_led_brush(C_LED_BG,    9, &g_bmLed[0]);
    g_brLedHover  = make_led_brush(C_LED_HOVER, 12, &g_bmLed[1]);
    g_brLedSel    = make_led_brush(C_LED_SEL,   16, &g_bmLed[2]);
    g_brLedSolid  = CreateSolidBrush(C_LED_BG);
    g_brLedLine   = CreateSolidBrush(C_LED_LINE);
    /* 窗口图标优先用 exe 内嵌的 ICON 资源（资源 ID 1），失败时回退到运行时绘制 */
    g_iconBig = (HICON)LoadImageW(GetModuleHandleW(NULL), (LPCWSTR)1, IMAGE_ICON, 32, 32, LR_DEFAULTCOLOR);
    g_iconSmall = (HICON)LoadImageW(GetModuleHandleW(NULL), (LPCWSTR)1, IMAGE_ICON, 16, 16, LR_DEFAULTCOLOR);
    if (!g_iconBig) g_iconBig = make_tv_icon(32);
    if (!g_iconSmall) g_iconSmall = make_tv_icon(16);
    g_bmLogo    = tv_bitmap(24, 1, C_METAL_MID);
}

/* ---------- 自绘辅助 ---------- */
static void grad_fill(HDC dc, RECT r, int r1, int g1, int b1, int r2, int g2, int b2) {
    int h = r.bottom - r.top;
    if (h <= 0) return;
    for (int i = 0; i < h; i++) {
        int t = i * 255 / (h > 1 ? h - 1 : 1);
        HBRUSH b = CreateSolidBrush(RGB(r1 + (r2 - r1) * t / 255,
                                        g1 + (g2 - g1) * t / 255,
                                        b1 + (b2 - b1) * t / 255));
        RECT ln = {r.left, r.top + i, r.right, r.top + i + 1};
        FillRect(dc, &ln, b);
        DeleteObject(b);
    }
}
/* 金属银白：垂直渐变 + 细密横向拉丝纹理（3px 周期明暗，幅度极小） */
static void metal_fill(HDC dc, RECT r, int r1, int g1, int b1,
                       int r2, int g2, int b2, int brushed) {
    int h = r.bottom - r.top;
    if (h <= 0) return;
    for (int i = 0; i < h; i++) {
        int t = i * 255 / (h > 1 ? h - 1 : 1);
        int rr = r1 + (r2 - r1) * t / 255;
        int gg = g1 + (g2 - g1) * t / 255;
        int bb = b1 + (b2 - b1) * t / 255;
        if (brushed) {
            int k = i % 3, d = (k == 0) ? 6 : (k == 1 ? -5 : 0);
            rr += d; gg += d; bb += d;
            if (rr < 0) rr = 0; if (rr > 255) rr = 255;
            if (gg < 0) gg = 0; if (gg > 255) gg = 255;
            if (bb < 0) bb = 0; if (bb > 255) bb = 255;
        }
        HBRUSH b = CreateSolidBrush(RGB(rr, gg, bb));
        RECT ln = {r.left, r.top + i, r.right, r.top + i + 1};
        FillRect(dc, &ln, b);
        DeleteObject(b);
    }
    /* 顶部高光 / 底部阴影：铝板的立体边 */
    RECT hi = {r.left, r.top, r.right, r.top + 1};
    HBRUSH bh = CreateSolidBrush(RGB(255, 255, 255));
    FillRect(dc, &hi, bh); DeleteObject(bh);
    RECT lo = {r.left, r.bottom - 1, r.right, r.bottom};
    HBRUSH bl = CreateSolidBrush(C_METAL_SH);
    FillRect(dc, &lo, bl); DeleteObject(bl);
}
/* ---------- 圆润 3D / LED 屏绘制辅助 ---------- */
/* 3D 胶囊：逐行球面渐变 + 逐行圆角缩进。
   全程不使用 DC 裁剪区，避免在 WM_PAINT 上影响关闭按钮 X、右侧提示条等后续绘制。 */
static void pill3d(HDC dc, RECT r, int rad,
                   int r1, int g1, int b1, int r2, int g2, int b2, int hi, int sh) {
    int h = r.bottom - r.top, w = r.right - r.left;
    if (h <= 3 || w <= 3) return;
    static const int ctab[8] = {8, 4, 3, 2, 1, 1, 0, 0}; /* 半径 8 的圆角行缩进 */
    int half = h / 2;
    for (int i = 0; i < h; i++) {
        int t = i * 255 / (h - 1);
        int add = 0, pct = i * 100 / h;
        if (pct < 30) { int q = 30 - pct; add = hi * q * q / 900; }
        else if (pct > 70) { int q = pct - 70; add = -(sh * q * q / 900); }
        int dy = i < half ? i : (h - 1 - i);
        int inset = 0;
        if (dy < rad) {
            int idx = dy * 8 / rad;
            if (idx > 7) idx = 7;
            inset = (ctab[idx] * rad + 7) / 8;
            if (inset > rad) inset = rad;
        }
        if (inset * 2 >= w) continue;
        HBRUSH b = CreateSolidBrush(RGB(
            clamp255(r1 + (r2 - r1) * t / 255 + add),
            clamp255(g1 + (g2 - g1) * t / 255 + add),
            clamp255(b1 + (b2 - b1) * t / 255 + add)));
        RECT ln = {r.left + inset, r.top + i, r.right - inset, r.top + i + 1};
        FillRect(dc, &ln, b); DeleteObject(b);
    }
    int pad = rad + 2;
    /* 内侧顶部高光线 / 底部阴影线 */
    HBRUSH wh = CreateSolidBrush(RGB(clamp255(r1 + hi + 20), clamp255(g1 + hi + 20), clamp255(b1 + hi + 20)));
    RECT hl = {r.left + pad, r.top + 1, r.right - pad, r.top + 2};
    FillRect(dc, &hl, wh); DeleteObject(wh);
    HBRUSH dk = CreateSolidBrush(RGB(clamp255(r2 - sh - 10), clamp255(g2 - sh - 10), clamp255(b2 - sh - 10)));
    RECT dl = {r.left + pad, r.bottom - 2, r.right - pad, r.bottom - 1};
    FillRect(dc, &dl, dk); DeleteObject(dk);
    /* 整圈柔和描边 */
    HPEN ep = CreatePen(PS_SOLID, 1, RGB((r1 + r2) / 2, (g1 + g2) / 2, (b1 + b2) / 2));
    HGDIOBJ epo = SelectObject(dc, ep);
    HGDIOBJ ebo = SelectObject(dc, GetStockObject(NULL_BRUSH));
    RoundRect(dc, r.left, r.top, r.right, r.bottom, rad, rad);
    SelectObject(dc, ebo); SelectObject(dc, epo); DeleteObject(ep);
}
/* 圆角实心框（屏框 / 输入凹槽） */
static void round_box(HDC dc, RECT b, int rad, COLORREF outer, COLORREF inner) {
    HBRUSH o = CreateSolidBrush(outer);
    HGDIOBJ ob = SelectObject(dc, o);
    HGDIOBJ op = SelectObject(dc, GetStockObject(NULL_PEN));
    RoundRect(dc, b.left, b.top, b.right, b.bottom, rad, rad);
    HBRUSH i = CreateSolidBrush(inner);
    SelectObject(dc, i);
    RoundRect(dc, b.left + 2, b.top + 2, b.right - 2, b.bottom - 2,
              rad > 2 ? rad - 2 : 1, rad > 2 ? rad - 2 : 1);
    SelectObject(dc, op); SelectObject(dc, ob);
    DeleteObject(o); DeleteObject(i);
}
/* LED 屏外框：金属圆角边 + 近黑内衬 + 上沿高光 */
static void led_bezel(HDC dc, RECT b) {
    round_box(dc, b, 9, C_LED_BEZEL, C_LED_LINE);
    HPEN hp = CreatePen(PS_SOLID, 1, C_WHITE);
    HGDIOBJ po = SelectObject(dc, hp);
    MoveToEx(dc, b.left + 9, b.top + 1, NULL); LineTo(dc, b.right - 9, b.top + 1);
    SelectObject(dc, po); DeleteObject(hp);
}
/* 荧光字：8 邻域暗色光晕 + 亮色本体，模拟 LED 发光 */
static void led_text(HDC dc, RECT *r, const wchar_t *t, COLORREF core, COLORREF halo) {
    static const int ox[8] = {-1, 1, 0, 0, -1, -1, 1, 1};
    static const int oy[8] = {0, 0, -1, 1, -1, 1, -1, 1};
    UINT fmt = DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX;
    HFONT of = (HFONT)SelectObject(dc, g_font_led);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, halo);
    for (int i = 0; i < 8; i++) {
        RECT q = *r;
        q.left += ox[i]; q.top += oy[i]; q.right += ox[i]; q.bottom += oy[i];
        DrawTextW(dc, t, -1, &q, fmt);
    }
    SetTextColor(dc, core);
    DrawTextW(dc, t, -1, r, fmt);
    SelectObject(dc, of);
}
/* 走马灯：把「正文+间隔」画两份，按 phase 左移，形成无缝循环。
   只在行内文本区裁剪，DC 状态用 SaveDC/RestoreDC 完整隔离。 */
static void led_marquee(HDC dc, RECT *r, const wchar_t *t,
                        COLORREF core, COLORREF halo, int phase, int span) {
    static const int ox[8] = {-1, 1, 0, 0, -1, -1, 1, 1};
    static const int oy[8] = {0, 0, -1, 1, -1, 1, -1, 1};
    wchar_t line[1088];
    int n = (int)wcslen(t);
    if (n > 1000) n = 1000;
    for (int i = 0; i < n; i++) line[i] = t[i];
    wcscpy(line + n, MQ_SEP);
    UINT fmt = DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_NOCLIP;
    if (span < 1) span = 1;
    if (phase < 0) phase = 0;
    phase %= span;   /* 宽度变化时相位可能越界，取模保证循环连续 */
    int sv = SaveDC(dc);
    IntersectClipRect(dc, r->left, r->top, r->right, r->bottom);
    HFONT of = (HFONT)SelectObject(dc, g_font_led);
    SetBkMode(dc, TRANSPARENT);
    for (int k = 0; k < 2; k++) {
        int x0 = r->left - phase + k * span;
        RECT q = {x0, r->top, x0 + span + 64, r->bottom};
        SetTextColor(dc, halo);
        for (int i = 0; i < 8; i++) {
            RECT s = q;
            s.left += ox[i]; s.right += ox[i]; s.top += oy[i]; s.bottom += oy[i];
            DrawTextW(dc, line, -1, &s, fmt);
        }
        SetTextColor(dc, core);
        DrawTextW(dc, line, -1, &q, fmt);
    }
    SelectObject(dc, of);
    RestoreDC(dc, sv);
}
/* 子控件矩形换算到父窗口客户区坐标 */
static void child_client_rect(HWND c, HWND parent, RECT *out) {
    RECT r; GetWindowRect(c, &r);
    POINT a = {r.left, r.top}, b = {r.right, r.bottom};
    ScreenToClient(parent, &a); ScreenToClient(parent, &b);
    out->left = a.x; out->top = a.y; out->right = b.x; out->bottom = b.y;
}
static void draw_play_tri(HDC dc, int x, int y, int s, COLORREF c) {
    POINT pt[3] = {{x, y}, {x + s, y + s / 2}, {x, y + s}};
    HBRUSH b = CreateSolidBrush(c);
    HGDIOBJ ob = SelectObject(dc, b);
    HPEN oldp = (HPEN)SelectObject(dc, GetStockObject(NULL_PEN));
    Polygon(dc, pt, 3);
    SelectObject(dc, oldp); SelectObject(dc, ob);
    DeleteObject(b);
}
static void draw_list_item(DRAWITEMSTRUCT *d, int is_cat) {
    HDC dc = d->hDC; RECT r = d->rcItem;
    if (d->itemID == (UINT)-1) { FillRect(dc, &r, g_brLed); return; }
    int sel = (d->itemState & ODS_SELECTED) != 0;
    int hov = is_cat ? (hover_cat == (int)d->itemID) : (hover_chan == (int)d->itemID);
    /* 熄灭的 LED 点阵屏底 + 扫描线 */
    FillRect(dc, &r, sel ? g_brLedSel : (hov ? g_brLedHover : g_brLed));
    COLORREF core = is_cat ? C_LED_AMBER : C_LED_GREEN;
    COLORREF halo = is_cat ? C_LED_DIMA : C_LED_DIMG;
    if (sel) { /* 选中：左侧发光条 + 上沿亮线 */
        RECT bar = {r.left, r.top + 2, r.left + 3, r.bottom - 2};
        HBRUSH bb = CreateSolidBrush(core); FillRect(dc, &bar, bb); DeleteObject(bb);
        RECT tl = {r.left, r.top, r.right, r.top + 1};
        HBRUSH tb = CreateSolidBrush(halo); FillRect(dc, &tl, tb); DeleteObject(tb);
    }
    RECT sep = {r.left, r.bottom - 1, r.right, r.bottom};
    FillRect(dc, &sep, g_brLedLine);
    int cy = r.top + (r.bottom - r.top) / 2;
    if (is_cat) { /* 类别：小圆 LED 指示灯 */
        HBRUSH b = CreateSolidBrush(sel ? core : halo);
        HGDIOBJ ob = SelectObject(dc, b);
        HGDIOBJ op = SelectObject(dc, GetStockObject(NULL_PEN));
        Ellipse(dc, r.left + 8, cy - 3, r.left + 14, cy + 3);
        SelectObject(dc, op); SelectObject(dc, ob); DeleteObject(b);
    } else if (d->itemID < (UINT)nvisible && visible[d->itemID] == play_idx && play_state) {
        /* 当前频道：起播 spinner / 播放均衡器 / 暂停双竖条，都与普通三角区分 */
        if (play_state == 3) {
            /* 已暂停：两根琥珀竖条 */
            for (int i = 0; i < 2; i++) {
                int x = r.left + 8 + i * 6;
                RECT glow = {x - 1, cy - 6, x + 4, cy + 6};
                RECT bar  = {x, cy - 5, x + 3, cy + 5};
                HBRUSH gb = CreateSolidBrush(C_LED_DIMA); FillRect(dc, &glow, gb); DeleteObject(gb);
                HBRUSH bb = CreateSolidBrush(C_LED_AMBER); FillRect(dc, &bar, bb); DeleteObject(bb);
                HBRUSH hb = CreateSolidBrush(C_LED_HI);
                RECT top = {x, cy - 5, x + 3, cy - 4};
                FillRect(dc, &top, hb); DeleteObject(hb);
            }
        } else if (play_state == 1) {
            int cx = r.left + 14, rr = 5;
            HPEN dp = CreatePen(PS_SOLID, 1, C_LED_DIMG);
            HGDIOBJ dop = SelectObject(dc, dp);
            HGDIOBJ dbo = SelectObject(dc, GetStockObject(NULL_BRUSH));
            Ellipse(dc, cx - rr, cy - rr, cx + rr, cy + rr);
            SelectObject(dc, dbo);
            double a0 = play_spin_phase * 0.7;
            HPEN sp = CreatePen(PS_SOLID, 2, C_LED_HI);
            HGDIOBJ spo = SelectObject(dc, sp);
            Arc(dc, cx - rr, cy - rr, cx + rr, cy + rr,
                (int)(cx + rr * cos(a0)), (int)(cy - rr * sin(a0)),
                (int)(cx + rr * cos(a0 + 4.4)), (int)(cy - rr * sin(a0 + 4.4)));
            SelectObject(dc, spo); SelectObject(dc, dop);
            DeleteObject(sp); DeleteObject(dp);
        } else {
            /* 播放中：三根琥珀 LED 均衡器柱 + 暗光晕，一眼区别于未播放频道的三角 */
            int heights[3] = {5, 10, 7};
            for (int i = 0; i < 3; i++) {
                int x = r.left + 7 + i * 5, hh = heights[i];
                RECT glow = {x - 1, cy - hh / 2 - 1, x + 4, cy + hh / 2 + 1};
                RECT bar  = {x, cy - hh / 2, x + 3, cy + hh / 2};
                HBRUSH gb = CreateSolidBrush(C_LED_DIMA); FillRect(dc, &glow, gb); DeleteObject(gb);
                HBRUSH bb = CreateSolidBrush(C_LED_AMBER); FillRect(dc, &bar, bb); DeleteObject(bb);
                HBRUSH hb = CreateSolidBrush(C_LED_HI);
                RECT top = {x, cy - hh / 2, x + 3, cy - hh / 2 + 1};
                FillRect(dc, &top, hb); DeleteObject(hb);
            }
        }
    } else { /* 频道：带光晕的播放三角 */
        draw_play_tri(dc, r.left + 8, cy - 6, 12, halo);
        draw_play_tri(dc, r.left + 9, cy - 5, 9, sel ? C_LED_HI : core);
    }
    wchar_t t[1024]; t[0] = 0;
    SendMessageW(d->hwndItem, LB_GETTEXT, d->itemID, (LPARAM)t);
    /* 播放失败的频道名固定显示灰色，连选中高亮也不覆盖；播放成功后自动恢复原色 */
    int failed = 0;
    if (!is_cat && d->itemID < (UINT)nvisible) {
        int ci = visible[d->itemID];
        failed = (ci >= 0 && ci < nch && chs[ci].failed);
    }
    COLORREF text_core = failed ? C_LED_GRAY : (sel ? C_LED_HI : core);
    COLORREF text_halo = failed ? C_LED_DIMGR : halo;
    RECT tr = {r.left + 22, r.top, r.right - 4, r.bottom};
    /* 悬停且文本超出可视宽度 → 走马灯；否则静态省略 */
    int target = (mq_hwnd == d->hwndItem && mq_item == (int)d->itemID);
    int needs = 0;
    {
        HFONT mf = (HFONT)SelectObject(dc, g_font_led);
        SIZE sz, gs; memset(&sz, 0, sizeof(sz)); memset(&gs, 0, sizeof(gs));
        GetTextExtentPoint32W(dc, t, (int)wcslen(t), &sz);
        GetTextExtentPoint32W(dc, MQ_SEP, (int)wcslen(MQ_SEP), &gs);
        SelectObject(dc, mf);
        if (hov && sz.cx > tr.right - tr.left) needs = sz.cx + gs.cx;
    }
    if (target) mq_span = needs;   /* 定时器据此推进/暂停相位 */
    if (target && needs > 0)
        led_marquee(dc, &tr, t, text_core, text_halo, mq_phase, needs);
    else
        led_text(dc, &tr, t, text_core, text_halo);
}
static void draw_button(DRAWITEMSTRUCT *d) {
    HDC dc = d->hDC; RECT r = d->rcItem;
    int primary = 0;   /* 加载按钮已移除，类别/日志统一用次要胶囊样式 */
    int pressed = (d->itemState & ODS_SELECTED) != 0;
    int hov = (hover_btn == (int)d->CtlID);
    int rad = 9;  /* 胶囊圆角 */
    if (primary) {
        /* 主按钮：钢蓝阳极氧化 3D 胶囊 */
        int a1 = GetRValue(C_ACCENT),    a2 = GetGValue(C_ACCENT),    a3 = GetBValue(C_ACCENT);
        int b1 = GetRValue(C_ACCENT_L),  b2 = GetGValue(C_ACCENT_L),  b3 = GetBValue(C_ACCENT_L);
        int c1 = GetRValue(C_ACCENT_XL), c2 = GetGValue(C_ACCENT_XL), c3 = GetBValue(C_ACCENT_XL);
        int d1 = GetRValue(C_ACCENT_D),  d2 = GetGValue(C_ACCENT_D),  d3 = GetBValue(C_ACCENT_D);
        if (pressed) pill3d(dc, r, rad, d1, d2, d3, a1, a2, a3, 20, 10);
        else if (hov) pill3d(dc, r, rad, a1, a2, a3, c1, c2, c3, 30, 12);
        else pill3d(dc, r, rad, b1, b2, b3, d1, d2, d3, 26, 14);
    } else {
        /* 次要按钮：银白拉丝铝 3D 胶囊 */
        int t1 = GetRValue(C_METAL_TOP), t2 = GetGValue(C_METAL_TOP), t3 = GetBValue(C_METAL_TOP);
        int m1 = GetRValue(C_METAL_MID), m2 = GetGValue(C_METAL_MID), m3 = GetBValue(C_METAL_MID);
        int b1 = GetRValue(C_METAL_BOT), b2 = GetGValue(C_METAL_BOT), b3 = GetBValue(C_METAL_BOT);
        if (pressed) pill3d(dc, r, rad, b1, b2, b3, m1, m2, m3, 12, 10);
        else if (hov) pill3d(dc, r, rad, 255, 255, 255, m1, m2, m3, 6, 14);
        else pill3d(dc, r, rad, t1, t2, t3, b1, b2, b3, 12, 16);
    }
    wchar_t t[64]; t[0] = 0;
    GetWindowTextW(d->hwndItem, t, 64);
    HFONT of = (HFONT)SelectObject(dc, g_font);
    SetBkMode(dc, TRANSPARENT);
    RECT tx = r;
    if (pressed) { tx.top++; tx.bottom++; }
    UINT fmt = DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX;
    RECT sh = tx; sh.top++; sh.bottom++;
    SetTextColor(dc, primary ? C_ACCENT_D : C_WHITE);
    DrawTextW(dc, t, -1, &sh, fmt);
    SetTextColor(dc, primary ? C_WHITE : C_TEXT);
    DrawTextW(dc, t, -1, &tx, fmt);
    SelectObject(dc, of);
}

/* ---------- 源名称工具 ---------- */
/* 从 URL/文件路径推导一个默认名称：取主机名或文件名 */
static void derive_src_name(const wchar_t *src, wchar_t *out, int cap) {
    out[0] = 0;
    if (!src || !*src) { wcscpy(out, L"新源"); return; }
    const wchar_t *p = wcsstr(src, L"://");
    if (p) {
        const wchar_t *h = p + 3, *e = wcschr(h, L'/');
        int n = e ? (int)(e - h) : (int)wcslen(h);
        if (n > cap - 1) n = cap - 1;
        wcsncpy(out, h, n); out[n] = 0;
    } else {
        const wchar_t *sl = wcsrchr(src, L'\\');
        if (!sl) sl = wcsrchr(src, L'/');
        const wchar_t *b = sl ? sl + 1 : src;
        wcsncpy(out, b, cap - 1); out[cap - 1] = 0;
    }
    if (!out[0]) wcscpy(out, L"新源");
}
/* 文件名安全化：去掉 Windows 非法字符，空串回退为「新源」 */
static void safe_file_name(const wchar_t *name, wchar_t *out, int cap) {
    int n = 0;
    for (const wchar_t *p = name; *p && n < cap - 1; p++) {
        wchar_t c = *p;
        if (c == L'\\' || c == L'/' || c == L':' || c == L'*' || c == L'?' ||
            c == L'"' || c == L'<' || c == L'>' || c == L'|' || c < 32) c = L'_';
        out[n++] = c;
    }
    out[n] = 0;
    trim(out);
    if (!out[0]) wcscpy(out, L"新源");
}
/* 按地址查已有名称；没找到时按地址推导一个 */
static void hist_name_of(const wchar_t *src, wchar_t *out, int cap) {
    for (int i = 0; i < nhistory; i++) if (wcscmp(history[i], src) == 0) {
        wcsncpy(out, hist_names[i], cap - 1); out[cap - 1] = 0;
        return;
    }
    derive_src_name(src, out, cap);
}

/* ---------- 历史 ---------- */
/* 用内存数组整体重建下拉，避免增量插删导致顺序错位或丢项 */
static void hist_sync_combo(void) {
    SendMessageW(hSrc, CB_RESETCONTENT, 0, 0);
    for (int i = 0; i < nhistory; i++)
        SendMessageW(hSrc, CB_ADDSTRING, 0, (LPARAM)hist_names[i]);
    if (nhistory) SendMessageW(hSrc, CB_SETCURSEL, 0, 0);
}
static void hist_write(void) {
    char path[MAX_PATH]; path_join(path, "m3u_history.txt");
    FILE *f = fopen(path, "w");
    if (!f) return;
    /* 首行写上次源标记，历史条目随后；加载方按 # 前缀区分 */
    if (last_src[0]) {
        char *ls = w2u8(last_src);
        fputs("#last=", f); fputs(ls, f); fputc('\n', f);
        free(ls);
    }
    for (int i = 0; i < nhistory; i++) {
        char *n = w2u8(hist_names[i]), *s = w2u8(history[i]);
        fputs(n, f); fputc('\t', f); fputs(s, f); fputc('\n', f);
        free(n); free(s);
    }
    fclose(f);
}
static void hist_load(void) {
    char path[MAX_PATH]; path_join(path, "m3u_history.txt");
    FILE *f = fopen(path, "r");
    if (!f) return;
    char line[2048];
    while (fgets(line, sizeof(line), f) && nhistory < 50) {
        line[strcspn(line, "\r\n")] = 0;
        if (!line[0]) continue;
        if (strncmp(line, "#last=", 6) == 0) {          /* 上次源标记 */
            wchar_t *w = u8(line + 6);
            wcsncpy(last_src, w, 2047); last_src[2047] = 0;
            free(w);
            continue;
        }
        if (line[0] == '#') continue;                /* 其它注释行忽略 */
        char *tab = strchr(line, '\t');
        wchar_t *w = u8(tab ? tab + 1 : line);        /* 兼容旧格式：整行就是地址 */
        wcsncpy(history[nhistory], w, 1023); history[nhistory][1023] = 0;
        free(w);
        if (tab) {
            *tab = 0;
            wchar_t *n = u8(line);
            wcsncpy(hist_names[nhistory], n, 127); hist_names[nhistory][127] = 0;
            free(n);
        } else derive_src_name(history[nhistory], hist_names[nhistory], 128);
        if (!hist_names[nhistory][0]) derive_src_name(history[nhistory], hist_names[nhistory], 128);
        nhistory++;
    }
    fclose(f);
    if (nhistory || last_src[0]) src_bar_needed = 1;   /* 有历史/恢复标记：空状态也保留源栏便于换源 */
    hist_sync_combo();
}
/* 新增源（name 为 NULL 时按地址推导/保留已有名称） */
static void hist_add(const wchar_t *name, const wchar_t *src) {
    if (!src || !*src || wcscmp(src, L"(剪贴板内容)") == 0) return;
    for (int i = 0; i < nhistory; i++) if (wcscmp(history[i], src) == 0) {
        /* 已存在：若这次给了明确名称则更新显示 */
        if (name && *name && wcscmp(hist_names[i], name)) {
            wcsncpy(hist_names[i], name, 127); hist_names[i][127] = 0;
            hist_sync_combo();
            SendMessageW(hSrc, CB_SETCURSEL, i, 0);
            hist_write();
        }
        return;
    }
    if (nhistory == 50) nhistory--;
    for (int i = nhistory; i > 0; i--) {
        wcscpy(history[i], history[i - 1]);
        wcscpy(hist_names[i], hist_names[i - 1]);
    }
    wcsncpy(history[0], src, 1023); history[0][1023] = 0;
    if (name && *name) { wcsncpy(hist_names[0], name, 127); hist_names[0][127] = 0; }
    else derive_src_name(src, hist_names[0], 128);
    nhistory++;
    hist_sync_combo();
    hist_write();
}
static void hist_remove(const wchar_t *src) {
    if (!src || !*src) return;
    for (int i = 0; i < nhistory; i++) if (wcscmp(history[i], src) == 0) {
        for (int j = i; j < nhistory - 1; j++) {
            wcscpy(history[j], history[j + 1]);
            wcscpy(hist_names[j], hist_names[j + 1]);
        }
        nhistory--;
        hist_sync_combo();
        if (nhistory) SendMessageW(hSrc, CB_SETCURSEL, 0, 0);
        hist_write();
        return;
    }
}
/* 按地址把下拉选中项切过去（启动恢复用） */
/* 按索引重命名源：只改显示名称，地址不变 */
static void hist_rename(int idx, const wchar_t *name) {
    if (idx < 0 || idx >= nhistory || !name || !*name) return;
    wcsncpy(hist_names[idx], name, 127); hist_names[idx][127] = 0;
    hist_sync_combo();
    SendMessageW(hSrc, CB_SETCURSEL, idx, 0);
    hist_write();
}
/* 按索引改源：同时更新名称、地址、缓存文件与「上次源 / 当前源」标记 */
static void hist_edit_at(int idx, const wchar_t *name, const wchar_t *new_src) {
    if (idx < 0 || idx >= nhistory || !new_src || !*new_src) return;
    wchar_t old[1024]; wcsncpy(old, history[idx], 1023); old[1023] = 0;
    if (name && *name) { wcsncpy(hist_names[idx], name, 127); hist_names[idx][127] = 0; }
    if (wcscmp(old, new_src) != 0) {
        wcsncpy(history[idx], new_src, 1023); history[idx][1023] = 0;
        if (wcscmp(old, last_src) == 0) { wcsncpy(last_src, new_src, 2047); last_src[2047] = 0; }
        if (wcscmp(old, loaded_src) == 0) { wcsncpy(loaded_src, new_src, 2047); loaded_src[2047] = 0; }
        if (wcsstr(old, L"m3u_sources") != NULL) DeleteFileW(old);  /* 旧缓存文件随地址更新作废 */
    }
    hist_sync_combo();
    SendMessageW(hSrc, CB_SETCURSEL, idx, 0);
    clear_src_sel();
    hist_write();
}
/* 按索引删除源：同时清理缓存文件与「上次源」标记。返回删除后顶上来的索引（-1=已清空） */
static int hist_remove_at(int idx) {
    if (idx < 0 || idx >= nhistory) return -1;
    wchar_t src[1024]; wcsncpy(src, history[idx], 1023); src[1023] = 0;
    if (wcscmp(src, last_src) == 0) { last_src[0] = 0; }
    if (wcscmp(src, loaded_src) == 0) { loaded_src[0] = 0; }
    /* 粘贴文本缓存的 m3u_sources\*.m3u 一并删除；URL 源只删历史 */
    if (wcsstr(src, L"m3u_sources") != NULL) DeleteFileW(src);
    hist_remove(src);
    int keep = idx < nhistory ? idx : nhistory - 1;
    SendMessageW(hSrc, CB_SETCURSEL, keep, 0);
    clear_src_sel();
    return keep;
}
static void hist_select_by_src(const wchar_t *src) {
    int sel = 0;
    for (int i = 0; i < nhistory; i++) if (wcscmp(history[i], src) == 0) { sel = i; break; }
    SendMessageW(hSrc, CB_SETCURSEL, sel, 0);
    clear_src_sel();
}

static int hist_contains(const wchar_t *src) {
    if (!src || !*src) return 0;
    for (int i = 0; i < nhistory; i++) if (wcscmp(history[i], src) == 0) return 1;
    return 0;
}

/* 加载失败：弹窗让用户选择是否从历史删除该源。不在历史里的源直接跳过询问。
   提示里用源地址前 20 个字符标识（超长加省略号），避免长 URL 撑爆对话框。 */
static void relayout(void);   /* 前置声明：失败处理需触发空状态源栏重布局 */

static void confirm_remove_source(const wchar_t *src, const wchar_t *reason) {
    /* 失败后即便没有频道，也让源地址栏保持可见，用户可直接换源重试 */
    if (!src_bar_needed) { src_bar_needed = 1; relayout(); }
    wchar_t short_src[24];
    int n = 0;
    if (src) for (; n < 20 && src[n]; n++) short_src[n] = src[n];
    short_src[n] = 0;
    if (src && src[n]) { short_src[n] = L'…'; short_src[n + 1] = 0; }
    wchar_t label[400];
    swprintf(label, L"%ls\n\n源：%ls", reason, short_src);
    if (!hist_contains(src)) { set_text(hStatus, label); return; }
    wchar_t box[768];
    swprintf(box, L"%ls\n\n是否从历史记录中删除该源？", label);
    /* 模态弹窗期间 dock_tick 停摆，热键会残留 → 提前注销，关闭后由 dock_tick 恢复 */
    if (hotkey_on) { UnregisterHotKey(hMain, 1); hotkey_on = 0; }
    int ans = MessageBoxW(NULL, box, L"加载失败", MB_YESNO | MB_ICONWARNING | MB_TOPMOST | MB_SETFOREGROUND);
    wchar_t final[768];
    if (ans == IDYES) { hist_remove(src); swprintf(final, L"%ls（已从历史删除）", label); }
    else swprintf(final, L"%ls（已保留在历史）", label);
    set_text(hStatus, final);
}

/* ---------- 上次加载的源（持久化在 m3u_history.txt 的 #last= 标记里） ---------- */
static void last_save(const wchar_t *src) {
    if (!src || !*src) return;
    wcsncpy(last_src, src, 2047); last_src[2047] = 0;
    hist_write();   /* 重写历史文件，顺带更新 #last= 标记 */
}

/* ---------- 收藏：按 URL 持久化到 m3u_favorites.txt ---------- */
static int fav_has(const wchar_t *url) {
    if (!url || !*url) return 0;
    for (int i = 0; i < nfav; i++) if (wcscmp(favs[i], url) == 0) return 1;
    return 0;
}
static void fav_save(void) {
    char path[MAX_PATH]; path_join(path, "m3u_favorites.txt");
    FILE *f = fopen(path, "w");
    if (!f) return;
    for (int i = 0; i < nfav; i++) { char *s = w2u8(favs[i]); fputs(s, f); fputc('\n', f); free(s); }
    fclose(f);
}
static void fav_load(void) {
    char path[MAX_PATH]; path_join(path, "m3u_favorites.txt");
    FILE *f = fopen(path, "r");
    if (!f) return;
    char line[2048];
    while (fgets(line, sizeof(line), f)) {
        line[strcspn(line, "\r\n")] = 0;
        if (!line[0]) continue;
        wchar_t *w = u8(line);
        if (!fav_has(w)) {
            if (nfav == capfav) { capfav = capfav ? capfav * 2 : 32; favs = (wchar_t **)xrealloc(favs, capfav * sizeof(wchar_t *)); }
            favs[nfav++] = dupw(w);
        }
        free(w);
    }
    fclose(f);
}
static int fav_toggle(const wchar_t *url) {
    if (!url || !*url) return 0;
    for (int i = 0; i < nfav; i++) if (wcscmp(favs[i], url) == 0) {
        free(favs[i]);
        for (int j = i; j < nfav - 1; j++) favs[j] = favs[j + 1];
        nfav--; fav_save();
        return 0;   /* 已取消收藏 */
    }
    if (nfav == capfav) { capfav = capfav ? capfav * 2 : 32; favs = (wchar_t **)xrealloc(favs, capfav * sizeof(wchar_t *)); }
    favs[nfav++] = dupw(url); fav_save();
    return 1;   /* 已收藏 */
}

/* ---------- m3u 解析 ---------- */
static int group_index(const wchar_t *g) {
    for (int i = 0; i < ngroup; i++) if (wcscmp(groups[i], g) == 0) return i;
    if (ngroup == capgroup) { capgroup = capgroup ? capgroup * 2 : 8; groups = (wchar_t **)xrealloc(groups, capgroup * sizeof(wchar_t *)); }
    groups[ngroup] = dupw(g);
    return ngroup++;
}
static void add_channel(wchar_t *name, wchar_t *group, wchar_t *url) {
    if (nch == capch) { capch = capch ? capch * 2 : 64; chs = (Channel *)xrealloc(chs, capch * sizeof(Channel)); }
    chs[nch].name = dupw(name);
    chs[nch].url = dupw(url);
    chs[nch].group = group_index(group);
    chs[nch].failed = 0;
    chs[nch].fav = fav_has(url);
    nch++;
}
static void get_attr(wchar_t *line, const wchar_t *key, wchar_t *out, int cap) {
    wchar_t pat[128]; swprintf(pat, L"%ls=\"", key);
    out[0] = 0;
    wchar_t *p = wcsstr(line, pat);
    if (!p) return;
    p += wcslen(pat);
    wchar_t *q = wcschr(p, L'"');
    int n = q ? (int)(q - p) : (int)wcslen(p);
    if (n > cap - 1) n = cap - 1;
    wcsncpy(out, p, n); out[n] = 0;
}
static wchar_t *resolve_url(const wchar_t *url, const wchar_t *base) {
    if (!base || !*base || has_scheme(url) || url[0] == L'\\') return dupw(url);
    if (wcsstr(base, L"://")) {
        const wchar_t *p = wcsstr(base, L"://");
        wchar_t scheme[32];
        int n = (int)(p - base); if (n > 31) n = 31;
        wcsncpy(scheme, base, n); scheme[n] = 0;
        const wchar_t *host = p + 3;
        const wchar_t *slash = wcschr(host, L'/');
        wchar_t hostbuf[512];
        if (slash) { n = (int)(slash - host); if (n > 511) n = 511; wcsncpy(hostbuf, host, n); hostbuf[n] = 0; }
        else { wcsncpy(hostbuf, host, 511); hostbuf[511] = 0; }
        wchar_t dir[1024];
        wcsncpy(dir, base, 1023); dir[1023] = 0;
        wchar_t *last = wcsrchr(dir, L'/'); if (last) last[1] = 0;
        const wchar_t *rel = url;
        if (rel[0] == L'.' && rel[1] == L'/') rel += 2;
        wchar_t out[2048];
        if (url[0] == L'/' && url[1] == L'/') swprintf(out, L"%ls:%ls", scheme, url);
        else if (url[0] == L'/') swprintf(out, L"%ls://%ls%ls", scheme, hostbuf, url);
        else swprintf(out, L"%ls%ls", dir, rel);
        return dupw(out);
    }
    wchar_t out[2048];
    swprintf(out, L"%ls\\%ls", base, url);
    if (file_exists_w(out)) return dupw(out);
    return dupw(url);
}
static void parse_m3u(wchar_t *text, const wchar_t *base) {
    set_play_icon(-1, 0);   /* 换源后旧频道索引失效，图标状态一并清空 */
    nch = 0; ngroup = 0;
    wchar_t *p = text, *line;
    wchar_t pending_name[512] = L"", pending_group[512] = L"", ext_group[512] = L"";
    while ((line = next_line(&p)) != NULL) {
        if (!*line) continue;
        if (wcsncmp(line, L"#EXTINF:", 8) == 0) {
            wchar_t *comma = wcsrchr(line, L',');
            pending_name[0] = 0;
            if (comma) { wcsncpy(pending_name, trim(comma + 1), 511); pending_name[511] = 0; }
            if (!pending_name[0]) get_attr(line, L"tvg-name", pending_name, 512);
            pending_group[0] = 0;
            get_attr(line, L"group-title", pending_group, 512);
            if (!pending_group[0] && ext_group[0]) wcscpy(pending_group, ext_group);
        } else if (wcsncmp(line, L"#EXTGRP:", 8) == 0) {
            wcsncpy(ext_group, trim(line + 8), 511); ext_group[511] = 0;
        } else if (line[0] == L'#') {
            continue;
        } else {
            wchar_t nm[512], gr[512];
            if (!pending_name[0]) {
                wchar_t *slash = wcsrchr(line, L'/'); if (!slash) slash = wcsrchr(line, L'\\');
                wcsncpy(nm, slash ? slash + 1 : line, 511); nm[511] = 0;
                wchar_t *q = wcschr(nm, L'?'); if (q) *q = 0;
                if (!nm[0]) swprintf(nm, L"频道 %d", nch + 1);
            } else wcscpy(nm, pending_name);
            if (!pending_group[0]) wcscpy(gr, ext_group[0] ? ext_group : L"未分类");
            else wcscpy(gr, pending_group);
            wchar_t *url = resolve_url(line, base);
            add_channel(nm, gr, url);
            free(url);
            pending_name[0] = 0; pending_group[0] = 0;
        }
    }
    group_sel = 0;
}

/* ---------- 文件 / 编码 ---------- */
static wchar_t *decode_bytes(const unsigned char *data, int len) {
    if (len >= 3 && data[0] == 0xEF && data[1] == 0xBB && data[2] == 0xBF) {
        int n = MultiByteToWideChar(CP_UTF8, 0, (const char *)data + 3, len - 3, NULL, 0);
        wchar_t *p = (wchar_t *)xmalloc((n + 1) * sizeof(wchar_t));
        MultiByteToWideChar(CP_UTF8, 0, (const char *)data + 3, len - 3, p, n); p[n] = 0; return p;
    }
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, (const char *)data, len, NULL, 0);
    if (n > 0) {
        wchar_t *p = (wchar_t *)xmalloc((n + 1) * sizeof(wchar_t));
        MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, (const char *)data, len, p, n); p[n] = 0; return p;
    }
    n = MultiByteToWideChar(CP_ACP, 0, (const char *)data, len, NULL, 0);
    wchar_t *p = (wchar_t *)xmalloc((n + 1) * sizeof(wchar_t));
    MultiByteToWideChar(CP_ACP, 0, (const char *)data, len, p, n); p[n] = 0; return p;
}
static unsigned char *read_all(const wchar_t *path, int *len) {
    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return NULL;
    DWORD size = GetFileSize(h, NULL);
    unsigned char *buf = (unsigned char *)xmalloc(size + 1);
    DWORD got = 0; ReadFile(h, buf, size, &got, NULL); CloseHandle(h);
    buf[got] = 0; *len = (int)got; return buf;
}
/* 带超时执行：返回 1=子进程正常退出，0=退出码非零或启动失败，-1=超时被终止。
   没有超时兜底时，卡住的 curl 会让后台加载线程永不回传结果，界面 spinner 一直转。 */
static int run_hidden_to(const wchar_t *cmd, DWORD timeout_ms) {
    STARTUPINFOW si; PROCESS_INFORMATION pi;
    memset(&si, 0, sizeof(si)); memset(&pi, 0, sizeof(pi));
    si.cb = sizeof(si); si.dwFlags = STARTF_USESHOWWINDOW; si.wShowWindow = SW_HIDE;
    if (!CreateProcessW(NULL, (wchar_t *)cmd, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) return 0;
    DWORD w = WaitForSingleObject(pi.hProcess, timeout_ms);
    DWORD code = 0; if (w != WAIT_TIMEOUT) GetExitCodeProcess(pi.hProcess, &code);
    if (w == WAIT_TIMEOUT) { TerminateProcess(pi.hProcess, 1); CloseHandle(pi.hThread); CloseHandle(pi.hProcess); return -1; }
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    return code == 0;
}
/* 原有语义：一直等到子进程退出，>0 视为成功 */
static int run_hidden(const wchar_t *cmd) {
    return run_hidden_to(cmd, INFINITE) > 0;
}

/* ---------- mpv 环境 ---------- */
static int find_mpv(wchar_t *out, int cap) {
    wchar_t local[1024];
    swprintf(local, L"%ls\\mpv\\mpv.exe", appdir ? u8(appdir) : L".");
    if (file_exists_w(local)) { wcsncpy(out, local, cap - 1); out[cap - 1] = 0; return 1; }
    DWORD n = SearchPathW(NULL, L"mpv.exe", NULL, cap, out, NULL);
    return n > 0 && n < (DWORD)cap;
}
static DWORD WINAPI download_mpv_thread(LPVOID arg) {
    wchar_t zip[MAX_PATH], dest[MAX_PATH], cmd[2048];
    swprintf(zip, L"%ls\\mpv_download.zip", u8(appdir));
    swprintf(dest, L"%ls\\mpv", u8(appdir));
    CreateDirectoryW(dest, NULL);
    swprintf(cmd, L"C:\\Windows\\System32\\curl.exe -sSL -o \"%ls\" \"%hs\"", zip, MPV_URL);
    PostMessageW(hMain, WM_APP_STATUS, 0, (LPARAM)dupw(L"正在下载 mpv 最小环境…"));
    if (!run_hidden(cmd)) {
        PostMessageW(hMain, WM_APP_STATUS, 0, (LPARAM)dupw(L"mpv 下载失败，请手动指定路径"));
        return 0;
    }
    swprintf(cmd, L"C:\\Windows\\System32\\tar.exe -xf \"%ls\" -C \"%ls\"", zip, dest);
    run_hidden(cmd);
    DeleteFileW(zip);
    wchar_t exe[1024];
    swprintf(exe, L"%ls\\mpv.exe", dest);
    if (file_exists_w(exe)) {
        PostMessageW(hMain, WM_APP_STATUS, 0, (LPARAM)dupw(L"mpv 已就绪"));
        SendMessageW(hMpv, WM_SETTEXT, 0, (LPARAM)exe);
    } else PostMessageW(hMain, WM_APP_STATUS, 0, (LPARAM)dupw(L"mpv 解压失败，请手动指定路径"));
    return 0;
}

/* ---------- 布局 ---------- */
#ifndef DEFAULT_GUI_FONT
#define DEFAULT_GUI_FONT 17
#endif
static HWND measure_ctrl(void) { return hChanList ? hChanList : hMain; }
static HDC measure_begin(HWND ctrl, void **old) {
    HDC dc = GetDC(ctrl);
    *old = NULL;
    if (!dc) return NULL;
    HFONT f = g_font_led ? g_font_led : (g_font ? g_font : (HFONT)GetStockObject(DEFAULT_GUI_FONT));
    if (f) *old = (void *)SelectObject(dc, f);
    return dc;
}
static void measure_end(HWND ctrl, HDC dc, void *old) {
    if (!dc) return;
    if (old) SelectObject(dc, old);
    ReleaseDC(ctrl, dc);
}
static int text_px_ex(HDC dc, const wchar_t *s) {
    SIZE sz; memset(&sz, 0, sizeof(sz));
    int n = (int)wcslen(s);
    if (!dc || !GetTextExtentPoint32W(dc, s, n, &sz) || sz.cx <= 0) return n * 8;
    return sz.cx;
}
/* 自绘行用 DT_END_ELLIPSIS 省略，这里保留全名 */
static wchar_t *fit_text(const wchar_t *s, int limit) { (void)limit; return dupw(s); }
static void fill_lists(void) {
    mq_span = 0; mq_phase = 0;   /* 列表重建，走马灯重新测量 */
    SendMessageW(hCatList, WM_SETREDRAW, FALSE, 0);
    SendMessageW(hCatList, LB_RESETCONTENT, 0, 0);
    /* 固定首项「收藏」，其后是 m3u 里的真实类别 */
    { wchar_t *lab = fit_text(L"收藏", 0); SendMessageW(hCatList, LB_ADDSTRING, 0, (LPARAM)lab); free(lab); }
    for (int i = 0; i < ngroup; i++) {
        wchar_t *lab = fit_text(groups[i], 0);
        SendMessageW(hCatList, LB_ADDSTRING, 0, (LPARAM)lab); free(lab);
    }
    {
        int selrow = (group_sel == GRP_FAV) ? 0 : group_sel + 1;
        if (selrow <= ngroup) SendMessageW(hCatList, LB_SETCURSEL, selrow, 0);
    }
    SendMessageW(hCatList, WM_SETREDRAW, TRUE, 0);

    SendMessageW(hChanList, WM_SETREDRAW, FALSE, 0);
    SendMessageW(hChanList, LB_RESETCONTENT, 0, 0);
    if (nch + 1 > capvis) { capvis = nch + 1; visible = (int *)xrealloc(visible, capvis * sizeof(int)); }
    nvisible = 0;
    for (int i = 0; i < nch; i++) {
        if (show_cat) {
            if (group_sel == GRP_FAV) { if (!chs[i].fav) continue; }
            else if (chs[i].group != group_sel) continue;
        }
        if (filter[0] && !match_i(chs[i].name, filter)) continue;
        visible[nvisible++] = i;
        wchar_t *lab = fit_text(chs[i].name, 0);
        SendMessageW(hChanList, LB_ADDSTRING, 0, (LPARAM)lab); free(lab);
    }
    SendMessageW(hChanList, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(hChanList, NULL, TRUE);
    if (filter[0]) {
        wchar_t st[128]; swprintf(st, L"匹配 %d 个频道", nvisible);
        set_text(hStatus, st);
    }
}
/* 依据 has_content / console_on 更新所有子控件可见性（不依赖 hMain，可在 WM_CREATE 中调用） */
static void update_controls_visible(void) {
    /* 空状态但有历史/加载失败史：只露源下拉 + 状态栏，方便换源重试 */
    int bar = has_content || src_bar_needed;
    HWND bar_ctls[] = {hSrc, hStatus};
    HWND main[] = {hCatBtn, hConBtn, hSearch, hCatList, hChanList};
    HWND con[]  = {hMpvLbl, hMpv, hUaLbl, hUa, hRefLbl, hRef, hSidLbl, hSid, hSub, hLog};
    int show_con = has_content && console_on;
    for (unsigned i = 0; i < sizeof(bar_ctls) / sizeof(bar_ctls[0]); i++)
        ShowWindow(bar_ctls[i], bar ? SW_SHOW : SW_HIDE);
    for (unsigned i = 0; i < sizeof(main) / sizeof(main[0]); i++)
        ShowWindow(main[i], has_content ? SW_SHOW : SW_HIDE);
    for (unsigned i = 0; i < sizeof(con) / sizeof(con[0]); i++)
        ShowWindow(con[i], show_con ? SW_SHOW : SW_HIDE);
    dbglog("[vis] bar=%d hc=%d sbn=%d srcVis=%d statusVis=%d", bar, has_content, src_bar_needed,
           hSrc ? IsWindowVisible(hSrc) : -1, hStatus ? IsWindowVisible(hStatus) : -1);
}
static void relayout(void) {
    static int last_state = -1;
    int state = (has_content ? 1 : 0) | (console_on ? 2 : 0) | (show_cat ? 4 : 0) | (src_bar_needed ? 8 : 0);
    if (state != last_state) {
        last_state = state;
        update_controls_visible();
        if (hMain) InvalidateRect(hMain, NULL, TRUE);
    }
    if (!has_content) {
        /* 空状态：有历史/失败史时仍布局源下拉 + 状态栏，供换源重试 */
        if (src_bar_needed) {
            RECT crc; GetClientRect(hMain, &crc);
            int cw = crc.right, bw = 44, gap = 4;
            MoveWindow(hSrc, 8, ROW1_Y, cw - 12 - 2 * (bw + gap), 200, TRUE);
            MoveWindow(hStatus, 10, STATUS_Y, cw - 44, 18, TRUE);
            RECT sr; GetWindowRect(hSrc, &sr);
            dbglog("[relayout-empty] cw=%d srcRect=%d,%d,%d,%d", cw, sr.left, sr.top, sr.right, sr.bottom);
        }
        return;   /* 其余控件不布局、不填充列表，父窗口只画说明文字 */
    }
    RECT rc; GetClientRect(hMain, &rc);
    int w = rc.right, h = rc.bottom;
    if (!user_width) {
        int px = 0;
        void *old; HDC dc = measure_begin(measure_ctrl(), &old);
        for (int i = 0; i < ngroup; i++) { int t = text_px_ex(dc, groups[i]); if (t > px) px = t; }
        for (int i = 0; i < nch; i++) { int t = text_px_ex(dc, chs[i].name); if (t > px) px = t; }
        measure_end(measure_ctrl(), dc, old);
        int total = px + 46;
        int want = total < 250 ? 250 : (total > 320 ? 320 : total);
        auto_width = want;
        if (w != want) { setting_pos = 1; SetWindowPos(hMain, NULL, 0, 0, want, h, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE); setting_pos = 0; w = want; }
    }
    int top = LIST_TOP;
    int bottom = console_on ? h - 216 : h - 8;
    int bw = 44, gap = 4;
    /* ComboBox 的 MoveWindow 高度 = 编辑框 + 下拉列表总高度，压成 24 会让下拉列表
       只剩几像素（看不到历史条目）。给足 200，可见的编辑框部分仍按字体自然高度显示。 */
    MoveWindow(hSrc, 8, ROW1_Y, w - 12 - 2 * (bw + gap), 200, TRUE);
    MoveWindow(hCatBtn, w - 4 - 2 * (bw + gap), ROW1_Y, bw, 24, TRUE);
    MoveWindow(hConBtn, w - 4 - (bw + gap), ROW1_Y, bw, 24, TRUE);
    MoveWindow(hStatus, 10, STATUS_Y, w - 44, 18, TRUE);  /* 右端留 34px 给加载 spinner */
    /* 搜索 EDIT 右端留 28px 条带给「一键清除 ×」（画在父窗口上） */
    MoveWindow(hSearch, 30, SEARCH_Y, w - 58, 22, TRUE);
    { HRGN sr = CreateRoundRectRgn(0, 0, w - 58, 22, 8, 8);
      SetWindowRgn(hSearch, sr, TRUE); }
    int lh = bottom - top; if (lh < 40) lh = 40;
    if (show_cat) {
        int lw = w * 42 / 100; if (lw < 96) lw = 96; if (lw > 128) lw = 128;
        MoveWindow(hCatList, 8, top, lw, lh, TRUE);
        MoveWindow(hChanList, 8 + lw + 6, top, w - lw - 22, lh, TRUE);
    } else {
        MoveWindow(hCatList, 8, top, 0, 0, TRUE);
        MoveWindow(hChanList, 8, top, w - 16, lh, TRUE);
    }
    if (console_on) {
        int y = h - 212;
        MoveWindow(hMpvLbl, 8, y + 3, 32, 20, TRUE);
        MoveWindow(hMpv, 42, y + 1, w - 50, 20, TRUE);
        MoveWindow(hUaLbl, 8, y + 27, 28, 20, TRUE);
        MoveWindow(hUa, 38, y + 25, w - 46, 20, TRUE);
        MoveWindow(hRefLbl, 8, y + 51, 56, 20, TRUE);
        MoveWindow(hRef, 66, y + 49, w - 74, 20, TRUE);
        MoveWindow(hSidLbl, 8, y + 75, 64, 20, TRUE);
        MoveWindow(hSid, 74, y + 73, 46, 20, TRUE);
        MoveWindow(hSub, 130, y + 73, 92, 20, TRUE);
        MoveWindow(hLog, 8, y + 98, w - 16, 106, TRUE);
    }
    fill_lists();
}

/* ---------- 播放 ---------- */
/* 后台线程参数：句柄 + 播放序号，切台后旧线程的迟到消息会被 UI 丢弃 */
typedef struct { HANDLE h; unsigned seq; } MpvThreadArg;
static DWORD WINAPI pipe_thread(LPVOID p) {
    MpvThreadArg *arg = (MpvThreadArg *)p;
    HANDLE h = arg->h; unsigned seq = arg->seq; free(arg);
    char buf[512], line[2048]; int ln = 0;
    DWORD got;
    while (ReadFile(h, buf, sizeof(buf), &got, NULL) && got) {
        for (DWORD i = 0; i < got; i++) {
            char c = buf[i];
            if (c == '\n' || c == '\r') {
                if (ln > 0) {
                    line[ln] = 0;
                    wchar_t *w = u8(line);
                    /* mpv 真正开始播放时会输出 Playing:/AV:/VO:/AO:，此时把 spinner 换成播放中图标 */
                    if (wcsistr(w, L"Playing:") || wcsistr(w, L"AV:") ||
                        wcsistr(w, L"VO:") || wcsistr(w, L"AO:"))
                        PostMessageW(hMain, WM_APP_PLAYSTART, 0, (LPARAM)seq);
                    PostMessageW(hMain, WM_APP_LOG, 0, (LPARAM)w);
                    ln = 0;
                }
            } else if (ln < 2040) line[ln++] = c;
        }
    }
    return 0;
}
/* 最近错误行收集：播放失败弹窗直接显示，免去翻日志面板 */
#define MAX_ERR_LINES 5
static wchar_t err_lines[MAX_ERR_LINES][256];
static int nerr = 0;
static void record_error(const wchar_t *s) {
    static const wchar_t *keys[] = {L"error", L"fail", L"cannot open", L"unable",
                                    L"denied", L"forbidden", L"timeout", NULL};
    int hit = 0;
    for (int i = 0; keys[i]; i++) if (wcsistr(s, keys[i])) { hit = 1; break; }
    if (!hit) return;
    if (nerr && !wcscmp(err_lines[nerr - 1], s)) return;   /* 相邻重复只记一次 */
    if (nerr < MAX_ERR_LINES) {
        wcsncpy(err_lines[nerr], s, 255); err_lines[nerr][255] = 0; nerr++;
    } else {
        memmove(err_lines, err_lines[1], (MAX_ERR_LINES - 1) * sizeof(err_lines[0]));
        wcsncpy(err_lines[MAX_ERR_LINES - 1], s, 255); err_lines[MAX_ERR_LINES - 1][255] = 0;
    }
}
static void append_log(const wchar_t *s) {
    record_error(s);
    /* info 级别日志量大：接近 EDIT 控件 1MB 上限时丢掉前一半旧行 */
    DWORD len = (DWORD)SendMessageW(hLog, WM_GETTEXTLENGTH, 0, 0);
    if (len > 950000) {
        int lines = (int)SendMessageW(hLog, EM_GETLINECOUNT, 0, 0);
        DWORD idx = (DWORD)SendMessageW(hLog, EM_LINEINDEX, lines / 2, 0);
        SendMessageW(hLog, EM_SETSEL, 0, idx);
        SendMessageW(hLog, EM_REPLACESEL, FALSE, (LPARAM)L"");
    }
    SendMessageW(hLog, EM_SETSEL, -1, -1);
    SendMessageW(hLog, EM_REPLACESEL, FALSE, (LPARAM)s);
    SendMessageW(hLog, EM_REPLACESEL, FALSE, (LPARAM)L"\r\n");
    free((void *)s);
}

/* mpv 退出监控：非零退出码 = 播放失败，通知 UI 弹窗显示错误行 */
static DWORD WINAPI exit_watch(LPVOID p) {
    MpvThreadArg *arg = (MpvThreadArg *)p;
    HANDLE h = arg->h; unsigned seq = arg->seq; free(arg);
    WaitForSingleObject(h, INFINITE);
    DWORD code = 0; GetExitCodeProcess(h, &code);
    CloseHandle(h);
    /* 无论成功结束还是失败退出，都要把频道图标从 spinner/播放中还原 */
    PostMessageW(hMain, WM_APP_PLAYEND, (WPARAM)code, (LPARAM)seq);
    return 0;
}

/* 关闭可能还停在屏幕上的"播放失败"弹窗：点新频道时自动消失，不用手动点 */
static BOOL CALLBACK close_fail_box_cb(HWND w, LPARAM lp) {
    wchar_t cls[16], title[64];
    DWORD pid = 0;
    GetWindowThreadProcessId(w, &pid);
    if (pid != GetCurrentProcessId()) return TRUE;
    GetClassNameW(w, cls, 16);
    if (wcscmp(cls, L"#32770")) return TRUE;   /* 只看对话框类窗口 */
    GetWindowTextW(w, title, 64);
    if (!wcscmp(title, L"播放失败")) { PostMessageW(w, WM_CLOSE, 0, 0); return FALSE; }
    return TRUE;
}

/* ---------- mpv 命名管道 IPC：暂停/恢复当前频道 ---------- */
static void ipc_close(void) {
    if (mpv_ipc) { CloseHandle(mpv_ipc); mpv_ipc = NULL; }
}
/* mpv 启动后管道可能尚未就绪，短暂重试建立连接 */
static HANDLE ipc_connect(const wchar_t *name) {
    for (int i = 0; i < 20; i++) {
        HANDLE h = CreateFileW(name, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
        if (h != INVALID_HANDLE_VALUE) return h;
        if (GetLastError() != ERROR_FILE_NOT_FOUND && GetLastError() != ERROR_PIPE_BUSY) break;
        Sleep(50);
    }
    return NULL;
}
/* 发送一条 JSON IPC 命令；不读响应（pause 切换无需回读，避免阻塞 UI） */
static int ipc_send(const char *json) {
    if (!mpv_ipc) return 0;
    DWORD written = 0, len = (DWORD)strlen(json);
    return WriteFile(mpv_ipc, json, len, &written, NULL) && written == len;
}
/* 点击已播放频道：在暂停/恢复之间切换，图标与状态同步 */
static void toggle_play_pause(void) {
    if (play_idx < 0 || play_idx >= nch) return;
    last_toggle_tick = GetTickCount();
    if (play_state == 2) {
        if (ipc_send("{\"command\":[\"set_property\",\"pause\",true]}\n")) {
            set_play_icon(play_idx, 3);   /* 已暂停：双竖条图标 */
            set_text(hStatus, L"已暂停，再次点击继续播放");
        } else set_text(hStatus, L"暂停失败：控制通道不可用");
    } else if (play_state == 3) {
        if (ipc_send("{\"command\":[\"set_property\",\"pause\",false]}\n")) {
            set_play_icon(play_idx, 2);   /* 恢复：均衡器图标 */
            set_text(hStatus, L"继续播放");
        } else set_text(hStatus, L"恢复失败：控制通道不可用");
    }
}

/* 判定 URL 是否为「直播流」（=可重连）而非点播文件。
   点播：url 路径以常见媒体文件扩展名结尾（.mp4/.mkv/.ts 等）→ 播完即结束，不重连。
   直播：.m3u8、无扩展名、带查询参数（虎牙转推等）→ 异常 EOF 时重连。 */
static int is_live_stream(const wchar_t *url) {
    const wchar_t *q = wcschr(url, L'?');       /* 忽略查询串 */
    wchar_t path[512]; int n = q ? (int)(q - url) : (int)wcslen(url);
    if (n > 511) n = 511;
    wcsncpy(path, url, n); path[n] = 0;
    const wchar_t *dot = wcsrchr(path, L'.');
    if (!dot) return 1;                          /* 无扩展名(如 /huya/123) → 直播 */
    const wchar_t *vod[] = { L".mp4", L".mkv", L".avi", L".mov", L".flv", L".ts",
                             L".wmv", L".m4v", L".webm", L".mp3", L".aac", L".wav" };
    for (int i = 0; i < (int)(sizeof(vod) / sizeof(vod[0])); i++)
        if (_wcsicmp(dot, vod[i]) == 0) return 0;  /* 点播文件，不重连 */
    return 1;                                    /* .m3u8 及其它 → 直播 */
}

/* 真正启动 mpv：首次播放与直播断流重连共用。
   调用方（play_channel）负责 toggle 判定与重连计数，本函数只管拉起进程。 */
static void spawn_mpv(int idx) {
    if (idx < 0 || idx >= nch) return;
    if (hMain) KillTimer(hMain, RECONNECT_TIMER_ID);   /* 取消任何待触发的重连 */
    play_seq++;              /* 切台后旧 mpv 的消息全部作废 */
    play_began_tick = 0;     /* 新一轮播放：等真正出画后再记录起始时刻 */
    set_play_icon(idx, 1);   /* 点下频道即刻转 spinner，mpv 真正出画后再换成播放中图标 */
    if (mpv_proc) { TerminateProcess(mpv_proc, 0); CloseHandle(mpv_proc); mpv_proc = NULL; }
    if (mpv_pipe) { CloseHandle(mpv_pipe); mpv_pipe = NULL; }
    ipc_close();
    wchar_t exe[1024], ua[1024], ref[1024], sid[64], url[2048];
    get_text(hMpv, exe, 1024); if (!exe[0]) wcscpy(exe, L"mpv");
    get_text(hUa, ua, 1024); if (!ua[0]) MultiByteToWideChar(CP_UTF8, 0, UA_STR, -1, ua, 1024);
    get_text(hRef, ref, 1024);
    get_text(hSid, sid, 64); if (!sid[0]) wcscpy(sid, L"no");
    wcscpy(url, chs[idx].url);
    wchar_t cmd[8192];
    int vis = SendMessageW(hSub, BM_GETCHECK, 0, 0) == BST_CHECKED ? 1 : 0;
    /* 容错参数：直播转推流常有损坏包/时间戳错乱，discardcorrupt 丢坏包不中断、
       genpts 重建时间戳、framedrop 丢非参考帧，降低因数据损坏导致的提前 End-of-file。
       只对 m3u8/直播流加（点播文件本身数据完整，无需且避免副作用）。 */
    {
        int live = is_live_stream(chs[idx].url);
        if (live)
            /* loop-playlist=inf：分段/转推直播流 EOF 后重新加载同一 URL（重新拉流），
               不是 loop-file 那样在缓存内重播同一段。进程不退出、窗口不闪烁，实现持续续播。
               点播流不加，播完正常结束。 */
            swprintf(cmd, L"\"%ls\" --no-border --msg-level=all=info --sub-auto=all --sid=%ls --sub-visibility=%ls --user-agent=\"%ls\" --demuxer-lavf-o=\"fflags=+discardcorrupt+genpts\" --vd-lavc-framedrop=nonref --loop-playlist=inf",
                     exe, sid, vis ? L"yes" : L"no", ua);
        else
            swprintf(cmd, L"\"%ls\" --no-border --msg-level=all=info --sub-auto=all --sid=%ls --sub-visibility=%ls --user-agent=\"%ls\"",
                     exe, sid, vis ? L"yes" : L"no", ua);
    }
    /* 命名管道名带进程号+播放序号，避免多实例/多次播放冲突 */
    swprintf(mpv_ipc_name, L"\\\\.\\pipe\\m3u_mpv_%lu_%u", (unsigned long)GetCurrentProcessId(), play_seq);
    {
        wchar_t tipc[8192];
        swprintf(tipc, L"%ls --input-ipc-server=\"%ls\"", cmd, mpv_ipc_name);
        wcscpy(cmd, tipc);
    }
    if (ref[0]) {
        wchar_t tmp[2048]; swprintf(tmp, L"%ls --referrer=\"%ls\"", cmd, ref);
        wcscpy(cmd, tmp);
        const wchar_t *p = wcsstr(ref, L"://");
        if (p) {
            const wchar_t *hh = p + 3; const wchar_t *sl = wcschr(hh, L'/');
            wchar_t host[512]; int n = sl ? (int)(sl - hh) : (int)wcslen(hh);
            if (n > 511) n = 511; wcsncpy(host, hh, n); host[n] = 0;
            wchar_t scheme[32]; int sn = (int)(p - ref);
            if (sn > 31) sn = 31; wcsncpy(scheme, ref, sn); scheme[sn] = 0;
            wchar_t org[1024]; swprintf(org, L"--http-header-fields=Origin: %ls://%ls", scheme, host);
            wchar_t tmp2[2048]; swprintf(tmp2, L"%ls \"%ls\"", cmd, org); wcscpy(cmd, tmp2);
        }
    }
    wchar_t tmp3[4096]; swprintf(tmp3, L"%ls \"%ls\"", cmd, url); wcscpy(cmd, tmp3);

    SECURITY_ATTRIBUTES sa; memset(&sa, 0, sizeof(sa)); sa.nLength = sizeof(sa); sa.bInheritHandle = TRUE;
    HANDLE rd, wr;
    if (!CreatePipe(&rd, &wr, &sa, 0)) {
        set_channel_failed(idx, 1);
        set_play_icon(-1, 0);
        set_text(hStatus, L"播放失败：无法创建管道");
        return;
    }
    STARTUPINFOW si; PROCESS_INFORMATION pi;
    memset(&si, 0, sizeof(si)); memset(&pi, 0, sizeof(pi));
    si.cb = sizeof(si); si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = wr; si.hStdError = wr; si.hStdInput = NULL;
    /* mpv 输出走管道进日志面板（详细级别 all=info，接近 ffplay 的输出量） */
    if (CreateProcessW(NULL, cmd, NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
        mpv_proc = pi.hProcess; CloseHandle(pi.hThread);
        mpv_pipe = rd;
        CloseHandle(wr);
        mpv_ipc = ipc_connect(mpv_ipc_name);   /* 供点击已播放频道时 toggle 暂停/恢复 */
        { MpvThreadArg *a = (MpvThreadArg *)xmalloc(sizeof(MpvThreadArg));
          a->h = rd; a->seq = play_seq;
          CreateThread(NULL, 0, pipe_thread, a, 0, NULL); }
        { HANDLE wh = NULL;
          if (DuplicateHandle(GetCurrentProcess(), pi.hProcess, GetCurrentProcess(), &wh, 0, FALSE, DUPLICATE_SAME_ACCESS)) {
              MpvThreadArg *a = (MpvThreadArg *)xmalloc(sizeof(MpvThreadArg));
              a->h = wh; a->seq = play_seq;
              CreateThread(NULL, 0, exit_watch, a, 0, NULL);
          } }
        set_text(hLog, L"");                    /* 每次播放重新记录日志 */
        nerr = 0;
        append_log(dupw(cmd));                  /* 启动命令也打进日志便于排查 */
        wchar_t st[1024]; swprintf(st, L"正在播放: %ls%ls", chs[idx].name, vis ? L" (字幕已开启)" : L"");
        set_text(hStatus, st);
    } else {
        CloseHandle(rd); CloseHandle(wr);
        set_channel_failed(idx, 1);
        set_play_icon(-1, 0);
        set_text(hStatus, L"播放失败：未找到 mpv");
    }
}

/* 用户点击频道的入口：toggle 判定 + 重置重连状态 + 真正拉起 mpv */
static void play_channel(int idx) {
    if (idx < 0 || idx >= nch) return;
    EnumThreadWindows(GetCurrentThreadId(), close_fail_box_cb, 0);
    /* 已播放/已暂停的频道：点击只切换暂停状态，不重载 mpv
       双击会连发 SELCHANGE/DBLCLK，用时间戳抑制第二次重复 toggle */
    if (mpv_proc && play_idx == idx && (play_state == 2 || play_state == 3)) {
        if (GetTickCount() - last_toggle_tick > 400) toggle_play_pause();
        return;
    }
    reconnect_count = 0;    /* 用户主动切台：清空上一次的重连计数 */
    reconnect_idx = -1;
    spawn_mpv(idx);
}

/* ---------- m3u 内容校验 ----------
   只解析语法正确的 m3u：含 #EXTM3U 头（忽略大小写、允许 BOM），
   或无头的简单列表（非空行必须是 # 指令或带 :// 的频道地址，且至少一行地址）。
   网页与任意文本一律拒绝。 */
static int is_valid_m3u(const wchar_t *text) {
    while (*text == 0xFEFF) text++;              /* 跳过 UTF-8 BOM 解码残留 */
    if (wcsistr(text, L"#extm3u")) return 1;     /* 标准 m3u 头 */
    if (looks_like_html(text)) return 0;         /* 网页内容 */
    int urls = 0;
    wchar_t *t = dupw(text), *p = t, *line;
    while ((line = next_line(&p)) != NULL) {
        if (!*line) continue;
        if (*line == L'#') continue;             /* EXT 指令 / 注释 */
        if (!has_scheme(line)) { free(t); return 0; }  /* 非 URL 行：不是 m3u */
        urls++;
    }
    free(t);
    return urls > 0;
}

/* ---------- 加载源（后台线程：curl 下载不再冻结 UI，加载中画 spinner） ---------- */
/* 加载中的全局状态：dock_tick 60ms 推进 spin_phase 驱动旋转动画 */
static volatile int loading = 0;
static int spin_phase = 0;

/* worker 传参：UA 必须在主线程读取控件后再带入 */
typedef struct { wchar_t *src; wchar_t *ua; } LoadArg;
/* worker 回传：整体堆分配，主线程处理后逐项释放 */
typedef struct {
    wchar_t *src, *data, *base;
    int ok;      /* 数据有效且是合法 m3u */
    int html;    /* 内容像网页（用于错误文案） */
    int err;     /* 0=网络失败 1=读取失败 2=文件不存在 3=内容无效 4=下载超时 */
    int is_url;  /* 成功后按 URL 推导 Referer */
} LoadResult;

static DWORD WINAPI load_thread(LPVOID p) {
    LoadArg *a = (LoadArg *)p;
    LoadResult *r = (LoadResult *)calloc(1, sizeof(LoadResult));
    wchar_t *src = a->src;
    if (!r) { free(a->ua); free(a); free(src); return 0; }
    r->src = src;
    wchar_t *data = NULL; int len = 0;
    if (has_scheme(src)) {
        r->is_url = 1;
        wchar_t tmp[MAX_PATH]; swprintf(tmp, L"%ls\\_m3u_tmp.txt", u8(appdir));
        wchar_t cmd[4096];
        /* curl 自带 connect/max 超时，外层再兜一层：挂起的连接最多 13 秒强制终止，spinner 不会永转 */
        swprintf(cmd, L"C:\\Windows\\System32\\curl.exe -sSL --connect-timeout 5 --max-time 10 -A \"%ls\" -o \"%ls\" \"%ls\"", a->ua, tmp, src);
        int rc = run_hidden_to(cmd, 13000);
        if (rc < 0) { r->err = 4; DeleteFileW(tmp); }
        else if (rc == 0) r->err = 0;
        else {
            unsigned char *b = read_all(tmp, &len);
            if (!b) r->err = 1;
            else { data = decode_bytes(b, len); free(b); }
        }
    } else {
        unsigned char *b = read_all(src, &len);
        if (!b) r->err = 2;
        else {
            data = decode_bytes(b, len); free(b);
            /* 粘贴文本的缓存文件不代表原始 URL 路径，不用它补全相对地址 */
            if (!wcsstr(src, L"m3u_sources")) {
                wchar_t dir[2048]; wcscpy(dir, src);
                wchar_t *sl = wcsrchr(dir, L'\\'); if (sl) sl[1] = 0;
                r->base = dupw(dir);
            }
        }
    }
    if (data) {
        if (is_valid_m3u(data)) { r->data = data; r->ok = 1; }
        else { r->html = looks_like_html(data); r->err = 3; free(data); }
    }
    free(a->ua); free(a);
    PostMessageW(hMain, WM_APP_LOADRESULT, 0, (LPARAM)r);
    return 0;
}

/* ---------- 粘贴源命名弹窗 ---------- */
typedef struct {
    wchar_t name[128];
    wchar_t src[2048];          /* 编辑模式下的链接/内容 */
    const wchar_t *preview;
    const wchar_t *title;
    int accepted;
    int src_cap;
    int editable_src;           /* 1=链接框可编辑（编辑源），0=只读预览（粘贴新源） */
} NameCtx;
static NameCtx *g_nctx = NULL;
static int name_dlg_done = 0;

static LRESULT CALLBACK NameDlgProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: {
        HFONT f = g_font ? g_font : (HFONT)GetStockObject(DEFAULT_GUI_FONT);
        CreateWindowExW(0, L"STATIC", L"源名称：", WS_CHILD | WS_VISIBLE,
                        14, 14, 80, 20, h, (HMENU)ID_NAME_LBL1, NULL, NULL);
        CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
                        14, 36, 392, 24, h, (HMENU)ID_NAME_EDIT, NULL, NULL);
        CreateWindowExW(0, L"STATIC", (g_nctx && g_nctx->editable_src) ? L"源链接 / 内容（可编辑）：" : L"粘贴的地址 / 内容预览：",
                        WS_CHILD | WS_VISIBLE, 14, 70, 392, 18, h, (HMENU)ID_NAME_LBL2, NULL, NULL);
        {
            DWORD es = WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_WANTRETURN | WS_VSCROLL;
            if (!(g_nctx && g_nctx->editable_src)) es |= ES_READONLY;   /* 粘贴新源时只读；编辑源时可改链接 */
            CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", es,
                            14, 92, 392, 110, h, (HMENU)ID_NAME_PREVIEW, NULL, NULL);
        }
        CreateWindowExW(0, L"BUTTON", L"确定", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                        254, 214, 80, 26, h, (HMENU)ID_NAME_OK, NULL, NULL);
        CreateWindowExW(0, L"BUTTON", L"取消", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                        342, 214, 64, 26, h, (HMENU)ID_NAME_CANCEL, NULL, NULL);
        int ids[6] = {ID_NAME_LBL1, ID_NAME_EDIT, ID_NAME_LBL2, ID_NAME_PREVIEW, ID_NAME_OK, ID_NAME_CANCEL};
        for (int i = 0; i < 6; i++) SendMessageW(GetDlgItem(h, ids[i]), WM_SETFONT, (WPARAM)f, TRUE);
        if (g_nctx) {
            SetDlgItemTextW(h, ID_NAME_EDIT, g_nctx->name);
            SetDlgItemTextW(h, ID_NAME_PREVIEW, g_nctx->preview ? g_nctx->preview : L"");
        }
        HWND e = GetDlgItem(h, ID_NAME_EDIT);
        SetFocus(e); SendMessageW(e, EM_SETSEL, 0, -1);
        return 0;
    }
    case WM_COMMAND:
        if (LOWORD(wp) == ID_NAME_OK) {
            wchar_t t[128]; GetDlgItemTextW(h, ID_NAME_EDIT, t, 128);
            trim(t);
            if (!t[0]) { MessageBoxW(h, L"请输入源名称", L"提示", MB_OK | MB_ICONINFORMATION); return 0; }
            if (g_nctx && g_nctx->editable_src) {
                wchar_t s[2048]; GetDlgItemTextW(h, ID_NAME_PREVIEW, s, 2048);
                trim(s);
                if (!s[0]) { MessageBoxW(h, L"请输入源链接 / 内容", L"提示", MB_OK | MB_ICONINFORMATION); return 0; }
                wcsncpy(g_nctx->src, s, g_nctx->src_cap - 1); g_nctx->src[g_nctx->src_cap - 1] = 0;
            }
            if (g_nctx) { wcscpy(g_nctx->name, t); g_nctx->accepted = 1; }
            DestroyWindow(h); return 0;
        }
        if (LOWORD(wp) == ID_NAME_CANCEL || LOWORD(wp) == IDCANCEL) { DestroyWindow(h); return 0; }
        break;
    case WM_KEYDOWN:
        if (wp == VK_RETURN) { SendMessageW(h, WM_COMMAND, ID_NAME_OK, 0); return 0; }
        if (wp == VK_ESCAPE) { DestroyWindow(h); return 0; }
        break;
    case WM_CLOSE: DestroyWindow(h); return 0;
    case WM_DESTROY: name_dlg_done = 1; return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}
/* 弹窗返回 1=确认（name_out 为输入名称），0=取消
   edit_src!=NULL 时进入「编辑源」模式：链接框可编辑，确认后写回 edit_src（容量 edit_cap）。 */
static int show_name_dialog_ex(wchar_t *name_out, int cap, const wchar_t *def_name, const wchar_t *preview,
                               const wchar_t *title, wchar_t *edit_src, int edit_cap) {
    static int cls_ok = 0;
    if (!cls_ok) {
        WNDCLASSW wc; memset(&wc, 0, sizeof(wc));
        wc.lpfnWndProc = NameDlgProc;
        wc.hInstance = GetModuleHandleW(NULL);
        wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
        wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
        wc.lpszClassName = L"m3u_name_dlg";
        cls_ok = RegisterClassW(&wc) != 0;
    }
    NameCtx ctx;
    memset(&ctx, 0, sizeof(ctx));
    wcsncpy(ctx.name, def_name ? def_name : L"新源", 127);
    ctx.preview = preview;
    ctx.title = title;
    if (edit_src && edit_cap > 1) {
        ctx.editable_src = 1;
        ctx.src_cap = edit_cap;
        wcsncpy(ctx.src, edit_src, edit_cap - 1); ctx.src[edit_cap - 1] = 0;
    }
    g_nctx = &ctx; name_dlg_done = 0;

    RECT wr; GetWindowRect(hMain, &wr);
    int x = wr.left + (wr.right - wr.left - 420) / 2;
    int y = wr.top + 90;
    if (x < 8) x = 8;
    if (y < 8) y = 8;
    if (x + 420 > GetSystemMetrics(SM_CXSCREEN) - 8) x = GetSystemMetrics(SM_CXSCREEN) - 428;
    if (y + 280 > GetSystemMetrics(SM_CYSCREEN) - 8) y = GetSystemMetrics(SM_CYSCREEN) - 288;

    if (hotkey_on) { UnregisterHotKey(hMain, 1); hotkey_on = 0; }
    modal_name_dlg = 1;
    EnableWindow(hMain, FALSE);
    HWND dlg = CreateWindowExW(WS_EX_DLGMODALFRAME | WS_EX_TOPMOST, L"m3u_name_dlg",
        title ? title : L"添加播放源", WS_POPUP | WS_CAPTION | WS_SYSMENU, x, y, 420, 280,
        hMain, NULL, GetModuleHandleW(NULL), NULL);
    if (!dlg) { modal_name_dlg = 0; EnableWindow(hMain, TRUE); g_nctx = NULL; return 0; }
    ShowWindow(dlg, SW_SHOW); SetForegroundWindow(dlg);
    SendMessageW(dlg, DM_SETDEFID, ID_NAME_OK, 0);   /* 回车 = 确定 */
    HWND first_edit = GetDlgItem(dlg, ID_NAME_EDIT);
    SetFocus(first_edit); SendMessageW(first_edit, EM_SETSEL, 0, -1);
    MSG msg;
    while (!name_dlg_done && GetMessageW(&msg, NULL, 0, 0)) {
        if (!IsDialogMessageW(dlg, &msg)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    }
    EnableWindow(hMain, TRUE); SetForegroundWindow(hMain);
    modal_name_dlg = 0;
    int ok = ctx.accepted;
    if (ok) {
        wcsncpy(name_out, ctx.name, cap - 1); name_out[cap - 1] = 0;
        if (ctx.editable_src && edit_src) { wcsncpy(edit_src, ctx.src, edit_cap - 1); edit_src[edit_cap - 1] = 0; }
    }
    g_nctx = NULL;
    return ok;
}
/* 粘贴新源：链接框只读预览 */
static int show_name_dialog(wchar_t *name_out, int cap, const wchar_t *def_name, const wchar_t *preview, const wchar_t *title) {
    return show_name_dialog_ex(name_out, cap, def_name, preview, title, NULL, 0);
}
/* 把粘贴的 m3u 文本保存为独立缓存文件，使命名源可重复加载 */
static int save_source_content(const wchar_t *name, const wchar_t *content, wchar_t *path_out, int cap) {
    wchar_t dir[1024], base[80], path[1024];
    swprintf(dir, L"%ls\\m3u_sources", u8(appdir));
    CreateDirectoryW(dir, NULL);
    safe_file_name(name, base, 60);
    for (int k = 1; k < 1000; k++) {
        if (k == 1) swprintf(path, L"%ls\\%ls.m3u", dir, base);
        else swprintf(path, L"%ls\\%ls_%d.m3u", dir, base, k);
        if (!file_exists_w(path)) break;
        if (k == 999) return 0;
    }
    FILE *f = _wfopen(path, L"wb");
    if (!f) return 0;
    char *s = w2u8(content);
    fputs(s, f); free(s); fclose(f);
    wcsncpy(path_out, path, cap - 1); path_out[cap - 1] = 0;
    return 1;
}

static void load_source(const wchar_t *src0) {
    wchar_t src[2048];
    if (src0) wcsncpy(src, src0, 2047); else { src[0] = 0; }
    src[2047] = 0;
    trim(src);
    if (!src[0]) return;
    if (loading) { set_text(hStatus, L"正在加载中，请稍候…"); return; }
    if (has_content && loaded_src[0] && wcscmp(src, loaded_src) == 0) {
        set_text(hStatus, L"该源已加载，未重复加载"); return;
    }
    loading = 1;
    /* 加载提示必须有地方显示：空状态下源栏默认隐藏，先露出来再写文案 */
    if (!src_bar_needed) { src_bar_needed = 1; relayout(); }
    wchar_t nm[128], st[512]; hist_name_of(src, nm, 128);
    swprintf(st, L"正在加载：%ls…", nm); set_text(hStatus, st);
    wchar_t ua[1024]; get_text(hUa, ua, 1024); if (!ua[0]) MultiByteToWideChar(CP_UTF8, 0, UA_STR, -1, ua, 1024);
    LoadArg *a = (LoadArg *)malloc(sizeof(LoadArg));
    if (!a) { loading = 0; set_text(hStatus, L"加载失败：内存不足"); return; }
    a->src = dupw(src); a->ua = dupw(ua);
    if (!a->src || !a->ua) { free(a->src); free(a->ua); free(a); loading = 0; set_text(hStatus, L"加载失败：内存不足"); return; }
    CreateThread(NULL, 0, load_thread, a, 0, NULL);
    InvalidateRect(hMain, NULL, FALSE);   /* 立即画出 spinner */
}
static void paste_clipboard(void) {
    if (modal_name_dlg) return;
    if (!OpenClipboard(hMain)) return;
    HANDLE h = GetClipboardData(CF_UNICODETEXT);
    if (!h) { CloseClipboard(); return; }
    wchar_t *txt = (wchar_t *)GlobalLock(h);
    wchar_t *full = dupw(txt);
    GlobalUnlock(h);
    CloseClipboard();   /* 弹窗前必须释放，否则弹窗输入框拿不到剪贴板 */
    if (!full || !full[0]) { free(full); return; }

    wchar_t *p = wcschr(full, L'\n');
    wchar_t first[2048];
    if (p) { int n = (int)(p - full); if (n > 2047) n = 2047; wcsncpy(first, full, n); first[n] = 0; }
    else { wcsncpy(first, full, 2047); first[2047] = 0; }
    trim(first);
    int is_text = wcsstr(full, L"#EXTM3U") != NULL;

    wchar_t def_name[128], preview[1024];
    if (is_text) {
        wcscpy(def_name, L"粘贴的源");
        wcsncpy(preview, full, 1023); preview[1023] = 0;
    } else {
        derive_src_name(first, def_name, 128);
        wcsncpy(preview, first, 1023); preview[1023] = 0;
    }
    wchar_t name[128];
    if (!show_name_dialog(name, 128, def_name, preview, L"添加播放源")) { free(full); return; }

    wchar_t src[2048];
    if (is_text) {
        if (!save_source_content(name, full, src, 2048)) {
            set_text(hStatus, L"保存源失败：无法写入 m3u_sources 目录"); free(full); return;
        }
    } else wcsncpy(src, first, 2047), src[2047] = 0;

    free(full);
    hist_add(name, src);
    /* 新增源立刻露出源栏：否则空状态下下拉与状态栏都隐藏，
       用户看不到新源名称、也看不到「正在加载：xxx」在拉哪个源 */
    if (!src_bar_needed) { src_bar_needed = 1; relayout(); }
    SendMessageW(hSrc, CB_SETCURSEL, 0, 0);   /* 下拉选中刚加入的新源 */
    load_source(src);   /* 命名确认后立刻加载新源 */
}

/* ---------- 停靠栏 / hover 轮询 ---------- */
/* 只重绘走马灯那一行，避免整屏闪烁 */
static void mq_invalidate_row(HWND lb, int idx) {
    RECT ir;
    if (!lb || idx < 0) return;
    if ((int)SendMessageW(lb, LB_GETITEMRECT, idx, (LPARAM)&ir) != -1)
        InvalidateRect(lb, &ir, FALSE);
}
static void dock_tick(void) {
    POINT p;
    /* Ctrl+V 热键按需注册：停靠栏显示时才截获，隐藏时立即释放给系统，
       焦点在本应用输入框（地址/搜索/UA 等）时也不截获，保证框内正常粘贴 */
    { int editing = 0;
      HWND f = GetFocus();
      if (f) editing = (f == hSearch || f == hSrc || f == hUa || f == hRef || f == hSid || f == hMpv || f == hLog);
      int want = dock_shown && !editing && !modal_name_dlg;
      if (want != hotkey_on) {
          if (want) hotkey_on = RegisterHotKey(hMain, 1, MOD_CONTROL, 'V') ? 1 : 0;
          else { UnregisterHotKey(hMain, 1); hotkey_on = 0; }
      }
    }
    /* 加载中 spinner：先于鼠标逻辑推进动画并只重绘状态行右端的小区域 */
    if (loading) {
        spin_phase++;
        RECT cr2; GetClientRect(hMain, &cr2);
        RECT sr = {cr2.right - 34, STATUS_Y, cr2.right, STATUS_Y + 18};
        InvalidateRect(hMain, &sr, FALSE);
    }
    /* 频道起播 spinner：60ms 一帧，只重绘该行图标的 17px 条带 */
    if (play_state == 1) {
        play_spin_phase++;
        invalidate_play_icon_row(play_idx);
    }
    if (modal_name_dlg) return;   /* 命名弹窗期间主窗口保持原地，不随鼠标隐藏 */
    if (!GetCursorPos(&p)) return;
    RECT wr; GetWindowRect(hMain, &wr);
    int ww = wr.right - wr.left;
    int x_hidden = -ww + DOCK_EDGE;
    if (!dock_shown) {
        if (p.x <= DOCK_TRIG && p.y >= wr.top && p.y <= wr.bottom) dock_shown = 1;
    } else {
        int inside = PtInRect(&wr, p);
        int dropped = (int)SendMessageW(hSrc, CB_GETDROPPEDSTATE, 0, 0);
        int editing = (GetFocus() == hSearch);
        if (!inside && !dropped && !menu_open && !editing) dock_shown = 0;
    }
    int target = dock_shown ? 0 : x_hidden;
    int prev = dock_x;
    if (dock_shown) {
        if (dock_x < target) { dock_x += (int)((target - dock_x) * 0.6) + 2; if (dock_x > target) dock_x = target; }
        else dock_x = target;
    } else dock_x = target;
    if (dock_ready && dock_x != prev)
        SetWindowPos(hMain, HWND_TOPMOST, dock_x, wr.top, 0, 0,
                     SWP_NOSIZE | SWP_NOACTIVATE);
    /* 关闭按钮 hover（换算到客户区坐标，与点击判定一致） */
    { POINT org = {0, 0}; ClientToScreen(hMain, &org);
      RECT cr; GetClientRect(hMain, &cr);
      int lx = p.x - org.x, ly = p.y - org.y;
      int hc = (lx >= cr.right - 28 && lx <= cr.right - 6 && ly >= 4 && ly <= HEADER_H - 4);
      if (hc != hover_close) { hover_close = hc; InvalidateRect(hMain, NULL, FALSE); }
      /* 搜索栏清除 × hover：只重绘小条带，避免闪烁 */
      { int hv2 = (has_content && filter[0] &&
                   lx >= cr.right - 26 && lx <= cr.right - 12 &&
                   ly >= SEARCH_Y + 3 && ly <= SEARCH_Y + 21);
        if (hv2 != hover_clear) { hover_clear = hv2;
            RECT sr2 = {cr.right - 28, SEARCH_Y, cr.right - 10, SEARCH_Y + 24};
            InvalidateRect(hMain, &sr2, FALSE); } } }
    /* 按钮 hover */
    int nh = 0;
    HWND btns[2] = {hCatBtn, hConBtn};
    int ids[2] = {ID_CAT, ID_CON};
    for (int i = 0; i < 2; i++) {
        RECT r; GetWindowRect(btns[i], &r);
        if (PtInRect(&r, p)) { nh = ids[i]; break; }
    }
    if (nh != hover_btn) {
        int oh = hover_btn; hover_btn = nh;
        if (oh) InvalidateRect(oh == ID_CAT ? hCatBtn : hConBtn, NULL, FALSE);
        if (nh) InvalidateRect(nh == ID_CAT ? hCatBtn : hConBtn, NULL, FALSE);
    }
    /* 列表行 hover */
    HWND ls[2] = {hCatList, hChanList};
    int *hv[2] = {&hover_cat, &hover_chan};
    for (int i = 0; i < 2; i++) {
        POINT cp = p; ScreenToClient(ls[i], &cp);
        DWORD rr = (DWORD)SendMessageW(ls[i], LB_ITEMFROMPOINT, 0, MAKELPARAM(cp.x, cp.y));
        int v = HIWORD(rr) ? -1 : (int)(short)LOWORD(rr);
        if (v != *hv[i]) { *hv[i] = v; InvalidateRect(ls[i], NULL, FALSE); }
    }
    /* 走马灯状态机：目标行变化 → 重置相位；超长行按 60ms 步进循环滚动，起止停顿 */
    HWND nl = NULL; int ni = -1;
    if (hover_chan >= 0) { nl = hChanList; ni = hover_chan; }
    else if (hover_cat >= 0) { nl = hCatList; ni = hover_cat; }
    if (nl != mq_hwnd || ni != mq_item) {
        mq_invalidate_row(mq_hwnd, mq_item);   /* 旧行恢复静态显示 */
        mq_hwnd = nl; mq_item = ni;
        mq_phase = 0; mq_span = 0; mq_hold = MQ_HOLD_IN;
        mq_invalidate_row(nl, ni);            /* 触发绘制以测量并写回 mq_span */
    } else if (mq_hwnd && mq_span > 0) {
        if (mq_hold > 0) mq_hold--;
        else {
            mq_phase += MQ_STEP;
            if (mq_phase >= mq_span) { mq_phase = 0; mq_hold = MQ_HOLD_END; }
            mq_invalidate_row(mq_hwnd, mq_item);
        }
    }
}

/* 复制任意文本到剪贴板（CF_UNICODETEXT） */
static void copy_text_to_clipboard(HWND h, const wchar_t *s) {
    if (!OpenClipboard(h)) return;
    EmptyClipboard();
    size_t n = (wcslen(s) + 1) * sizeof(wchar_t);
    HGLOBAL gm = GlobalAlloc(GMEM_MOVEABLE, n);
    if (gm) { memcpy(GlobalLock(gm), s, n); GlobalUnlock(gm); SetClipboardData(CF_UNICODETEXT, gm); }
    CloseClipboard();
}

/* ---------- 源下拉右键菜单：子类化 combo 及其内部列表，在源头拦截右键 ----------
   CBS_DROPDOWNLIST 展开后真正接收右键的是 combo 内部的 list 窗口，
   同时子类化 combo 与 hwndList，两条路径都记录日志并弹菜单。 */
static WNDPROC orig_src_proc = NULL;
static WNDPROC orig_src_list_proc = NULL;
static HWND hSrcList = NULL;

static void src_show_menu(HWND owner, int x, int y, int idx) {
    int cmd;
    dbglog("[menu] show owner=%p x=%d y=%d idx=%d n=%d", owner, x, y, idx, nhistory);
    if (idx < 0 && nhistory) idx = 0;
    if (idx < 0 || idx >= nhistory) { dbglog("[menu] ABORT: invalid idx"); return; }
    SendMessageW(hSrc, CB_SETCURSEL, idx, 0);   /* 高亮目标项，不触发加载 */
    HMENU m = CreatePopupMenu();
    AppendMenuW(m, MF_STRING, ID_SRC_EDIT, L"编辑源名称");
    AppendMenuW(m, MF_STRING, ID_SRC_DEL, L"删除该源");
    menu_open = 1;
    cmd = (int)TrackPopupMenu(m, TPM_RIGHTBUTTON | TPM_RETURNCMD, x, y, 0, owner, NULL);
    menu_open = 0;
    DestroyMenu(m);
    dbglog("[menu] result=%d", cmd);
    if (cmd == ID_SRC_EDIT || cmd == ID_SRC_DEL)
        SendMessageW(hMain, WM_COMMAND, MAKEWPARAM(cmd, 0), 0);
}

static void src_handle_rclick(HWND h, UINT msg, LPARAM lp, int from_list) {
    POINT pt;
    int idx = -1;
    dbglog("[rclick] HIT h=%p msg=%u from_list=%d", h, msg, from_list);
    if (msg == WM_CONTEXTMENU) {
        pt.x = (short)LOWORD(lp); pt.y = (short)HIWORD(lp);
        if (pt.x == -1 && pt.y == -1) { RECT r; GetWindowRect(h, &r); pt.x = r.left + 12; pt.y = r.top + 10; }
    } else {
        pt.x = (short)LOWORD(lp); pt.y = (short)HIWORD(lp);
        ClientToScreen(h, &pt);
    }
    if (from_list && hSrcList) {
        POINT cp = pt; ScreenToClient(hSrcList, &cp);
        LRESULT r = SendMessageW(hSrcList, LB_ITEMFROMPOINT, 0, MAKELPARAM(cp.x, cp.y));
        dbglog("[rclick] LB_ITEMFROMPOINT r=%08lx", r);
        if (HIWORD(r) == 0) idx = (int)LOWORD(r);
    }
    if (idx < 0) idx = (int)SendMessageW(hSrc, CB_GETCURSEL, 0, 0);
    dbglog("[rclick] pos=%d,%d idx=%d", pt.x, pt.y, idx);
    src_show_menu(hMain, pt.x, pt.y, idx);
}

static LRESULT CALLBACK src_subproc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_RBUTTONDOWN || msg == WM_RBUTTONUP || msg == WM_CONTEXTMENU)
        dbglog("[combo] msg=%u wp=%p lp=%08lx", msg, (void*)wp, (unsigned long)lp);
    if (msg == WM_RBUTTONUP || msg == WM_CONTEXTMENU) {
        src_handle_rclick(h, msg, lp, 0);
        return 0;   /* 吞掉，不让 combo 把右键当普通点击处理 */
    }
    return CallWindowProcW(orig_src_proc, h, msg, wp, lp);
}
static LRESULT CALLBACK src_list_subproc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_RBUTTONDOWN || msg == WM_RBUTTONUP || msg == WM_CONTEXTMENU)
        dbglog("[list] msg=%u wp=%p lp=%08lx", msg, (void*)wp, (unsigned long)lp);
    if (msg == WM_RBUTTONUP || msg == WM_CONTEXTMENU) {
        src_handle_rclick(h, msg, lp, 1);
        return 0;
    }
    return CallWindowProcW(orig_src_list_proc, h, msg, wp, lp);
}

/* 频道列表子类化：单击「当前已播放/已暂停」的频道时 toggle，
   该情况下项已是选中态，不会发 LBN_SELCHANGE，只能在鼠标抬起时拦截。 */
static LRESULT CALLBACK chan_subproc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_LBUTTONUP) {
        int x = (short)LOWORD(lp), y = (short)HIWORD(lp);
        LRESULT r = SendMessageW(h, LB_ITEMFROMPOINT, 0, MAKELPARAM(x, y));
        if (HIWORD(r) == 0) {
            int item = (int)LOWORD(r);
            if (item >= 0 && item < nvisible && visible[item] == play_idx &&
                mpv_proc && (play_state == 2 || play_state == 3) &&
                GetTickCount() - last_toggle_tick > 400) {
                SendMessageW(h, LB_SETCURSEL, item, 0);
                toggle_play_pause();
            }
        }
    }
    return CallWindowProcW(orig_chan_proc, h, msg, wp, lp);
}

/* ---------- 窗口过程 ---------- */
static LRESULT CALLBACK WndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: {
        /* 先挂上主窗口句柄：WM_CREATE 及其后的 WM_SIZE 都发生在 CreateWindowExW 返回前，
           此时 hMain 若仍为 NULL，relayout 里 GetClientRect 失败会拿到栈垃圾，
           把源下拉宽度算成负数压成 0，启动后源栏永远看不见 */
        hMain = h;
        /* 源下拉只显示名称：CBS_DROPDOWNLIST 不可编辑，选中即加载 */
        hSrc = CreateWindowExW(0, L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST,
            4, 4, 100, 200, h, (HMENU)ID_SRC, NULL, NULL);
        orig_src_proc = (WNDPROC)SetWindowLongPtrW(hSrc, GWLP_WNDPROC, (LONG_PTR)src_subproc);
        {
            COMBOBOXINFO cbi; memset(&cbi, 0, sizeof(cbi)); cbi.cbSize = sizeof(cbi);
            BOOL ok = GetComboBoxInfo(hSrc, &cbi);
            dbglog("[init] combo=%p subclass_combo=%p getinfo=%d hwndList=%p hwndItem=%p",
                   (void*)hSrc, (void*)orig_src_proc, ok, (void*)cbi.hwndList, (void*)cbi.hwndItem);
            if (ok && cbi.hwndList) {
                hSrcList = cbi.hwndList;
                orig_src_list_proc = (WNDPROC)SetWindowLongPtrW(hSrcList, GWLP_WNDPROC, (LONG_PTR)src_list_subproc);
                dbglog("[init] subclass_list=%p", (void*)orig_src_list_proc);
            }
        }
        hCatBtn = CreateWindowExW(0, L"BUTTON", L"类别", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
            0, 0, 44, 24, h, (HMENU)ID_CAT, NULL, NULL);
        hConBtn = CreateWindowExW(0, L"BUTTON", L"日志", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
            0, 0, 44, 24, h, (HMENU)ID_CON, NULL, NULL);
        hStatus = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_VISIBLE,
            0, 0, 100, 18, h, (HMENU)ID_STATUS, NULL, NULL);
        /* 节目单上方的过滤栏：实时过滤当前显示的频道列表 */
        hSearch = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
            0, 0, 100, 22, h, (HMENU)ID_SEARCH, NULL, NULL);
        /* owner-draw 固定行高，无 LBS_SORT，保证 visible[] 映射不出错 */
        hCatList = CreateWindowExW(0, L"LISTBOX", L"",
            WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_NOTIFY | LBS_OWNERDRAWFIXED | LBS_HASSTRINGS,
            0, 0, 100, 100, h, (HMENU)ID_CATLIST, NULL, NULL);
        hChanList = CreateWindowExW(0, L"LISTBOX", L"",
            WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_NOTIFY | LBS_OWNERDRAWFIXED | LBS_HASSTRINGS,
            0, 0, 100, 100, h, (HMENU)ID_CHANLIST, NULL, NULL);
        orig_chan_proc = (WNDPROC)SetWindowLongPtrW(hChanList, GWLP_WNDPROC, (LONG_PTR)chan_subproc);
        hMpvLbl = CreateWindowExW(0, L"STATIC", L"mpv:", WS_CHILD, 4, 0, 32, 18, h, NULL, NULL, NULL);
        hMpv = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_BORDER | ES_AUTOHSCROLL,
            0, 0, 100, 20, h, (HMENU)ID_MPV, NULL, NULL);
        hUaLbl = CreateWindowExW(0, L"STATIC", L"UA:", WS_CHILD, 4, 0, 28, 18, h, NULL, NULL, NULL);
        hUa = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_BORDER | ES_AUTOHSCROLL,
            0, 0, 100, 18, h, (HMENU)ID_UA, NULL, NULL);
        hRefLbl = CreateWindowExW(0, L"STATIC", L"Referer:", WS_CHILD, 4, 0, 56, 18, h, NULL, NULL, NULL);
        hRef = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_BORDER | ES_AUTOHSCROLL,
            0, 0, 100, 18, h, (HMENU)ID_REF, NULL, NULL);
        hSidLbl = CreateWindowExW(0, L"STATIC", L"字幕轨:", WS_CHILD, 4, 0, 64, 18, h, NULL, NULL, NULL);
        hSid = CreateWindowExW(0, L"EDIT", L"1", WS_CHILD | WS_BORDER | ES_AUTOHSCROLL,
            0, 0, 50, 18, h, (HMENU)ID_SID, NULL, NULL);
        hSub = CreateWindowExW(0, L"BUTTON", L"显示字幕", WS_CHILD | BS_AUTOCHECKBOX,
            0, 0, 90, 18, h, (HMENU)ID_SUB, NULL, NULL);
        hLog = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_BORDER | ES_MULTILINE | ES_READONLY |
            ES_WANTRETURN | WS_VSCROLL, 0, 0, 100, 100, h, (HMENU)ID_LOG, NULL, NULL);
        { wchar_t ua[1024]; MultiByteToWideChar(CP_UTF8, 0, UA_STR, -1, ua, 1024); set_text(hUa, ua); }
        { HWND cs[] = {hSrc, hCatBtn, hConBtn, hStatus, hSearch, hCatList, hChanList,
                       hMpvLbl, hMpv, hUaLbl, hUa, hRefLbl, hRef, hSidLbl, hSid, hSub, hLog};
          for (unsigned i = 0; i < sizeof(cs) / sizeof(cs[0]); i++)
              SendMessageW(cs[i], WM_SETFONT, (WPARAM)g_font, TRUE); }
        /* 两个 LED 屏用等宽点阵字体，中文自动回退到雅黑 */
        SendMessageW(hCatList, WM_SETFONT, (WPARAM)g_font_led, TRUE);
        SendMessageW(hChanList, WM_SETFONT, (WPARAM)g_font_led, TRUE);
        SendMessageW(hLog, EM_SETLIMITTEXT, 1 << 20, 0);   /* 日志面板容量提到 1MB，配合 append_log 裁剪 */
        SendMessageW(hSub, BM_SETCHECK, BST_CHECKED, 0);
        SendMessageW(hSearch, EM_SETCUEBANNER, TRUE, (LPARAM)L"过滤当前频道列表…");
        SendMessageW(hSearch, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(6, 4));
        hist_load();
        fav_load();   /* 收藏在 parse_m3u 时按 URL 匹配，必须先于任何源加载 */
        if (!nhistory) {
            char path[MAX_PATH]; path_join(path, "m3u_player.cfg");
            FILE *f = fopen(path, "r");
            if (f) {
                char line[2048];
                if (fgets(line, sizeof(line), f)) {
                    line[strcspn(line, "\r\n")] = 0;
                    if (line[0]) hist_add(NULL, u8(line));
                }
                fclose(f);
            }
        }
        /* Ctrl+V 热键不再全局常驻：dock_tick 按需动态注册/注销，避免拦截其它应用的粘贴 */
        SetTimer(h, TIMER_ID, 60, NULL);
        /* 启动无节目单：隐藏全部子控件，父窗口只留中英文说明；
           有历史/恢复标记时先摆放源栏，否则下拉与状态条停在创建时的小坐标上看不见 */
        dbglog("[wmcreate] sbn=%d hc=%d nh=%d last=%d", src_bar_needed, has_content, nhistory, last_src[0] ? 1 : 0);
        relayout();
        update_controls_visible();
    }
    return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps);
        RECT rc; GetClientRect(h, &rc);
        FillRect(dc, &rc, g_brBg);
        /* header 品牌带：拉丝银白铝板 */
        RECT hd = {0, 0, rc.right, HEADER_H};
        metal_fill(dc, hd,
            GetRValue(C_METAL_TOP), GetGValue(C_METAL_TOP), GetBValue(C_METAL_TOP),
            GetRValue(C_METAL_BOT), GetGValue(C_METAL_BOT), GetBValue(C_METAL_BOT), 1);
        /* 与内容区分隔的双线 */
        RECT hs1 = {0, HEADER_H, rc.right, HEADER_H + 1};
        HBRUSH hsb = CreateSolidBrush(C_METAL_DK); FillRect(dc, &hs1, hsb); DeleteObject(hsb);
        RECT hs2 = {0, HEADER_H + 1, rc.right, HEADER_H + 2};
        HBRUSH hsb2 = CreateSolidBrush(C_WHITE); FillRect(dc, &hs2, hsb2); DeleteObject(hsb2);
        if (g_bmLogo) {
            HDC md = CreateCompatibleDC(dc);
            HGDIOBJ ob = SelectObject(md, g_bmLogo);
            BitBlt(dc, 8, 4, 24, 24, md, 0, 0, SRCCOPY);
            SelectObject(md, ob); DeleteDC(md);
        }
        HFONT of = (HFONT)SelectObject(dc, g_font_bold);
        SetBkMode(dc, TRANSPARENT);
        /* 石墨刻字：下移 1px 白色高光 */
        RECT ts = {38, 1, rc.right - 32, HEADER_H + 1};
        SetTextColor(dc, C_WHITE);
        DrawTextW(dc, L"m3u 播放器", -1, &ts, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        SetTextColor(dc, C_TEXT);
        RECT tr = {38, 0, rc.right - 32, HEADER_H};
        DrawTextW(dc, L"m3u 播放器", -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        SelectObject(dc, of);
        if (has_content) {
            /* 圆角输入凹槽：银色外框 + 白色内芯（搜索框自身也做了圆角裁剪） */
            { RECT well = {28, SEARCH_Y - 2, rc.right - 6, SEARCH_Y + 24};
              round_box(dc, well, 10, C_METAL_SH, C_WHITE);
              HPEN wp = CreatePen(PS_SOLID, 1, C_METAL_DK);
              HGDIOBJ wpo = SelectObject(dc, wp);
              MoveToEx(dc, well.left + 9, well.top + 1, NULL); LineTo(dc, well.right - 9, well.top + 1);
              SelectObject(dc, wpo); DeleteObject(wp); }
            /* LED 显示屏的金属圆角外框：画在列表外 3px，屏内由列表自绘覆盖 */
            { RECT c2; child_client_rect(hChanList, h, &c2);
              RECT b2 = {c2.left - 3, c2.top - 3, c2.right + 3, c2.bottom + 3};
              if (show_cat) {
                  RECT c1; child_client_rect(hCatList, h, &c1);
                  RECT b1 = {c1.left - 3, c1.top - 3, c1.right + 3, c1.bottom + 3};
                  led_bezel(dc, b1);
              }
              led_bezel(dc, b2); }
            /* 过滤栏左侧放大镜：画在 EDIT 外的父窗口上，不会被子控件覆盖 */
            { int cx = 17, cy = SEARCH_Y + 11;
              HPEN sp = CreatePen(PS_SOLID, 2, C_METAL_DK);
              HGDIOBJ spo = SelectObject(dc, sp);
              HGDIOBJ sbo = SelectObject(dc, GetStockObject(NULL_BRUSH));
              Ellipse(dc, cx - 5, cy - 5, cx + 5, cy + 5);
              MoveToEx(dc, cx + 4, cy + 4, NULL); LineTo(dc, cx + 8, cy + 8);
              SelectObject(dc, sbo); SelectObject(dc, spo); DeleteObject(sp); }
            /* 搜索栏一键清除 ×：有过滤词时显示在凹槽右端，hover 加亮 */
            if (filter[0]) {
                int cx2 = rc.right - 19, cy2 = SEARCH_Y + 11, d2 = 4;
                HPEN xp = CreatePen(PS_SOLID, 2, hover_clear ? C_TEXT : C_MUTED);
                HGDIOBJ xpo = SelectObject(dc, xp);
                MoveToEx(dc, cx2 - d2, cy2 - d2, NULL); LineTo(dc, cx2 + d2, cy2 + d2);
                MoveToEx(dc, cx2 + d2, cy2 - d2, NULL); LineTo(dc, cx2 - d2, cy2 + d2);
                SelectObject(dc, xpo); DeleteObject(xp);
            }
        } else {
            /* 空状态：隐藏全部子控件，父窗口仅自绘中英文说明，垂直居中于内容区 */
            HFONT hf = (HFONT)SelectObject(dc, g_font_bold);
            SetBkMode(dc, TRANSPARENT);
            RECT calc = {16, 0, rc.right - 16, 0};
            DrawTextW(dc, HINT_TEXT, -1, &calc, DT_CALCRECT | DT_CENTER | DT_WORDBREAK | DT_NOPREFIX);
            int th = calc.bottom - calc.top;
            int y = HEADER_H + (rc.bottom - HEADER_H - th) / 2;
            if (y < HEADER_H + 16) y = HEADER_H + 16;
            RECT ht = {16, y, rc.right - 16, rc.bottom};
            SetTextColor(dc, C_TEXT);
            DrawTextW(dc, HINT_TEXT, -1, &ht, DT_CENTER | DT_WORDBREAK | DT_NOPREFIX);
            /* 操作反馈（加载失败 / mpv 下载进度）附一行淡色小字，不算控件；
               源栏可见时 hStatus 已作为控件显示文本，不再重复自绘 */
            wchar_t st[512]; get_text(hStatus, st, 512);
            if (!src_bar_needed && st[0]) {
                HFONT sf = (HFONT)SelectObject(dc, g_font);
                RECT sr = {16, y + th + 14, rc.right - 34, rc.bottom};
                SetTextColor(dc, C_MUTED);
                DrawTextW(dc, st, -1, &sr, DT_CENTER | DT_WORDBREAK | DT_NOPREFIX);
                SelectObject(dc, sf);
            }
            SelectObject(dc, hf);
        }
        /* 加载中：状态行右端的旋转圆弧 spinner（后台下载 UI 不冻结，动画由 dock_tick 驱动） */
        if (loading) {
            int cx = rc.right - 20, cy = STATUS_Y + 9, rr = 7;
            double a0 = spin_phase * 0.7;
            HPEN lpn = CreatePen(PS_SOLID, 2, C_TEXT);
            HGDIOBJ opn = SelectObject(dc, lpn);
            Arc(dc, cx - rr, cy - rr, cx + rr, cy + rr,
                (int)(cx + rr * cos(a0)), (int)(cy - rr * sin(a0)),
                (int)(cx + rr * cos(a0 + 4.4)), (int)(cy - rr * sin(a0 + 4.4)));
            SelectObject(dc, opn); DeleteObject(lpn);
        }
        /* 关闭按钮：与顶部按钮同款 3D 圆球胶囊 */
        RECT cb = {rc.right - 26, 6, rc.right - 8, HEADER_H - 6};
        if (hover_close) pill3d(dc, cb, 8,
            GetRValue(C_ACCENT_L), GetGValue(C_ACCENT_L), GetBValue(C_ACCENT_L),
            GetRValue(C_ACCENT_D), GetGValue(C_ACCENT_D), GetBValue(C_ACCENT_D), 26, 12);
        else pill3d(dc, cb, 8, 255, 255, 255,
            GetRValue(C_METAL_BOT), GetGValue(C_METAL_BOT), GetBValue(C_METAL_BOT), 8, 18);
        HPEN xp = CreatePen(PS_SOLID, 2, hover_close ? C_WHITE : C_TEXT);
        HGDIOBJ xpo = SelectObject(dc, xp);
        MoveToEx(dc, cb.left + 6, cb.top + 6, NULL); LineTo(dc, cb.right - 6, cb.bottom - 6);
        MoveToEx(dc, cb.right - 6, cb.top + 6, NULL); LineTo(dc, cb.left + 6, cb.bottom - 6);
        SelectObject(dc, xpo); DeleteObject(xp);
        /* 右侧强调竖条：隐藏时只露这一点，作为停靠提示（钢蓝金属渐变） */
        RECT edge = {rc.right - 3, 0, rc.right, rc.bottom};
        grad_fill(dc, edge,
            GetRValue(C_ACCENT_L), GetGValue(C_ACCENT_L), GetBValue(C_ACCENT_L),
            GetRValue(C_ACCENT_D), GetGValue(C_ACCENT_D), GetBValue(C_ACCENT_D));
        EndPaint(h, &ps);
        return 0;
    }
    case WM_MEASUREITEM:
        ((MEASUREITEMSTRUCT *)lp)->itemHeight = ROW_H;
        return TRUE;
    case WM_DRAWITEM: {
        DRAWITEMSTRUCT *d = (DRAWITEMSTRUCT *)lp;
        if (d->CtlType == ODT_LISTBOX) draw_list_item(d, d->CtlID == ID_CATLIST);
        else if (d->CtlType == ODT_BUTTON) draw_button(d);
        return TRUE;
    }
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORLISTBOX:
    case WM_CTLCOLORBTN: {
        HDC dc = (HDC)wp;
        HWND ctl = (HWND)lp;
        SetBkMode(dc, TRANSPARENT);
        if (msg == WM_CTLCOLORLISTBOX) {
            SetBkColor(dc, C_LED_BG);
            SetTextColor(dc, C_LED_GREEN);
            return (LRESULT)g_brLedSolid;
        }
        if (msg == WM_CTLCOLOREDIT) {
            if (ctl == hLog) {   /* 播放日志：同一套 LED 终端配色 */
                SetBkColor(dc, C_LED_BG);
                SetTextColor(dc, C_LED_GREEN);
                return (LRESULT)g_brLedSolid;
            }
            SetBkColor(dc, C_WHITE);
            SetTextColor(dc, C_TEXT);
            return (LRESULT)g_brWhite;
        }
        SetTextColor(dc, ctl == hStatus ? C_MUTED : C_TEXT);
        return (LRESULT)g_brBg;
    }
    case WM_APP_STATUS:
        set_text(hStatus, (wchar_t *)lp); free((void *)lp); return 0;
    case WM_APP_LOG:
        append_log((wchar_t *)lp); return 0;
    case WM_APP_PLAYSTART:
        if ((unsigned)lp == play_seq && play_state == 1 && play_idx >= 0 && play_idx < nch) {
            set_channel_failed(play_idx, 0);   /* mpv 已开始播放 → 频道名恢复正常色 */
            play_began_tick = GetTickCount();  /* 记录真正出画时刻，供断流重连判定 */
            set_play_icon(play_idx, 2);
        }
        return 0;
    case WM_APP_PLAYEND:
        if ((unsigned)lp != play_seq) return 0;   /* 旧 mpv 的退出消息，不影响当前频道 */
        ipc_close();               /* mpv 已退出，关闭 IPC 客户端句柄 */
        {
            int idx = play_idx;                /* 图标状态清空前先记住本次播放的频道 */
            int code = (int)wp;
            /* 直播流中断重连：退出码0 + 确实出画过 + 播放够久才断 + 直播流 + 未超次数。
               加「最短播放时长」门槛：分段流每次只播几秒就 EOF 属正常结束，重连只会造成频繁开关，
               故只有播满 RECONNECT_MIN_PLAY_MS 才判定为中途断流、值得重连。
               注意必须排除「主动切台」——切台会递增 play_seq，旧消息在上面已被丢弃。 */
            if (code == 0 && idx >= 0 && idx < nch && play_began_tick &&
                (GetTickCount() - play_began_tick) >= RECONNECT_MIN_PLAY_MS &&
                reconnect_count < MAX_RECONNECT && is_live_stream(chs[idx].url)) {
                reconnect_idx = idx;
                reconnect_count++;
                set_channel_failed(idx, 0);
                set_play_icon(idx, 1);   /* 保持该频道，转回 spinner 表示重连中 */
                {
                    wchar_t st[160];
                    swprintf(st, L"直播中断，正在重连（%d/%d）…", reconnect_count, MAX_RECONNECT);
                    set_text(hStatus, st);
                }
                SetTimer(h, RECONNECT_TIMER_ID, 1500, NULL);   /* 1.5 秒后重连，避免密集重试 */
                return 0;
            }
            if (idx >= 0 && idx < nch) {
                if (code != 0) set_channel_failed(idx, 1);   /* 非零退出码 → 频道名变灰 */
                else set_channel_failed(idx, 0);              /* 正常结束 → 保持/恢复正常色 */
            }
            set_play_icon(-1, 0);   /* 还原频道图标 */
            reconnect_count = 0;    /* 结束/失败：重连序列终止 */
            reconnect_idx = -1;
            if (code == 0) {
                set_text(hStatus, L"播放结束");
                return 0;
            }
        }
        /* 播放失败弹窗：退出码 + 最近捕获的错误行，免去手动翻日志 */
        {
        wchar_t box[1600];
        int n = swprintf(box, L"播放失败（mpv 退出码 %lu）", (unsigned long)wp);
        if (nerr == 0)
            n += swprintf(box + n, L"\n\n未捕获到明确的错误行，点「日志」查看完整输出");
        else
            for (int i = 0; i < nerr && n < 1400; i++)
                n += swprintf(box + n, L"\n%ls", err_lines[i]);
        nerr = 0;
        wchar_t st[128]; swprintf(st, L"播放失败（退出码 %lu）", (unsigned long)wp);
        set_text(hStatus, st);
        /* owner 置空成非模态：主窗口保持可用，点新频道即自动关掉本弹窗 */
        MessageBoxW(NULL, box, L"播放失败", MB_OK | MB_ICONWARNING | MB_TOPMOST);
        return 0;
    }
    case WM_APP_LOADRESULT: {
        /* 后台加载完成：错误走历史移除 + 状态提示；成功才解析并恢复界面。
           无论成败，加载结束都必须把源栏摆到可见位置：失败后用户要能直接换源重试 */
        LoadResult *r = (LoadResult *)lp;
        loading = 0;
        if (!src_bar_needed) src_bar_needed = 1;
        relayout();
        InvalidateRect(hMain, NULL, FALSE);   /* 撤掉 spinner */
        wchar_t *src = r->src;
        if (!r->ok) {
            wchar_t reason[400];
            switch (r->err) {
            case 0: swprintf(reason, L"加载失败：网络请求失败（可能无法连接或响应超时）"); break;
            case 1: swprintf(reason, L"加载失败：读取失败"); break;
            case 2: swprintf(reason, L"加载失败：文件不存在或地址无效"); break;
            case 4: swprintf(reason, L"加载失败：下载超时，地址无响应"); break;
            default: swprintf(reason, r->html ? L"加载失败：地址返回的是网页，不是 m3u 播放列表"
                                              : L"加载失败：不是有效的 m3u 内容（需 #EXTM3U 头或频道地址列表）"); break;
            }
            confirm_remove_source(src, reason);
        } else {
            const wchar_t *base = r->is_url ? (const wchar_t *)r->src : (const wchar_t *)r->base;
            wcsncpy(base_url, base, 1023); base_url[1023] = 0;
            parse_m3u(r->data, base);
            has_content = (nch > 0);
            if (nch > 0) {
                hist_add(NULL, src);
                last_save(src);   /* 记住本次成功加载的源，下次启动优先恢复它 */
                wcsncpy(loaded_src, src, 2047); loaded_src[2047] = 0;
                wchar_t nm[128], st[320]; hist_name_of(src, nm, 128);
                swprintf(st, L"%ls：共 %d 个频道 / %d 个类别", nm, nch, ngroup);
                set_text(hStatus, st);
            } else { confirm_remove_source(src, L"解析失败：无频道（m3u 里没有可用频道）"); }
            /* URL 加载成功后按同源推导 Referer（原逻辑在 worker，移回主线程操作控件） */
            if (r->is_url) {
                const wchar_t *p = wcsstr(src, L"://");
                if (p) {
                    const wchar_t *sl = wcschr(p + 3, L'/');
                    wchar_t ref[1024];
                    if (sl) { int n = (int)(sl - src + 1); if (n > 1023) n = 1023; wcsncpy(ref, src, n); ref[n] = 0; }
                    else swprintf(ref, L"%ls/", src);
                    set_text(hRef, ref);
                }
            }
            relayout();
            clear_src_sel();
        }
        free(r->data); free(r->base); free(r->src); free(r);
        return 0;
    }
    case WM_HOTKEY:
        paste_clipboard(); return 0;
    case WM_TIMER:
        if (wp == TIMER_ID) dock_tick();
        else if (wp == RECONNECT_TIMER_ID) {
            KillTimer(h, RECONNECT_TIMER_ID);
            int ri = reconnect_idx;
            if (ri >= 0 && ri < nch) spawn_mpv(ri);   /* 直接重启 mpv，不经 play_channel 的 toggle 分支 */
            else { reconnect_count = 0; reconnect_idx = -1; }
        }
        return 0;
    case WM_LBUTTONDOWN: {
        int x = (short)LOWORD(lp), y = (short)HIWORD(lp);
        RECT cr; GetClientRect(h, &cr);
        if (x >= cr.right - 28 && x <= cr.right - 6 && y >= 4 && y <= HEADER_H - 4)
            PostMessageW(h, WM_CLOSE, 0, 0);
        /* 搜索栏一键清除 ×：清空过滤词并刷新列表（EN_CHANGE 自动触发 fill_lists） */
        else if (has_content && filter[0] &&
                 x >= cr.right - 26 && x <= cr.right - 12 &&
                 y >= SEARCH_Y + 3 && y <= SEARCH_Y + 21) {
            set_text(hSearch, L"");
            InvalidateRect(hMain, NULL, FALSE);
        }
        return 0;
    }
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case ID_SEARCH:
            if (HIWORD(wp) == EN_CHANGE) {
                get_text(hSearch, filter, 256);
                trim(filter);
                fill_lists();
                /* 过滤词空↔非空切换时 × 显隐，重绘清除按钮条带 */
                { RECT sr2; GetClientRect(hMain, &sr2);
                  RECT strip = {sr2.right - 28, SEARCH_Y, sr2.right - 10, SEARCH_Y + 24};
                  InvalidateRect(hMain, &strip, FALSE); }
                hover_clear = 0;
            }
            break;
        case ID_SRC:
            if (HIWORD(wp) == CBN_SELCHANGE) {
                int i = (int)SendMessageW(hSrc, CB_GETCURSEL, 0, 0);
                if (i >= 0 && i < nhistory) {
                    if (has_content && loaded_src[0] && wcscmp(history[i], loaded_src) == 0)
                        set_text(hStatus, L"该源已加载，未重复加载");
                    else load_source(history[i]);
                }
            }
            break;
        case ID_SRC_EDIT: {
            int i = (int)SendMessageW(hSrc, CB_GETCURSEL, 0, 0);
            dbglog("[command] SRC_EDIT i=%d n=%d", i, nhistory);
            if (i >= 0 && i < nhistory) {
                wchar_t nm[128], src[2048];
                wcsncpy(src, history[i], 2047); src[2047] = 0;
                if (show_name_dialog_ex(nm, 128, hist_names[i], src, L"编辑播放源", src, 2048)) {
                    hist_edit_at(i, nm, src);
                    wchar_t st[256]; swprintf(st, L"已更新源：%ls", nm); set_text(hStatus, st);
                }
            }
            break;
        }
        case ID_SRC_DEL: {
            int i = (int)SendMessageW(hSrc, CB_GETCURSEL, 0, 0);
            dbglog("[command] SRC_DEL i=%d n=%d", i, nhistory);
            if (i >= 0 && i < nhistory) {
                wchar_t box[512], deleted[2048];
                wcsncpy(deleted, history[i], 2047); deleted[2047] = 0;
                int was_loaded = (has_content && wcscmp(deleted, loaded_src) == 0);
                swprintf(box, L"确定删除源「%ls」吗？\n\n%ls", hist_names[i], history[i]);
                if (hotkey_on) { UnregisterHotKey(hMain, 1); hotkey_on = 0; }
                int ans = MessageBoxW(h, box, L"删除源", MB_YESNO | MB_ICONQUESTION | MB_TOPMOST);
                if (ans == IDYES) {
                    int keep = hist_remove_at(i);
                    wchar_t st[256]; swprintf(st, L"已删除源（剩余 %d 个）", nhistory); set_text(hStatus, st);
                    /* 删除的是当前已加载源：立即加载顶上来的那个，避免停留在空/旧内容 */
                    if (was_loaded && keep >= 0 && keep < nhistory) load_source(history[keep]);
                }
            }
            break;
        }
        case ID_CAT:
            show_cat = !show_cat;
            set_text(hCatBtn, show_cat ? L"类别" : L"全频");
            relayout(); break;
        case ID_CON:
            console_on = !console_on;
            set_text(hConBtn, console_on ? L"收起" : L"日志");
            ShowWindow(hMpvLbl, console_on); ShowWindow(hMpv, console_on);
            ShowWindow(hUaLbl, console_on); ShowWindow(hUa, console_on);
            ShowWindow(hRefLbl, console_on); ShowWindow(hRef, console_on);
            ShowWindow(hSidLbl, console_on); ShowWindow(hSid, console_on);
            ShowWindow(hSub, console_on); ShowWindow(hLog, console_on);
            relayout(); break;
        case ID_FAV: {
            int idx = (int)SendMessageW(hChanList, LB_GETCURSEL, 0, 0);
            if (idx >= 0 && idx < nvisible) {
                int ci = visible[idx];
                if (ci >= 0 && ci < nch) {
                    int now = fav_toggle(chs[ci].url);
                    chs[ci].fav = now;
                    wchar_t st[256];
                    swprintf(st, now ? L"已收藏：%ls" : L"已取消收藏：%ls", chs[ci].name);
                    set_text(hStatus, st);
                    fill_lists();   /* 收藏分类下取消收藏会移除该项，需重建 visible[] 映射 */
                }
            }
            break;
        }
        case ID_COPY: {
            int idx = (int)SendMessageW(hChanList, LB_GETCURSEL, 0, 0);
            if (idx >= 0 && idx < nvisible) copy_text_to_clipboard(h, chs[visible[idx]].url), set_text(hStatus, L"已复制播放地址");
            break;
        }
        case ID_COPYNAME: {
            int idx = (int)SendMessageW(hChanList, LB_GETCURSEL, 0, 0);
            if (idx >= 0 && idx < nvisible) copy_text_to_clipboard(h, chs[visible[idx]].name), set_text(hStatus, L"已复制频道名称");
            break;
        }
        case ID_CATLIST:
            if (HIWORD(wp) == LBN_SELCHANGE) {
                int row = (int)SendMessageW(hCatList, LB_GETCURSEL, 0, 0);
                group_sel = (row <= 0) ? GRP_FAV : (row - 1);   /* 第 0 行固定为收藏 */
                set_play_icon(-1, 0);   /* 切分类后频道索引失效 */
                fill_lists();
            }
            break;
        case ID_CHANLIST:
            if (HIWORD(wp) == LBN_DBLCLK || HIWORD(wp) == LBN_SELCHANGE) {
                int idx = (int)SendMessageW(hChanList, LB_GETCURSEL, 0, 0);
                if (idx >= 0 && idx < nvisible) play_channel(visible[idx]);
            }
            break;
        }
        return 0;
    case WM_CONTEXTMENU: {
        COMBOBOXINFO cbi; memset(&cbi, 0, sizeof(cbi)); cbi.cbSize = sizeof(cbi);
        GetComboBoxInfo(hSrc, &cbi);
        dbglog("[wnd] WM_CONTEXTMENU wp=%p combo=%p list=%p item=%p",
               (void*)wp, (void*)hSrc, (void*)cbi.hwndList, (void*)cbi.hwndItem);
        /* 右键下拉列表时，wParam 可能是 combo 内部 listbox/edit 的句柄，不一定就是 hSrc */
        int from_src = ((HWND)wp == hSrc) ||
                       (cbi.hwndList && (HWND)wp == cbi.hwndList) ||
                       (cbi.hwndItem && (HWND)wp == cbi.hwndItem);
        if (from_src) {
            POINT pt; pt.x = (short)LOWORD(lp); pt.y = (short)HIWORD(lp);
            if (pt.x == -1 && pt.y == -1) { RECT r; GetWindowRect(hSrc, &r); pt.x = r.left + 12; pt.y = r.top + 10; }
            int idx = -1;
            /* 先按鼠标位置在下拉列表里精确命中；回退到当前选中项；再回退到第 0 项 */
            if (cbi.hwndList) {
                POINT cp = pt; ScreenToClient(cbi.hwndList, &cp);
                LRESULT r = SendMessageW(cbi.hwndList, LB_ITEMFROMPOINT, 0, MAKELPARAM(cp.x, cp.y));
                if (HIWORD(r) == 0 && (int)LOWORD(r) >= 0 && (int)LOWORD(r) < nhistory)
                    idx = (int)LOWORD(r);
            }
            if (idx < 0) idx = (int)SendMessageW(hSrc, CB_GETCURSEL, 0, 0);
            if (idx < 0 && nhistory) idx = 0;
            if (idx >= 0 && idx < nhistory) {
                SendMessageW(hSrc, CB_SETCURSEL, idx, 0);   /* 高亮点中的项，不触发加载 */
                HMENU m = CreatePopupMenu();
                AppendMenuW(m, MF_STRING, ID_SRC_EDIT, L"编辑源名称");
                AppendMenuW(m, MF_STRING, ID_SRC_DEL, L"删除该源");
                menu_open = 1;
                TrackPopupMenu(m, TPM_RIGHTBUTTON, pt.x, pt.y, 0, h, NULL);
                menu_open = 0;
                DestroyMenu(m);
            }
            return 0;
        }
        if ((HWND)wp == hChanList) {
            POINT pt; pt.x = (short)LOWORD(lp); pt.y = (short)HIWORD(lp);
            if (pt.x == -1 && pt.y == -1) { RECT r; GetWindowRect(hChanList, &r); pt.x = r.left + 20; pt.y = r.top + 20; }
            POINT cp = pt; ScreenToClient(hChanList, &cp);
            int idx = (int)SendMessageW(hChanList, LB_ITEMFROMPOINT, 0, MAKELPARAM(cp.x, cp.y));
            if (idx >= 0 && idx < nvisible) {
                SendMessageW(hChanList, LB_SETCURSEL, idx, 0);
                int ci = visible[idx];
                HMENU m = CreatePopupMenu();
                AppendMenuW(m, MF_STRING, ID_FAV, ci >= 0 && ci < nch && chs[ci].fav ? L"取消收藏" : L"收藏该频道");
                AppendMenuW(m, MF_SEPARATOR, 0, NULL);
                AppendMenuW(m, MF_STRING, ID_COPY, L"复制播放地址");
                AppendMenuW(m, MF_STRING, ID_COPYNAME, L"复制频道名称");
                menu_open = 1;
                TrackPopupMenu(m, TPM_RIGHTBUTTON, pt.x, pt.y, 0, h, NULL);
                menu_open = 0;
                DestroyMenu(m);
            }
        }
        return 0;
    }
    case WM_SIZE:
        if (!setting_pos && LOWORD(lp) > 100 && LOWORD(lp) != auto_width) user_width = LOWORD(lp);
        /* 整窗圆角，配合内部胶囊/屏框形成圆润外观 */
        { RECT wr; GetWindowRect(h, &wr);
          HRGN rg = CreateRoundRectRgn(0, 0, wr.right - wr.left + 1, wr.bottom - wr.top + 1, 14, 14);
          SetWindowRgn(h, rg, TRUE); }
        relayout(); return 0;
    case WM_DESTROY:
        KillTimer(h, TIMER_ID);
        KillTimer(h, RECONNECT_TIMER_ID);
        if (hotkey_on) UnregisterHotKey(h, 1);
        if (mpv_proc) TerminateProcess(mpv_proc, 0);
        PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE prev, wchar_t *cmd, int show) {
    init_appdir();
    { char p[MAX_PATH]; path_join(p, "m3u_dbg.log"); FILE *fp = fopen(p, "w"); if (fp) fclose(fp); }
    dbglog("=== start ===");
    init_theme();
    WNDCLASSW wc; memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = WndProc; wc.hInstance = inst;
    wc.lpszClassName = L"m3u_player_win";
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = g_brBg;
    wc.hIcon = g_iconBig;
    RegisterClassW(&wc);
    int sh = GetSystemMetrics(SM_CYSCREEN);
    hMain = CreateWindowExW(WS_EX_APPWINDOW, L"m3u_player_win", L"m3u 播放器",
        WS_POPUP | WS_THICKFRAME, 0, 0, 250, sh, NULL, NULL, inst, NULL);
    SendMessageW(hMain, WM_SETICON, ICON_BIG, (LPARAM)g_iconBig);
    SendMessageW(hMain, WM_SETICON, ICON_SMALL, (LPARAM)g_iconSmall);
    ShowWindow(hMain, show);
    UpdateWindow(hMain);
    wchar_t mpv[1024];
    if (!find_mpv(mpv, 1024)) {
        set_text(hStatus, L"未检测到 mpv，正在自动下载最小环境…");
        CreateThread(NULL, 0, download_mpv_thread, NULL, 0, NULL);
    } else set_text(hMpv, mpv);
    /* 启动恢复：加载 #last= 标记的源。粘贴文本的源已缓存成 m3u_sources 下的文件，
       和 URL/本地文件走同一条后台加载链路，历史里没有也会按地址补一个名称。 */
    if (last_src[0]) {
        hist_select_by_src(last_src);
        load_source(last_src);
    }
    /* 没有恢复标记时保持空状态说明页，不再自动加载历史最近一条 */
    /* 启动即停靠隐藏：只露最右侧几像素彩色边条 */
    SetWindowPos(hMain, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    RECT wr; GetWindowRect(hMain, &wr);
    dock_x = -(wr.right - wr.left) + DOCK_EDGE;
    dock_shown = 0;
    SetWindowPos(hMain, HWND_TOPMOST, dock_x, wr.top, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE);
    dock_ready = 1;
    MSG msg;
    dbglog("[loop] entering message loop hMain=%p hSrc=%p hSrcList=%p", (void*)hMain, (void*)hSrc, (void*)hSrcList);
    while (GetMessageW(&msg, NULL, 0, 0)) {
        if (msg.message == WM_RBUTTONDOWN || msg.message == WM_RBUTTONUP || msg.message == WM_CONTEXTMENU) {
            wchar_t cname[64]; cname[0] = 0;
            GetClassNameW(msg.hwnd, cname, 64);
            char cna[128]; cna[0] = 0;
            WideCharToMultiByte(CP_ACP, 0, cname, -1, cna, sizeof(cna), NULL, NULL);
            dbglog("[loop] msg=%u hwnd=%p class=%s", msg.message, (void*)msg.hwnd, cna);
        }
        TranslateMessage(&msg); DispatchMessageW(&msg);
    }
    return 0;
}
