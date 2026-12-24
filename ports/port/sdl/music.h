/*
 * music.h  The player's own songs, from the music folder
 */

#ifndef MUSIC_H
#define MUSIC_H

void music_open(const char* folder);    /* at each start of the game: the folder's songs found, nothing playing */
int music_songs(void);                  /* how many it has */
int music_on(void);                     /* mvc2.cfg's music, on unless off */
void music_set_on(int on);              /* at once, and saved: the song playing starts again, as the game's or as theirs */
int music_volume(void);                 /* mvc2.cfg's music_volume, 0 to 200: 100 the game's own level */
void music_save_volume(int percent);

#endif
