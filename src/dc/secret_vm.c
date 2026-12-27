/* The home game's memory card menus: the system file's save and load. */
#include "hit_work.h"
#include "work.h"
#include "tex_load.h"
#include "sys_task.h"
#include "vms.h"
#include "sound.h"
#include "fade.h"
#include "shinobi.h"
#include "dm.h"
#include "secret.h"

extern void vms_port_move( Uint16 key ) ;

/****************************************************************/
/*			The memory card menu's steps, from the start		*/
/****************************************************************/
void vm_menu_clear( void )
{
	Sys->r_no_3 = 0 ;
	Sys->r_no_4 = 0 ;
	Sys->r_no_5 = 0 ;
}

/****************************************************************/
/*			The memory card menu: SAVE, LOAD and EXIT			*/
/****************************************************************/
void vm_menu( void )
{
	Uint16 sw ;

	sw = menu_sw_get( 3 ) ;
	switch( Sys->r_no_3 ){
	case 0 :
		Palette_Init() ;
		Texture_Init() ;
		TexLoad( 19 ) ;
		Sys->r_no_4 = 0 ;
		Sys->r_no_5 = 0 ;
	case 1 :
		Sys->r_no_3 = 2 ;
		work_init() ;
		vms_work.card_bit = 0 ;
		vms_work.card_bit_keep = 0 ;
		dm10_set( 0 ) ;
		dm0c_wall_paper( 8 ) ;
		fade_set( 0xff000000, 10, FADE_IN ) ;
		break ;
	case 2 :
		if( !fade_cnt() ) Sys->r_no_3 ++ ;
		break ;
	case 3 :
		Sys->r_no_4 = ud_select_loop( sw, Sys->r_no_4, 2 ) ;
		if( decide_ck() ){
			if( Sys->r_no_4 == 2 ) goto six ;
			Sys->r_no_3 = 4 ;
			fade_set( 0xff000000, 10, FADE_OUT ) ;
			return ;
		}
		if( cancel_ck() ){
		six :
			Sys->r_no_3 = 6 ;
			fade_set( 0xff000000, 10, FADE_OUT ) ;
		}
		break ;
	case 4 :
		if( !fade_cnt() ){
			Sys->r_no_3 ++ ;
			return ;
		}
		break ;
	case 5 :
		switch( Sys->r_no_4 ){
		case 0 :
			vm_save_port( sw ) ;
			break ;
		case 1 :
			vm_load_port( sw ) ;
			break ;
		default :
			Sys->r_no_3 ++ ;
			fade_set( 0xff000000, 10, FADE_OUT ) ;
			break ;
		}
		break ;
	case 6 :
		if( !fade_cnt() ){
			Sys->r_no_1 = Sys->r_no_2 = 0 ;
			vm_menu_clear() ;
		}
		break ;
	}
}

/****************************************************************/
/*			SAVE: the card to save to							*/
/****************************************************************/
void vm_save_port( Uint16 sw )
{
	vms_card_bit_set() ;
	switch( Sys->r_no_5 ){
	case 0 :
		work_init() ;
		Sys->r_no_5 = 1 ;
		vms_work.cursor_port = -1 ;
		dm10_set( 1 ) ;
		dm0c_wall_paper( 8 ) ;
		fade_set( 0xff000000, 10, FADE_IN ) ;
		break ;
	case 1 :
		if( !fade_cnt() ){
			Sys->r_no_5 ++ ;
			return ;
		}
		break ;
	case 2 :
		if( !vms_port_first() ){
			Sys->r_no_5 = 5 ;
			Sys->r_no_6 = 0 ;
			vms_work.cursor_port = -1 ;
			break ;
		}
		Sys->r_no_5 ++ ;
		vms_work.vm_msg[0] = 1 ;
		dm10_vm_msg_set() ;
		break ;
	case 3 :
		if( !vms_work.card_bit ){
			Sys->r_no_5 = 5 ;
			Sys->r_no_6 = 0 ;
			vms_work.cursor_port = -1 ;
			break ;
		}
		vms_port_move( sw ) ;
		if( decide_ck() ) Sys->r_no_5 = 4 ;
		else if( cancel_ck() ){
			Sys->r_no_5 = 6 ;
			fade_set( 0xff000000, 10, FADE_OUT ) ;
		}
		break ;
	case 4 :
		vm_save( sw ) ;
		break ;
	case 5 :
		if( vms_work.card_bit != 0 ){
			Sys->r_no_5 = 2 ;
			Sys->r_no_6 = 0 ;
			vms_work.vm_msg[0] = 1 ;
			dm10_vm_msg_set() ;
			break ;
		}
		switch( Sys->r_no_6 ){
		case 0 :
			Sys->r_no_6 ++ ;
			vms_work.vm_msg[0] = 2 ;
			dm10_vm_msg_set() ;
		case 1 :
			if( decide_cancel_ck() ){
				Sys->r_no_6 ++ ;
				vms_work.vm_msg[0] = 4 ;
				dm10_vm_msg_set() ;
			}
			break ;
		case 2 :
			if( decide_cancel_ck() ){
				na_req( 3 ) ;
				Sys->r_no_5 = 6 ;
				fade_set( 0xff000000, 10, FADE_OUT ) ;
			}
			break ;
		}
		break ;
	case 6 :
		if( !fade_cnt() ){
			Sys->r_no_3 = 1 ;
			Sys->r_no_5 = 0 ;
			Sys->r_no_6 = 0 ;
			Sys->r_no_7 = 0 ;
			vms_work.vm_msg[0] = 0 ;
		}
		break ;
	}
}

