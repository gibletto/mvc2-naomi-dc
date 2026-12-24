/*
 * fight.c  The fight's state copied from the running program's works, for the OSC output (port/sdl/osc.c) and
 * netplay's auto delay (port/net/net_play.c) and finished games (port/net/net_report.c), and players' own colours
 * (port/sdl/custom_color.c).
 * Built into each game program with its own headers. It only reads, and keeps no data of its own (the program's
 * data is the saved state). Written for this port.
 */

#include "player.h"
#include "vs_sys.h"
#include "work.h"
#include "naomi_host.h"

/* where the game is, from the system task and its scene (sys_task.c, sys_mode.c, game.c, s_play.c) */
static int scene( void )
{
	switch( SystemWork.r_no_0 ){
	case 1 :	/* the attract; its step 5 is the demo fight, under way from its scene 1 */
		return SystemWork.r_no_1 == 5 && SystemWork.r_no_2 == 1 ? HOST_SCENE_DEMO : HOST_SCENE_ATTRACT ;
	case 2 :
		if( !SystemWork.r_no_1 ) return HOST_SCENE_SELECT ;
		switch( SystemWork.r_no_2 ){
		case 2 :	/* GameMainMove's steps */
			switch( SystemWork.r_no_3 ){
			case 2 : return HOST_SCENE_VERSUS ;
			case 3 : return HOST_SCENE_FIGHT ;
			case 4 : return HOST_SCENE_RESULT ;
			}
			return HOST_SCENE_SELECT ;
		case 3 : return HOST_SCENE_CONTINUE ;
		case 4 : return HOST_SCENE_ENDING ;
		case 5 : return HOST_SCENE_OVER ;
		case 6 : return HOST_SCENE_ATTRACT ;
		}
		return HOST_SCENE_SELECT ;
	case 3 :	/* the board's test menu, the Dreamcast's mode menu */
		return HOST_SCENE_MENU ;
	}
	return HOST_SCENE_BOOT ;
}

/* how the fight ended, as the game scores its last hit (vs_sys.c's round_end_set) */
static int ending( void )
{
	const VS_SYS_WORK *vs = &vs_sys_work ;

	if( vs->vs_st < VS_END_WAIT ) return HOST_END_KO ;
#ifdef TARGET_DC
	return vs->end_kind ;
#endif
	if( vs->winner_id < 0 ) return vs->time_over ? HOST_END_TIME_DRAW : HOST_END_DOUBLE_KO ;
	if( vs->time_over ) return HOST_END_TIME ;
	if( !vs->ko_hit_data || !( vs->ko_hit_data->atck_kind & A_HYPER ) ) return HOST_END_KO ;
	if( vs->team_hyper_flag && vs->be_cnt[vs->winner_id] > 1 ) return HOST_END_TEAM_HYPER ;
	return vs->team_w[vs->winner_id][0]->team_type == 6 ? HOST_END_DELAYED_HYPER : HOST_END_HYPER ;
}

void host_fight( HOST_FIGHT *f )
{
	int i ;

	f->scene = scene() ;
	/* a fight's works are set once play_start has run (the game's r_no_4 2) */
	f->fight = f->scene == HOST_SCENE_DEMO || ( f->scene == HOST_SCENE_FIGHT && SystemWork.r_no_4 >= 2 ) ;
	for( i = 0 ; i < 6 ; i ++ ){
		const PLAYER_WORK *w = &pl_work[i] ;
		HOST_FIGHTER *p = &f->team[i & 1].pl[i >> 1] ;

		p->pl_type = w->pl_type ;
		p->load_type = w->load_type ;
		p->load_color = w->load_color ;
		p->pl_color = w->pl_color ;
		p->body_rows = w->col_cnt ;
		p->colors = ( const Uint16 * )w->col_adrs ;
		f->team[i & 1].cpu = pl_work[i & 1].cpu_flag != 0 ;
	}
	if( !f->fight ) return ;
	for( i = 0 ; i < 6 ; i ++ ){
		const PLAYER_WORK *w = &pl_work[i] ;
		HOST_FIGHTER *p = &f->team[i & 1].pl[i >> 1] ;

		p->vital = w->vital_new ;
		p->vital_red = w->vital_red ;
		p->team_no = w->team_no ;
		p->assist = w->pl_personal ;
		p->be_flag = w->be_flag != 0 ;
		p->in_hyper = w->be_flag && w->act_st == N_SUPER ;
	}
	for( i = 0 ; i < 2 ; i ++ ){
		HOST_TEAM *t = &f->team[i] ;

		t->gauge = vs_sys_work.gauge[i] ;
		t->gauge_level = vs_sys_work.gauge_level[i] ;
		t->combo = vs_sys_work.combo_total[i] ;
		t->win_cnt = pl_work[i].win_cnt ;
		t->hyper_cnt = vs_sys_work.hyper_chain_cnt[i] ;
		t->team_hyper = vs_sys_work.team_hyper_flag >> i & 1 ;
		t->combo_most = vs_sys_work.combo_max[i] ;
		t->only = -1 ;
#ifdef TARGET_DC
		if( SystemWork.one_char ) t->only = vs_sys_work.one_char_no[i] >> 1 ;
#endif
	}
	f->vs_st = vs_sys_work.vs_st ;
	/* the game counts a fight once its win pose is over */
	f->round_cnt = vs_sys_work.round_cnt - ( vs_sys_work.vs_st > VS_WIN ) ;
	f->round_time = SystemWork.round_time_no == 3 ? -1 : vs_sys_work.round_time ;
	f->time_over = vs_sys_work.time_over ;
	f->winner_id = vs_sys_work.winner_id ;
	f->stage_no = stage_no ;
	f->versus = SystemWork.vs_flag != 0 ;
	f->ending = ending() ;
}
