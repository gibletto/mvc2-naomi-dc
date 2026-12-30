/*
 * lobby_tv.h  Decomp-TV: a match told to the lobby's server for others to watch, and one watched (lobby_tv.c). It knows
 * nothing of the game but its replays.
 */

#ifndef LOBBY_TV_H
#define LOBBY_TV_H

#include <stddef.h>

/* the match played here, from its key's coming: told once it starts, when both players allow it */
void tv_match(const char* id, int host);
void tv_game(void);                         /* a game of it was finished */
void tv_tick(double now_ms, const char* server, const char* game, const char* token);
int tv_viewers(void);                       /* how many watch it */

/* a match watched: CODE, or CODE/3 for a kept one's third game. What comes goes to these */
typedef struct {
    int (*head)(const unsigned char* p, size_t n);      /* 0: no good, as for the next */
    int (*data)(const unsigned char* p, size_t n);
    void (*from)(unsigned frame);           /* all there was has come: start here, or 0xFFFFFFFF for the newest */
    void (*end)(const char* why);           /* no more will: what to tell the player */
} TV_SCREEN;
void tv_watch(const char* server, const char* game, const char* token, const char* code, const TV_SCREEN* to);
void tv_watch_tick(void);
void tv_watch_close(void);
const char* tv_name(int side);              /* the host's (0) or the joiner's; "" when they're anonymous */
int tv_live(void);                          /* it's being played now */
int tv_others(void);                        /* how many watch it, this side too */

#endif