/****************************************************************/
/*			SAVE: to the card chosen							*/
/****************************************************************/
void vm_save( Uint16 sw )
{
	int ret ;
	int bit ;

	switch( Sys->r_no_6 ){
	case 0 :
		if( vms_card_sys_ck( vms_work.cursor_port ) ){
			Sys->r_no_6 = 1 ;
			vms_work.vm_msg[0] = 6 ;
			vms_work.vm_msg[1] = 1 ;
			dm10_vm_msg_set() ;
		} else Sys->r_no_6 = 2 ;
		Sys->r_no_7 = 0 ;
		return ;
		break ;	/* left out of the build */
	case 1 :
		ret = vms_card_ck( vms_work.cursor_port ) ;
		if( ret == 0 || ret == -1 ) goto back ;
		switch( Sys->r_no_7 ){
		case 0 :
			vms_work.vm_msg[1] = ud_select_loop( sw, vms_work.vm_msg[1], 1 ) ;
			if( decide_ck() ){
				if( !vms_work.vm_msg[1] ) Sys->r_no_7 = 1 ;
				else Sys->r_no_7 = 2 ;
				vms_work.vm_msg[1] |= 0x80 ;
			} else if( cancel_ck() ){
				vms_work.vm_msg[1] = 0xff ;
				Sys->r_no_7 = 2 ;
			}
			break ;
		case 1 :
			if( !vms_work.vm_msg[1] ) goto save ;
			else break ;
		case 2 :
			if( !vms_work.vm_msg[1] ) goto back ;
			break ;
		}
		break ;
	case 2 :
		bit = vms_check_free_data() ;
		if( bit & ( 1 << vms_work.cursor_port ) ){
		save :
			Sys->r_no_6 = 4 ;
			Sys->r_no_7 = 0 ;
			vms_work.vm_msg[0] = 7 ;
			dm10_vm_msg_set() ;
			return ;
		}
		Sys->r_no_6 = 3 ;
		Sys->r_no_7 = 0 ;
		vms_work.vm_msg[0] = 3 ;
		dm10_vm_msg_set() ;
		break ;
	case 3 :
		switch( Sys->r_no_7 ){
		case 0 :
			if( decide_cancel_ck() ){
				Sys->r_no_7 ++ ;
				vms_work.vm_msg[0] = 4 ;
				dm10_vm_msg_set() ;
			}
			break ;
		case 1 :
			if( decide_cancel_ck() ){
				na_req( 3 ) ;
				goto back ;
			}
			break ;
		}
		break ;
		if( 0 ) ;	/* left out of the build */
	case 4 :
		vms_work.save_busy = 1 ;
		ret = vms_data_save( 1, vms_work.cursor_port ) ;
		if( ret == -1 ) break ;
		if( ret ){
			vms_work.save_busy = 0 ;
			Sys->r_no_6 = 7 ;
			if( vms_work.file_port == vms_work.cursor_port && vms_work.file_flag == 1 ){
				vms_work.vm_msg[0] = 10 ;
				vms_work.file_flag = 0 ;
			} else vms_work.vm_msg[0] = 11 ;
			dm10_vm_msg_set() ;
			break ;
		}
		bit = vms_check_execfile() ;
		if( bit & ( 1 << vms_work.cursor_port ) ){
			Sys->r_no_6 ++ ;
			break ;
		}
		vms_work.save_busy = 0 ;
		Sys->r_no_6 = 6 ;
		goto done ;
	case 5 :
		vms_work.save_busy = 1 ;
		ret = vms_exec_resave( vms_work.cursor_port, 0 ) ;
		if( ret == -1 ) break ;
		if( ret ) goto fail ;
		vms_work.save_busy = 0 ;
		Sys->r_no_6 ++ ;
	done :
		if( vms_work.file_port == vms_work.cursor_port && vms_work.file_flag == 1 ){
			Sys->r_no_7 = 2 ;
			vms_work.vm_msg[0] = 8 ;
		} else {
			Sys->r_no_7 = 0 ;
			vms_work.vm_msg[0] = 9 ;
			vms_work.vm_msg[1] = 1 ;
		}
		dm10_vm_msg_set() ;
		break ;
	fail :
		vms_work.save_busy = 0 ;
		Sys->r_no_6 = 7 ;
		if( vms_work.file_port == vms_work.cursor_port && vms_work.file_flag == 1 ){
			vms_work.vm_msg[0] = 10 ;
			vms_work.file_flag = 0 ;
		} else vms_work.vm_msg[0] = 11 ;
		dm10_vm_msg_set() ;
		break ;
	case 6 :
		switch( Sys->r_no_7 ){
		case 0 :
			vms_work.vm_msg[1] = ud_select_loop( sw, vms_work.vm_msg[1], 1 ) ;
			if( decide_ck() ){
				if( !vms_work.vm_msg[1] ){
					vms_work.file_port = vms_work.cursor_port ;
					vms_work.file_flag = 1 ;
					vms_date_keep( vms_work.file_port ) ;
				}
				Sys->r_no_7 = 1 ;
				vms_work.vm_msg[1] |= 0x80 ;
				return ;
			} else if( cancel_ck() ){
				Sys->r_no_7 = 1 ;
				vms_work.vm_msg[1] = 0xff ;
			}
			break ;
		case 1 :
			if( !vms_work.vm_msg[1] ){
				Sys->r_no_6 = 8 ;
				fade_set( 0xff000000, 10, FADE_OUT ) ;
			}
			break ;
		case 2 :
			if( !decide_cancel_ck() ) break ;
			na_req( 3 ) ;
			Sys->r_no_6 = 8 ;
			fade_set( 0xff000000, 10, FADE_OUT ) ;
			break ;
		}
		break ;
	case 7 :
		if( decide_cancel_ck() ){
			na_req( 3 ) ;
			goto back ;
		}
		break ;
	case 8 :
		if( !fade_cnt() ){
			Sys->r_no_3 = 1 ;
			Sys->r_no_5 = 0 ;
			Sys->r_no_6 = 0 ;
			Sys->r_no_7 = 0 ;
			vms_work.vm_msg[0] = 0 ;
		}
		break ;
	back :
		Sys->r_no_5 = 1 ;
		Sys->r_no_6 = 0 ;
		Sys->r_no_7 = 0 ;
		Sys->cnt_1 = 0 ;
		vms_work.vm_msg[0] = 1 ;
		dm10_vm_msg_set() ;
		break ;
	}
}

