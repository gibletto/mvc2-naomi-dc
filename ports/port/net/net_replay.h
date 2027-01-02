/*
 * net_replay.h  A netplay match kept as a file or for others to watch, and read back to be watched (net_replay.c)
 */

#ifndef NET_REPLAY_H
#define NET_REPLAY_H

#include <stddef.h>
#include <stdint.h>

#include "naomi_host.h"

/* how the game plays: one more for each change after which older matches would go differently, or older builds would play
   a newer one wrong. A build still plays those with a lower number the old way, so that no replay is ever lost to an
   update; one with a higher number needs an update. 2: the host's speed setting; without it, the players picked. 3: its game type */
#define REPLAY_RULES 3

/* what the match started from: with the inputs, all it takes to play it again */
typedef struct {
    uint64_t build;             /* the game that made it: another one's frames may differ */
    uint64_t data;              /* game_data_id */
    int64_t clock;
    uint32_t rate;              /* frames a second, in mHz */
    uint32_t image[2][2];       /* the two sides' executables' places (state_peer_image), this side's first */
    uint8_t dc, unlock, freeplay, country, speed, type;
    uint8_t lockstep;           /* the checksums are delay-based play's (state_sum_rolling) */
    uint16_t sum_parts;
    uint8_t newer;              /* read back: made by a newer version, which this one can't play */
} REPLAY_HEAD;

/* keeping one: a frame may come again, run with other inputs, till it's too old for a rollback */
int replay_save_open(const char* path, const REPLAY_HEAD* h);       /* path: NULL for the tape alone */
void replay_save_frame(unsigned frame, const uint32_t player[2], int coin);
/* the checksums kept, after every REPLAY_EACH frames: the fight's, the same on every host, and the whole state's (0
   when it wasn't made), which only a host with the same two images can compare */
enum { REPLAY_EACH = 64 };
void replay_save_fight(unsigned frame, const HOST_FIGHT* f);
void replay_save_state(unsigned frame, uint32_t sum);
uint32_t replay_fight_sum(const HOST_FIGHT* f);
/* a player's own colours for a fighter from here on, as custom_color.c packs them: REPLAY_COLOR bytes at most */
enum { REPLAY_COLOR = 187, REPLAY_SLOTS = 4 };
void replay_save_color(int side, int slot, const uint8_t* piece, int size);
void replay_save_close(void);

/* the tape: the match as its file would be, but for the end, in memory for those watching (lobby_tv.c). Asked for before
   the match starts, and there till it's asked for again */
void replay_tape_ask(void);
int replay_tape_asked(void);
size_t replay_tape(const unsigned char** p);            /* so far: whole records */
int replay_tape_done(void);                             /* the match is over */
int replay_tape_sum(unsigned* frame, uint32_t* sum);    /* the last fight's checksum on it; 0: none yet */
size_t replay_record(const unsigned char* p, size_t left);  /* a record's size; 0: it isn't all there, or can't be right */
enum { REPLAY_HEAD_SIZE = 64 };

/* reading one */
int replay_open(const char* path, REPLAY_HEAD* h);      /* 0: not a replay, or damaged at its start */
unsigned replay_frames(void);
int replay_frame(unsigned frame, uint32_t player[2], int* coin);    /* 0 past the end */
int replay_sums(unsigned frame, uint32_t* fight, uint32_t* state);   /* 0: none kept for that frame */
int replay_color(unsigned frame, int* side, int* slot, uint8_t* piece);  /* the next colours due by that frame: their size, or 0 */
void replay_back(void);     /* its checksums and colours from the start again, for frames played once more */
void replay_close(void);

/* one read as it comes: its head, then whole records */
int replay_live_open(const unsigned char* p, size_t n, REPLAY_HEAD* h);
int replay_live_add(const unsigned char* p, size_t n);      /* 0: they can't be right */

#endif
