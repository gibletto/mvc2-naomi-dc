// Pads shared from MiSTer_MVC2 to the game. joy_mask bits are MvC2's buttons
// (the MVC2 core's J1 line; on Pinedra's core the wrapper maps its buttons to
// them): 0 right, 1 left, 2 down, 3 up, 4 LP, 5 HP, 6 A1, 7 LK, 8 HK, 9 A2,
// 10 Start, 11 Coin, 12 Test, 13 Service. The game's first start unpacking its
// data is shown on the OSD from unpack_*: a game sees them when the page is
// that long. The game's netplay puts its state there too (net_*, a line in
// note), for the wrapper's Netplay page; and the pause and the game's
// settings are asked for and shown there (pause_*, set_*). Bit 14 is the
// pad's Pause button.
#ifndef MVC2_JOY_SHM_H
#define MVC2_JOY_SHM_H

#include <stdint.h>

#define MVC2_JOY_SHM_PATH    "/dev/shm/mvc2-joy"
#define MVC2_JOY_SHM_MAGIC   0x3243564Du   /* "MVC2" */
#define MVC2_JOY_SHM_VERSION 1
#define MVC2_JOY_PLAYERS     2
#define MVC2_SET_VALUES      24

typedef struct {
	uint32_t magic;
	uint32_t version;
	uint32_t joy_mask[MVC2_JOY_PLAYERS];
	int8_t   left_stick_x[MVC2_JOY_PLAYERS];
	int8_t   left_stick_y[MVC2_JOY_PLAYERS];
	int8_t   right_stick_x[MVC2_JOY_PLAYERS];
	int8_t   right_stick_y[MVC2_JOY_PLAYERS];
	uint32_t unpack_kb, unpack_kb_total;   // none while the total is 0
	char     unpack_name[32];
	uint32_t note_serial;
	char     note[96];
	uint32_t net_state;              // MVC2_NET_*, and 0x100 delay-based, 0x200 another version seen, the delay << 16
	uint32_t net_ping;               // ms, ~0 unknown
	char     net_code[24];           // this side's room code, or ""
	uint32_t pause_asked;            // one more each time Pause is chosen on the OSD
	uint32_t pause_state;            // the game's MVC2_PAUSE_*
	uint32_t set_asked;              // a setting asked for: a serial << 16, MVC2_SET_* << 8, the value
	uint32_t set_taken;              // the serial of the last one the game took
	uint32_t set_state;              // the game's MVC2_SETS_* bits
	int8_t   set_value[MVC2_SET_VALUES]; // each MVC2_SET_* as saved
} MisterJoyShm;

enum { MVC2_NET_OFF, MVC2_NET_CONNECTING, MVC2_NET_PLAYING, MVC2_NET_OVER };
#define MVC2_NET_OTHER 0x200         // connecting: another version seen on this network (never which)
#define MVC2_NET_EXIT 20             // a netplay run's exit: the game started again as it was
#define MVC2_RESTART_EXIT 21         // the game asked to be started again (a new crop needs it)

// the pause: running, paused, or not now (netplay, a replay, the test menu)
enum { MVC2_PAUSE_RUNNING, MVC2_PAUSE_PAUSED, MVC2_PAUSE_NET, MVC2_PAUSE_SCRIPT, MVC2_PAUSE_TEST };
// the arcade's settings, as its test menu keeps them (JOIN 1: off); unlock= (1: all); region= (the board's country: 0
// japan, 1 usa, 2 export, 3 korea, 4 australia); volume= (0 to 100); crop= (-1: none); then three acts, the defaults, a restart and the test menu opened
enum { MVC2_SET_DIFFICULTY, MVC2_SET_DAMAGE, MVC2_SET_TIMER, MVC2_SET_SPEED, MVC2_SET_CONTINUE, MVC2_SET_JOIN,
	MVC2_SET_EVENT, MVC2_SET_SOUND, MVC2_SET_DEMO, MVC2_SET_FREEPLAY, MVC2_SETS, MVC2_SET_UNLOCK = 10, MVC2_SET_REGION = 11, MVC2_SET_VOLUME = 12,
	MVC2_SET_CROP = 13, MVC2_SET_DEFAULTS = 14, MVC2_SET_RESTART = 15, MVC2_SET_TEST = 16,
	MVC2_SET_LOBBY = 18, MVC2_SET_NETSTATS = 19,
	MVC2_SET_PALETTES = 20 };
// LOBBY: 1 opens the online lobby, 0 leaves its match (its value: 1 in one); NETSTATS: 0 none, 1 names, 2 ping, 3 all;
// PALETTES (custom_colors=): 0 all, 1 mine, 2 off
#define MVC2_SETS_SHOWN   1          // set_value holds the arcade's settings
#define MVC2_SETS_NET     2          // not now: netplay (both sides play the host's)
#define MVC2_SETS_SCRIPT  4          // not now: a replay or a test runs
#define MVC2_SETS_TEST    8          // not now: the test menu is open
#define MVC2_SETS_WAITING 16         // saved, taken at the game's next start (crop too)
#define MVC2_SETS_DC      32         // the Dreamcast version: its settings are its own
#define MVC2_SETS_VOLUME  64         // set_value has the volume
#define MVC2_SETS_UNLOCK  128        // set_value has unlock and the game takes it (an older game doesn't)
#define MVC2_SETS_TESTMENU 256       // the game opens its test menu when asked
#define MVC2_SETS_REGION  512        // set_value has the region and the game takes it (an older game doesn't)
#define MVC2_SETS_LOBBY   1024       // the game has the online lobby
#define MVC2_SETS_PALETTES 2048      // set_value has the palettes shown

#endif
