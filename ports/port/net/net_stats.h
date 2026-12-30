/*
 * net_stats.h  A match's names, ping, frames rolled back and input delay, as the front ends show them at the top of the
 * picture (net_stats.c)
 */

#ifndef NET_STATS_H
#define NET_STATS_H

#include <stddef.h>
#include <stdint.h>

/* a line in each top corner, over the portraits and above the game's own text (from line 12): the left one's place in
   the picture, and the right one's the same from the other edge. The most a side can have is a name of 12 letters and
   9999MS R99 D99, short of the wins */
enum { STATS_X = 2, STATS_SIDE = 164, STATS_W = 2 * STATS_SIDE, STATS_H = 10 };

int net_stats_read(void);       /* 1: something to show has changed since the last call */
int net_stats_shown(void);      /* 0: no match, or net_stats is off */
/* both sides beside each other, STATS_W by STATS_H ARGB pixels, each k by k */
void net_stats_paint(uint32_t* px, int k);
/* how far a watched match is (net_watch_progress), as 1:23 / 4:56 and as a bar with an edge k wide */
void net_progress_text(char* s, size_t n, int at, int of);
void net_progress_bar(uint32_t* px, int stride, int x, int y, int w, int h, int k, int at, int of);
void net_progress_draw(uint32_t* px, int w, int h, int at, int of);     /* both, under a pause's PAUSED */

#endif
