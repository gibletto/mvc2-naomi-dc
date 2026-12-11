/*
 * netmenu_sdl.h  Netplay's screens (netmenu_sdl.c): its page in the F1 menu, the screen while connecting, and why a
 * session ended
 */

#ifndef NETMENU_SDL_H
#define NETMENU_SDL_H

#include <stdint.h>

#include "sdl_front.h"

void netmenu_open(void);
void netmenu_open_code(const char* code);  /* the page, with a code to join filled in */
int netmenu_active(void);
int netmenu_editing(void);                  /* a code being put together on a pad: the page keeps the shoulders */
int netmenu_event(const SDL_Event* e);      /* the page's: 1 when it took the event; ESC/B closes it */
void netmenu_draw(uint32_t* frame, int w, int h);  /* the page's rows, under the F1 menu's tabs */
void netmenu_lobby_draw(uint32_t* frame, int w, int h);
int netmenu_lobby_event(const SDL_Event* e);   /* 0: the player gave up */
void netmenu_said_draw(uint32_t* frame, int w, int h, const char* text, int back);
int netmenu_said_event(const SDL_Event* e);    /* 1: read */

/* netplay.c: the game started again from its boot, as --host or --join VALUE, or without netplay (flag NULL) */
void net_relaunch(const char* flag, const char* value);

#endif
