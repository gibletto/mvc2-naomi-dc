/*
 * rematch.c  The REMATCH game type (host_game_type): on the win screen both sides are asked for another fight with the
 * same teams. YES from both goes straight to the VS screen; otherwise the game goes on as it always has.
 * Built into each game program with its own headers, and called from the decomp's HOST_PORT lines (s_play.c, vs_sys.c,
 * game.c, tex_load.c). What it keeps is in the program's data, which is the saved state, and it reads only the game's
 * own buttons, so rollback and replays go through it as through the rest. Written for this port.
 */

#include "player.h"
#include "key.h"
#include "system.h"
#include "vs_sys.h"
#include "work.h"
#include "select.h"
#include "cpu_level.h"
#include "back_color.h"
#include "sound.h"
#include "sys_trans.h"
#include "tex_load.h"

extern int host_game_type ;
extern void stage_decide( void ) ;
#ifdef TARGET_DC
extern void fight_load_start( int no ) ;
#endif

enum { ASK_OFF, ASK_ON, ASK_NO, ASK_AGREED } ;
enum { ANSWER_NONE, ANSWER_YES, ANSWER_NO } ;

#define ASK_TIME	600	/* frames to answer in; no answer is a NO */
#define ASK_GRACE	60	/* and before a button answers, for who still hits them after the KO */

static struct {
	Sint32	step;		/* ASK_ */
	Sint32	timer;
	Uint8	cursor[2];	/* 1 on NO */
	Uint8	answer[2];	/* ANSWER_ */
} ask ;

/* a new select: no rematch on the way */
void rematch_init( void )
{
	ask.step = ASK_OFF ;
}

/* 1 once both sides want one, until the next fight is on */
int rematch_ck( void )
{
	return ask.step == ASK_AGREED ;
}

/* 1 while the win screen has to stay for an answer */
int rematch_wait( void )
{
	return ask.step == ASK_ON ;
}

static void ask_side( int side )
{
	Uint16 on = sw_work[side].on ;

	if( on & ( KEY_LEFT | KEY_RIGHT ) ){	/* a side can change its mind until both have answered */
		ask.cursor[side] = on & KEY_RIGHT ? 1 : 0 ;
		ask.answer[side] = ANSWER_NONE ;
	}
	if( on & KEY_BUTTON && ask.timer < ASK_TIME - ASK_GRACE ) ask.answer[side] = ask.cursor[side] ? ANSWER_NO : ANSWER_YES ;
}

static void ask_disp( int side )
{
	static const Uint8 left[2] = { 12, 112 } ;
	int x = left[side] ;
	int no = ask.cursor[side] ;
	int sure = ask.answer[side] != ANSWER_NONE ;

	STrPrint( x, 88, 29, "REMATCH?" ) ;
	STrPrint( x + 4, 94, no ? 16 : sure ? 24 : 11, "YES" ) ;
	STrPrint( x + 20, 94, !no ? 16 : sure ? 24 : 11, "NO" ) ;
	if( !sure && ask.timer & 16 ) return ;
	STrPrint( no ? x + 16 : x, 94, sure ? 24 : 11, ">" ) ;
}

/* each frame of a fight, after its works have moved */
void rematch_move( void )
{
	VS_SYS_WORK *vs_w = &vs_sys_work ;
	int i, left ;

	if( vs_w->vs_st < VS_WIN ){
		ask.step = ASK_OFF ;
		return ;
	}
	if( !host_game_type || !Sys->vs_flag || vs_w->vs_st == VS_BOSS ) return ;
#ifdef TARGET_DC
	if( Sys->home_mode != HOME_ARCADE && Sys->home_mode != HOME_VERSUS ) return ;
#endif
	switch( ask.step ){
	case ASK_OFF :
		ask.step = ASK_ON ;
		ask.timer = ASK_TIME ;
		ask.cursor[0] = ask.cursor[1] = 0 ;
		ask.answer[0] = ask.answer[1] = ANSWER_NONE ;
		break ;
	case ASK_ON :
		ask.timer -- ;
		ask_side( 0 ) ;
		ask_side( 1 ) ;
		if( ask.answer[0] == ANSWER_NO || ask.answer[1] == ANSWER_NO || ask.timer <= 0 ) ask.step = ASK_NO ;
		else if( ask.answer[0] == ANSWER_YES && ask.answer[1] == ANSWER_YES ) ask.step = ASK_AGREED ;
		break ;
	case ASK_AGREED :	/* the music's fade is the last second */
		left = vs_w->vs_st == VS_WIN ? 1 : 60 ;
		if( vs_w->vs_timer > left ) vs_w->vs_timer = left ;
		break ;
	}
	if( ask.step == ASK_NO ) return ;
	for( i = 0 ; i < 2 ; i ++ ) ask_disp( i ) ;
	if( ask.step == ASK_ON ) STrPrint( ask.timer >= 540 ? 76 : 78, 94, 29, "%d", ( ask.timer + 59 ) / 60 ) ;
}

/* from the fight's end to the next one's set-up: what the select would have done on the way (game.c's initialize, and
   select.c), with both sides still in and their teams as they were */
void rematch_set( void )
{
	Palette_Init() ;
	Texture_Init() ;
	back_color_set( 0 ) ;
	stream_stop() ;
	vs_sys_init() ;
	cpu_level_init() ;
	stage_decide() ;
#ifdef TARGET_DC
	/* the versus mode's stage is the one chosen, or random again */
	if( Sys->home_mode == HOME_VERSUS && !sel_w.stage_cur ) stage_no = nlRand() % 8 ;
	/* the VS screen's files and the fight's; the players' are still there */
	fight_load_start( 0 ) ;
	fight_load_start( 2 ) ;
#endif
	Sys->r_no_3 = 0 ;
	Sys->r_no_4 = 0 ;
	Sys->r_no_5 = 0 ;
	Sys->r_no_6 = 0 ;
	Sys->r_no_7 = 0 ;
}
