/*
 * main_sdl.c  The PC front end on SDL3 (with the GPU renderer) or SDL2: the window, the frame loop, input
 */

#include <math.h>
#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "frame_log.h"
#include "sdl_front.h"
#ifdef MVC2_SDL3
#include <SDL3/SDL_main.h>
#endif

#include "naomi_host.h"
#include "diag.h"
#include "../nl/nl_port.h"
#include "snd.h"
#include "naomi_input.h"
#include "naomi_state.h"
#include "rd.h"
#ifdef MVC2_SDL3
#include "rd_gpu.h"
#include "gl_sdl.h"
#include "rd_gl1.h"
#endif
#include "input_sdl.h"
#include "menu_sdl.h"
#include "menu_font.h"
#include "menu_look.h"
#include "menu_words.h"
#include "update_check.h"
#include "custom_color.h"
#include "pad_fix.h"
#include "test_mode.h"
#include "hunt.h"
#ifdef MVC2_NETPLAY
#include "netplay.h"
#include "lobby.h"
#include "net_opts.h"
#include "net_stats.h"
#include "netmenu_sdl.h"
#endif
#ifdef MVC2_OSC
#include "osc.h"
#endif
#ifdef _WIN32
#include "console_win32.h"
#include "display_win32.h"
#endif

void sdl_audio_open(void);         /* sdl_audio.c */
void sdl_audio_frame(void);
void sdl_audio_unheard(void);
void sdl_audio_cut(void);
void sdl_audio_close(void);
void sdl_audio_event(const SDL_Event* e);   /* an output unplugged */
void snd_close(void);

static SDL_Window* window;
static SDL_Renderer* renderer;
static SDL_Texture* screen;

#ifdef MVC2_SDL3
static SDL_GPUDevice* gpu;
static SDL_Texture* gpu_screen;
static SDL_Texture* layer;          /* F1's and the pause's, over the GPU's own frame: 640 by 480, see-through */
static int glr;             /* the OpenGL renderer (gl_sdl.c), where SDL_GPU has neither Vulkan nor Direct3D 12 */
#define gl_uploads() (glr ? rd_gl1_stats.uploads : 0)
#define gl_upload_kb() (glr ? rd_gl1_stats.upload_bytes >> 10 : 0)
#else
#define gpu 0
#define glr 0
#define gl_uploads() 0
#define gl_upload_kb() 0u
#endif
static HOST_INPUT input;

const HOST_INPUT* host_input(void) {
    return &input;
}

static unsigned presented;
static int switch_req;      /* F9 */
static int restart_req;     /* F1's restart, leaving the test menu, MVC2_PRESS's restart */
static int coin_req;
static int pause_req;       /* MVC2_PRESS's pause: a test's own, the pause kept MVC2_PAUSE_TURNS (60) turns */
static int test_run;        /* MVC2_FRAMES: the press list is the only input */
static int console_read = 1;    /* stderr outlives the game: a file, a pipe or the terminal it was started from */

/* MVC2_PRESS=n:key,...: player 1 holds the key for 5 frames from frame n (p2key: player 2); coin, switch, restart and
   pause happen at n */
static uint32_t pressed(int side) {
    static const struct {
        const char* name;
        uint32_t bit;
    } keys[] = {
        { "start", JVS_START }, { "up", JVS_UP }, { "down", JVS_DOWN }, { "left", JVS_LEFT }, { "right", JVS_RIGHT },
        { "b1", JVS_B1 }, { "b2", JVS_B2 }, { "b3", JVS_B3 }, { "b4", JVS_B4 }, { "b5", JVS_B5 }, { "b6", JVS_B6 },
    };
    static unsigned coin_at = ~0u;      /* a coin is one turn's: netplay's turns waiting for the other side read again */
    static unsigned pause_at = ~0u;
    const char* p = getenv("MVC2_PRESS");
    uint32_t bits = 0;
    while (p != NULL && *p != 0) {
        char entry[32], name[16];
        unsigned at;
        size_t i, n = strcspn(p, ",");
        /* an entry at a time: glibc's sscanf measures the whole string it's given, each call */
        snprintf(entry, sizeof entry, "%.*s", (int)(n < sizeof entry ? n : sizeof entry - 1), p);
        if (sscanf(entry, "%u:%15[a-z0-9]", &at, name) == 2) {
            if (presented == at && strcmp(name, "switch") == 0) {
                switch_req = 1;
            }
            if (presented == at && strcmp(name, "restart") == 0) {
                restart_req = 1;
            }
            if (presented == at && strcmp(name, "coin") == 0 && coin_at != at) {
                coin_req = 1;
                coin_at = at;
            }
            if (side == 0 && presented == at && strcmp(name, "pause") == 0 && pause_at != at) {
                pause_req = 1;
                pause_at = at;
            }
            if (presented >= at && presented < at + 5) {
                const char* key = side == 0 ? name : name[0] == 'p' && name[1] == '2' ? name + 2 : "";
                for (i = 0; i < sizeof keys / sizeof keys[0]; i++) {
                    if (strcmp(key, keys[i].name) == 0) {
                        bits |= keys[i].bit;
                    }
                }
            }
        }
        p = p[n] == ',' ? p + n + 1 : NULL;
    }
    return bits;
}

static int hunting, hunt_done;

/* P (when no control has it) or Pause: the game stops on its frame, PAUSED on it, its sound held. No game frame runs
   until it ends. Not in netplay, or while a replay plays */
static int paused, pause_turns;

static void pause_ask(void) {
#ifdef MVC2_NETPLAY
    if (net_watching()) {
        net_watch_pause();
        return;
    }
    if (net_on()) {
        host_log("pause: not now: netplay");
        return;
    }
#endif
    if (hunting) {
        host_log("pause: not now: a replay plays");
        return;
    }
    paused = !paused;
    pause_turns = 0;
    host_log(paused ? "pause: at frame %u" : "pause: on again at frame %u", presented);
}

static int pause_key(const SDL_Event* e) {
    int pl, a, k;
    if (e->type != SDL_EVENT_KEY_DOWN || e->key.repeat) {
        return 0;
    }
    if (key_scancode(e) == SDL_SCANCODE_PAUSE) {
        return 1;
    }
    if (key_scancode(e) != SDL_SCANCODE_P) {
        return 0;
    }
    for (pl = 0; pl < 2; pl++) {
        for (a = 0; a < ACTIONS; a++) {
            for (k = 0; k < MAX_BINDINGS && bindings[pl][a][k].type != BIND_NONE; k++) {
                if (bindings[pl][a][k].type == BIND_KEY && bindings[pl][a][k].code == SDL_SCANCODE_P) {
                    return 0;
                }
            }
        }
    }
    return 1;
}

static void read_input(void) {
    if (hunting) {
        hunt_done = hunt_frame(&input, presented);
        input.test = 0;
        return;
    }
    input.player[0] = pressed(0);
    input.player[1] = pressed(1);
    input.coin = 0;
    input.test = 0;
    if (!test_run) {
        input_read(&input);
        if (key_held(SDL_SCANCODE_9)) {
            input.player[0] |= JVS_SERVICE;
        }
    }
    if (coin_req) {
        input.coin = 1;
        coin_req = 0;
    }
}

static uint32_t frame[RD_WIDTH * RD_HEIGHT];

static void put32(unsigned char* p, uint32_t v) {
    p[0] = v & 0xFF, p[1] = v >> 8 & 0xFF, p[2] = v >> 16 & 0xFF, p[3] = v >> 24;
}

/* SDL2's BMP header (BITMAPV4HEADER), so shots match whichever SDL is used */
static void save_bmp(const char* name, const uint32_t* argb, int w, int h) {
    unsigned char hd[122];
    uint32_t* row = malloc((size_t)w * 4);
    FILE* f = row != NULL ? fopen(name, "wb") : NULL;
    int y, x;
    if (f == NULL) {
        free(row);
        return;
    }
    memset(hd, 0, sizeof hd);
    hd[0] = 'B', hd[1] = 'M';
    put32(hd + 2, sizeof hd + (uint32_t)(w * h * 4));
    put32(hd + 10, sizeof hd);
    put32(hd + 14, 108);
    put32(hd + 18, (uint32_t)w);
    put32(hd + 22, (uint32_t)h);
    hd[26] = 1, hd[28] = 32, hd[30] = 3;
    put32(hd + 34, (uint32_t)(w * h * 4));
    put32(hd + 54, 0x00FF0000), put32(hd + 58, 0x0000FF00), put32(hd + 62, 0x000000FF), put32(hd + 66, 0xFF000000);
    put32(hd + 70, 0x57696E20);             /* "Win " */
    fwrite(hd, sizeof hd, 1, f);
    for (y = h - 1; y >= 0; y--) {
        for (x = 0; x < w; x++) {
            put32((unsigned char*)&row[x], argb[(size_t)y * w + x]);
        }
        fwrite(row, (size_t)w * 4, 1, f);
    }
    fclose(f);
    free(row);
}

/* the GPU's frame read back, at most once a frame */
#ifdef MVC2_SDL3
static int frame_read;
static char window_shot[32];    /* a shot show() takes from the window this frame */
#endif

static void read_frame(void) {
#ifdef MVC2_SDL3
    if (gpu && !frame_read) {
        frame_read = rd_gpu_read(frame);
    }
    if (glr && !frame_read) {
        gl_read(renderer, frame);
        frame_read = 1;
    }
#endif
}

/* MVC2_SHOT=n,m,...: frames saved as shot_n.bmp */
static void screenshot(void) {
    const char* list = getenv("MVC2_SHOT");
    char want[16], name[32];
    if (list == NULL) {
        return;
    }
    snprintf(want, sizeof want, "%u", presented);
    for (;;) {
        size_t n = strcspn(list, ",");
        if (n == strlen(want) && strncmp(list, want, n) == 0) {
            break;
        }
        if (list[n] == 0) {
            return;
        }
        list += n + 1;
    }
    snprintf(name, sizeof name, "shot_%u.bmp", presented);
#ifdef MVC2_SDL3
    /* MVC2_SHOTVIEW=1: the picture as the window shows it */
    if (gpu && getenv("MVC2_SHOTVIEW") != NULL) {
        int w, h;
        uint32_t* big;
        rd_gpu_frame_size(&w, &h);
        big = malloc((size_t)w * h * 4);
        if (big != NULL && rd_gpu_read_view(big)) {
            save_bmp(name, big, w, h);
        }
        free(big);
        return;
    }
    if (gpu) {
        snprintf(window_shot, sizeof window_shot, "%s", name);
        return;
    }
#endif
    read_frame();
    save_bmp(name, frame, RD_WIDTH, RD_HEIGHT);
}

/* the default rate, 59.94 Hz: 858 by 525 at 27 MHz */
#define BOARD_RATE (27000000.0 / (858.0 * 525.0))
static double frame_rate = BOARD_RATE;
static double next_at;      /* the next frame's time, in performance counter ticks */
static double sync_step;    /* exclusive full screen's (sync_judge): ticks a frame, 0 for frame_rate's */
static int sync_keep;       /* after a stall, the frames kept on the display's refreshes */
#ifdef MVC2_SDL3
static void sync_snap(void);
#endif
static double pace_slow;    /* netplay: each frame this much longer (or shorter), to keep in step with the other side */
static int pace_skip;       /* a frame run outside the schedule: no wait, not shown */

#ifdef MVC2_NETPLAY
/* tests: MVC2_NET_FIXED=1 keeps in step as a front at a fixed rate must (the MiSTer's), with frames left out or run
   extra; MVC2_NET_FIXED=2 as the 3DS does, only leaving frames out and never catching up; MVC2_NET_STALL=every,ms stalls every so many frames, as a busy PC does */
static int net_fixed, net_held, net_extra, stall_every, stall_ms, net_frames;
static double net_debt;
static int net_ui;          /* started by the netplay page (--host or --join, not a test): its end goes back to the game */
#endif

#ifdef MVC2_NETPLAY
void net_set_rate(double hz) {
    if (frame_rate > 0) {
        frame_rate = hz;    /* a test run stays unpaced */
        snd_set_rate(frame_rate);
    }
}
#endif

static int netting(void) {
#ifdef MVC2_NETPLAY
    return net_on();
#else
    return 0;
#endif
}

static int holds_only(void) {
#ifdef MVC2_NETPLAY
    return net_fixed == 2;
#else
    return 0;
#endif
}

