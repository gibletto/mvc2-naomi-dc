/*
 * net_stats.c  A match's names, ping, frames rolled back and input delay, as text and drawn (net_stats.h)
 */

#include <stdio.h>
#include <string.h>

#include "lobby.h"
#include "lobby_tv.h"
#include "net_opts.h"
#include "net_play.h"
#include "net_stats.h"
#include "../sdl/menu_font.h"
#include "../sdl/menu_words.h"

typedef struct {
    char name[2][13], ping[16], tail[2][32];
    int ms, progress, at, of, newest;
} STATS;

static STATS shown;
enum { PROGRESS_W = 140 };       /* the bar at the picture's right edge, within its half */

int net_stats_shown(void) {
    int at, of;
    if (net_watch_paused()) {
        return 0;       /* the pause says it all */
    }
    return ((net_play() || net_watch_code()[0] != 0) && net_opt_stats() != STATS_NONE) || net_watch_progress(&at, &of);
}

/* a match watched: who plays, whether it's live, and how many watch */
static void read_watched(STATS* s) {
    int pl;
    s->ms = -1;
    s->progress = net_watch_progress(&s->at, &s->of);
    s->newest = net_watch_newest();
    if (net_watch_code()[0] == 0 || net_opt_stats() == STATS_NONE) {
        return;     /* a file, whose players it doesn't say */
    }
    for (pl = 0; pl < 2; pl++) {
        snprintf(s->name[pl], sizeof s->name[pl], "%.12s", tv_name(pl)[0] != 0 ? tv_name(pl) : "ANONYMOUS");
    }
    if (net_opt_stats() >= STATS_PING) {
        snprintf(s->tail[0], sizeof s->tail[0], tv_live() ? "LIVE" : "REPLAY");
        if (tv_others() > 1) {
            snprintf(s->tail[1], sizeof s->tail[1], "%d WATCHING", tv_others());
        }
    }
}

int net_stats_read(void) {
    STATS s;
    int pl, changed;
    memset(&s, 0, sizeof s);
    s.ms = net_ping();
    if (s.ms >= 0 && net_opt_stats() >= STATS_PING) {
        snprintf(s.ping, sizeof s.ping, "%dMS", s.ms > 9999 ? 9999 : s.ms);
    }
    if (net_watching()) {
        read_watched(&s);
    }
    for (pl = 0; pl < 2 && !net_watching(); pl++) {
        int delay, back, own = pl == (net_hosting() ? 0 : 1);
        net_side(pl, &delay, &back);
        snprintf(s.name[pl], sizeof s.name[pl], "%.12s", !lobby_meeting() ? (pl == 0 ? "P1" : "P2")
                                                         : own            ? lobby_name()
                                                                          : lobby_meet_name());
        if (delay < 0 || net_opt_stats() < STATS_ALL) {
            continue;
        }
        if (net_lockstep()) {
            snprintf(s.tail[pl], sizeof s.tail[pl], "D%d", delay > 99 ? 99 : delay);
        } else {
            snprintf(s.tail[pl], sizeof s.tail[pl], "R%d D%d", back > 99 ? 99 : back, delay > 99 ? 99 : delay);
        }
    }
    changed = memcmp(&s, &shown, sizeof s) != 0;
    shown = s;
    return changed;
}

/* x and y in the picture's pixels, each k of px's */
static int part(uint32_t* px, int k, int x, int y, const char* s, uint32_t color) {
    int i, n;
    for (n = 0; n < 2; n++) {       /* the outline, then the letters */
        for (i = n == 0 ? 0 : 4; i < (n == 0 ? 9 : 5); i++) {
            menu_text(px, STATS_W * k, STATS_H * k, (x + (n == 0 ? i % 3 - 1 : 0)) * k,
                      (y + (n == 0 ? i / 3 - 1 : 0)) * k, s, n == 0 ? 0xFF000000u : color, k);
        }
    }
    return x + (int)strlen(s) * 6;
}

static void progress_text(char* s, size_t n, int at, int of, int newest) {
    if (newest) {
        snprintf(s, n, "%d:%02d LIVE", at / 60, at % 60);
        return;
    }
    snprintf(s, n, "%d:%02d / %d:%02d", at / 60, at % 60, of / 60, of % 60);
}

static void progress_bar(uint32_t* px, int stride, int x, int y, int w, int h, int k, int at, int of) {
    int done = of > 0 ? (int)((long long)(w - 2 * k) * (at < of ? at : of) / of) : 0, i, j;
    for (j = 0; j < h; j++) {
        for (i = 0; i < w; i++) {
            int edge = i < k || j < k || i >= w - k || j >= h - k;
            px[(size_t)(y + j) * stride + x + i] = edge ? 0xFFFFFFFFu : i - k < done ? 0xFFFFD83Cu : 0xFF000000u;
        }
    }
}

