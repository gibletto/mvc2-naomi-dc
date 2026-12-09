/*
 * hunt.h  A scripted run for comparing moves with an emulator (hunt.c)
 */

#ifndef HUNT_H
#define HUNT_H

#include "naomi_input.h"

int hunt_init(int no_log);     /* no_log: no line as the script moves on */
int hunt_frame(HOST_INPUT* in, unsigned frame);

extern int hunt_poked;     /* the script wrote the game's memory */

/* the frame's writes, for a rollback to write again (hunt_keep, hunt_again) */
typedef struct {
    uint32_t addr, val;
    int size;
} HUNT_POKE;
extern HUNT_POKE* hunt_pokes;
extern int hunt_npokes;
void hunt_poke(const HUNT_POKE* p);
void hunt_keep(unsigned frame);      /* netplay's front ends: the writes before this frame kept */
void hunt_again(unsigned frame);     /* and written again as it is run again */

#endif