/* after mvc2.cfg is read: its rate, and each frame's sound as long */
static void pace_init(void) {
    frame_rate = getenv("MVC2_FRAMES") != NULL && getenv("MVC2_FPS") == NULL ? 0 : config_rate();
    snd_set_rate(frame_rate);
}

double pace_part(void) {
    return frame_rate > 0 ? pace_slow : 0;
}

/* sleep most of the way, then spin the last 2 ms; 1 when the frame is a whole frame late (behind after a stall) */
static int pace(void) {
    double freq = (double)SDL_GetPerformanceFrequency(), step, now;
    int late;
    snd_set_rate(frame_rate);   /* again after a restart, which puts the sound's statics back */
    if (pace_skip) {
        return 1;
    }
    if (frame_rate <= 0) {
        return 0;
    }
    if (netting()) {
        /* netplay keeps the timer's steps, a little longer or shorter to keep in step with the other side */
        step = freq / frame_rate * (1.0 + pace_slow);
        now = (double)SDL_GetPerformanceCounter();
        if (next_at == 0 || now > next_at + step * (holds_only() ? 1 : 30)) {
            next_at = now;  /* after a stall, don't catch up (up to half a second, unless it holds only) */
        }
        if (now > next_at && (pace_slow > 0 || (net_watching() && now > next_at + step))) {
            next_at = now;  /* ahead of the other side, or a match watched, which has none: nothing more to make up */
        }
    } else {
        step = sync_step > 0 ? sync_step : freq / frame_rate;
        now = (double)SDL_GetPerformanceCounter();
        if (next_at == 0 || (now > next_at + step * 4 && !sync_keep)) {
            next_at = now;  /* after a stall, don't catch up */
        } else if (now > next_at + step * 4) {
            next_at += floor((now - next_at) / step) * step;
        }
#ifdef MVC2_SDL3
        sync_snap();
#endif
    }
    while (now < next_at) {
        double left_ms = (next_at - now) * 1000 / freq;
#ifdef MVC2_NETPLAY
        if (netting()) {
            static double polled;
            if (now - polled > freq / 2000) {
                net_poll();     /* the other side's packets as they come, half a ms apart */
                polled = now;
            }
            left_ms = left_ms > 3 ? 3 : left_ms;
        }
#endif
        if (left_ms > 2) {
            SDL_Delay((Uint32)(left_ms - 2));
        }
        now = (double)SDL_GetPerformanceCounter();
    }
    late = now >= next_at + step;
    next_at += step;
    return late;
}

#ifdef MVC2_SDL3
/* The timer paces every renderer; vsync only times each present to a refresh. A display slower than the game's
   rate (a 50 Hz TV, or 60 Hz for rate = 61) would hold it back, so there vsync is off: from the display's mode, or measured, when the
   frames come late with it on and in time without (a GL driver waits in the next frame's drawing, not the present) */
enum { VSYNC_TRUSTED, VSYNC_TRIED_OFF, VSYNC_KEPT_OFF, VSYNC_NOT_THE_CAUSE };
static int vsync_on = -1, vsync_trial;
static Uint64 watch_last, watch_with;
static Uint64 watch_gaps[120];
static int watch_frames;

/* Exclusive full screen at the board's rate, with vsync. A display with variable refresh (VRR: G-Sync, FreeSync) on
   follows the timer's 59.94 Hz, each frame shown as it comes. One without shows each frame for a whole number N of
   its refreshes, and against the timer one frame in every few hundred for one more (at 240 Hz, every 3 s): there the
   frames are locked to N refreshes (60.02 Hz at 240.08, 60.00 at 60), each present 2 ms before its refresh by the
   compositor's clock, the sound stretched to match (sdl_audio.c). Locked frames on a VRR display come unevenly (the
   clock means nothing there), so they are only for a display known to be without. Which: mvc2.cfg's vrr = on or off,
   else NVIDIA's driver, asked after a second of frames (it says so only for a program presenting), else not known,
   and the timer stays. At another rate the timer paces whichever, and the log says which. The presents themselves
   can't tell: SDL's swapchains queue them, not waiting a refresh each */
enum { SYNC_TIMER, SYNC_ASKING, SYNC_VRR, SYNC_LOCKED };
static int sync_mode, sync_n, sync_frames;
static float sync_hz;
static double sync_lead;    /* ticks before the refresh */

static int vrr_wanted(void) {
    return config_on("vrr");
}

/* the last refresh's time and the period, in performance counter ticks */
static int sync_clock(Uint64* last, Uint64* period) {
#ifdef _WIN32
    return display_vblank(last, period);
#else
    (void)last, (void)period;
    return 0;
#endif
}

static void sync_say(const char* text) {
    static char said[320];
    if (strcmp(said, text) != 0) {
        snprintf(said, sizeof said, "%s", text);
        host_log("%s", text);
    }
}

/* vrr: 1 on, 0 off, -1 not known; how: who says */
static void sync_set(int vrr, const char* how) {
    double freq = (double)SDL_GetPerformanceFrequency();
    char text[320];
    Uint64 last, period;
    sync_mode = SYNC_TIMER, sync_step = 0, sync_keep = 0;
    if (vrr == 1) {
        sync_mode = SYNC_VRR;
        snprintf(text, sizeof text, "pacing: VRR on (%s): the timer at %.2f Hz, the display (%.2f Hz at most) following",
                 how, frame_rate, sync_hz);
    } else if (vrr < 0) {
        snprintf(text, sizeof text, "pacing: VRR not known (%s): the timer at %.2f Hz%s", how, frame_rate,
                 fabs(frame_rate - BOARD_RATE) > 0.001 ? ""
                 : " (vrr = off locks the frames to the refreshes, for a display without)");
    } else if (fabs(frame_rate - BOARD_RATE) > 0.001) {
        snprintf(text, sizeof text, "pacing: no VRR (%s): the timer at %.2f Hz, each frame shown at the refresh after "
                 "it (locked to the refreshes only at the default rate)", how, frame_rate);
    } else if (!sync_clock(&last, &period) || fabs(period * sync_hz / freq - 1) > 0.005) {
        snprintf(text, sizeof text, "pacing: no VRR (%s), and no clock of the refreshes: the timer at %.2f Hz", how,
                 frame_rate);
    } else {
        double now = (double)SDL_GetPerformanceCounter();
        sync_mode = SYNC_LOCKED, sync_keep = 1;
        sync_step = sync_n * (double)period;
        sync_lead = freq * 0.002 < period / 2.0 ? freq * 0.002 : period / 2.0;
        next_at = (double)last + ceil((now - (double)last) / (double)period) * (double)period - sync_lead;
        snprintf(text, sizeof text, "pacing: no VRR (%s): locked to %d refreshes of %.2f Hz a frame, %.3f Hz, each "
                 "present %.1f ms before its refresh; the sound stretched to match", how, sync_n,
                 freq / (double)period, freq / sync_step, sync_lead * 1000 / freq);
    }
    sync_say(text);
}

static void sync_judge(void) {
    const SDL_DisplayMode* m = window != NULL ? SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(window)) : NULL;
    int vrr = vrr_wanted();
    sync_hz = m != NULL ? m->refresh_rate : 0;
    sync_mode = SYNC_TIMER, sync_step = 0, sync_keep = 0, sync_frames = 0;
    if (frame_rate <= 0 || vsync_on != 1 || renderer == NULL || fullscreen_kind() != FULL_EXCLUSIVE || sync_hz <= 0 ||
        (sync_n = (int)(sync_hz / BOARD_RATE + 0.5)) < 1) {
        char text[100];
        snprintf(text, sizeof text, "pacing: the timer at %.2f Hz", frame_rate);
        sync_say(text);
        return;
    }
    if (vrr >= 0) {
        sync_set(vrr, "mvc2.cfg's vrr");
        return;
    }
    sync_mode = SYNC_ASKING;    /* the timer meanwhile */
    sync_frames = 0;
}

/* after each present: NVIDIA's driver asked, a second into exclusive full screen, and if it didn't say yes, once more
   ten seconds in (a mode just switched to may not have its variable refresh yet); the log has its bits. Its "on" is
   for presents it sees as the program's own, Direct3D's: with Vulkan's or OpenGL's it said off on a display whose
   own readout showed its refresh following the game. So there its "off" is not known (the timer, unlocked), unless
   the display is in VRR mode, which in exclusive full screen only this program's presents can have made it */
static void sync_presented(void) {
    if (sync_mode == SYNC_ASKING ? ++sync_frames < 60 : sync_frames <= 0 || ++sync_frames != 600) {
        return;
    }
#ifdef _WIN32
    {
        const char* api = gpu != NULL ? SDL_GetGPUDeviceDriver(gpu) : glr ? "opengl" : "";
        int seen = api != NULL && strcmp(api, "direct3d12") == 0;
        unsigned bits = 0;
        int vrr = display_vrr(SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_WIN32_HWND_POINTER,
                                                     NULL), &bits);
        int asked = vrr >= 0;
        char how[240];
        snprintf(how, sizeof how, "NVIDIA's driver: on %s, possible %s, requested %s, indicator %s, display in VRR %s%s%s%s",
                 bits & 1 ? "yes" : "no", bits & 2 ? "yes" : "no", bits & 4 ? "yes" : "no", bits & 8 ? "yes" : "no",
                 bits & 16 ? "yes" : "no", vrr == 0 && !(bits & 16) && !seen ? "; it may not see " : "",
                 vrr == 0 && !(bits & 16) && !seen ? api : "",
                 vrr == 0 && !(bits & 16) && !seen ? "'s presents: the display's own refresh readout tells" : "");
        if (vrr == 0 && (bits & 16)) {
            vrr = 1;
        } else if (vrr == 0 && !seen) {
            vrr = -1;
        }
        if (vrr == 1 && sync_mode == SYNC_VRR) {
            return;
        }
        sync_set(vrr, asked ? how : "no NVIDIA driver to ask");
        sync_frames = asked && vrr != 1 && sync_frames < 600 ? sync_frames : 0;
    }
#else
    sync_set(-1, "nothing to ask");
    sync_frames = 0;
#endif
}

/* the frame's time on the refreshes' clock: the refresh nearest it, less the lead */
static void sync_snap(void) {
    Uint64 last, period;
    if (sync_mode == SYNC_LOCKED && sync_clock(&last, &period)) {
        double k = floor((next_at + sync_lead - (double)last) / (double)period + 0.5);
        next_at = (double)last + k * (double)period - sync_lead;
    }
}

static void set_vsync(void) {
    const SDL_DisplayMode* m = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(window));
    float hz = m != NULL ? m->refresh_rate : 0;
    int off = vsync_trial == VSYNC_TRIED_OFF || vsync_trial == VSYNC_KEPT_OFF;
    int on = config_on("vsync") >= 0 ? config_on("vsync") : !off && !(frame_rate > 0 && hz > 0 && hz < frame_rate - 0.05);
    if (on != vsync_on) {
        if (!SDL_SetRenderVSync(renderer, on)) {
            host_log("pacing: vsync not set (%s)", SDL_GetError());
        }
        vsync_on = on;
        watch_frames = 0, watch_last = 0;
        host_log("pacing: a timer at %.2f Hz, vsync %s (the display at %.2f Hz%s)", frame_rate, on ? "on" : "off", hz,
                 vsync_trial == VSYNC_TRIED_OFF   ? "; frames late with it on: tried off"
                 : vsync_trial == VSYNC_KEPT_OFF  ? "; in time only with it off"
                 : vsync_trial == VSYNC_NOT_THE_CAUSE ? "; as late with it off" : "");
    }
    sync_judge();
}

static int by_size(const void* a, const void* b) {
    Uint64 x = *(const Uint64*)a, y = *(const Uint64*)b;
    return x < y ? -1 : x > y;
}

/* each frame: the middle interval of 120, late by 3% with vsync on, tries it off for 120 more; kept off when that
   is in time, and on again, not tried again, when not */
