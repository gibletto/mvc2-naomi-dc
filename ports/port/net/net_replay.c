/*
 * net_replay.c  A netplay match as a file: what it started from, both players' inputs and a checksum now and then.
 * Every match starts from the same fresh game, so playing the inputs again gives the same match. Numbers are little
 * endian. After the head, records follow, each a byte and what it says:
 *   1 to 126 (and 128 with a coin)     so many frames with these inputs: 2 bytes for each player
 *   0                                  a frame's checksums: the frame, the fight's and the state's, 4 bytes each
 *   127                                a player's own colours: 16 * side + slot, a size and so many bytes
 *   128                                the end, with the number of frames: a file without it was cut short
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "naomi_host.h"
#include "net_replay.h"

enum {
    FORMAT = 1, HEAD_SIZE = REPLAY_HEAD_SIZE, KEPT = 64,
    SURE = 20,                  /* past the longest prediction window, 16: nothing changes a frame that old */
    RUN_MOST = 126, COLOR = 127, COIN = 128, SUMS_SIZE = 13, COLOR_HEAD = 3, COLORS_MOST = 4000, COLORS_FREE = 48, COLORS_EACH = 600 /* frames, for one more: the server takes no more than twice that */, FLUSH_EACH = 600,
    TAPE_MOST = 4 << 20, FILE_MOST = 64 << 20, FRAMES_MOST = 10 * 3600 * 60
};
static const char magic[4] = { 'M', '2', 'R', 'P' };

static void put(unsigned char* p, uint64_t v, int n) {
    for (; n > 0; n--, v >>= 8) {
        *p++ = (unsigned char)v;
    }
}

static uint64_t get(const unsigned char* p, int n) {
    uint64_t v = 0;
    while (n > 0) {
        v = v << 8 | p[--n];
    }
    return v;
}

/* ---- keeping one ---- */

typedef struct {
    uint16_t player[2];
    uint8_t coin;
} INPUTS;

static FILE* out;
static int keeping;             /* to the file, the tape or both */
static INPUTS kept[KEPT], run;
static struct {
    uint32_t fight, state;
    uint8_t any;
} sums[KEPT];
static int run_n;
static unsigned colors_kept;
static unsigned newest, written;    /* the newest frame run; the frames written */

static unsigned char* tape;
static size_t tape_n, tape_room;
static int tape_state;          /* asked for, then on, then done */
enum { TAPE_OFF, TAPE_ASKED, TAPE_ON, TAPE_DONE };
static unsigned sum_frame;
static uint32_t sum_last;
static int sum_any;

static void to_tape(const unsigned char* p, size_t n) {
    if (tape_state != TAPE_ON) {
        return;
    }
    if (tape_n + n > tape_room) {
        size_t room = tape_room == 0 ? 16384 : tape_room * 2;
        unsigned char* more = room <= TAPE_MOST ? realloc(tape, room) : NULL;
        if (more == NULL) {
            tape_state = TAPE_DONE;
            return;
        }
        tape = more, tape_room = room;
    }
    memcpy(tape + tape_n, p, n);
    tape_n += n;
}

static void record(const unsigned char* p, size_t n) {
    if (out != NULL) {
        fwrite(p, 1, n, out);
    }
    to_tape(p, n);
}

void replay_tape_ask(void) {
    tape_state = TAPE_ASKED;
    tape_n = 0;
    sum_any = 0;
}

int replay_tape_asked(void) {
    return tape_state == TAPE_ASKED;
}

size_t replay_tape(const unsigned char** p) {
    *p = tape;
    return tape_state >= TAPE_ON ? tape_n : 0;
}

int replay_tape_done(void) {
    return tape_state == TAPE_DONE;
}

int replay_tape_sum(unsigned* frame, uint32_t* sum) {
    *frame = sum_frame, *sum = sum_last;
    return sum_any && tape_state >= TAPE_ON;
}

size_t replay_record(const unsigned char* p, size_t left) {
    size_t n = left == 0 || p[0] == (COIN | COLOR) ? 0 : p[0] == 0 ? SUMS_SIZE : 5;
    if (n != 0 && p[0] == COLOR) {
        n = left >= COLOR_HEAD && p[2] <= REPLAY_COLOR ? (size_t)COLOR_HEAD + p[2] : 0;
    }
    return n <= left ? n : 0;
}

