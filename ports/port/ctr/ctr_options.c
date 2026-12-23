/*
 * ctr_options.c  The bottom screen while the game runs: the options' buttons, drawn when something changes, and the
 * screens they open (the version chooser, the controls, the region)
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <3ds.h>

#include "naomi_host.h"
#include "naomi_input.h"
#include "ctr_front.h"
#include "ctr_render.h"
#include "ctr_audio.h"
#include "options_bg_lz.h"
#include "native_lz.h"
#include "stretch_lz.h"
#include "bars_lz.h"
#include "switch_lz.h"
#include "controls_lz.h"
#include "unlock_lz.h"
#include "dip_lz.h"
#include "hires_lz.h"
#include "lores_lz.h"
#include "netplay_lz.h"
#include "leave_lz.h"
#include "region_lz.h"
#include "test_mode.h"
#ifdef MVC2_NETPLAY
#include "net_play.h"
#endif

volatile int ctr_bottom_lost;

enum { BUTTON_W = 116, BUTTON_H = 29, DIM = 110, LEFT_X = 28, MID_X = 102, RIGHT_X = 176 };
enum { B_SCALE, B_VERSION, B_CONTROLS, B_UNLOCK, B_DIP, B_WIDE, B_NET, B_REGION, BUTTONS };

static int shown;           /* the screen is ours: drawn once, and again only when it changes */
static int pressed = -1;    /* the button under a touch held */
static int scale;           /* 0 native between the pillars, 1 native with black bars, 2 stretched */
static int wide;            /* -1: not on this model */
static int apt_hooked;
static aptHookCookie apt_cookie;

static void apt_event(APT_HookType type, void* param) {
    (void)param;
    if (type == APTHOOK_ONRESTORE || type == APTHOOK_ONWAKEUP) {
        ctr_bottom_lost = 1;
    }
}

static int arcade(void) {
    return strstr(game_title(), "Dreamcast") == NULL;
}

static int netplay(void) {
#ifdef MVC2_NETPLAY
    return net_on();
#else
    return 0;
#endif
}

/* in netplay only the picture's buttons and LEAVE: the others would stop this side's game */
static int visible(int b) {
    if (b == B_NET) {
#ifdef MVC2_NETPLAY
        return 1;
#else
        return 0;
#endif
    }
    if (netplay() && b != B_SCALE && b != B_WIDE) {
        return 0;
    }
    return b == B_WIDE ? wide >= 0 : (b != B_CONTROLS && b != B_DIP && b != B_REGION) || arcade();
}

/* the shown buttons in order, two to a row and one left over in the middle, closer with four rows; in netplay LEAVE
   in the last row, below the session's line */
static int place(int b, int* y) {
    static const int order[BUTTONS] = { B_SCALE, B_VERSION, B_CONTROLS, B_DIP, B_WIDE, B_UNLOCK, B_REGION, B_NET };
    int i, n = 0, all = 0;
    for (i = 0; i < BUTTONS; i++) {
        if (order[i] == b) {
            n = all;
        }
        all += visible(order[i]);
    }
    if (netplay() && b == B_NET) {
        *y = 190;
        return MID_X;
    }
    all -= netplay();
    *y = all > 6 ? 70 + n / 2 * 41 : 84 + n / 2 * 53;
    return n == all - 1 && n % 2 == 0 ? MID_X : n % 2 ? RIGHT_X : LEFT_X;
}

static int at_button(int x, int y) {
    int b;
    for (b = 0; b < BUTTONS; b++) {
        int py, px = place(b, &py);
        if (visible(b) && x >= px && x < px + BUTTON_W && y >= py && y < py + BUTTON_H) {
            return b;
        }
    }
    return -1;
}

static int button_at(const void* ctx, int x, int y) {
    (void)ctx;
    return at_button(x, y);
}

/* src over dst (0xRRGGBB), a tex3ds texel R G B A, the source dimmed to dim / 256 */
static u32 blend(u32 dst, u32 t, int dim) {
    int a = (int)(t & 0xFF), c, out = 0;
    for (c = 0; c < 3; c++) {
        int s = (int)(t >> (24 - 8 * c) & 0xFF) * dim / 256, d = (int)(dst >> (16 - 8 * c) & 0xFF);
        out |= (d + (s - d) * a / 255) << (16 - 8 * c);
    }
    return (u32)out;
}