static void watch_vsync(void) {
    Uint64 now = SDL_GetPerformanceCounter(), step, mid;
    sync_presented();
    if (frame_rate <= 0 || vsync_trial == VSYNC_KEPT_OFF || vsync_trial == VSYNC_NOT_THE_CAUSE ||
        sync_mode == SYNC_LOCKED || config_on("vsync") >= 0) {
        watch_frames = 0, watch_last = 0;
        return;
    }
    if (watch_last != 0) {
        watch_gaps[watch_frames++] = now - watch_last;
    }
    watch_last = now;
    if (watch_frames < 120) {
        return;
    }
    watch_frames = 0;
    qsort(watch_gaps, 120, sizeof *watch_gaps, by_size);
    mid = watch_gaps[60];
    step = (Uint64)(SDL_GetPerformanceFrequency() / frame_rate);
    if (vsync_trial == VSYNC_TRUSTED && vsync_on == 1 && mid > step * 103 / 100) {
        watch_with = mid;
        vsync_trial = VSYNC_TRIED_OFF;
        set_vsync();
    } else if (vsync_trial == VSYNC_TRIED_OFF) {
        vsync_trial = mid < watch_with * 97 / 100 ? VSYNC_KEPT_OFF : VSYNC_NOT_THE_CAUSE;
        if (vsync_trial == VSYNC_KEPT_OFF) {
            host_log("pacing: vsync kept off, the frames in time without it");
        }
        set_vsync();
    }
}
#endif

/* the menu's RATE, VSYNC and VRR, at once: mvc2.cfg's rate (not netplay's, nor a test run's), then vsync and the
   pacing judged again */
void pacing_changed(void) {
    if (frame_rate > 0 && !netting()) {
        frame_rate = config_rate();
        snd_set_rate(frame_rate);
    }
#ifdef MVC2_SDL3
    if (renderer != NULL) {
        vsync_trial = VSYNC_TRUSTED;
        vsync_on = -1;
        set_vsync();
    }
#endif
}

int vsync_now(void) {
#ifdef MVC2_SDL3
    return vsync_on;
#else
    return 1;
#endif
}

int vrr_now(void) {
#ifdef MVC2_SDL3
    return sync_mode == SYNC_VRR ? 1 : sync_mode == SYNC_LOCKED ? 0 : -1;
#else
    return -1;
#endif
}

static int scaling;     /* 0 aspect, 1 integer, 2 stretch */
static int scale_given; /* by mvc2.cfg or F10, else set_scaling's choice */
static void set_scaling(void);

#ifdef MVC2_SDL3
static SDL_GPUTexture* gpu_wrapped;     /* gpu_screen's */
static int gpu_wrapped_w, gpu_wrapped_h;
static int gpu_one_to_one;  /* the frame shown pixel for pixel, in the middle of the window */

/* the GPU's picture settings from mvc2.cfg: resolution (auto or 1 to 12, 4.2 say), aa (1 to 4), sprites, hud */
static float view_res;
static int view_aa = 1, view_sprites = RD_SPRITES_SHARP, view_hud = RD_HUD_ARCADE, view_grid;
static const char* const sprite_names[] = { "arcade", "sharp", "pixel", "smooth", "texel" };
static const char* const hud_names[] = { "sharp", "smooth", "arcade" };

void view_settings(void) {
    const char* r = config_get("resolution");
    const char* a = config_get("aa");
    const char* sp = config_get("sprites");
    const char* hud = config_get("hud");
    const char* grid = config_get("texel_grid");
    int i;
    view_res = r != NULL && atof(r) >= 1 ? (float)atof(r) : 0;
    view_aa = a != NULL && atoi(a) > 0 ? atoi(a) : 1;
    view_aa = view_aa > 4 ? 4 : view_aa;
    view_sprites = RD_SPRITES_SHARP;
    for (i = 0; i < (int)(sizeof sprite_names / sizeof sprite_names[0]); i++) {
        if (sp != NULL && strcmp(sp, sprite_names[i]) == 0) {
            view_sprites = i;
        }
    }
    view_grid = grid == NULL || strcmp(grid, "object") != 0;
    view_hud = RD_HUD_ARCADE;
    for (i = 0; i < (int)(sizeof hud_names / sizeof hud_names[0]); i++) {
        if (hud != NULL && strcmp(hud, hud_names[i]) == 0) {
            view_hud = i;
        }
    }
    if (renderer != NULL) {
        set_scaling();
    }
}

/* the game's picture's size in the window, in pixels */
static void view_size(int* w, int* h) {
    SDL_FRect r;
    *w = *h = 0;
    if (SDL_GetRenderLogicalPresentationRect(renderer, &r) && r.w >= 1 && r.h >= 1) {
        *w = (int)(r.w + 0.5f), *h = (int)(r.h + 0.5f);
    }
}

/* rd_gpu_view's resolution and aa, and the size the frame is shown at (w by h); 1 when shown pixel for pixel */
static int view_args(float* res, int* aa, int* w, int* h) {
    view_size(w, h);
    *res = view_res, *aa = view_aa;
    if (view_sprites == RD_SPRITES_TEXEL && scaling == 1) {
        /* texel sprites in whole pixels: 2688 by 2016 when it fits, 7 by 9 to a character's pixel, else the largest
           whole multiple of 640 by 480; each shown pixel for pixel */
        int ow, oh, fw, fh;
        SDL_GetRenderOutputSize(renderer, &ow, &oh);
        if (*res <= 0) {
            int k = oh / RD_HEIGHT < ow / RD_WIDTH ? oh / RD_HEIGHT : ow / RD_WIDTH;
            *res = ow >= 2688 && oh >= 2016 ? 4.2f : k < 1 ? 1 : (float)k;
        }
        fh = 3 * (int)(RD_HEIGHT * *res / 3 + 0.5f), fw = fh / 3 * 4;
        *res *= view_aa < 1 ? 1 : view_aa, *aa = 1;
        if (fw <= ow && fh <= oh) {
            *w = fw, *h = fh;
            return 1;
        }
    }
    return 0;
}

/* the OpenGL renderer's: resolution times the game's 640 by 480, or (auto) enough for h; no aa */
static void gl_size(int h, int* fw, int* fh) {
    float k = view_res > 0 ? view_res : h <= 0 ? 1 : (float)((h + RD_HEIGHT - 1) / RD_HEIGHT);
    k = k < 1 ? 1 : k > RD_GPU_MAX_SCALE ? RD_GPU_MAX_SCALE : k;
    *fh = 3 * (int)(RD_HEIGHT * k / 3 + 0.5f), *fw = *fh / 3 * 4;
}

void view_drawn(int* fw, int* fh) {
    float res;
    int aa, w, h;
    if (glr) {
        view_size(&w, &h);
        gl_size(h, fw, fh);
        return;
    }
    view_args(&res, &aa, &w, &h);
    rd_gpu_view_size(res, aa, h, view_sprites, fw, fh);
}

/* the frame drawn by OpenGL, shown nearest when at the picture's size and filtered when not */
static SDL_Texture* gl_picture(void) {
    SDL_Texture* t;
    int w, h, fw, fh;
    view_size(&w, &h);
    gl_size(h, &fw, &fh);
    t = gl_frame(renderer, fw, fh);
    if (t == NULL) {
        return screen;
    }
    SDL_SetTextureScaleMode(t, fh == h || h <= 0 ? SDL_SCALEMODE_NEAREST : SDL_SCALEMODE_LINEAR);
    return t;
}

static SDL_Texture* gpu_frame(void) {
    SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(gpu);
    SDL_GPUTexture* t;
    float res;
    int aa, w, h;
    if (cmd == NULL) {
        return gpu_screen;
    }
    gpu_one_to_one = view_args(&res, &aa, &w, &h);
    rd_gpu_view(res, aa, w, h, view_sprites);
    rd_gpu_hud(view_hud);
    rd_gpu_texel_grid(view_grid);
    t = rd_gpu_end_frame(cmd);
    rd_gpu_submit(cmd);
    rd_gpu_frame_size(&w, &h);
    if (gpu_screen != NULL && (t != gpu_wrapped || w != gpu_wrapped_w || h != gpu_wrapped_h)) {
        SDL_DestroyTexture(gpu_screen);
        gpu_screen = NULL;
    }
    if (gpu_screen == NULL && t != NULL) {
        SDL_PropertiesID props = SDL_CreateProperties();
        SDL_SetNumberProperty(props, SDL_PROP_TEXTURE_CREATE_FORMAT_NUMBER, SDL_PIXELFORMAT_ABGR8888);
        SDL_SetNumberProperty(props, SDL_PROP_TEXTURE_CREATE_ACCESS_NUMBER, SDL_TEXTUREACCESS_STATIC);
        SDL_SetNumberProperty(props, SDL_PROP_TEXTURE_CREATE_WIDTH_NUMBER, w);
        SDL_SetNumberProperty(props, SDL_PROP_TEXTURE_CREATE_HEIGHT_NUMBER, h);
        SDL_SetPointerProperty(props, SDL_PROP_TEXTURE_CREATE_GPU_TEXTURE_POINTER, t);
        gpu_screen = SDL_CreateTextureWithProperties(renderer, props);
        SDL_DestroyProperties(props);
        if (gpu_screen != NULL) {
            SDL_SetTextureScaleMode(gpu_screen, SDL_SCALEMODE_NEAREST);
            SDL_SetTextureBlendMode(gpu_screen, SDL_BLENDMODE_NONE);    /* the frame's alpha isn't shown */
        }
        gpu_wrapped = t, gpu_wrapped_w = w, gpu_wrapped_h = h;
    }
    return gpu_screen;
}
#endif

/* F3: the game's and the drawing's time a frame, and the frame rate, averaged over half a second */
enum { TIMES_W = 240, TIMES_H = 12 };
static int times_on;
static SDL_Texture *times_tex, *stats_tex;
static Uint64 game_ticks, draw_ticks, present_ticks, times_start;
static unsigned times_frames;

static void times_update(void) {
    static uint32_t text[TIMES_W * TIMES_H];
    char line[64];
    double freq = (double)SDL_GetPerformanceFrequency();
    Uint64 now = SDL_GetPerformanceCounter();
    int i;
    if (times_start == 0) {
        game_ticks = draw_ticks = 0, times_frames = 0, times_start = now;
        return;
    }
    if (now - times_start < freq / 2) {
        return;
    }
    snprintf(line, sizeof line, "GAME %5.1f MS  DRAW %5.1f MS  %5.1f FPS", game_ticks * 1000.0 / freq / times_frames,
             draw_ticks * 1000.0 / freq / times_frames, times_frames * freq / (now - times_start));
    game_ticks = draw_ticks = 0, times_frames = 0, times_start = now;
    if (times_tex == NULL) {
        times_tex = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, TIMES_W, TIMES_H);
        if (times_tex == NULL) {
            return;
        }
        SDL_SetTextureBlendMode(times_tex, SDL_BLENDMODE_BLEND);
#ifdef MVC2_SDL3
        SDL_SetTextureScaleMode(times_tex, SDL_SCALEMODE_NEAREST);
#endif
    }
    for (i = 0; i < TIMES_W * TIMES_H; i++) {
        text[i] = 0xA0000000u;
    }
    menu_text(text, TIMES_W, TIMES_H, 3, 2, line, 0xFFFFFFFFu, 1);
    SDL_UpdateTexture(times_tex, NULL, text, TIMES_W * 4);
}

#ifdef MVC2_NETPLAY
/* A match's names, ping, frames rolled back and delay (net_stats.c), drawn as large as the window needs, so the small
   letters stay sharp */
enum { STATS_MOST = 6 };
static int stats_now;       /* the frame shown is the match's, not a page */
static Uint64 stats_next;   /* when the numbers are next read */

static int stats_scale(void) {
    int k = 2;
#ifdef MVC2_SDL3
    SDL_FRect r;
    if (SDL_GetRenderLogicalPresentationRect(renderer, &r)) {
        float by = r.w / RD_WIDTH > r.h / RD_HEIGHT ? r.w / RD_WIDTH : r.h / RD_HEIGHT;
        k = (int)SDL_ceilf(by - 0.01f);
    }
#endif
    return k < 1 ? 1 : k > STATS_MOST ? STATS_MOST : k;
}

static void stats_side(int k, int side, int x) {
#ifdef MVC2_SDL3
    SDL_FRect from = { (float)(side * STATS_SIDE * k), 0, (float)(STATS_SIDE * k), (float)(STATS_H * k) };
    SDL_FRect to = { (float)x, 0, (float)STATS_SIDE, (float)STATS_H };
    SDL_RenderTexture(renderer, stats_tex, &from, &to);
#else
    SDL_Rect from = { side * STATS_SIDE * k, 0, STATS_SIDE * k, STATS_H * k }, to = { x, 0, STATS_SIDE, STATS_H };
    SDL_RenderCopy(renderer, stats_tex, &from, &to);
#endif
}