int replay_save_open(const char* path, const REPLAY_HEAD* h) {
    unsigned char p[HEAD_SIZE] = { 0 };
    replay_save_close();
    out = path != NULL ? fopen(path, "wb") : NULL;
    if (path != NULL && out == NULL) {
        host_log("replay: %s can't be written", path);
    }
    tape_state = tape_state == TAPE_ASKED ? TAPE_ON : TAPE_OFF;
    keeping = out != NULL || tape_state == TAPE_ON;
    if (!keeping) {
        return 0;
    }
    memcpy(p, magic, 4);
    p[4] = FORMAT;
    p[5] = h->dc, p[6] = h->unlock, p[7] = h->freeplay, p[8] = h->country, p[9] = h->speed, p[10] = h->type;
    p[12] = h->lockstep;      /* 11: zero, for a setting to come */
    p[13] = h->type != 0 ? REPLAY_RULES : h->speed != 0 ? 2 : 1;     /* older builds can play the rest */
    put(p + 14, h->sum_parts, 2);
    put(p + 16, h->build, 8);
    put(p + 24, h->data, 8);
    put(p + 32, (uint64_t)h->clock, 8);
    put(p + 40, h->rate, 4);
    to_tape(p, sizeof p);       /* without the two sides' places in memory, which are nobody else's business */
    put(p + 44, h->image[0][0], 4), put(p + 48, h->image[0][1], 4);
    put(p + 52, h->image[1][0], 4), put(p + 56, h->image[1][1], 4);
    if (out != NULL) {
        fwrite(p, 1, sizeof p, out);
        host_log("replay: kept in %s", path);
    }
    memset(sums, 0, sizeof sums);
    run_n = 0;
    newest = written = colors_kept = 0;
    return 1;
}

static void run_out(void) {
    unsigned char p[5];
    if (run_n > 0) {
        p[0] = (unsigned char)(run_n | (run.coin ? COIN : 0));
        put(p + 1, run.player[0], 2);
        put(p + 3, run.player[1], 2);
        record(p, sizeof p);
        run_n = 0;
    }
}

static void frame_out(unsigned f) {
    const INPUTS* i = &kept[f % KEPT];
    if (run_n == RUN_MOST || run_n == 0 || i->player[0] != run.player[0] || i->player[1] != run.player[1] ||
        i->coin != run.coin) {
        run_out();
        run = *i;
    }
    run_n++;
    if (sums[f % KEPT].any) {
        unsigned char p[SUMS_SIZE] = { 0 };
        put(p + 1, f, 4);
        put(p + 5, sums[f % KEPT].fight, 4);
        put(p + 9, sums[f % KEPT].state, 4);
        run_out();
        record(p, sizeof p);
        sum_frame = f, sum_last = sums[f % KEPT].fight, sum_any = 1;
        memset(&sums[f % KEPT], 0, sizeof sums[0]);
    }
    if (out != NULL && f % FLUSH_EACH == 0) {
        fflush(out);
    }
}

void replay_save_frame(unsigned frame, const uint32_t player[2], int coin) {
    INPUTS* i = &kept[frame % KEPT];
    if (!keeping || frame < written) {
        return;
    }
    i->player[0] = (uint16_t)player[0], i->player[1] = (uint16_t)player[1];
    i->coin = coin != 0;
    newest = frame > newest ? frame : newest;
    for (; written + SURE <= newest; written++) {
        frame_out(written);
    }
}

void replay_save_color(int side, int slot, const uint8_t* piece, int size) {
    unsigned char p[COLOR_HEAD + REPLAY_COLOR];
    if (keeping && size > 0 && size <= REPLAY_COLOR && colors_kept < COLORS_FREE + written / COLORS_EACH) {
        colors_kept++;
        p[0] = COLOR, p[1] = (unsigned char)(side << 4 | slot), p[2] = (unsigned char)size;
        memcpy(p + COLOR_HEAD, piece, (size_t)size);
        run_out();
        record(p, (size_t)(COLOR_HEAD + size));
    }
}

static int sum_wanted(unsigned frame) {
    return keeping && frame % REPLAY_EACH == 0 && frame >= written && frame < written + KEPT;
}

void replay_save_fight(unsigned frame, const HOST_FIGHT* f) {
    if (sum_wanted(frame)) {
        sums[frame % KEPT].fight = replay_fight_sum(f);
        sums[frame % KEPT].any = 1;
    }
}

void replay_save_state(unsigned frame, uint32_t sum) {
    if (sum_wanted(frame)) {
        sums[frame % KEPT].state = sum;
    }
}

