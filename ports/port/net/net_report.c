/*
 * net_report.c  Notes each fight of a netplay match as the game decides it, and writes it as one line of whole numbers
 * (the server's PROTOCOL.md lists them). A frame played on a guess can be taken back, so a frame is only read once it's
 * too old for that: both sides then read the same frames, and write the same line.
 */

#include <stdio.h>
#include <string.h>

#include "net_report.h"

enum { KEPT = 32, SURE = 20, WAITING = 4, FORMAT = 1, FULL_VITAL = 144, FIGHT = 4, OVER = 5 };
/* SURE: past the longest prediction window, 16. FIGHT and OVER: vs_st's steps */

static HOST_FIGHT kept[KEPT];
static unsigned next;           /* the next frame to read */
static int seen;                /* this fight was seen from its start */
static unsigned frames;         /* the fight's so far */
static char done[WAITING][REPORT_TEXT];
static int ndone;

void net_report_begin(void) {
    next = frames = 0;
    ndone = seen = 0;
}

static void put(char* to, int* at, int v) {
    if (*at < REPORT_TEXT - 12) {
        *at += snprintf(to + *at, (size_t)(REPORT_TEXT - *at), *at > 0 ? " %d" : "%d", v);
    }
}

/* the life left: 0 only once beaten, as a team can win on less than 1% */
static int percent(int vital) {
    int n = vital * 100 / FULL_VITAL;
    return vital <= 0 ? 0 : n < 1 ? 1 : n > 100 ? 100 : n;
}

static void finished(const HOST_FIGHT* f) {
    char* to = done[ndone];
    int at = 0, i, k;
    if (ndone == WAITING) {
        return;
    }
    put(to, &at, FORMAT);
    put(to, &at, f->winner_id == 0 || f->winner_id == 1 ? f->winner_id : 2);
    put(to, &at, (int)(frames / 60) > 0 ? (int)(frames / 60) : 1);
    put(to, &at, f->ending);
    put(to, &at, f->round_time < 0 ? 100 : f->round_time);     /* 100: no clock */
    for (i = 0; i < 2; i++) {
        const HOST_TEAM* t = &f->team[i];
        put(to, &at, t->combo_most);
        put(to, &at, t->only >= 0 ? 1 : 3);
        for (k = 0; k < 3; k++) {
            if (t->only < 0 || t->only == k) {
                put(to, &at, t->pl[k].pl_type);
                put(to, &at, t->pl[k].assist);
                put(to, &at, percent(t->pl[k].vital));
            }
        }
    }
    ndone++;
    host_log("netplay: a finished game: %s", to);
}

/* a frame nothing can take back */
static void sure(const HOST_FIGHT* f) {
    if (!f->fight || f->scene != HOST_SCENE_FIGHT || !f->versus || f->team[0].cpu || f->team[1].cpu) {
        seen = 0;
    } else if (f->vs_st < FIGHT) {
        seen = 1, frames = 0;
    } else if (f->vs_st == FIGHT) {
        frames++;
    } else if (seen && f->vs_st >= OVER) {
        seen = 0;
        finished(f);
    }
}

void net_report_frame(unsigned frame, const HOST_FIGHT* f) {
    kept[frame % KEPT] = *f;
    for (; frame >= SURE && next <= frame - SURE; next++) {
        sure(&kept[next % KEPT]);
    }
}

int net_report_take(char text[REPORT_TEXT]) {
    if (ndone == 0) {
        return 0;
    }
    memcpy(text, done[0], REPORT_TEXT);
    memmove(done[0], done[1], (size_t)(--ndone) * sizeof done[0]);
    return 1;
}
