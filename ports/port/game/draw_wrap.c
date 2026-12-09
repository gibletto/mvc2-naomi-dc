/* draw_wrap.c  Linked into each game program's relocatable, where ld -r --wrap (CMakeLists) sends the main loop's
   calls to SysTrans and SysTrans2 here: they run the frame's queued draw routines and print its text, and nothing
   else. A frame replayed after a rollback isn't shown, so they are skipped then (state_resim_nodraw), but for the
   last before a frame shown: the next frame's drawing starts from the matrices and projection they left. A skipped
   fight frame still makes its models' matrices (disp_matrices, port/game/disp_host.c), as game logic reads one. The
   routine
   profilers (MVC2_GAMEZ, the 3DS's MVC2_PROF_GAMEZ) time them here too, and the memory trace learns from MVC2_GAMEZ
   what the drawing writes. */

#include "naomi_state.h"
#ifdef MVC2_GAMEZ
#include "../sys/gamez.h"
#define IN(zone) gamez_in(GZH_##zone)
#define OUT() gamez_out()
#elif defined(MVC2_PROF_GAMEZ)
#include "../ctr/ctr_gamez.h"
#define GZ_SysTrans GZ_SYS_TRANS
#define GZ_SysTrans2 GZ_SYS_TRANS2
#define IN(zone) gamez_in(GZ_##zone)
#define OUT() gamez_out()
#else
#define IN(zone)
#define OUT()
#endif

extern void game_disp(void);
extern void disp_matrices(void);
static int fight_queued;    /* game_disp queued this frame */

void __real_SysTransSet(void (*func)(void));
void __wrap_SysTransSet(void (*func)(void)) {
    fight_queued |= func == game_disp;
    __real_SysTransSet(func);
}

void __real_SysTrans(void);
void __wrap_SysTrans(void) {
    if (board_drawn()) {
        IN(SysTrans);
        __real_SysTrans();
        OUT();
    } else if (fight_queued) {
        disp_matrices();
    }
    fight_queued = 0;
}

void __real_SysTrans2(void);
void __wrap_SysTrans2(void) {
    if (board_drawn()) {
        IN(SysTrans2);
        __real_SysTrans2();
        OUT();
    }
}