static void put(u16* fb, int x, int y, u32 c) {
    fb[x * 240 + 239 - y] = (u16)((c >> 8 & 0xF800) | (c >> 5 & 0x07E0) | (c >> 3 & 0x1F));
}

static u32 get(const u16* fb, int x, int y) {
    u16 p = fb[x * 240 + 239 - y];
    return (u32)(p >> 11) << 19 | (u32)(p >> 5 & 0x3F) << 10 | (u32)(p & 0x1F) << 3;
}

/* the console's 8x8 font, in colour c with a dark shadow */
void ctr_ui_text(u16* fb, int x, int y, const char* s, u32 c) {
    const ConsoleFont* font = &consoleGetDefault()->font;
    for (; *s != 0; s++, x += 8) {
        int ch = (unsigned char)*s - font->asciiOffset, r, b;
        if (ch < 0 || ch >= font->numChars) {
            continue;
        }
        for (r = 0; r < 8; r++) {
            u8 bits = font->gfx[ch * 8 + r];
            for (b = 0; b < 8; b++) {
                if (bits & (0x80 >> b) && x + b + 1 < 320 && y + r + 1 < 240) {
                    put(fb, x + b + 1, y + r + 1, 0);
                    put(fb, x + b, y + r, c);
                }
            }
        }
    }
}

/* a box dimmed, or filled with c */
void ctr_ui_panel(u16* fb, int x0, int y0, int w, int h, u32 c) {
    int x, y;
    for (y = y0; y < y0 + h; y++) {
        for (x = x0; x < x0 + w; x++) {
            put(fb, x, y, c != 0 ? c : (get(fb, x, y) >> 2 & 0x3F3F3F));
        }
    }
}

static u16* back;   /* the background, as the screen has it */

/* the background, made once; 0 when there is no memory for it */
int ctr_ui_back(u16* fb) {
    if (back == NULL) {
        u16* bg = ctr_art_unpack(options_bg_lz, options_bg_lz_size, 512 * 256 * 2);     /* RGB565 */
        int x, y;
        back = bg != NULL ? host_try_malloc(320 * 240 * 2) : NULL;
        for (x = 0; x < 320 && back != NULL; x++) {
            for (y = 0; y < 240; y++) {
                back[x * 240 + 239 - y] = bg[ctr_art_texel(x, y, 512)];
            }
        }
        free(bg);
        if (back == NULL) {
            return 0;
        }
    }
    memcpy(fb, back, 320 * 240 * 2);
    return 1;
}

/* the keys that closed a screen let go before the game sees them */
static void wait_release(void) {
    do {
        gspWaitForVBlank();
        ctr_render_alive();
        hidScanInput();
    } while (aptMainLoop() && (hidKeysHeld() & (0xFFFF | KEY_TOUCH)) != 0);     /* not the circle pads */
}

static void draw_button(u16* fb, int b, int dim) {
    static const struct {
        const unsigned char* lz;
        const unsigned int* size;
    } art[] = { { native_lz, &native_lz_size }, { stretch_lz, &stretch_lz_size }, { switch_lz, &switch_lz_size },
                { controls_lz, &controls_lz_size }, { unlock_lz, &unlock_lz_size },
                { dip_lz, &dip_lz_size }, { lores_lz, &lores_lz_size }, { hires_lz, &hires_lz_size },
                { netplay_lz, &netplay_lz_size }, { leave_lz, &leave_lz_size }, { region_lz, &region_lz_size },
                { bars_lz, &bars_lz_size } };
    int i = b == B_SCALE ? (scale == 1 ? 11 : scale / 2) : b == B_WIDE ? 6 + wide : b == B_NET ? 8 + netplay() : b == B_REGION ? 10 : b + 1, x, y;
    int py, px0 = place(b, &py);
    u32* px = ctr_art_unpack(art[i].lz, *art[i].size, 128 * 32 * 4);
    if (px == NULL) {
        return;
    }
    for (x = 0; x < BUTTON_W; x++) {
        for (y = 0; y < BUTTON_H; y++) {
            int sx = px0 + x, sy = py + y;
            put(fb, sx, sy, blend(get(fb, sx, sy), px[ctr_art_texel(x, y, 128)], dim));
        }
    }
    free(px);
}