/* field by field, as what lies between them differs by host */
uint32_t replay_fight_sum(const HOST_FIGHT* f) {
    uint32_t h = 0x811C9DC5u;
    int i, k;
#define ADD(v) (h = (h ^ (uint32_t)(int32_t)(v)) * 0x01000193u, h ^= h >> 15)
    for (i = 0; i < 2; i++) {
        const HOST_TEAM* t = &f->team[i];
        for (k = 0; k < 3; k++) {
            const HOST_FIGHTER* p = &t->pl[k];
            ADD(p->vital), ADD(p->vital_red), ADD(p->pl_type), ADD(p->team_no), ADD(p->assist), ADD(p->be_flag);
            ADD(p->in_hyper), ADD(p->load_type), ADD(p->load_color), ADD(p->pl_color);
        }
        ADD(t->gauge), ADD(t->combo), ADD(t->gauge_level), ADD(t->cpu), ADD(t->win_cnt), ADD(t->hyper_cnt);
        ADD(t->team_hyper), ADD(t->combo_most), ADD(t->only);
    }
    ADD(f->scene), ADD(f->fight), ADD(f->vs_st), ADD(f->round_cnt), ADD(f->round_time), ADD(f->time_over);
    ADD(f->winner_id), ADD(f->stage_no), ADD(f->versus), ADD(f->ending);
#undef ADD
    return h;
}

void replay_save_close(void) {
    unsigned char p[5] = { COIN };
    int bad;
    if (!keeping) {
        return;
    }
    run_out();
    keeping = 0;
    tape_state = tape_state == TAPE_ON ? TAPE_DONE : tape_state;
    if (out == NULL) {
        return;
    }
    put(p + 1, written, 4);
    fwrite(p, 1, sizeof p, out);
    bad = ferror(out);
    bad |= fclose(out) != 0;
    out = NULL;
    host_log(bad ? "replay: it couldn't be written whole (%u frames)" : "replay: %u frames kept", written);
}

/* ---- reading one ---- */

typedef struct {
    unsigned frame;
    uint32_t fight, state;
} SUM;

typedef struct {
    unsigned frame;             /* from this one on */
    uint8_t where, size, piece[REPLAY_COLOR];
} COLORS;

static INPUTS* frames;
static SUM* checks;
static COLORS* colors;
static unsigned nframes, nchecks, check_at, frames_room, checks_room, ncolors, color_at, colors_room;

/* room for more of what's read: the list, or NULL when there's none */
static void* room(void* list, unsigned need, unsigned* has, size_t each) {
    unsigned to = *has == 0 ? 64 : *has;
    void* more;
    if (need <= *has) {
        return list;
    }
    while (to < need) {
        to *= 2;
    }
    more = realloc(list, to * each);
    if (more != NULL) {
        *has = to;
    }
    return more;
}

/* the records from p to end, after those before. 1: its end is there, 0: it goes on or was cut short, -1: it can't be
   right from here on */
static int records(const unsigned char* p, const unsigned char* end) {
    while (p < end) {
        int n = *p & ~COIN, i;
        size_t size = replay_record(p, (size_t)(end - p));
        if (size == 0) {
            return *p == (COIN | COLOR) ? -1 : 0;
        }
        if (*p == 0) {
            unsigned f = (unsigned)get(p + 1, 4);
            SUM* more = room(checks, nchecks + 1, &checks_room, sizeof *checks);
            if (more != NULL) {
                checks = more;
            }
            if (more == NULL || f >= FRAMES_MOST || (nchecks > 0 && f <= checks[nchecks - 1].frame)) {
                return -1;
            }
            checks[nchecks].frame = f;
            checks[nchecks].fight = (uint32_t)get(p + 5, 4);
            checks[nchecks++].state = (uint32_t)get(p + 9, 4);
        } else if (*p == COLOR) {
            int right = p[1] >> 4 <= 1 && (p[1] & 15) < REPLAY_SLOTS && ncolors < COLORS_MOST;
            COLORS* more = right ? room(colors, ncolors + 1, &colors_room, sizeof *colors) : NULL;
            if (more == NULL) {
                return -1;
            }
            colors = more;
            colors[ncolors].frame = nframes, colors[ncolors].where = p[1], colors[ncolors].size = p[2];
            memcpy(colors[ncolors++].piece, p + COLOR_HEAD, p[2]);
        } else if (*p == COIN) {
            return get(p + 1, 4) == nframes ? 1 : -1;
        } else {
            INPUTS* more = nframes + (unsigned)n <= FRAMES_MOST
                               ? room(frames, nframes + (unsigned)n, &frames_room, sizeof *frames) : NULL;
            if (more == NULL) {
                return -1;
            }
            frames = more;
            for (i = 0; i < n; i++, nframes++) {
                frames[nframes].player[0] = (uint16_t)get(p + 1, 2);
                frames[nframes].player[1] = (uint16_t)get(p + 3, 2);
                frames[nframes].coin = (*p & COIN) != 0;
            }
        }
        p += size;
    }
    return 0;
}

