/*
 * disp_host.c  disp.c, with one more routine
 *
 * The drawing makes each model's matrix (obj_calc, into obj_mtx), and one piece of game logic reads it back: stage
 * 02's machine part (set02_00's part 5) takes its place in the world from its matrix when the machine stops. So a
 * frame that rollback replays without drawing still makes those matrices, with disp_matrices, or the two sides of a
 * netplay match end up with that part in different places.
 */

#include "disp.c"

/* the stage objects' matrices as game_disp makes them, and nothing drawn: on stage 02 alone, whose machine's parts
   are all in list 5 */
void disp_matrices( void )
{
	if( stage_no != 2 || flash_flag_get() || Sys->hyper_bg ) return ;
	scr_matrix_set() ;
	obj_calc_list( 5 ) ;
}
