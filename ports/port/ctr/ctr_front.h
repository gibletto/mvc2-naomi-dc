/* ctr_front.h  The 3DS front end's messages (main_3ds.c), pictures (ctr_art.c) and ROM reads (ctr_rom.c) */

#ifndef CTR_FRONT_H
#define CTR_FRONT_H

#include <stdint.h>

void ctr_tell(const char* title, const char* text);    /* shown on the bottom screen until START */
void ctr_stop(const char* text);                        /* said as ctr_tell, then the program ends (main thread) */
void ctr_hung(const char* text, int cpu_too);           /* the same with the GPU stuck (or another thread too) */
extern volatile int ctr_ending;                         /* the program is ending: no stop reported after */
extern const char* ctr_alloc_error;                     /* another thread's failed allocation, or NULL */
int ctr_ask(const char* text);                          /* 0 arcade, 1 Dreamcast, -1 quit (START) */
uint32_t* ctr_art_pillars(int target_w, int bar);
#include <stddef.h>
void* ctr_art_unpack(const unsigned char* lz, unsigned size, size_t bytes);   /* a tex3ds picture, or NULL */
int ctr_art_texel(int x, int y, int w);                 /* x, y's place in such a picture w wide */
int ctr_ask_bottom(int current);                        /* the version chooser alone: 0, 1, or -1 for neither */
extern volatile int ctr_bottom_lost;                    /* the bottom screen to draw again (after the HOME Menu) */
uint16_t* ctr_art_bottom(void);                         /* the bottom screen to draw on */
void ctr_art_flush(void);                               /* and then shown */
/* a touch on the bottom screen's boxes, steadied (ctr_art.c): each frame after hidScanInput, with at the box at a
   point (-1 none); returns the box held (-1 none) and sets *act to the box let go on (-1 none) */
typedef struct {
    int readings, latched, first, box, changing;
} CTR_TOUCH;
int ctr_touch(CTR_TOUCH* s, int (*at)(const void* ctx, int x, int y), const void* ctx, int* act);

/* the options on the bottom screen while the game runs (ctr_options.c) */
enum { OPT_NONE, OPT_SWITCH, OPT_RESTART, OPT_NET, OPT_LEAVE };
void ctr_options_show(void);                            /* after a start or a switch */
int ctr_options_input(void);                            /* each frame, after hidScanInput: OPT_ */
uint32_t ctr_options_keys(uint32_t held);               /* the 3DS's buttons as the player's (JVS_) */
void ctr_options_net(const char* text);                 /* a netplay session's line, in place of the other buttons */
/* their look, for the other screens there */
int ctr_ui_back(uint16_t* fb);                          /* the background: 0 when there is no memory for it */
void ctr_ui_panel(uint16_t* fb, int x, int y, int w, int h, uint32_t c);   /* a box dimmed (0), or filled with c */
void ctr_ui_text(uint16_t* fb, int x, int y, const char* s, uint32_t c);   /* the console's 8x8 font */
void ctr_shot_bottom(const char* name);                 /* the bottom screen as drawn, saved (tests) */

/* netplay (ctr_net.c), delay-based, and its screens (ctr_netmenu.c) */
#include "naomi_input.h"
int ctr_net_start(void);                                /* before the game starts: 0 when asked for and not started */
const char* ctr_net_unable(void);                       /* why this console can't, or NULL */
void ctr_net_choose(const char* flag, const char* value);   /* the page's choice: --host PORT, --join lan|CODE|IP:PORT */
int ctr_net_chosen(void);                               /* and its session started, as ctr_net_start */
const char* ctr_net_why(void);                          /* why the last one ended or couldn't start, or "" */
int ctr_net_frame(HOST_INPUT* in, int test_run);        /* a turn of the session: 1 when a frame of the game ran */
void ctr_net_end(void);                                 /* the session's counts logged, and all let go */
int ctr_netmenu(const char* said);                      /* the Netplay page, said shown first: 1 a session chosen */
int ctr_netmenu_lobby(void);                            /* the connecting screen, each few ms: 0 when cancelled */
int ctr_netmenu_scripted(void);                         /* MVC2_NET_MENU's steps work the screens */

#define CTR_HOME "sdmc:/3ds/mvc2"
#ifdef OLD_3DS_TEST
#define CTR_LOG "mvc2_o3ds.log"
#define CTR_PROF "prof_o3ds"
#else
#define CTR_LOG "mvc2.log"
#define CTR_PROF "prof"
#endif
#define CTR_ROM_BUFFERS (16u << 16)                     /* the read-ahead's memory */
void ctr_rom_start(void);
void ctr_rom_poll(void);                                /* between frames */
void ctr_unpack_screen(const char* text);               /* a long unpack's text on the bottom screen, or NULL to clear it */
void ctr_unpack_progress(uint32_t done, uint32_t total);   /* its bar */
extern const char* ctr_rom_error;                       /* or NULL */
extern int ctr_memcpy_fast;                             /* MVC2_MEMCPY_FAST=1: memcpy by ldm and stm (ctr_memcpy.c) */
extern int ctr_vram_writable;                           /* the CPU may write VRAM: not in the Homebrew Launcher's 3dsx */
void* ctr_memcpy(void* to, const void* from, size_t n);
void* __real_memcpy(void* to, const void* from, size_t n);
#include <stdio.h>
void ctr_log_start(FILE* f);                            /* host_log's lines written to f by a thread (ctr_log.c) */
void ctr_log_flush(void);                               /* all written, and the rest as they come */

#endif