static int head(const unsigned char* p, REPLAY_HEAD* h) {
    memset(h, 0, sizeof *h);
    if (memcmp(p, magic, 4) == 0 && (p[4] > FORMAT || p[13] > REPLAY_RULES)) {
        h->newer = 1;
        return 0;
    }
    h->dc = p[5], h->unlock = p[6], h->freeplay = p[7], h->country = p[8], h->speed = p[9], h->type = p[10], h->lockstep = p[12];
    h->sum_parts = (uint16_t)get(p + 14, 2);
    h->build = get(p + 16, 8);
    h->data = get(p + 24, 8);
    h->clock = (int64_t)get(p + 32, 8);
    h->rate = (uint32_t)get(p + 40, 4);
    h->image[0][0] = (uint32_t)get(p + 44, 4), h->image[0][1] = (uint32_t)get(p + 48, 4);
    h->image[1][0] = (uint32_t)get(p + 52, 4), h->image[1][1] = (uint32_t)get(p + 56, 4);
    return memcmp(p, magic, 4) == 0 && p[4] == FORMAT && p[13] >= 1 && h->unlock <= 1 && h->freeplay <= 1 && h->speed <= 1 && h->type < GAME_TYPES && h->lockstep <= 1 && h->sum_parts >= 1 && h->sum_parts <= 4096;
}

int replay_open(const char* path, REPLAY_HEAD* h) {
    FILE* f = fopen(path, "rb");
    unsigned char* p = NULL;
    long size = 0;
    int ok = 0, whole = 0;
    replay_close();
    if (f == NULL) {
        host_log("replay: %s can't be opened", path);
        return 0;
    }
    if (fseek(f, 0, SEEK_END) == 0 && (size = ftell(f)) >= HEAD_SIZE && size <= FILE_MOST && fseek(f, 0, SEEK_SET) == 0) {
        p = malloc((size_t)size);
        ok = p != NULL && fread(p, 1, (size_t)size, f) == (size_t)size && head(p, h);
    }
    fclose(f);
    if (ok) {
        whole = records(p + HEAD_SIZE, p + size) == 1;
        ok = nframes > 0;
    }
    free(p);
    if (!ok) {
        host_log("replay: %s isn't a replay this version can read", path);
        replay_close();
        return 0;
    }
    host_log("replay: %s, %u frames, %u checksums, %ld bytes%s", path, nframes, nchecks, size, whole ? "" : ", cut short");
    return 1;
}

unsigned replay_frames(void) {
    return nframes;
}

int replay_frame(unsigned frame, uint32_t player[2], int* coin) {
    if (frame >= nframes) {
        return 0;
    }
    player[0] = frames[frame].player[0], player[1] = frames[frame].player[1];
    *coin = frames[frame].coin;
    return 1;
}

int replay_sums(unsigned frame, uint32_t* fight, uint32_t* state) {
    while (check_at < nchecks && checks[check_at].frame < frame) {
        check_at++;
    }
    if (check_at == nchecks || checks[check_at].frame != frame) {
        return 0;
    }
    *fight = checks[check_at].fight, *state = checks[check_at].state;
    return 1;
}

int replay_color(unsigned frame, int* side, int* slot, uint8_t* piece) {
    const COLORS* c = colors + color_at;
    if (color_at == ncolors || c->frame > frame) {
        return 0;
    }
    color_at++;
    *side = c->where >> 4, *slot = c->where & 15;
    memcpy(piece, c->piece, c->size);
    return c->size;
}

void replay_back(void) {
    check_at = color_at = 0;
}

void replay_close(void) {
    free(frames);
    free(checks);
    free(colors);
    frames = NULL, checks = NULL, colors = NULL;
    nframes = nchecks = check_at = frames_room = checks_room = ncolors = color_at = colors_room = 0;
}

int replay_live_open(const unsigned char* p, size_t n, REPLAY_HEAD* h) {
    replay_close();
    return n == HEAD_SIZE && head(p, h);
}

int replay_live_add(const unsigned char* p, size_t n) {
    return records(p, p + n) >= 0;
}
