/*
 * web_links.h  The website's buttons that start this game (web_links.c).
 */
#ifndef WEB_LINKS_H
#define WEB_LINKS_H

int web_links_can(void);        /* this system, and this kind of copy, can have them */
int web_links_on(void);         /* mvc2:// links start this very copy */
int web_links_set(int on);      /* 0 when it couldn't be done */

#endif
