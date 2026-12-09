/*
 * sprite_host.c  sprite.c, with two changes
 *
 * A frame rollback replays without drawing it skips sprite_tex_set's unpacking and texture loads: they only feed the
 * picture, and the next frame drawn makes them again. Its tile list (tile_top, tile_cnt), which the state keeps, is
 * still made.
 *
 * On the PSP, a sprite's tile is a 32 by 32 PAL4 texture reloaded from the cells unpacked for the frame, and its
 * sprite draws, point sampled, only the corner its first bytes hold; the rest is whatever the buffer held after them.
 * The reload is told how many bytes that is, so the rest doesn't make each tile a new texture.
 */

#include "player.h"
#include "naomi_state.h"

static int undrawn;     /* in sprite_tex_set on a replayed frame that isn't drawn */

#ifdef __psp__
extern int nlCommonTextureReloadDrawn( int index, const void *texels, int drawn ) ;
#define nlCommonTextureReloadA( tex, dst ) ( undrawn ? 0 : nlCommonTextureReloadDrawn( tex, dst, bytes ) )
#else
#define nlCommonTextureReloadA( tex, dst ) ( undrawn ? 0 : nlCommonTextureReloadA( tex, dst ) )
#endif
#define lz_unpack( src, size, dst ) ( undrawn ? 0 : lz_unpack( src, size, dst ) )
#define nlSpriteChangePalette( tex, col ) ( undrawn ? 0 : nlSpriteChangePalette( tex, col ) )
#define sprite_tex_set sprite_tex_set_all
#include "sprite.c"
#undef sprite_tex_set

int sprite_tex_set( PLAYER_WORK *w )
{
	int n ;

	undrawn = !board_drawn() ;
	n = sprite_tex_set_all( w ) ;
	undrawn = 0 ;
	return n ;
}