static void stats_draw(void) {
    static uint32_t px[STATS_W * STATS_H * STATS_MOST * STATS_MOST];
    static int made;
    int k = stats_scale(), fresh = 0, at, of;
    if (!stats_now || !net_stats_shown()) {
        return;
    }
    if (stats_tex != NULL && k != made) {
        SDL_DestroyTexture(stats_tex);
        stats_tex = NULL;
    }
    if (stats_tex == NULL) {
        stats_tex = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, STATS_W * k,
                                      STATS_H * k);
        if (stats_tex == NULL) {
            return;
        }
        SDL_SetTextureBlendMode(stats_tex, SDL_BLENDMODE_BLEND);
        made = k, fresh = 1;
    }
    if (fresh || SDL_GetTicks() >= stats_next || net_watch_progress(&at, &of)) {
        stats_next = SDL_GetTicks() + 500;   /* twice a second, so the numbers can be read */
        if (net_stats_read() || fresh) {
            net_stats_paint(px, k);
            SDL_UpdateTexture(stats_tex, NULL, px, STATS_W * k * 4);
        }
    }
    stats_side(k, 0, STATS_X);
    stats_side(k, 1, RD_WIDTH - STATS_X - STATS_SIDE);
}
#endif

#ifdef MVC2_SDL3
/* the game's picture as the window shows it, at r in the window's pixels, each of the 640 by 480 the average of the
   window's pixels whose centres are in it, saved as window_shot */
static void shot_window(const SDL_FRect* r) {
    static uint32_t shot[RD_WIDTH * RD_HEIGHT];
    SDL_Surface *s, *c = NULL;
    double sx = r->w / RD_WIDTH, sy = r->h / RD_HEIGHT;
    int x, y, i, j;
    SDL_SetRenderLogicalPresentation(renderer, 0, 0, SDL_LOGICAL_PRESENTATION_DISABLED);
    s = SDL_RenderReadPixels(renderer, NULL);
    set_scaling();
    if (s != NULL) {
        c = SDL_ConvertSurface(s, SDL_PIXELFORMAT_ARGB8888);
        SDL_DestroySurface(s);
    }
    if (c == NULL) {
        host_log("shot %s: %s", window_shot, SDL_GetError());
        return;
    }
    for (y = 0; y < RD_HEIGHT; y++) {
        int y0 = (int)ceil(r->y + y * sy - 0.5), y1 = (int)ceil(r->y + (y + 1) * sy - 0.5);
        y0 = y0 < 0 ? 0 : y0, y1 = y1 > c->h ? c->h : y1;
        for (x = 0; x < RD_WIDTH; x++) {
            int x0 = (int)ceil(r->x + x * sx - 0.5), x1 = (int)ceil(r->x + (x + 1) * sx - 0.5);
            uint32_t sum[3] = { 0, 0, 0 }, n;
            x0 = x0 < 0 ? 0 : x0, x1 = x1 > c->w ? c->w : x1;
            n = (uint32_t)((x1 - x0) * (y1 - y0));
            for (j = y0; j < y1; j++) {
                const uint32_t* p = (const uint32_t*)((const uint8_t*)c->pixels + (size_t)j * c->pitch);
                for (i = x0; i < x1; i++) {
                    sum[0] += p[i] >> 16 & 255, sum[1] += p[i] >> 8 & 255, sum[2] += p[i] & 255;
                }
            }
            /* the window shows no alpha */
            shot[y * RD_WIDTH + x] = n == 0 ? 0xFF000000u : 0xFF000000u | (sum[0] + n / 2) / n << 16 |
                                                                (sum[1] + n / 2) / n << 8 | (sum[2] + n / 2) / n;
        }
    }
    SDL_DestroySurface(c);
    save_bmp(window_shot, shot, RD_WIDTH, RD_HEIGHT);
}
#endif

/* in netplay a late frame isn't shown, so that it doesn't wait for the vsync: the time a stall cost is made up,
   and the side that fell behind catches up. Every fourth late frame in a row is shown all the same, so that a long
   catch-up doesn't freeze the picture */
static int page_now;    /* a page of the front's own (page_show): drawn once, so never left out */

static int shown_now(int late) {
    static int unshown;
    if (page_now || !late || !netting() || holds_only() || unshown >= 3) {
        unshown = 0;
        return 1;
    }
    unshown++;
    diag_unshown();
    return 0;
}

/* t, and over (a 640 by 480 layer, or NULL) on top of it in the same place */
static void show_over(SDL_Texture* t, SDL_Texture* over) {
    int unseen;
#ifdef MVC2_SDL3
    SDL_FRect r = { 0, 0, 0, 0 };
#endif
    SDL_RenderClear(renderer);
#ifdef MVC2_SDL3
    /* the GPU's frame drawn at the window's size, pixel for pixel; the 640 by 480 screens (the test menu) scaled as
       ever */
    if (gpu && gpu_one_to_one && t != NULL && t != screen) {
        int ow, oh;
        SDL_SetRenderLogicalPresentation(renderer, 0, 0, SDL_LOGICAL_PRESENTATION_DISABLED);
        SDL_GetRenderOutputSize(renderer, &ow, &oh);
        r.w = (float)t->w, r.h = (float)t->h, r.x = (float)((ow - t->w) / 2), r.y = (float)((oh - t->h) / 2);
        SDL_RenderTexture(renderer, t, NULL, &r);
        if (over != NULL) {
            SDL_RenderTexture(renderer, over, NULL, &r);
        }
        set_scaling();
    } else {
        SDL_GetRenderLogicalPresentationRect(renderer, &r);
        SDL_RenderTexture(renderer, t, NULL, NULL);
        if (over != NULL) {
            SDL_RenderTexture(renderer, over, NULL, NULL);
        }
    }
#else
    (void)over;
    SDL_RenderTexture(renderer, t, NULL, NULL);
#endif
#ifdef MVC2_NETPLAY
    stats_draw();
#endif
    if (times_on && times_tex != NULL) {
        render_at(renderer, times_tex, 4, 4, TIMES_W, TIMES_H);
    }
#ifdef MVC2_SDL3
    if (window_shot[0] != 0) {
        shot_window(&r);
        window_shot[0] = 0;
    }
#endif
    unseen = 0;
#ifdef MVC2_NETPLAY
    unseen = stats_now && net_watch_paused();   /* a watched match on its way to its pause: that's shown next */
#endif
    if (shown_now(pace()) && !unseen) {
        SDL_RenderPresent(renderer);
    }
#ifdef MVC2_SDL3
    watch_vsync();
#endif
}

static void show(SDL_Texture* t) {
    show_over(t, NULL);
}

static Uint64 fl_draw;     /* MVC2_FRAMELOG */
static uint32_t fl_hash;

#ifdef MVC2_NETPLAY
/* MVC2_REPLAY_PICTURES=file: a hash of each picture of a match watched, by its frame (renderer = soft), to compare one
   played through with one moved about in (tools/maint/replays.sh) */
static void watch_picture(void) {
    static FILE* f;
    uint32_t h = 2166136261u;
    int i;
    if (getenv("MVC2_REPLAY_PICTURES") == NULL || !net_watching() || gpu || glr) {
        return;
    }
    if (f == NULL && (f = fopen(getenv("MVC2_REPLAY_PICTURES"), "w")) == NULL) {
        return;
    }
    for (i = 0; i < RD_WIDTH * RD_HEIGHT; i++) {
        h = (h ^ frame[i]) * 16777619u;
    }
    fprintf(f, "%u %08X\n", presented, (unsigned)h);
}
#endif

void host_present(void) {
    SDL_Texture* t = screen;
    Uint64 start = SDL_GetPerformanceCounter();
    diag_at(DIAG_PRESENT);
#ifdef MVC2_SDL3
    if (gpu) {
        t = gpu_frame();
        frame_read = 0;
    } else if (glr) {
        t = gl_picture();
        frame_read = 0;
    } else
#endif
    {
        rd_end_frame(frame, RD_WIDTH);
    }
    rd_begin_frame();
    presented++;
#ifdef MVC2_NETPLAY
    if (net_watching() && getenv("MVC2_FRAMES") != NULL) {
        presented = net_watch_frame();      /* the same number for the same picture, wherever it was moved to */
    }
#endif
    screenshot();
    if (!gpu && !glr) {
        SDL_UpdateTexture(screen, NULL, frame, RD_WIDTH * 4);
    }
#ifdef MVC2_NETPLAY
    watch_picture();
#endif
    if (getenv("MVC2_FRAMELOG")) {
        uint32_t h = 2166136261u;
        int i;
        for (i = 0; i < RD_WIDTH * RD_HEIGHT; i += 7) {
            h = (h ^ frame[i]) * 16777619u;
        }
        fl_hash = h;
    }
    draw_ticks += SDL_GetPerformanceCounter() - start;
    fl_draw = SDL_GetPerformanceCounter() - start;
    times_frames++;
    if (times_on) {
        times_update();
    }
    {
        Uint64 drawn = SDL_GetPerformanceCounter();
        double ms = 1000.0 / (double)SDL_GetPerformanceFrequency();
#ifdef MVC2_NETPLAY
        stats_now = 1;
        show(t);
        stats_now = 0;
#else
        show(t);
#endif
        present_ticks += SDL_GetPerformanceCounter() - start;
        diag_shown(frame_rate, (double)(drawn - start) * ms, (double)(SDL_GetPerformanceCounter() - drawn) * ms);
    }
    diag_at(DIAG_GAME);
}

#ifdef MVC2_SDL3
#define FULLSCREEN SDL_WINDOW_FULLSCREEN    /* at the desktop's size */
#else
#define FULLSCREEN SDL_WINDOW_FULLSCREEN_DESKTOP
#endif

static const char* const scalings[] = { "aspect", "integer", "stretch" };
static int keep_settings;

static void set_scaling(void) {
    int w, h, small;
#ifdef MVC2_SDL3
    static const SDL_RendererLogicalPresentation mode[] = { SDL_LOGICAL_PRESENTATION_LETTERBOX,
                                                           SDL_LOGICAL_PRESENTATION_INTEGER_SCALE,
                                                           SDL_LOGICAL_PRESENTATION_STRETCH };
    SDL_GetRenderOutputSize(renderer, &w, &h);     /* the window's, not the picture's in it */
    if (!scale_given) {
        /* texel sprites full screen: 2688 by 2016 shown pixel for pixel where it fits */
        scaling = view_sprites == RD_SPRITES_TEXEL && (SDL_GetWindowFlags(window) & FULLSCREEN) && w >= 2688 && h >= 2016;
    }
    small = w < RD_WIDTH || h < RD_HEIGHT;
    SDL_SetRenderLogicalPresentation(renderer, RD_WIDTH, RD_HEIGHT, mode[scaling == 1 && small ? 0 : scaling]);
#else
    SDL_GetRendererOutputSize(renderer, &w, &h);
    small = w < RD_WIDTH || h < RD_HEIGHT;
    SDL_RenderSetLogicalSize(renderer, scaling == 2 ? 0 : RD_WIDTH, scaling == 2 ? 0 : RD_HEIGHT);
    SDL_RenderSetIntegerScale(renderer, scaling == 1 && !small);
#endif
}

/* the largest whole multiple of 640 by 480 in nine tenths of the desktop */
static void first_size(int* w, int* h) {
    SDL_Rect r;
    int k = 2;
#ifdef MVC2_SDL3
    if (SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &r)) {
#else
    if (SDL_GetDisplayUsableBounds(0, &r) == 0) {
#endif
        k = r.w * 9 / 10 / RD_WIDTH < r.h * 9 / 10 / RD_HEIGHT ? r.w * 9 / 10 / RD_WIDTH : r.h * 9 / 10 / RD_HEIGHT;
        k = k < 1 ? 1 : k;
    }
    *w = RD_WIDTH * k, *h = RD_HEIGHT * k;
}