/* netplay's line across the screen, over its own piece of the background */
enum { NET_Y = 146, NET_H = 20 };
static char net_text[48];

static void draw_net(u16* fb) {
    int x, len = (int)strlen(net_text);
    for (x = 0; x < 320; x++) {
        memcpy(&fb[x * 240 + 240 - NET_Y - NET_H], &back[x * 240 + 240 - NET_Y - NET_H], NET_H * 2);
    }
    if (len > 0) {
        ctr_ui_panel(fb, 8, NET_Y, 304, NET_H, 0);
        ctr_ui_text(fb, 160 - len * 4, NET_Y + 6, net_text, 0xFFFFFF);
    }
}

static void draw(void) {
    u16* fb = ctr_art_bottom();
    int b;
    if (!ctr_ui_back(fb)) {
        consoleClear();
        printf("Marvel vs. Capcom 2\n\nSELECT coin, SELECT+START other version\nSELECT+B quit\n"
               "SELECT+Y the sound's channels to the log\n");
        shown = 0;
        return;
    }
    for (b = 0; b < BUTTONS; b++) {
        if (visible(b)) {
            draw_button(fb, b, b == pressed || (b == B_UNLOCK && host_unlock) ? DIM : 256);
        }
    }
    if (netplay()) {
        draw_net(fb);
    }
    ctr_art_flush();
    shown = 1;
}

/* one button again over its own piece of the background */
static void redraw_button(u16* fb, int b) {
    int x, py, px = place(b, &py);
    for (x = px; x < px + BUTTON_W; x++) {
        memcpy(&fb[x * 240 + 240 - py - BUTTON_H], &back[x * 240 + 240 - py - BUTTON_H], BUTTON_H * 2);
    }
    draw_button(fb, b, b == pressed || (b == B_UNLOCK && host_unlock) ? DIM : 256);
}

/* the button let go of and the one touched, those two alone */
static void redraw_pressed(int now) {
    u16* fb = ctr_art_bottom();
    int was = pressed;
    pressed = now;
    if (was >= 0 && visible(was)) {
        redraw_button(fb, was);
    }
    if (now >= 0 && visible(now)) {
        redraw_button(fb, now);
    }
    ctr_art_flush();
}

/* the controls: each of the six buttons on one of the 3DS's, kept in mvc2.cfg (keys = Y,X,L,B,A,R) */
static const struct {
    const char* name;
    uint32_t bit;
} actions[] = { { "LIGHT PUNCH", JVS_B1 }, { "HEAVY PUNCH", JVS_B2 }, { "ASSIST 1", JVS_B3 },
                { "LIGHT KICK", JVS_B4 }, { "HEAVY KICK", JVS_B5 }, { "ASSIST 2", JVS_B6 } };
enum { ACTIONS = sizeof actions / sizeof actions[0] };
static const struct {
    const char* name;
    u32 key;
} pad[] = { { "A", KEY_A }, { "B", KEY_B }, { "X", KEY_X }, { "Y", KEY_Y },
            { "L", KEY_L }, { "R", KEY_R }, { "ZL", KEY_ZL }, { "ZR", KEY_ZR } };
enum { PAD = sizeof pad / sizeof pad[0] };
static const int default_keys[ACTIONS] = { 3, 2, 4, 1, 0, 5 };     /* Y X L B A R */
static int keys[ACTIONS];
static int custom = -1;     /* -1: not read yet */

static void read_keys(void) {
    const char* v = config_get("keys");
    int i, k;
    memcpy(keys, default_keys, sizeof keys);
    for (i = 0; v != NULL && i < ACTIONS; i++) {
        size_t n = strcspn(v, ",");
        for (k = 0; k < PAD; k++) {
            if (strlen(pad[k].name) == n && strncmp(v, pad[k].name, n) == 0) {
                keys[i] = k;
            }
        }
        v = v[n] == ',' ? v + n + 1 : NULL;
    }
    custom = memcmp(keys, default_keys, sizeof keys) != 0;     /* the first ones saved keep ZL and ZR */
}