static void darken(uint32_t* px, int w, int from, int to) {
    int i;
    for (i = from * w; i < to * w; i++) {
        px[i] = 0xFF000000u | (px[i] >> 2 & 0x3F3F3F);
    }
}

static void middle(uint32_t* px, int w, int h, int y, const char* s, uint32_t color) {
    menu_text(px, w, h, (w - menu_width(s, 2)) / 2, y, s, color, 2);
}

enum { BAR_W = 480, BAR_H = 14, BAR_Y = 34 };      /* below the picture's middle */

double net_watch_bar_at(int w, int h, int x, int y, int dragged) {
    int top = h / 2 + BAR_Y;
    if (!dragged && (y < top - 8 || y >= top + BAR_H + 8 || x < (w - BAR_W) / 2 - 8 || x >= (w + BAR_W) / 2 + 8)) {
        return -1;
    }
    x -= (w - BAR_W) / 2;
    return x < 0 ? 0 : x > BAR_W ? 1 : (double)x / BAR_W;
}

void net_watch_pause_draw(uint32_t* px, int w, int h) {
    static const char* const help[] = { "LEFT/RIGHT: 10 SECONDS, HOLD TO GO FASTER", "WITH AN ATTACK BUTTON: 30 SECONDS",
                                        "UP: SHOW THE TIME", "HOLD START TO RESTART, HOLD DOWN TO LEAVE" };
    int y = h / 2 + BAR_Y, at, of, i;
    char s[96];
    menu_paused(px, w, h);
    if (!net_watch_progress(&at, &of)) {
        return;
    }
    darken(px, w, h / 2 - 62, h / 2 - 28);      /* PAUSED's band made taller */
    darken(px, w, h / 2 + 28, y + 146);
    if (net_watch_code()[0] != 0) {
        int n = snprintf(s, sizeof s, "%.12s VS %.12s", tv_name(0)[0] != 0 ? tv_name(0) : tr("ANONYMOUS"),
                         tv_name(1)[0] != 0 ? tv_name(1) : tr("ANONYMOUS"));
        if (tv_others() > 1) {
            snprintf(s + n, sizeof s - (size_t)n, tr(", %d WATCHING"), tv_others());
        }
        middle(px, w, h, h / 2 - 52, s, 0xFFFFD83Cu);
    }
    progress_bar(px, w, (w - BAR_W) / 2, y, BAR_W, BAR_H, 2, at, of);
    progress_text(s, sizeof s, at, of, net_watch_newest());
    middle(px, w, h, y + 24, s, 0xFFFFFFFFu);
    for (i = 0; i < 4; i++) {
        middle(px, w, h, y + 54 + i * 22, tr(help[i]), 0xFFB0B0B0u);
    }
}

/* in the names' place: the time at the left edge, and the bar at the right */
static void paint_progress(uint32_t* px, int k) {
    char s[32];
    progress_text(s, sizeof s, shown.at, shown.of, shown.newest);
    part(px, k, 1, 1, s, 0xFFFFD83Cu);
    progress_bar(px, STATS_W * k, (STATS_W - 1 - PROGRESS_W) * k, k, PROGRESS_W * k, (STATS_H - 2) * k, k, shown.at, shown.of);
}

/* the name at the picture's edge, where the numbers beside it don't move it */
void net_stats_paint(uint32_t* px, int k) {
    int ping = (int)strlen(shown.ping), x;
    memset(px, 0, (size_t)(STATS_W * STATS_H * k * k) * sizeof *px);
    if (shown.progress) {
        paint_progress(px, k);
        return;
    }
    x = part(px, k, 1, 1, shown.name[0], 0xFFFFFFFFu) + 6;
    if (ping != 0) {
        x = part(px, k, x, 1, shown.ping, net_ping_color(shown.ms)) + 6;
    }
    part(px, k, x, 1, shown.tail[0], 0xFFFFFFFFu);
    x = STATS_W - 1 - (int)strlen(shown.name[1]) * 6;
    part(px, k, x, 1, shown.name[1], 0xFFFFFFFFu);
    if (shown.tail[1][0] != 0) {
        x -= ((int)strlen(shown.tail[1]) + 1) * 6;
        part(px, k, x, 1, shown.tail[1], 0xFFFFFFFFu);
    }
    if (ping != 0) {
        part(px, k, x - (ping + 1) * 6, 1, shown.ping, net_ping_color(shown.ms));
    }
}