#ifdef MVC2_SDL3
/* SDL_GPU's renderer; when a step fails, nothing is kept */
static int open_gpu(void) {
    /* Vulkan first: Direct3D 12 makes each new texture and buffer on its own, and a hyper combo's can stall a
       frame by 20 ms or more, enough to run the sound dry */
    static const char* const drivers[] = { "vulkan", NULL };
    int i;
    for (i = 0; i < 2; i++) {
        gpu = SDL_CreateGPUDevice(RD_GPU_SHADER_FORMATS | SDL_GPU_SHADERFORMAT_DXIL | SDL_GPU_SHADERFORMAT_SPIRV |
                                      SDL_GPU_SHADERFORMAT_MSL, false, drivers[i]);
        if (gpu != NULL) {
            if (rd_gpu_init(gpu)) {
                renderer = SDL_CreateGPURenderer(gpu, window);
                if (renderer != NULL) {
                    host_log("renderer: gpu (%s, %s)", SDL_GetGPUDeviceDriver(gpu), SDL_GetCurrentVideoDriver());
                    return 1;
                }
            }
            rd_gpu_quit();
            SDL_DestroyGPUDevice(gpu);
            gpu = NULL;
        }
    }
    host_log("renderer: no gpu (%s)", SDL_GetError());
    return 0;
}

/* the OpenGL renderer (gl_sdl.c) */
static int open_gl(void) {
    renderer = gl_open(window);
    glr = renderer != NULL;
    if (glr) {
        host_log("renderer: gl (%s, %s)", gl_name(), SDL_GetCurrentVideoDriver());
    } else {
        host_log("renderer: no gl (%s)", SDL_GetError());
    }
    return glr;
}

/* rd_gpu.c's state starts again with the other program */
static void gpu_restart(int stop) {
    static int stopped;
    if (!gpu || stop == stopped) {
        return;
    }
    stopped = stop;
    if (stop) {
        SDL_DestroyTexture(gpu_screen);
        gpu_screen = NULL;
        rd_gpu_quit();
    } else if (!rd_gpu_init(gpu)) {
        host_log("rd_gpu: could not start again");
    }
}
#else
#define gpu_restart(stop)
#endif

/* want: RENDERER_GPU tries SDL_GPU, then OpenGL; RENDERER_GL OpenGL; and where those fail, or RENDERER_SOFT, rd_soft
   draws, shown by SDL's own renderer */
static int make_renderer(int want) {
#ifdef MVC2_SDL3
    int up = want == RENDERER_GPU && open_gpu();
    up = up || (want != RENDERER_SOFT && open_gl());
    if (!up) {
        host_log("renderer: soft%s", want == RENDERER_SOFT ? " (as asked)" : "");
    }
    if (renderer == NULL) {
        renderer = SDL_CreateRenderer(window, NULL);
    }
    if (renderer == NULL) {
        return 0;
    }
    vsync_on = -1;
    set_vsync();
#else
    (void)want;
    renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (renderer == NULL) {
        return 0;
    }
#endif
    screen = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, RD_WIDTH, RD_HEIGHT);
    SDL_SetTextureBlendMode(screen, SDL_BLENDMODE_NONE);
#ifdef MVC2_SDL3
    SDL_SetTextureScaleMode(screen, SDL_SCALEMODE_NEAREST);     /* SDL3's default is linear */
    layer = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, RD_WIDTH, RD_HEIGHT);
    if (layer != NULL) {
        SDL_SetTextureBlendMode(layer, SDL_BLENDMODE_BLEND);
        SDL_SetTextureScaleMode(layer, SDL_SCALEMODE_NEAREST);
    }
#endif
    set_scaling();
    return screen != NULL;
}

int renderer_gpu(void) {
    return gpu != 0;
}

int renderer_kind(void) {
    return gpu ? RENDERER_GPU : glr ? RENDERER_GL : RENDERER_SOFT;
}

/* the renderer closed, with what it holds */
static void close_renderer(void) {
#ifdef MVC2_SDL3
    SDL_Texture** own[] = { &times_tex, &stats_tex, &screen, &gpu_screen, &layer };
    size_t i;
    for (i = 0; i < sizeof own / sizeof own[0]; i++) {
        if (*own[i] != NULL) {
            SDL_DestroyTexture(*own[i]);
            *own[i] = NULL;
        }
    }
    if (glr) {
        gl_close(renderer);
        glr = 0;
    }
    SDL_DestroyRenderer(renderer);
    renderer = NULL;
    if (gpu != NULL) {
        rd_gpu_quit();
        SDL_DestroyGPUDevice(gpu);
        gpu = NULL;
    }
#endif
}

#if defined(MVC2_SDL3) && defined(_WIN32)
/* Windows gives Vulkan and Direct3D no swapchain in a window that OpenGL has drawn in after one of theirs (access
   denied), so the renderer after OpenGL gets a new window, as SDL gives OpenGL itself: the same place, size and
   full screen */
static void window_again(void) {
    SDL_Window* old = window;
    SDL_Window* made;
    int kind = fullscreen_kind(), x, y, w, h;
    if (kind != FULL_OFF) {
        SDL_SetWindowFullscreen(old, false);
        SDL_SyncWindow(old);
    }
    SDL_GetWindowPosition(old, &x, &y);
    SDL_GetWindowSize(old, &w, &h);
    made = SDL_CreateWindow(SDL_GetWindowTitle(old), w, h, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIDDEN |
                                                               (SDL_GetWindowFlags(old) & SDL_WINDOW_MAXIMIZED));
    if (made != NULL) {
        SDL_SetWindowMinimumSize(made, RD_WIDTH / 2, RD_HEIGHT / 2);
        SDL_SetWindowPosition(made, x, y);
        SDL_DestroyWindow(old);
        window = made;
    }
    if (kind != FULL_OFF) {
        fullscreen_set(kind);
    }
    SDL_ShowWindow(window);
    SDL_RaiseWindow(window);
    SDL_SyncWindow(window);
}
#else
#define window_again()
#endif

int renderer_set(int want) {
#ifdef MVC2_SDL3
    int was_gl = glr;
    if (want == renderer_kind()) {
        return want;
    }
    read_frame();
    close_renderer();
    if (was_gl) {
        window_again();
    }
    if (!make_renderer(want)) {
        host_log("no renderer: %s", SDL_GetError());
    }
    if (was_gl || glr) {
        SDL_ResetKeyboard();    /* a new window: a key let go meanwhile may have told the old one */
    }
    frame_read = 1;     /* frame holds the last picture */
    return renderer_kind();
#else
    (void)want;
    return RENDERER_SOFT;
#endif
}

/* full screen: FULL_DESKTOP a window over the whole display at the desktop's mode, FULL_EXCLUSIVE a display mode of
   its own (SDL3's; SDL restores the desktop's when the window goes, loses the focus or is minimized); full_kind is
   the one Alt+Enter goes to */
static int full_kind = FULL_DESKTOP;

static int full_named(const char* v) {
    return v == NULL                                                       ? -1
           : strcmp(v, "off") == 0 || strcmp(v, "no") == 0                 ? FULL_OFF
           : strcmp(v, "desktop") == 0 || strcmp(v, "yes") == 0            ? FULL_DESKTOP
           : strcmp(v, "exclusive") == 0                                   ? FULL_EXCLUSIVE
                                                                           : -1;
}

int fullscreen_kind(void) {
    return !(SDL_GetWindowFlags(window) & FULLSCREEN) ? FULL_OFF
#ifdef MVC2_SDL3
           : SDL_GetWindowFullscreenMode(window) != NULL ? FULL_EXCLUSIVE
#endif
                                                         : FULL_DESKTOP;
}

#ifdef MVC2_SDL3
/* the exclusive mode: the desktop's size, at the most refreshes a frame of the game's 59.94 Hz that a whole number
   divides (240 or 120 Hz, nearest a multiple: 59.94 before 60), or at 60 alone with mvc2.cfg's refresh = 60; the
   desktop's own mode when none is */
static int exclusive_mode(SDL_DisplayMode* out) {
    SDL_DisplayID d = SDL_GetDisplayForWindow(window);
    const SDL_DisplayMode* desk = SDL_GetDesktopDisplayMode(d);
    const char* r = config_get("refresh");
    int only60 = r != NULL && strcmp(r, "60") == 0, n = 0, i, best_k = 0;
    float best_off = 1;
    SDL_DisplayMode** modes;
    if (desk == NULL) {
        return 0;
    }
    *out = *desk;
    modes = SDL_GetFullscreenDisplayModes(d, &n);
    for (i = 0; modes != NULL && i < n; i++) {
        const SDL_DisplayMode* m = modes[i];
        float k = m->refresh_rate / (float)(27000000.0 / (858.0 * 525.0));
        int whole = (int)(k + 0.5f);
        float off = fabsf(k - (float)whole) / (float)(whole > 0 ? whole : 1);
        if (m->w != desk->w || m->h != desk->h || whole < 1 || off > 0.005f || (only60 && whole != 1)) {
            continue;
        }
        if (whole > best_k || (whole == best_k && off < best_off)) {
            *out = *m, best_k = whole, best_off = off;
        }
    }
    SDL_free(modes);
    return 1;
}
#endif

static const char* const full_names[] = { "off", "desktop", "exclusive" };

/* kind (FULL_OFF, _DESKTOP or _EXCLUSIVE), kept in mvc2.cfg unless a test run's: fullscreen the state, and
   fullscreen_kind the kind last asked for, which Alt+Enter goes to from a window, at the next start too */