static void save_keys(void) {
    char v[64];
    int i, n = 0;
    for (i = 0; i < ACTIONS; i++) {
        n += snprintf(v + n, sizeof v - n, "%s%s", i ? "," : "", pad[keys[i]].name);
    }
    config_set("keys", v);
    custom = memcmp(keys, default_keys, sizeof keys) != 0;
}

uint32_t ctr_options_keys(uint32_t held) {
    const int* k;
    uint32_t bits = 0;
    int i;
    if (custom < 0) {
        read_keys();
    }
    /* the arcade's own controls, if set; else the first ones, with ZL and ZR the assists as well */
    k = custom && arcade() ? keys : default_keys;
    for (i = 0; i < ACTIONS; i++) {
        if (held & pad[k[i]].key) {
            bits |= actions[i].bit;
        }
    }
    if (k == default_keys) {
        bits |= (held & KEY_ZL ? JVS_B3 : 0) | (held & KEY_ZR ? JVS_B6 : 0);
    }
    return bits;
}

enum { ROW_Y = 64, ROW_H = 18, ROWS_X = 40, ROWS_W = 240 };

static void draw_controls(int chosen) {
    u16* fb = ctr_art_bottom();
    int i, x, y;
    ctr_ui_back(fb);
    for (y = ROW_Y - 6; y < ROW_Y + ACTIONS * ROW_H + 4; y++) {
        for (x = ROWS_X - 8; x < ROWS_X + ROWS_W + 8; x++) {
            int in = y >= ROW_Y + chosen * ROW_H - 5 && y < ROW_Y + chosen * ROW_H + 13;
            u32 c = get(fb, x, y);
            put(fb, x, y, in ? 0x6040A0 : (c >> 2 & 0x3F3F3F));
        }
    }
    for (i = 0; i < ACTIONS; i++) {
        u32 c = i == chosen ? 0xFFFFFF : 0xFFE040;
        ctr_ui_text(fb, ROWS_X, ROW_Y + i * ROW_H, actions[i].name, c);
        ctr_ui_text(fb, ROWS_X + ROWS_W - 8 * (int)strlen(pad[keys[i]].name), ROW_Y + i * ROW_H, pad[keys[i]].name, c);
    }
    ctr_ui_text(fb, 24, 186, "Choose a row, then press a button", 0xFFFFFF);
    ctr_ui_text(fb, 24, 202, "START done   SELECT the first ones", 0xFFFFFF);
    ctr_art_flush();
}

static int row_at(const void* ctx, int x, int y) {
    (void)ctx, (void)x;
    return y >= ROW_Y - 5 && y < ROW_Y + ACTIONS * ROW_H - 5 ? (y - ROW_Y + 5) / ROW_H : -1;
}

static void controls(void) {
    CTR_TOUCH touch = { 0 };
    int chosen = 0, drawn = -1, i, k, row, let_go;
    if (custom < 0) {
        read_keys();
    }
    while (aptMainLoop()) {
        u32 down;
        hidScanInput();
        down = hidKeysDown();
        if (down & KEY_START) {
            break;
        }
        if (down & KEY_SELECT) {
            memcpy(keys, default_keys, sizeof keys);
            drawn = -1;
        }
        if (down & (KEY_UP | KEY_DOWN)) {
            chosen = (chosen + (down & KEY_UP ? ACTIONS - 1 : 1)) % ACTIONS;
        }
        row = ctr_touch(&touch, row_at, NULL, &let_go);
        if (row >= 0 || let_go >= 0) {
            chosen = row >= 0 ? row : let_go;
        }
        for (k = 0; k < PAD; k++) {
            if (down & pad[k].key) {
                for (i = 0; i < ACTIONS; i++) {
                    if (keys[i] == k) {
                        keys[i] = keys[chosen];     /* the two swap */
                    }
                }
                keys[chosen] = k;
                chosen = (chosen + 1) % ACTIONS;
                drawn = -1;
                break;
            }
        }
        if (chosen != drawn || ctr_bottom_lost) {
            ctr_bottom_lost = 0;
            draw_controls(chosen);
            drawn = chosen;
        }
        gspWaitForVBlank();
        ctr_render_alive();
    }
    save_keys();
}

