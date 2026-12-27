/*
 * rd_gl1.h  The frame drawn with OpenGL 1.4's fixed function (the MiSTer's Pinedra GPU)
 */

#ifndef RD_GL1_H
#define RD_GL1_H

#include <stdint.h>

#include "rd_list.h"

/* a GL entry point by name: dlsym on the MiSTer, SDL_GL_GetProcAddress on the PC */
typedef void* (*RD_GL_PROC)(const char* name);

/* 0 when an entry point is missing; the context is current */
int rd_gl1_init(RD_GL_PROC proc);
/* the frame's lists into the bound framebuffer at 0, 0, RD_WIDTH by RD_HEIGHT, or the size set */
void rd_gl1_end_frame(void);
/* f with this palette and fog: a frame the game has handed on, drawn on another thread while it fills the next */
void rd_gl1_draw_frame(RD_FRAME* f, const uint32_t* palette, const RD_FOG* fog);
void rd_gl1_size(int width, int height);
void rd_gl1_crop(int lines);         /* cut lines off the top and bottom; the window is that much shorter */
/* the PC's: the frames drawn into a framebuffer object of the GL's of width by height (made again at a new size), in
   a context another user shares (SDL's renderer). Bound, with the GL's state set as the drawing takes it, and the
   size set: its texture's name, 0 when the GL has no framebuffer objects. rd_gl1_release then leaves the state at the
   GL's defaults, framebuffer 0 bound, for the other user */
unsigned rd_gl1_offscreen(int width, int height);
void rd_gl1_release(void);
/* a frame drawn on two threads: between rd_gl1_record(k) and rd_gl1_recorded (0: it ran out of memory) the GL's calls
   are kept in list k (0 or 1), none made; rd_gl1_replay(k) makes them, on the thread that has the context, while the
   other list may be recorded. Only where rd_gl1_can_record, asked with the context current and offscreen's made */
int rd_gl1_can_record(void);
void rd_gl1_record(int k);
int rd_gl1_recorded(void);
void rd_gl1_replay(int k);
/* what it drew, as ARGB rows from the top (drawn larger, averaged; nothing when smaller, unless smoothed: then the
   picture before it was shrunk) */
void rd_gl1_read(uint32_t* argb);
/* a window narrower than the picture as the screen shows it, the frame shown last, in the middle with black around
   it; any other as rd_gl1_read */
void rd_gl1_read_shown(uint32_t* argb);
/* a picture made on the CPU, RD_WIDTH by RD_HEIGHT ARGB rows from the top, drawn over the whole frame */
void rd_gl1_show(const uint32_t* argb);
/* a small ARGB picture, w by h, over each frame at the top, its left half from x and its right half as far from the other
   edge, its rows drawn two lines high so 240 lines show them all; NULL for none. Its pixels are read when it's given and must last till the next frame is drawn */
void rd_gl1_over(const uint32_t* argb, int x, int w, int h);
void rd_gl1_quit(void);

/* MVC2_GL1 words, also set by a front end: tex16 (16-bit textures as the GPU takes them, not RGBA8), up (drawn
   bottom row first), less (depth tests the other way, the opaque list nearest first), snap=N (the GPU's grid,
   N a pixel), deep=K, shallow=K (the translucent list's cuts), pool (small textures drawn again and again kept),
   atlas, order, clut, ztile=S (big 3D triangles drawn in parts on a grid of S pixels, 128 without =: Pinedra's depths
   off by at most S/16 units), ztiles (the opaque lists' only), sfilter (a window smaller than the picture drawn
   straight, with no second pass: flat triangles' corners kept off the pixels' centres, and flat point-sampled art
   that isn't a sprite's read with a linear filter where the shrink would drop or double its texels; smooth wins when
   both are given), smooth (a window smaller than the picture, a CRT's
   visible area, gets the frame drawn whole off screen and shrunk with a linear filter; needs framebuffer objects) */
void rd_gl1_options(const char* words);

typedef struct {
    int batches, tris, verts, uploads, textures, skipped, offset_lost;
    uint32_t upload_bytes;
    uint32_t us_build, us_draw;     /* the lists put in order, drawing as it goes, and the last draws: a clock read
                                       a frame, not a draw or an upload (on the MiSTer each is a system call) */
} RD_GL1_STATS;

extern RD_GL1_STATS rd_gl1_stats;   /* the last frame's */
extern int rd_gl1_timed;            /* us_build and us_draw kept (1); 0: no clock read */

typedef struct {
    int textures;                   /* the GL textures held for the lists' (not the pool's) */
    size_t texels;                  /* their bytes as sent, mips too */
    size_t arrays;                  /* the cache's and the build's own arrays */
    uint32_t untextured;            /* untextured model triangles with texture coordinates, so far */
    uint32_t untextured_add;        /* those translucent additive */
} RD_GL1_MEMORY;

void rd_gl1_memory(RD_GL1_MEMORY* m);

#endif