/****************************************************************/
/*			LOAD: the card to load from							*/
/****************************************************************/
void vm_load_port( Uint16 sw )
{
	vms_card_bit_set() ;
	switch( Sys->r_no_5 ){
	case 0 :
		Sys->r_no_5 ++ ;
		vms_work.cursor_port = -1 ;
		Work_chain_init( CHAIN_PIT ) ;
		dm10_set( 1 ) ;
		dm0c_wall_paper( 8 ) ;
		fade_set( 0xff000000, 10, FADE_IN ) ;
		break ;
	case 1 :
		if( !fade_cnt() ){
			if( vms_port_first() ){
				Sys->r_no_5 ++ ;
				Sys->r_no_5 = 2 ;
				vms_work.vm_msg[0] = 12 ;
				dm10_vm_msg_set() ;
			} else {
				Sys->r_no_5 = 4 ;
				Sys->r_no_6 = 0 ;
				vms_work.vm_msg[0] = 2 ;
				dm10_vm_msg_set() ;
			}
		}
		break ;
	case 2 :
		if( !vms_work.card_bit ){
			Sys->r_no_5 = 4 ;
			Sys->r_no_6 = 0 ;
			vms_work.vm_msg[0] = 2 ;
			dm10_vm_msg_set() ;
			vms_work.cursor_port = -1 ;
			break ;
		}
		vms_port_move( sw ) ;
		if( decide_ck() ){
			Sys->r_no_5 = 3 ;
			Sys->r_no_6 = 0 ;
			return ;
		} else if( cancel_ck() ){
			Sys->r_no_5 = 5 ;
			fade_set( 0xff000000, 10, FADE_OUT ) ;
		}
		break ;
	case 3 :
		vm_load( sw ) ;
		break ;
	case 4 :
		if( vms_work.card_bit != 0 ){
			Sys->r_no_5 = 2 ;
			vms_work.vm_msg[0] = 12 ;
			dm10_vm_msg_set() ;
			vms_port_first() ;
		}
		if( decide_cancel_ck() ){
			na_req( 3 ) ;
			Sys->r_no_5 = 5 ;
			fade_set( 0xff000000, 10, FADE_OUT ) ;
		}
		break ;
	case 5 :
		if( !fade_cnt() ){
			Sys->r_no_3 = 1 ;
			Sys->r_no_5 = 0 ;
			Sys->r_no_6 = 0 ;
			Sys->r_no_7 = 0 ;
		}
		break ;
	}
}