/* the region: the arcade board's country, one a row, the one now marked; taken at the game's next start */
static const char* const regions[REGIONS] = { "Japan", "USA", "Export", "Korea", "Australia" };

static void draw_regions(int chosen) {
    u16* fb = ctr_art_bottom();
    int i, x, y, now = config_region();
    ctr_ui_back(fb);
    for (y = ROW_Y - 6; y < ROW_Y + REGIONS * ROW_H + 4; y++) {
        for (x = ROWS_X - 8; x < ROWS_X + ROWS_W + 8; x++) {
            int in = y >= ROW_Y + chosen * ROW_H - 5 && y < ROW_Y + chosen * ROW_H + 13;
            u32 c = get(fb, x, y);
            put(fb, x, y, in ? 0x6040A0 : (c >> 2 & 0x3F3F3F));
        }
    }
    ctr_ui_text(fb, ROWS_X, ROW_Y - 24, "The arcade board's country", 0xFFFFFF);
    for (i = 0; i < REGIONS; i++) {
        u32 c = i == chosen ? 0xFFFFFF : 0xFFE040;
        ctr_ui_text(fb, ROWS_X, ROW_Y + i * ROW_H, regions[i], c);
        if (i == now) {
            ctr_ui_text(fb, ROWS_X + ROWS_W - 8 * 3, ROW_Y + i * ROW_H, "now", c);
        }
    }
    ctr_ui_text(fb, 24, 170, "Japan's has its own unlocks and", 0xFFFFFF);
    ctr_ui_text(fb, 24, 186, "difficulty. A new one restarts", 0xFFFFFF);
    ctr_ui_text(fb, 24, 202, "the game. A choose   B back", 0xFFFFFF);
    ctr_art_flush();
}

static int region_row_at(const void* ctx, int x, int y) {
    (void)ctx, (void)x;
    return y >= ROW_Y - 5 && y < ROW_Y + REGIONS * ROW_H - 5 ? (y - ROW_Y + 5) / ROW_H : -1;
}

/* the one chosen, or -1 for none */
static int choose_region(void) {
    CTR_TOUCH touch = { 0 };
    int chosen = config_region(), drawn = -1, row, let_go;
    while (aptMainLoop()) {
        u32 down;
        hidScanInput();
        down = hidKeysDown();
        if (down & (KEY_B | KEY_START)) {
            return -1;
        }
        if (down & KEY_A) {
            return chosen;
        }
        if (down & (KEY_UP | KEY_DOWN)) {
            chosen = (chosen + (down & KEY_UP ? REGIONS - 1 : 1)) % REGIONS;
        }
        row = ctr_touch(&touch, region_row_at, NULL, &let_go);
        if (row >= 0) {
            chosen = row;
        }
        if (let_go >= 0) {
            return let_go;
        }
        if (chosen != drawn || ctr_bottom_lost) {
            ctr_bottom_lost = 0;
            draw_regions(chosen);
            drawn = chosen;
        }
        gspWaitForVBlank();
        ctr_render_alive();
    }
    return -1;
}

/* the arcade's test menu: its 40 by 30 characters in the console's font, on black */
static void draw_test(void) {
    const TEST_SCREEN* s = test_mode_screen();
    u16* fb = ctr_art_bottom();
    int x, y;
    memset(fb, 0, 320 * 240 * 2);
    for (y = 0; y < TM_ROWS; y++) {
        for (x = 0; x < TM_COLS; x++) {
            char c[2] = { s->ch[y][x], 0 };
            if (c[0] != ' ') {
                ctr_ui_text(fb, x * 8, y * 8, c, s->color[y][x]);
            }
        }
    }
    ctr_art_flush();
}