void fullscreen_set(int kind) {
    int asked = kind;
#ifdef MVC2_SDL3
    SDL_DisplayMode m;
    if (kind == FULL_EXCLUSIVE && strcmp(SDL_GetCurrentVideoDriver(), "wayland") == 0) {
        host_log("fullscreen: Wayland has no exclusive mode; the desktop's");
        kind = FULL_DESKTOP;
    }
    if (kind == FULL_EXCLUSIVE && exclusive_mode(&m)) {
        if (!SDL_SetWindowFullscreenMode(window, &m)) {
            host_log("fullscreen: no exclusive mode (%s); the desktop's", SDL_GetError());
            kind = FULL_DESKTOP;
        } else {
            host_log("fullscreen: exclusive, %d by %d at %.2f Hz", m.w, m.h, m.refresh_rate);
        }
    }
    if (kind != FULL_EXCLUSIVE) {
        SDL_SetWindowFullscreenMode(window, NULL);
    }
    SDL_SetWindowFullscreen(window, kind != FULL_OFF);
#else
    SDL_SetWindowFullscreen(window, kind != FULL_OFF ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
#endif
    full_kind = asked != FULL_OFF ? asked : full_kind;
#ifdef MVC2_SDL3
    sync_judge();
#endif
    if (keep_settings) {
        const char* was = config_get("fullscreen_kind");
        config_set("fullscreen", full_names[asked]);     /* as asked: exclusive again where it can be */
        if (asked != FULL_OFF && (was == NULL || strcmp(was, full_names[asked]) != 0)) {
            config_set("fullscreen_kind", full_names[asked]);
        }
    }
}

/* the desktop's mode back however the game ends: at exit, and (where the system doesn't, as X11) on a crash */
static void full_restore(void) {
    if (window != NULL && SDL_WasInit(SDL_INIT_VIDEO) && (SDL_GetWindowFlags(window) & FULLSCREEN)) {
        SDL_SetWindowFullscreen(window, 0);
    }
}

#ifndef _WIN32
#include <signal.h>
static void full_crash(int sig) {
    diag_fatal(sig);
    full_restore();
    signal(sig, SIG_DFL);
    raise(sig);
}
#endif

/* SDL's own messages, into the log */
static void sdl_said(void* data, int category, SDL_LogPriority priority, const char* message) {
    (void)data, (void)category, (void)priority;
    host_log("SDL: %s", message);
}

/* sizes in pixels, so a whole multiple stays sharp at any display scaling */
static int open_window(void) {
    const char* size = config_get("window");
    const char* full = config_get("fullscreen");
    const char* scale = config_get("scale");
    const char* r;
    int w, h, i, kind;
    keep_settings = getenv("MVC2_FRAMES") == NULL;
    if (!keep_settings) {
        full = NULL;
    } else if (full == NULL && getenv("GAMESCOPE_WAYLAND_DISPLAY") != NULL) {
        /* Steam's Game Mode scales a window up to the screen: full screen unless mvc2.cfg says */
        full = "desktop";
    }
    full = getenv("MVC2_FULLSCREEN") != NULL ? getenv("MVC2_FULLSCREEN") : full;
    kind = full_named(full) < 0 ? FULL_OFF : full_named(full);
    full_kind = full_named(config_get("fullscreen_kind")) > FULL_OFF ? full_named(config_get("fullscreen_kind"))
                                                                     : full_kind;
    if (size == NULL || sscanf(size, "%dx%d", &w, &h) != 2) {
        first_size(&w, &h);
    }
    w = w < RD_WIDTH / 2 ? RD_WIDTH / 2 : w;
    h = h < RD_HEIGHT / 2 ? RD_HEIGHT / 2 : h;
#ifdef MVC2_SDL3
    /* hidden until full screen is set, so a window doesn't show first */
    window = SDL_CreateWindow(game_title(), w, h, SDL_WINDOW_RESIZABLE | (kind != FULL_OFF ? SDL_WINDOW_HIDDEN : 0));
    if (window == NULL) {
        return 0;
    }
    SDL_SetWindowMinimumSize(window, RD_WIDTH / 2, RD_HEIGHT / 2);
    if (kind != FULL_OFF) {
        fullscreen_set(kind);
        SDL_ShowWindow(window);
        SDL_SyncWindow(window);
    }
#else
    window = SDL_CreateWindow(game_title(), SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, w, h,
                              SDL_WINDOW_RESIZABLE | (kind != FULL_OFF ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0));
    if (window == NULL) {
        return 0;
    }
    SDL_SetWindowMinimumSize(window, RD_WIDTH / 2, RD_HEIGHT / 2);
#endif
    full_kind = kind != FULL_OFF ? kind : full_kind;
    atexit(full_restore);
#ifndef _WIN32
    signal(SIGSEGV, full_crash);
    signal(SIGABRT, full_crash);
    signal(SIGBUS, full_crash);     /* not SIGFPE: that is host_divzero_install's, a division by zero giving 0 */
#endif
    for (i = 0; i < 3; i++) {
        if (scale != NULL && strcmp(scale, scalings[i]) == 0) {
            scaling = i, scale_given = 1;
        }
    }
    /* the GPU (or OpenGL) unless mvc2.cfg says soft or gl; a test run draws by rd_soft.c's rules unless it says gpu
       or gl */
    r = config_get("renderer");
    return make_renderer(r == NULL ? (test_run ? RENDERER_SOFT : RENDERER_GPU)
                         : strcmp(r, "soft") == 0 ? RENDERER_SOFT
                         : strcmp(r, "gl") == 0   ? RENDERER_GL
                                                  : RENDERER_GPU);
}

/* 1 when the window took the event */
static int window_key(const SDL_Event* e) {
    if (window_resized(e)) {
        set_scaling();
#ifdef MVC2_SDL3
        if (e->type == SDL_EVENT_WINDOW_ENTER_FULLSCREEN || e->type == SDL_EVENT_WINDOW_LEAVE_FULLSCREEN) {
            sync_judge();
        }
#endif
        return 0;
    }
#ifdef MVC2_SDL3
    if (e->type == SDL_EVENT_WINDOW_DISPLAY_CHANGED || e->type == SDL_EVENT_DISPLAY_CURRENT_MODE_CHANGED) {
        vsync_trial = VSYNC_TRUSTED;   /* another display, or another mode: judged again */
        set_vsync();
        return 0;
    }
#endif
    if (e->type != SDL_EVENT_KEY_DOWN || e->key.repeat) {
        return 0;
    }
    if (key_sym(e) == SDLK_F11 || (key_sym(e) == SDLK_RETURN && key_alt(e))) {
        fullscreen_set(fullscreen_kind() == FULL_OFF ? full_kind : FULL_OFF);
        return 1;
    }
    if (key_sym(e) == SDLK_F3) {
#ifdef MVC2_NETPLAY
        if (net_play()) {
            net_opt_stats_turn(1);      /* a match's F3 is its names and connection */
            stats_next = 0;
            return 1;
        }
#endif
        times_on = !times_on;
        times_start = 0;
        return 1;
    }
    if (key_sym(e) == SDLK_F4 && !key_alt(e)) {
        custom_color_turn(1);
        return 1;
    }
    if (key_sym(e) == SDLK_F10) {
        scaling = (scaling + 1) % 3, scale_given = 1;
        set_scaling();
        if (keep_settings) {
            config_set("scale", scalings[scaling]);
        }
        return 1;
    }
    return 0;
}

static void save_window(void) {
    char size[32];
    const char* was = config_get("window");
    int w, h;
    if (!keep_settings || (SDL_GetWindowFlags(window) & (FULLSCREEN | SDL_WINDOW_MAXIMIZED))) {
        return;
    }
    SDL_GetWindowSize(window, &w, &h);
    snprintf(size, sizeof size, "%dx%d", w, h);
    if (was == NULL || strcmp(was, size) != 0) {
        config_set("window", size);
    }
}

/* the arcade's test menu (F2, the arcade only): its 40 by 30 characters, 16 pixels each, on black */
static int test_open;

static int test_key(const SDL_Event* e) {
    static int axis[2];
    if (e->type == SDL_EVENT_KEY_DOWN) {
        SDL_Scancode k = key_scancode(e);
        int first = !e->key.repeat;
        return k == SDL_SCANCODE_UP ? TM_UP : k == SDL_SCANCODE_DOWN ? TM_DOWN : k == SDL_SCANCODE_LEFT ? TM_LEFT
               : k == SDL_SCANCODE_RIGHT ? TM_RIGHT
               : (k == SDL_SCANCODE_RETURN || k == SDL_SCANCODE_KP_ENTER) && first ? TM_OK
               : (k == SDL_SCANCODE_ESCAPE || k == SDL_SCANCODE_F2) && first ? TM_BACK : 0;
    }
    if (e->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
        int b = e->gbutton.button;
        return b == SDL_GAMEPAD_BUTTON_DPAD_UP ? TM_UP : b == SDL_GAMEPAD_BUTTON_DPAD_DOWN ? TM_DOWN
               : b == SDL_GAMEPAD_BUTTON_DPAD_LEFT ? TM_LEFT : b == SDL_GAMEPAD_BUTTON_DPAD_RIGHT ? TM_RIGHT
               : b == SDL_GAMEPAD_BUTTON_SOUTH ? TM_OK : b == SDL_GAMEPAD_BUTTON_EAST ? TM_BACK : 0;
    }
    if (e->type == SDL_EVENT_GAMEPAD_AXIS_MOTION &&
        (e->gaxis.axis == SDL_GAMEPAD_AXIS_LEFTX || e->gaxis.axis == SDL_GAMEPAD_AXIS_LEFTY)) {
        int y = e->gaxis.axis == SDL_GAMEPAD_AXIS_LEFTY, way = e->gaxis.value > 24000 ? 1 : e->gaxis.value < -24000 ? -1 : 0;
        int moved = way != 0 && way != axis[y];
        axis[y] = way;
        return !moved ? 0 : y ? (way < 0 ? TM_UP : TM_DOWN) : (way < 0 ? TM_LEFT : TM_RIGHT);
    }
    return 0;
}

/* with F1's screen over it when that's open */
static void present_test(void) {
    static uint32_t shown[RD_WIDTH * RD_HEIGHT];
    const TEST_SCREEN* s = test_mode_screen();
    int i, x, y;
    for (i = 0; i < RD_WIDTH * RD_HEIGHT; i++) {
        shown[i] = 0xFF000000u;
    }
    for (y = 0; y < TM_ROWS; y++) {
        for (x = 0; x < TM_COLS; x++) {
            char c[2] = { s->ch[y][x], 0 };
            if (c[0] != ' ') {
                menu_text(shown, RD_WIDTH, RD_HEIGHT, x * 16 + 3, y * 16 + 1, c, 0xFF000000u | s->color[y][x], 2);
            }
        }
    }
    if (menu_active()) {
        menu_draw(shown, RD_WIDTH, RD_HEIGHT);
    }
    SDL_UpdateTexture(screen, NULL, shown, RD_WIDTH * 4);
    show(screen);
}

/* F1's screen or the pause's (draw), over the frame the game stopped on: with the GPU, as a layer over its own frame
   as it was shown, so that stays sharp; else over the frame read back at 640 by 480. clear: the layer where draw
   darkened it to black (its alpha: how much of the frame is hidden) */
static void present_over(void (*draw)(uint32_t* frame, int w, int h), uint32_t clear) {
    static uint32_t shown[RD_WIDTH * RD_HEIGHT];
#ifdef MVC2_SDL3
    if (gpu && gpu_screen != NULL && layer != NULL) {
        int i;
        memset(shown, 0, sizeof shown);
        draw(shown, RD_WIDTH, RD_HEIGHT);
        for (i = 0; i < RD_WIDTH * RD_HEIGHT; i++) {
            shown[i] = shown[i] == 0xFF000000u ? clear : shown[i];
        }
        SDL_UpdateTexture(layer, NULL, shown, RD_WIDTH * 4);
        show_over(gpu_screen, layer);
        return;
    }
#endif
    read_frame();
    memcpy(shown, frame, sizeof shown);
    draw(shown, RD_WIDTH, RD_HEIGHT);
    SDL_UpdateTexture(screen, NULL, shown, RD_WIDTH * 4);
    show(screen);
}

static void present_menu(void) {
    present_over(menu_draw, LOOK_CLEAR);
}

void menu_mouse_event(SDL_Event* e) {
#ifdef MVC2_SDL3
    if (gpu && gpu_one_to_one && gpu_screen != NULL && !test_open) {
        /* the frame shown pixel for pixel in the middle (show_over), not in the 640 by 480 box: placed by it */
        int ow, oh;
        float *x = &e->motion.x, *y = &e->motion.y;
        if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
            x = &e->button.x, y = &e->button.y;
        } else if (e->type == SDL_EVENT_MOUSE_WHEEL) {
            x = &e->wheel.mouse_x, y = &e->wheel.mouse_y;
        }
        SDL_SetRenderLogicalPresentation(renderer, 0, 0, SDL_LOGICAL_PRESENTATION_DISABLED);
        SDL_ConvertEventToRenderCoordinates(renderer, e);
        SDL_GetRenderOutputSize(renderer, &ow, &oh);
        set_scaling();
        *x = (*x - (float)((ow - gpu_screen->w) / 2)) * RD_WIDTH / (float)gpu_screen->w;
        *y = (*y - (float)((oh - gpu_screen->h) / 2)) * RD_HEIGHT / (float)gpu_screen->h;
        return;
    }
    SDL_ConvertEventToRenderCoordinates(renderer, e);
#else
    (void)e;    /* SDL2 gives it in the logical size already */
#endif
}

/* a long one-time job's screen (start.c): a box with its text, a bar and how far it is. Drawn at most about twenty
   times a second, with no pacing; the window keeps answering meanwhile. None in a test run */
void sdl_progress(const char* job, const char* text, uint32_t done, uint32_t total) {
    enum { X0 = 60, Y0 = 140, X1 = RD_WIDTH - 60, Y1 = 340, BAR_X0 = X0 + 20, BAR_X1 = X1 - 20 };
    static Uint64 drawn;
    Uint64 now = SDL_GetTicks();
    unsigned pct = total > 0 ? (unsigned)((uint64_t)done * 100 / total) : 0;
    int y = Y0 + 26, by;
    char line[64];
    SDL_PumpEvents();
    if (window == NULL || screen == NULL || test_run || (done > 0 && done < total && now - drawn < 50)) {
        return;
    }
    drawn = now;
    look_fill(frame, RD_WIDTH, RD_HEIGHT, 0, 0, RD_WIDTH - 1, RD_HEIGHT - 1, LOOK_TINT & 0xFFFFFFu, 255);
    look_box(frame, RD_WIDTH, RD_HEIGHT, X0, Y0, X1, Y1, LOOK_GAME, job);
    while (*text != 0) {    /* broken at spaces, to the box's width */
        int n = (int)strlen(text), most = (X1 - X0 - 40) / 12;
        if (n > most) {
            for (n = most; n > 0 && text[n] != ' '; n--) {
            }
            n = n > 0 ? n : most;
        }
        snprintf(line, sizeof line, "%.*s", n, text);
        menu_text(frame, RD_WIDTH, RD_HEIGHT, X0 + 20, y, line, LOOK_LABEL, 2);
        text += n;
        text += *text == ' ';
        y += 22;
    }
    by = Y1 - 76;
    look_fill(frame, RD_WIDTH, RD_HEIGHT, BAR_X0, by, BAR_X1, by + 18, LOOK_GAME & 0xFFFFFFu, 48);
    look_fill(frame, RD_WIDTH, RD_HEIGHT, BAR_X0, by, BAR_X0 + (BAR_X1 - BAR_X0) * (int)(pct > 100 ? 100 : pct) / 100,
              by + 18, LOOK_GAME & 0xFFFFFFu, 255);
    snprintf(line, sizeof line, "%u OF 100", pct);     /* the game's font has no percent sign */
    menu_text(frame, RD_WIDTH, RD_HEIGHT, (RD_WIDTH - (int)strlen(line) * 12) / 2, by + 30, line, LOOK_VALUE, 2);
    menu_text(frame, RD_WIDTH, RD_HEIGHT, (RD_WIDTH - 27 * 6) / 2, Y1 - 14, "PLEASE DON'T CLOSE THE GAME", LOOK_WORD, 1);
    page_show(frame);
}