/****************************************************************/
/*			LOAD: from the card chosen							*/
/****************************************************************/
void vm_load( register Uint16 sw )
{
	int ret ;
	int port ;

	port = vms_work.cursor_port ;
	switch( Sys->r_no_6 ){
	case 0 :
		Sys->r_no_6 ++ ;
		Sys->r_no_7 = 0 ;
		vms_work.disp_adjust_req = 0 ;
		break ;
	case 1 :
		switch( Sys->r_no_7 ){
		case 0 :
			if( vms_card_sys_ck( port ) ){
				Sys->r_no_6 = 2 ;
				Sys->r_no_7 = 0 ;
				vms_work.vm_msg[0] = 15 ;
				dm10_vm_msg_set() ;
				vms_work.card_task_step[0][0] = 0 ;
				return ;
			} else {
				Sys->r_no_7 = 1 ;
				vms_work.vm_msg[0] = 14 ;
				dm10_vm_msg_set() ;
			}
			break ;
		case 1 :
			if( decide_cancel_ck() ){
				na_req( 3 ) ;
				goto back ;
			}
			break ;
		}
		break ;
	case 2 :
		vms_work.card_done_bit = 1 ;
		ret = vms_task_load_all( vms_work.cursor_port, 0 ) ;
		if( ret == 1 ){
			vms_work.card_done_bit = 0 ;
			Sys->r_no_6 ++ ;
		} else if( ret == 0 ){
			vms_work.card_done_bit = 0 ;
			Sys->r_no_6 = 4 ;
		} else break ;
		Sys->r_no_7 = 0 ;
		return ;
	case 3 :
		switch( Sys->r_no_7 ){
		case 0 :
			if( vms_work.file_flag == 1 && vms_work.file_port == port ){
				Sys->r_no_7 = 4 ;
				vms_work.vm_msg[0] = 31 ;
			} else {
				Sys->r_no_7 = 1 ;
				vms_work.vm_msg[0] = 16 ;
				vms_work.vm_msg[1] = 1 ;
			}
			dm10_vm_msg_set() ;
			break ;
		case 1 :
			vms_work.vm_msg[1] = ud_select_loop( sw, vms_work.vm_msg[1], 1 ) ;
			if( decide_ck() ){
				if( !vms_work.vm_msg[1] ) Sys->r_no_7 = 2 ;
				else Sys->r_no_7 = 3 ;
				vms_work.vm_msg[1] |= 0x80 ;
				return ;
			} else if( cancel_ck() ){
				Sys->r_no_7 = 3 ;
				vms_work.vm_msg[1] = 0xff ;
			}
			break ;
		case 2 :
			if( !vms_work.vm_msg[1] ){
				vms_work.file_flag = 1 ;
				vms_work.file_port = vms_work.cursor_port ;
				vms_date_keep( vms_work.file_port ) ;
				Sys->r_no_6 = 5 ;
				fade_set( 0xff000000, 10, FADE_OUT ) ;
			}
			break ;
		case 3 :
			if( !vms_work.vm_msg[1] ){
				Sys->r_no_6 = 5 ;
				fade_set( 0xff000000, 10, FADE_OUT ) ;
				return ;
			}
			break ;
		case 4 :
			if( decide_cancel_ck() ){
				na_req( 3 ) ;
				Sys->r_no_6 = 5 ;
				fade_set( 0xff000000, 10, FADE_OUT ) ;
			}
			break ;
		}
		break ;
	case 4 :
		switch( Sys->r_no_7 ){
		case 0 :
			Sys->r_no_7 ++ ;
			if( vms_work.file_port == vms_work.cursor_port && vms_work.file_flag == 1 ){
				vms_work.vm_msg[0] = 17 ;
				vms_work.file_flag = 0 ;
			} else vms_work.vm_msg[0] = 18 ;
			dm10_vm_msg_set() ;
			break ;
		case 1 :
			if( decide_cancel_ck() ) goto back ;
			break ;
		}
		break ;
	case 5 :
		if( !fade_cnt() ){
			Sys->r_no_3 = 1 ;
			Sys->r_no_5 = 0 ;
			Sys->r_no_6 = 0 ;
			Sys->r_no_7 = 0 ;
			vms_work.vm_msg[0] = 0 ;
			if( vms_work.disp_adjust_req ){
				vms_work.disp_adjust_req = 0 ;
				disp_adjust_set() ;
			}
		}
		break ;
	back :
		Sys->r_no_5 = 1 ;
		Sys->r_no_6 = 0 ;
		Sys->r_no_7 = 0 ;
		Sys->cnt_1 = 0 ;
		vms_work.vm_msg[0] = 12 ;
		dm10_vm_msg_set() ;
		break ;
	}
}