static int test_menu(void) {
    int r = TM_OPEN, keys = -1;
    test_mode_open("A", "B");
    while (aptMainLoop() && r == TM_OPEN) {
        u32 down;
        if (keys != 0 || ctr_bottom_lost) {
            ctr_bottom_lost = 0;
            draw_test();
        }
        hidScanInput();
        down = hidKeysDown();
        keys = (down & KEY_UP ? TM_UP : 0) | (down & KEY_DOWN ? TM_DOWN : 0) | (down & KEY_LEFT ? TM_LEFT : 0) |
               (down & KEY_RIGHT ? TM_RIGHT : 0) | (down & KEY_A ? TM_OK : 0) | (down & KEY_B ? TM_BACK : 0);
        r = test_mode_keys(keys);
        gspWaitForVBlank();
        ctr_render_alive();
    }
    return r == TM_RESTART ? OPT_RESTART : OPT_NONE;
}

void ctr_options_show(void) {
    if (!apt_hooked) {
        aptHook(&apt_cookie, apt_event, NULL);
        apt_hooked = 1;
        {
            const char* p = getenv("MVC2_PILLARS") != NULL ? getenv("MVC2_PILLARS") : config_get("pillars");
            int stretch = config_get("scale") != NULL && strcmp(config_get("scale"), "stretch") == 0;
            if (getenv("MVC2_STRETCH") != NULL) {
                stretch = strcmp(getenv("MVC2_STRETCH"), "0") != 0;
            }
            scale = stretch ? 2 : p != NULL && (strcmp(p, "0") == 0 || strcmp(p, "off") == 0) ? 1 : 0;
        }
        wide = ctr_render_wide();
    }
    pressed = -1;
    if (!netplay()) {
        net_text[0] = 0;
    }
    draw();
}

/* drawn now when it changed */
void ctr_options_net(const char* s) {
    if (strcmp(s, net_text) == 0) {
        return;
    }
    snprintf(net_text, sizeof net_text, "%s", s);
    if (shown && back != NULL) {
        draw_net(ctr_art_bottom());
        ctr_art_flush();
    }
}

/* a button acts when the touch on it is let go (steadied, ctr_touch); the screens it opens hold the game until they
   close. A touch redraws only the buttons it changes */
int ctr_options_input(void) {
    static CTR_TOUCH touch;
    int act = OPT_NONE, b, touched;
    b = ctr_touch(&touch, button_at, NULL, &touched);
    if (b != pressed && shown && back != NULL && !ctr_bottom_lost && touched < 0) {
        redraw_pressed(b);
    }
    pressed = b;
    if (touched >= 0) {
        switch (touched) {
        case B_SCALE:
            /* native between the pillars, native with black bars, stretched, and round again */
            scale = (scale + 1) % 3;
            config_set("scale", scale == 2 ? "stretch" : "aspect");
            if (scale != 2) {
                config_set("pillars", scale == 1 ? "off" : "on");
                ctr_render_set_pillars(scale == 0);
            }
            ctr_render_set_stretch(scale == 2);
            break;
        case B_WIDE:
            wide = !wide;
            config_set("wide", wide ? "on" : "off");
            ctr_render_set_wide(wide);
            break;
        case B_VERSION: {
            int now = arcade() ? 0 : 1, want;
            ctr_audio_idle();
            want = ctr_ask_bottom(now);
            wait_release();
            if (want >= 0 && want != now) {
                config_set("mode", want ? "dc" : "arcade");
                act = OPT_SWITCH;
            }
            break;
        }
        case B_CONTROLS:
            ctr_audio_idle();
            controls();
            wait_release();
            break;
        case B_DIP:
            ctr_audio_idle();
            act = test_menu();
            wait_release();
            break;
        case B_UNLOCK:
            if (!host_unlock) {
                config_set("unlock", "all");
                act = OPT_RESTART;
            }
            break;
        case B_NET:
            act = netplay() ? OPT_LEAVE : OPT_NET;
            break;
        case B_REGION: {
            int want;
            ctr_audio_idle();
            want = choose_region();
            wait_release();
            if (want >= 0 && want != config_region()) {
                config_set("region", region_name(want));
                act = OPT_RESTART;
            }
            break;
        }
        }
    }
    if (touched >= 0 || ctr_bottom_lost) {
        ctr_bottom_lost = 0;
        if (shown) {
            draw();
        }
    }
    return act;
}