#ifdef MVC2_NETPLAY
/* the mouse in a watched match, only while it's paused: its bar clicked or dragged, and the wheel steps */
static int watch_mouse(SDL_Event* e) {
    static int dragging;
    double part;
    if (e->type == SDL_EVENT_MOUSE_WHEEL) {
        if (e->wheel.y != 0 && net_watch_paused()) {
            net_watch_step(e->wheel.y > 0 ? 1 : -1);
        }
        return 1;
    }
    if (e->type == SDL_EVENT_MOUSE_BUTTON_UP) {
        if (dragging && e->button.button == SDL_BUTTON_LEFT) {
            menu_mouse_event(e);
            net_watch_point(net_watch_bar_at(RD_WIDTH, RD_HEIGHT, (int)e->button.x, (int)e->button.y, 1), 0);
            dragging = 0;
        }
        return 1;
    }
    if (e->type == SDL_EVENT_MOUSE_MOTION) {
        if (dragging) {
            dragging = (e->motion.state & SDL_BUTTON_LMASK) != 0;   /* let go where we didn't hear of it */
            menu_mouse_event(e);
            net_watch_point(net_watch_bar_at(RD_WIDTH, RD_HEIGHT, (int)e->motion.x, (int)e->motion.y, 1), dragging);
        }
        return 1;
    }
    if (e->type != SDL_EVENT_MOUSE_BUTTON_DOWN) {
        return 0;
    }
    if (e->button.button == SDL_BUTTON_LEFT) {
        menu_mouse_event(e);
        part = net_watch_paused() ? net_watch_bar_at(RD_WIDTH, RD_HEIGHT, (int)e->button.x, (int)e->button.y, 0) : -1;
        dragging = part >= 0;
        if (dragging) {
            net_watch_point(part, 1);
        }
    }
    return 1;
}
#endif

static void present_paused(void) {
#ifdef MVC2_NETPLAY
    if (net_watching()) {
        present_over(net_watch_pause_draw, 0xC0000000u);
        return;
    }
#endif
    present_over(menu_paused, 0xC0000000u);   /* a quarter shows */
}

/* broken at spaces into lines of cols characters; the y below it */
static int draw_wrapped(int x, int y, int cols, const char* text, uint32_t color) {
    char line[128];
    while (*text != 0) {
        int n = (int)strcspn(text, "\n"), cut = n;
        if (n > cols) {
            for (cut = cols; cut > 0 && text[cut] != ' '; cut--) {
            }
            cut = cut > 0 ? cut : cols;
        }
        snprintf(line, sizeof line, "%.*s", cut, text);
        menu_text(frame, RD_WIDTH, RD_HEIGHT, x, y, line, color, 1);
        y += 12;
        text += cut;
        text += *text == ' ' || *text == '\n';
    }
    return y;
}

/* a front end's own screen (netplay's), at the game's size */
void page_show(const uint32_t* pixels) {
    SDL_UpdateTexture(screen, NULL, pixels, RD_WIDTH * 4);
    page_now = 1;
    show(screen);
    page_now = 0;
}

int page_window_event(const SDL_Event* e) {
    return window_key(e);
}

/* what data is missing, until Enter finds it (1) or Escape quits (0) */
static int missing_screen(int argc, char** argv) {
    if (pick_message()[0] == 0 || getenv("MVC2_FRAMES") != NULL) {
        return 0;
    }
    if (!open_window()) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Marvel vs. Capcom 2", pick_message(), NULL);
        return 0;
    }
    SDL_SetWindowTitle(window, "Marvel vs. Capcom 2");
    for (;;) {
        SDL_Event e;
        int i, y;
        for (i = 0; i < RD_WIDTH * RD_HEIGHT; i++) {
            frame[i] = 0xFF101830u;
        }
        y = draw_wrapped(16, 16, 100, "MARVEL VS. CAPCOM 2", 0xFFFFE040u);
        y = draw_wrapped(16, y + 12, 100, pick_message(), 0xFFFFFFFFu);
        draw_wrapped(16, y + 12, 100, "ENTER: LOOK AGAIN    ESCAPE: QUIT", 0xFFA0A0A0u);
        SDL_UpdateTexture(screen, NULL, frame, RD_WIDTH * 4);
        show(screen);
        diag_turn();
        while (SDL_PollEvent(&e)) {
            input_event(&e);
            if (window_key(&e)) {
                continue;
            }
            if (e.type == SDL_EVENT_QUIT || (e.type == SDL_EVENT_KEY_DOWN && key_sym(&e) == SDLK_ESCAPE)) {
                return 0;
            }
            if (e.type == SDL_EVENT_KEY_DOWN && (key_sym(&e) == SDLK_RETURN || key_sym(&e) == SDLK_KP_ENTER)) {
                if (pick_game(argc, argv)) {
                    SDL_SetWindowTitle(window, game_title());
                    return 1;
                }
                if (pick_message()[0] == 0) {
                    return 0;
                }
            }
        }
    }
}

void* host_try_malloc(size_t bytes) {
    return malloc(bytes);
}

void* host_try_calloc(size_t n, size_t size) {
    return calloc(n, size);
}

/* why the game stops: on stderr, and in a box where nobody would read that */
static void stop_box(const char* text) {
    host_log("%s", text);
    if (!console_read && !test_run) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Marvel vs. Capcom 2", text, window);
    }
}

/* a start that failed, unless the player was already told why */
static void not_started(void) {
    if (pick_why() == PICK_BAD_DISC) {
        return;
    }
    stop_box(console_read || test_run ? "The game could not start."
                                      : "The game could not start. With console = yes in mvc2.cfg, the console says why.");
}

/* what the game's layers hold outside them let go, before a restart clears them */
static void layers_stop(void) {
    gpu_restart(1);
    sdl_save_flush();
}

/* the game stopped, its layers as they were when the program started */
static void game_stop(void) {
    layers_stop();
    host_restart();
}

/* and started again, or the other version; 0 when it couldn't, the player told */
static int game_again(int switching) {
    int netplay = 0;
#ifdef MVC2_NETPLAY
    netplay = net_on();
#endif
    if (switching ? !switch_game() : !start_game()) {
        not_started();
        return 0;
    }
    gpu_restart(0);
    if (!netplay) {
        if (frame_rate > 0 && config_rate() != frame_rate) {
            pacing_changed();   /* the other version's own rate, or a match's */
        }
        SDL_SetWindowTitle(window, game_title());
    }
    rd_quality(config_get("render"));   /* reset by the stop */
    rd_begin_frame();
    diag_idle();
    return 1;
}

#ifdef MVC2_NETPLAY
/* the match over, left or not begun: the game alone again, with the lobby over it when the match was the lobby's. 0
   when the program can't go on */
static int session_end(void) {
    char left[168] = "";
    int lobby;
    if (net_left_lobby()) {
        snprintf(left, sizeof left, "%s left the match", lobby_meet_name());
    } else if (net_watch_code()[0] != 0 && strcmp(net_over_text(), NET_LEFT) != 0) {
        snprintf(left, sizeof left, "%s", net_over_text());
    }
    lobby = net_end();
    net_ui = 0, net_debt = 0, pace_slow = 0;
    game_stop();
    if (!game_again(0)) {
        return 0;
    }
    if (lobby) {
        menu_open_lobby();
        lobby_say(left);
    }
    return 1;
}

/* the match a screen asked for: the other side found and the game started again with it, all in this window */
static int session_begin(void) {
    menu_shut();
    paused = test_open = 0;
    sdl_audio_turn(1);
    game_stop();
    net_ui = 1;
    if (net_begin(window)) {
        return game_again(0);
    }
    return !net_quit_asked() && session_end();
}
#endif

void host_out_of_memory(const char* what, size_t bytes) {
    char text[200];
    snprintf(text, sizeof text, "Out of memory: %s of %lu bytes failed.", what, (unsigned long)bytes);
    host_log("stopped: %s", text);
    sdl_save_flush();
    if (getenv("MVC2_FRAMES") == NULL) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Marvel vs. Capcom 2", text, NULL);
    }
    exit(1);
}

/* the computer's first language is Japanese */
static int system_japanese(void) {
#ifdef MVC2_SDL3
    SDL_Locale** l = SDL_GetPreferredLocales(NULL);
    int ja = l != NULL && l[0] != NULL && strcmp(l[0]->language, "ja") == 0;
#else
    SDL_Locale* l = SDL_GetPreferredLocales();
    int ja = l != NULL && l[0].language != NULL && strcmp(l[0].language, "ja") == 0;
#endif
    SDL_free(l);
    return ja;
}

int main(int argc, char** argv) {
    int quit = 0;
#ifdef MVC2_NETPLAY
    int leave = 0;
#endif
    long frames_left = getenv("MVC2_FRAMES") ? atol(getenv("MVC2_FRAMES")) : -1;

#ifdef MVC2_NETPLAY
    net_ui = net_args(&argc, argv) && frames_left < 0;
    net_fixed = getenv("MVC2_NET_FIXED") != NULL ? atoi(getenv("MVC2_NET_FIXED")) : 0;
    if (getenv("MVC2_NET_STALL") != NULL) {
        sscanf(getenv("MVC2_NET_STALL"), "%d,%d", &stall_every, &stall_ms);
    }
#endif
    test_run = frames_left >= 0;
#ifdef _WIN32
    console_read = console_start();
#endif
    config_read();
    if (!test_run && !config_log_off()) {
        /* the last run's log, mvc2.log beside the game, and the one before it (log = off: neither written) */
        char old[1100];
        snprintf(old, sizeof old, "%s", host_save_path("mvc2.old.log"));
        remove(old);
        rename(host_save_path("mvc2.log"), old);
        host_log_file = fopen(host_save_path("mvc2.log"), "w");
    }
    {
        time_t now = time(NULL);
        char when[40];
        strftime(when, sizeof when, "%Y-%m-%d %H:%M:%S", localtime(&now));
        host_log("log: %s started %s", argv[0], when);
    }
    diag_start();
    hunting = test_run && hunt_init(0);

    if (!naomi_map_ram()) {
        char text[100];
        snprintf(text, sizeof text, "Could not map the game's main RAM at %08X.", NAOMI_RAM_BASE);
        stop_box(text);
        return 1;
    }
    host_divzero_install();
    SDL_SetLogOutputFunction(sdl_said, NULL);
#ifdef _WIN32
    if (!test_run) {
        pad_fix();
    }
#endif
#ifdef MVC2_SDL3
#ifdef _WIN32
    SDL_SetWindowsMessageHook(display_keys, NULL);
#endif
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS | (test_run ? 0 : SDL_INIT_GAMEPAD))) {
#else
    SDL_SetHint(SDL_HINT_WINDOWS_DPI_AWARENESS, "permonitorv2");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS | (test_run ? 0 : SDL_INIT_GAMECONTROLLER)) != 0) {
#endif
        char text[300];
        snprintf(text, sizeof text, "SDL_Init: %s", SDL_GetError());
        stop_box(text);
        return 1;
    }
    words_system(system_japanese());
#ifdef _WIN32
    config_read();
    if (config_get("console") != NULL && strcmp(config_get("console"), "yes") == 0) {
        console_open();     /* closed with the game: a stop still shows its box */
    }
#endif
    if (!pick_game(argc, argv) && !missing_screen(argc, argv)) {
        return 1;
    }
    rd_quality(config_get("render"));   /* MVC2_RDQUALITY overrides it */
    pace_init();
#ifdef MVC2_SDL3
    view_settings();
#endif
    input_init();
    if (window == NULL && !open_window()) {
        char text[300];
        snprintf(text, sizeof text, "No window: %s", SDL_GetError());
        stop_box(text);
        return 1;
    }
    if (frames_left < 0 || getenv("MVC2_FL_AUDIO")) {
        sdl_audio_open();
    }
    host_keep_start();
    rd_begin_frame();
    state_test_on();
    update_tidy();
    custom_color_start();
    update_start();
#ifdef MVC2_NETPLAY
    if (!net_connect(window, net_ui)) {
        if (!net_ui || net_quit_asked()) {
            return 1;
        }
        /* given up, or refused: the game alone */
        net_end();
        net_ui = 0;
        game_stop();
        if (!game_again(0)) {
            return 1;
        }
    } else
#endif
    if (!start_game()) {
        not_started();
        return 1;
    }
#ifdef MVC2_NETPLAY
    if (net_link_watch()[0] != 0 && !test_run) {
        net_ask("--watch", net_link_watch());   /* a mvc2://watch/CODE link: a match to watch, live or kept */
    } else if (net_link()[0] != 0 && !test_run) {
        menu_open_join(net_link());     /* a mvc2://join/CODE link: the player chooses to join */
    } else if (net_link_lobby() != NULL && !test_run) {
        lobby_room_join(net_link_lobby());      /* a private lobby's, when it's a code */
        menu_open_lobby();
    }
#endif
#ifdef MVC2_OSC
    osc_init();
#endif
    while (!quit) {
        SDL_Event e;
        diag_turn();
        diag_at(DIAG_EVENTS);
        if (diag_turns == 600 && getenv("MVC2_DIAG_TEST") != NULL) {
            /* the log's crash and stall notes, tried: crash or stall */
            if (strcmp(getenv("MVC2_DIAG_TEST"), "crash") == 0) {
                volatile int* volatile nowhere = NULL;
                *nowhere = 1;
            } else {
                SDL_Delay(7000);
            }
        }
        while (SDL_PollEvent(&e)) {
            if (test_run) {
                quit |= e.type == SDL_EVENT_QUIT;
                continue;
            }
            sdl_audio_event(&e);
            input_event(&e);
            if (window_key(&e)) {
                continue;
            }
            if (test_open && e.type != SDL_EVENT_QUIT) {
                int r;
                if (menu_event(&e) || menu_active()) {
                    continue;
                }
                r = test_mode_keys(test_key(&e));
                if (r != TM_OPEN) {
                    test_open = 0;
                    restart_req = r == TM_RESTART;
                }
                continue;
            }
#ifdef MVC2_NETPLAY
            /* netplay: no menus, test mode or switch, which would stop this side's game */
            if (net_on() && e.type == SDL_EVENT_KEY_DOWN && (key_sym(&e) == SDLK_F2 || key_sym(&e) == SDLK_F9)) {
                continue;
            }
#endif
            if (!menu_active() && pause_key(&e)) {
                pause_ask();
                continue;
            }
            if (e.type == SDL_EVENT_KEY_DOWN && key_scancode(&e) == SDL_SCANCODE_F2 && !e.key.repeat &&
                !menu_active() && strstr(game_title(), "Dreamcast") == NULL) {
                test_mode_open("ENTER", "ESC");
                test_open = 1;
                continue;
            }
#ifdef MVC2_NETPLAY
            if (!net_on() && menu_event(&e)) {
#else
            if (menu_event(&e)) {
#endif
                continue;
            }
#ifdef MVC2_NETPLAY
            if (net_watching() && !menu_active() && watch_mouse(&e)) {
                continue;
            }
#endif
            if (e.type == SDL_EVENT_QUIT || (e.type == SDL_EVENT_KEY_DOWN && key_sym(&e) == SDLK_ESCAPE)) {
#ifdef MVC2_NETPLAY
                if (e.type != SDL_EVENT_QUIT && net_ui && (net_play() || net_watching())) {
                    leave = 1;      /* the match, for the game */
                    continue;
                }
#endif
                quit = 1;
            }
            if (e.type == SDL_EVENT_KEY_DOWN && key_sym(&e) == SDLK_F9 && !e.key.repeat) {
                switch_req = 1;
            }
        }
        if (!test_run && !netting() && !menu_active() && update_note_due()) {
            /* a newer release: UPDATE NOW, LATER or DON'T REMIND ME; MVC2_UPDATE_NOW=1 (tests) picks the first */
            menu_open_update(getenv("MVC2_UPDATE_NOW") != NULL && atoi(getenv("MVC2_UPDATE_NOW")) != 0);
        }
#ifdef MVC2_NETPLAY
        if (!test_run && !net_on() && lobby_state() != LOBBY_OFF) {
            lobby_tick((double)SDL_GetTicks());
            if (lobby_asked() != NULL && menu_lobby_ready()) {
                menu_open_lobby();
            }
            if (lobby_state() == LOBBY_MATCHED) {
                net_ask(NULL, NULL);
            } else {
                const char* watch = lobby_watch_wanted();
                if (watch != NULL) {
                    net_ask("--watch", watch);
                }
            }
        } else if (net_on() && lobby_state() == LOBBY_MATCHED) {
            lobby_tick((double)SDL_GetTicks());     /* what the others do, for the lobby afterwards */
        }
        if (leave || net_asked()) {
            int ok = leave ? session_end() : session_begin();
            leave = 0;
            quit |= !ok;
            continue;
        }
#endif
        if (update_status(NULL, NULL) == UPDATE_READY) {
            quit = 1;   /* the new one is in: this one closes as ever, saves and all, then starts it */
            continue;
        }
        switch (menu_take_ask()) {
        case MENU_ASK_TEST:
            if (!test_open) {       /* else back to it as it was left */
                test_mode_open("ENTER", "ESC");
                test_open = 1;
            }
            break;
        case MENU_ASK_RESTART:
            test_open = 0;
            restart_req = 1;
            paused = 0;
            break;
        }
        if (test_open) {
            diag_idle();
            present_test();
            continue;
        }
        if (pause_req) {
            pause_req = 0;
            pause_ask();
        }
        if (paused && test_run && ++pause_turns > (getenv("MVC2_PAUSE_TURNS") ? atoi(getenv("MVC2_PAUSE_TURNS")) : 60)) {
            pause_ask();
        }
#ifdef MVC2_NETPLAY
        sdl_audio_turn(menu_active() || paused || net_watch_paused());
#else
        sdl_audio_turn(menu_active() || paused);
#endif
        if (menu_active() || paused) {
            diag_idle();
        }
        if (menu_active()) {
            present_menu();
            continue;
        }
        if (paused) {
            present_paused();
            continue;
        }
        read_input();
        if (switch_req || restart_req) {
            int switching = switch_req;
            switch_req = restart_req = 0;
            if (switching) {
                layers_stop();      /* switch_game stops the rest, when there is another version */
            } else {
                game_stop();
            }
            if (!game_again(switching)) {
                quit = 1;
                continue;
            }
        }
#ifdef MVC2_NETPLAY
        if (net_on()) {
            int shown;
            double waited;
            diag_at(DIAG_NETPLAY);
            if (net_fixed) {
                double s = net_step();
                s = holds_only() && s < 0 ? 0 : s;
                net_debt = s != 0 ? net_debt + s : 0;
            }
            if (net_fixed && net_debt >= 1) {
                net_debt -= 1;
                net_held++;
                pace();     /* a frame left out, as a front at a fixed rate does */
                net_keep_presses(&input);
                continue;
            }
            if (net_fixed && net_debt <= -1) {
                net_debt += 1;
                net_extra++;
                pace_skip = 1;  /* and one more run, not shown */
                if (net_frame(&input, test_run)) {
                    sdl_audio_frame();
                }
                pace_skip = 0;
            }
            if (stall_every > 0 && ++net_frames % stall_every == 0) {
                SDL_Delay((Uint32)stall_ms);
            }
            waited = (double)SDL_GetPerformanceCounter();
            lobby_watch_tick();
            shown = net_frame(&input, test_run);
            custom_color_net();
            if (net_watch_moved()) {
                sdl_audio_cut();
            }
            if (shown) {
#ifdef MVC2_OSC
                if (net_watching()) {
                    osc_update();
                }
#endif
                if (net_watch_paused()) {
                    sdl_audio_unheard();    /* the one frame a paused match moved to: no blip of it */
                } else {
                    sdl_audio_frame();
                }
            } else if (net_watch_paused() == 1) {
                present_paused();
                diag_idle();
            } else {
                /* waiting on the other side: the schedule stays, so that the frames the wait cost are made up,
                   unless the wait is a held frame */
                if (holds_only() || net_wait_holds()) {
                    pace();
                } else {
                    net_poll();
                    net_watch_page();
                    SDL_Delay(1);
                    /* but not when this side is ahead: it can't make the wait up, and would leave its frames
                       unshown till net_pace closed the gap (at a session's start, seconds) */
                    if (next_at != 0 && net_wait_free()) {
                        next_at += (double)SDL_GetPerformanceCounter() - waited;
                    }
                }
            }
            pace_slow = net_fixed ? 0 : net_pace();
            if (net_over()) {
                if (!test_run) {
                    if (!net_left_lobby() && !(net_ui && net_watch_code()[0] != 0) &&
                        !(net_watching() && strcmp(net_over_text(), NET_LEFT) == 0)) {
                        /* let go first, or the other side waits till this one has read it */
                        char why[320];
                        snprintf(why, sizeof why, "%s", net_over_text());
                        net_close();
                        lobby_meet_cut();       /* and why is kept, should the game be closed at the message */
                        net_said(why, net_ui);
                    }
                    if (net_ui && !net_quit_asked()) {
                        quit |= !session_end();
                        continue;
                    }
                }
                quit = 1;
            }
            if (!shown) {
                continue;
            }
        } else
#endif
        {
            Uint64 start = SDL_GetPerformanceCounter(), presenting = present_ticks;
            state_test_before(&input, hunt_poked);
            hunt_poked = 0;
            diag_at(DIAG_GAME);
            naomi_run_frame();
            diag_at(DIAG_SOUND);
            sdl_audio_frame();
            state_test_after(&input);
            game_ticks += SDL_GetPerformanceCounter() - start - (present_ticks - presenting);
            if (getenv("MVC2_FRAMELOG")) {
                static FILE* f;
                static uint32_t last_hash;
                double ms = 1000.0 / (double)SDL_GetPerformanceFrequency();
                if (f == NULL) {
                    f = fopen(getenv("MVC2_FRAMELOG"), "w");
                    fprintf(f, "frame game_ms draw_ms gd_ms gd_kb sync req open tex_calls conv conv_ms same hash wall_ms gl_up gl_kb\n");
                }
                fprintf(f, "%u %.3f %.3f %.3f %u %u %u %u %u %u %.3f %d %08X %.3f %d %u\n", presented,
                        (double)(SDL_GetPerformanceCounter() - start - (present_ticks - presenting)) * ms,
                        (double)fl_draw * ms, fl.gd_ns / 1e6, fl.gd_bytes >> 10, fl.gd_sync, fl.gd_req, fl.gd_open,
                        fl.tex_calls, fl.tex_conv, fl.conv_ns / 1e6, fl_hash == last_hash, fl_hash, (double)SDL_GetPerformanceCounter() * ms,
                        gl_uploads(), gl_upload_kb());
                last_hash = fl_hash;
                memset(&fl, 0, sizeof fl);
            }
        }
#ifdef MVC2_OSC
        osc_update();
#endif
        if ((frames_left > 0 && --frames_left == 0) || hunt_done) {
            quit = 1;
        }
    }
#ifdef MVC2_OSC
    osc_close();
#endif
    save_window();
#ifdef MVC2_NETPLAY
    lobby_meet_cut();       /* closed in a match: into the file before the goodbye, which takes a moment */
    net_report();
    if (net_fixed) {
        host_log("netplay: %d frames left out and %d run extra to keep in step (MVC2_NET_FIXED)", net_held, net_extra);
    }
    if (lobby_meeting()) {      /* closed in a match: the server hears why at the next start */
        net_close();
        lobby_meet_end();
    }
#endif
    diag_at(DIAG_EXIT);
    host_log("exit: asked for, after %u frames shown", presented);
    diag_stop();
    if (nl_tex_collisions > 5) {
        host_log("tex: %u sources with one hash in all, told apart by their bytes", nl_tex_collisions);
    }
    state_test_report();
    sdl_save_flush();
    snd_close();
    sdl_audio_close();
    host_stub_report();
    if (gpu || glr) {
        close_renderer();
    }
    SDL_Quit();
    update_relaunch(argv);
    return 0;
}
