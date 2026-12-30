/*
 * custom_color.c  Players' own colours for the fighters: palettes/ryu-hp.png is Ryu's when picked with heavy punch,
 * palettes/ryu.png his for every button without a file of its own.
 *
 * Only what is drawn changes. The game keeps its own colours, so its state, its saves and netplay's checksums are the
 * same with and without them; in a netplay match each player's are sent to the other, and kept
 * in its replay. As a frame's palettes are made ready to draw (nl_palette_show), a line that holds a fighter's own colours gets the player's instead, darkened when
 * the game has darkened it for a hyper combo, and faded or lit where the game does that. A flash of one colour or two
 * has the game's own colours, whoever it is, and keeps them
 */

#include <stdio.h>
#include <string.h>

#include "naomi_host.h"
#include "naomi_state.h"
#include "color_file.h"
#include "custom_color.h"
#include "../nl/nl_port.h"
#ifdef MVC2_NETPLAY
#include "../net/net_play.h"
#endif

/* a file's colours: six sets, each of eight lines of 16. The six fighters' lines are from LINE on (col_no_tbl) */
enum { ROWS = 8, ROW = 16, SETS = 6, SIDES = 2, TEAM = 3, PLAYERS = SIDES * TEAM, LINE = 16, FIGHTERS = 59,
       FLASHES = 8, SAID = 16 };

/* by pl_type (include/fighter.h) */
static const COLOR_NAME names[] = {
    { "ryu", 0 }, { "zangief", 1 }, { "gief", 1 }, { "guile", 2 }, { "morrigan", 3 }, { "anakaris", 4 },
    { "strider", 5 }, { "striderhiryu", 5 }, { "hiryu", 5 }, { "cyclops", 6 }, { "wolverine", 7 },
    { "adamantiumwolverine", 7 }, { "psylocke", 8 }, { "iceman", 9 }, { "rogue", 10 }, { "captainamerica", 11 },
    { "capamerica", 11 }, { "spiderman", 12 }, { "hulk", 13 }, { "venom", 14 }, { "doom", 15 }, { "drdoom", 15 },
    { "doctordoom", 15 }, { "tron", 16 }, { "tronbonne", 16 }, { "jill", 17 }, { "jillvalentine", 17 },
    { "hayato", 18 }, { "rubyheart", 19 }, { "ruby", 19 }, { "sonson", 20 }, { "amingo", 21 }, { "marrow", 22 },
    { "cable", 23 }, { "abyss", 24 }, { "abyss1", 24 }, { "abyss2", 25 }, { "abyss3", 26 }, { "chunli", 27 },
    { "megaman", 28 }, { "rockman", 28 }, { "roll", 29 }, { "akuma", 30 }, { "gouki", 30 }, { "bbhood", 31 },
    { "babybonniehood", 31 }, { "bulleta", 31 }, { "felicia", 32 }, { "charlie", 33 }, { "nash", 33 }, { "sakura", 34 },
    { "dan", 35 }, { "cammy", 36 }, { "dhalsim", 37 }, { "sim", 37 }, { "mbison", 38 }, { "bison", 38 },
    { "dictator", 38 }, { "ken", 39 }, { "gambit", 40 }, { "juggernaut", 41 }, { "juggs", 41 }, { "storm", 42 },
    { "sabretooth", 43 }, { "magneto", 44 }, { "shumagorath", 45 }, { "shuma", 45 }, { "warmachine", 46 },
    { "silversamurai", 47 }, { "samurai", 47 }, { "omegared", 48 }, { "omega", 48 }, { "spiral", 49 },
    { "colossus", 50 }, { "ironman", 51 }, { "sentinel", 52 }, { "blackheart", 53 }, { "thanos", 54 }, { "jin", 55 },
    { "captaincommando", 56 }, { "capcom", 56 }, { "commando", 56 }, { "bonewolverine", 57 }, { "boneclaw", 57 },
    { "boneclawwolverine", 57 }, { "wolverinebone", 57 }, { "servbot", 58 }, { "kobun", 58 }, { NULL, 0 }
};

/* a colour's number, by the button that picks it in the character select (select.c's sel_color_get) */
static const COLOR_NAME buttons[] = {
    { "lp", 0 }, { "lk", 1 }, { "hp", 2 }, { "hk", 3 }, { "a1", 4 }, { "a2", 5 }, { NULL, 0 }
};

/* a fighter's colours from a file: the fighter, the colour picked, a bit for each row given, and the rows (0RGB) */
typedef struct {
    int who, color;             /* -1 none */
    int rows;
    uint16_t own[ROWS][ROW];
} COLORS;

static COLORS player[PLAYERS];  /* as pl_work: player 1's first, player 2's first, player 1's second... */

static const char* const words[] = { "all", "mine", "off" };
enum { ALL, MINE, OFF, WORDS };
static int shown;

#ifdef MVC2_NETPLAY
static const char* names_of(int who) {
    int i;
    for (i = 0; names[i].name != NULL && names[i].no != who; i++) {
    }
    return names[i].name != NULL ? names[i].name : "a fighter";
}
#endif

int custom_color_shown(void) {
    return shown;
}

const char* custom_color_word(void) {
    return words[shown];
}

void custom_color_turn(int way) {
    shown = (shown + way + WORDS) % WORDS;
    config_set("custom_colors", words[shown]);
}

/* a row to be shown: 12 bits a colour, whatever it came with; the first is always clear and isn't used. 0 for one of a
   single colour (what fills a list made longer, or a fighter made a shadow): the game's row stays */
static int row_ok(uint16_t* row) {
    int i, differ = 0;
    row[0] = 0;
    for (i = 1; i < ROW; i++) {
        row[i] &= 0x0FFF;
        differ |= row[i] != row[1];
    }
    return differ;
}

/* the colours in the file for a fighter and colour, read again each time, so a file just put there is found */
static void read_file(COLORS* c, int who, int color) {
    static char last[SAID][400];
    static int at;
    char folder[1024], path[1300], file[256], said[400];
    uint32_t list[COLOR_FILE_MOST];
    const char* why;
    int n, r, i;
    memset(c, 0, sizeof *c);
    c->who = who;
    c->color = color;
    snprintf(folder, sizeof folder, "%s", host_save_path("palettes"));
    if (!color_file_find(folder, names, buttons, who, color, file, sizeof file)) {
        return;
    }
    snprintf(path, sizeof path, "%s/%s", folder, file);
    n = color_png_file(path, list, &why);
    for (r = 0; (r + 1) * ROW <= n && r < ROWS; r++) {
        for (i = 0; i < ROW; i++) {
            uint32_t v = list[r * ROW + i], red = v >> 16 & 255, green = v >> 8 & 255, blue = v & 255;
            c->own[r][i] = (uint16_t)((red + 8) / 17 << 8 | (green + 8) / 17 << 4 | (blue + 8) / 17);
        }
        c->rows |= row_ok(c->own[r]) << r;
    }
    if (c->rows == 0) {
        snprintf(said, sizeof said, "palettes/%s isn't used: %s", file, n == 0 ? why : "it needs 16 colours or more");
    } else {
        snprintf(said, sizeof said, "palettes/%s: read", file);
    }
    for (i = 0; i < SAID && strcmp(said, last[i]) != 0; i++) {
    }
    if (i == SAID) {            /* not said lately */
        strcpy(last[at++ % SAID], said);
        host_log("%s", said);
    }
}

static int fighter_ok(int who, int color) {
    return who >= 0 && who < FIGHTERS && color >= 0 && color < SETS;
}

/* the fighters are loaded and drawn: from the versus picture to the fight's result, and the attract's fight */
static int fighting(const HOST_FIGHT* f) {
    return f->scene == HOST_SCENE_VERSUS || f->scene == HOST_SCENE_FIGHT || f->scene == HOST_SCENE_RESULT ||
           f->scene == HOST_SCENE_DEMO;
}

#ifdef MVC2_NETPLAY
/* the players' colours shared in a netplay match: each side reads its own team's files and sends the colours alone,
   never the file: the fighter, the colour picked, the rows' bits, then each row's colours 1 to 15, 12 bits each with
   the last half byte 0 */
enum { ROW_BYTES = 23, PIECE_MOST = 3 + ROWS * ROW_BYTES };
typedef char piece_fits[(int)PIECE_MOST <= (int)SHARE_MOST && (int)TEAM <= (int)SHARE_SLOTS ? 1 : -1];

static COLORS sent[TEAM], theirs[SIDES][TEAM];       /* theirs: by side, as in a match watched both come */
static int theirs_new;

static int pack(const COLORS* c, uint8_t* p) {
    int n = 3, r, i, k;
    p[0] = (uint8_t)c->who;
    p[1] = (uint8_t)c->color;
    p[2] = (uint8_t)c->rows;
    for (r = 0; r < ROWS; r++) {
        if (c->rows >> r & 1) {
            memset(p + n, 0, ROW_BYTES);
            for (k = 0; k < (ROW - 1) * 3; k++) {
                i = c->own[r][1 + k / 3] >> (8 - k % 3 * 4) & 15;
                p[n + k / 2] |= (uint8_t)(k & 1 ? i : i << 4);
            }
            n += ROW_BYTES;
        }
    }
    return n;
}

/* the other side's bytes, which can be anything: 0 unless they are exactly a fighter's colours */
static int unpack(COLORS* c, const uint8_t* p, int size) {
    int n = 3, want = 3, r, k;
    memset(c, 0, sizeof *c);
    c->who = c->color = -1;
    if (size < 3 || !fighter_ok(p[0], p[1])) {
        return 0;
    }
    for (r = 0; r < ROWS; r++) {
        want += p[2] >> r & 1 ? ROW_BYTES : 0;
    }
    if (size != want) {
        return 0;
    }
    for (r = 0; r < ROWS; r++) {
        if (p[2] >> r & 1) {
            for (k = 0; k < (ROW - 1) * 3; k++) {
                c->own[r][1 + k / 3] |= (uint16_t)((k & 1 ? p[n + k / 2] & 15 : p[n + k / 2] >> 4) << (8 - k % 3 * 4));
            }
            n += ROW_BYTES;
            c->rows |= row_ok(c->own[r]) << r;
        }
    }
    c->who = p[0];
    c->color = p[1];
    return 1;
}

static int share_piece(int slot) {
    uint8_t piece[SHARE_MOST];
    int n = pack(&sent[slot], piece);
    if (!net_share(slot, piece, n)) {
        return 0;
    }
    net_share_kept(!net_mine(0), slot, piece, n);
    return 1;
}

static void share(int slot, int who, int color) {
    if (sent[slot].who == who && sent[slot].color == color) {
        return;
    }
    read_file(&sent[slot], who, color);
    if (!share_piece(slot)) {
        sent[slot].who = -1;    /* tried again */
    }
}

static void theirs_clear(void) {
    int i;
    for (i = 0; i < TEAM; i++) {
        theirs[0][i].who = theirs[1][i].who = -1;
        theirs[0][i].rows = theirs[1][i].rows = 0;
    }
    theirs_new = 1;
}

/* a match watched: both players' colours, as they came to be in it */
static void watched_colors(void) {
    uint8_t piece[SHARE_MOST];
    COLORS c;
    int n, pl, slot;
    while ((n = net_watch_color(&pl, &slot, piece)) != 0) {
        if (n < 0) {
            theirs_clear();
        } else if (slot < TEAM && unpack(&c, piece, n)) {
            theirs[pl][slot] = c;
            theirs_new = 1;
        }
    }
}

void custom_color_net(void) {
    const HOST_PROGRAM* p = board_program();
    HOST_FIGHT f;
    uint8_t piece[SHARE_MOST];
    COLORS c;
    int i, n, mine, other = net_mine(0);
    if (net_watching()) {
        watched_colors();
        return;
    }
    if (!net_play() || net_over()) {
        return;
    }
    if (net_share_first()) {
        for (i = 0; i < TEAM; i++) {
            sent[i].who = -1;
            sent[i].rows = 0;
        }
        theirs_clear();
    }
    for (i = 0; i < TEAM; i++) {
        static int said;
        if ((n = net_shared(i, piece)) > 0 && unpack(&c, piece, n)) {
            theirs[other][i] = c;
            net_share_kept(other, i, piece, n);
            theirs_new = 1;
            if (c.rows != 0 && said < 40) {
                said++;
                host_log("the other player's colours for %s came", names_of(c.who));
            }
        }
    }
    if (shown == OFF) {
        /* not shown to the other player either */
        for (i = 0; i < TEAM; i++) {
            if (sent[i].who >= 0) {
                sent[i].rows = 0;
                share_piece(i);
                sent[i].who = -1;
            }
        }
        return;
    }
    if (p == NULL || p->fight == NULL) {
        return;
    }
    p->fight(&f);
    mine = net_mine(0) ? 0 : 1;
    if (!fighting(&f)) {
        for (i = 0; i < TEAM; i++) {
            sent[i].who = -1;       /* the files are read again for the next fight */
        }
        return;
    }
    if (f.team[mine].cpu) {
        return;
    }
    for (i = 0; i < TEAM; i++) {
        const HOST_FIGHTER* w = &f.team[mine].pl[i];
        if (fighter_ok(w->load_type, w->load_color)) {
            share(i, w->load_type, w->load_color);
        }
    }
}
#endif

/* a player's colours: this side's from the file, the other side's as they came */
static void load(int no, int who, int color) {
#ifdef MVC2_NETPLAY
    if (net_watching() || (net_play() && !net_mine(no % SIDES))) {
        int i;
        memset(&player[no], 0, sizeof player[no]);
        player[no].who = who;
        player[no].color = color;
        for (i = 0; i < TEAM; i++) {
            if (theirs[no % SIDES][i].who == who && theirs[no % SIDES][i].color == color) {
                player[no] = theirs[no % SIDES][i];
            }
        }
        return;
    }
#endif
    read_file(&player[no], who, color);
}

/* a colour at half its brightness, as sprite.c's col_send makes it */
static uint16_t dark(uint16_t c) {
    return (uint16_t)((c & 0xF000) | (c >> 1 & 0x0777));
}

/* the line's colours are the game's row: 1 as it is, 2 darkened, else 0 */
static int is(const uint16_t* line, const uint16_t* row) {
    int i, same = 1, half = 1;
    for (i = 1; i < ROW && (same || half); i++) {
        same = same && line[i] == row[i];
        half = half && line[i] == dark(row[i]);
    }
    return same ? 1 : half ? 2 : 0;
}

static int part(uint16_t c, int k) {
    return c >> k * 4 & 15;
}

static int inside(float x) {
    return x < 0 ? 0 : x > 15 ? 15 : (int)(x + 0.5f);
}

/* a line that is the game's row one step into a fade: every colour moved by one scale, and red, green and blue each by
   a step, stopping at 0 and 15. The player's row is changed the same way */
static int shade(uint16_t* line, const uint16_t* row, const uint16_t* own) {
    float from[3], to[3], step[3], var = 0, both = 0, scale, steps = 0;
    int n[3], i, k, all = 0, known = 0;
    for (k = 0; k < 3; k++) {
        int a = 0, b = 0;
        n[k] = 0;
        for (i = 1; i < ROW; i++) {
            int v = part(line[i], k);
            if (v > 0 && v < 15) {      /* one at 0 or 15 may have been stopped there */
                a += part(row[i], k);
                b += v;
                n[k]++;
            }
        }
        from[k] = n[k] ? (float)a / n[k] : 0;
        to[k] = n[k] ? (float)b / n[k] : 0;
        for (i = 1; i < ROW; i++) {
            int v = part(line[i], k);
            if (v > 0 && v < 15) {
                float d = part(row[i], k) - from[k];
                var += d * d;
                both += d * (v - to[k]);
            }
        }
        all += n[k];
    }
    if (all < 12 || var < 40 || both < var * 0.2f || both > var * 1.4f) {
        return 0;
    }
    scale = both / var;
    for (k = 0; k < 3; k++) {
        step[k] = to[k] - from[k] * scale;
        steps += n[k] ? step[k] : 0;
        known += n[k] != 0;
    }
    for (k = 0; k < 3; k++) {
        step[k] = n[k] ? step[k] : steps / known;
        for (i = 1; i < ROW; i++) {
            float x = part(row[i], k) * scale + step[k], off = (x < 0 ? 0 : x > 15 ? 15 : x) - part(line[i], k);
            if (off > 1.35f || off < -1.35f) {
                return 0;
            }
        }
    }
    for (i = 1; i < ROW; i++) {
        uint16_t v = line[i] & 0xF000;
        for (k = 0; k < 3; k++) {
            v |= (uint16_t)(inside(part(own[i], k) * scale + step[k]) << k * 4);
        }
        line[i] = v;
    }
    return 1;
}

/* a line near the game's row, as a glow leaves it: each colour of the player's moved as the game's was */
static void glow(uint16_t* line, const uint16_t* row, const uint16_t* own) {
    int i, k, far = 0;
    for (i = 1; i < ROW; i++) {
        for (k = 0; k < 3; k++) {
            int d = part(line[i], k) - part(row[i], k);
            far += d < 0 ? -d : d;
        }
    }
    for (i = 1; i < ROW && far < (ROW - 1) * 3 * 5; i++) {
        uint16_t v = line[i] & 0xF000;
        for (k = 0; k < 3; k++) {
            int x = part(own[i], k) + part(line[i], k) - part(row[i], k);
            v |= (uint16_t)((x < 0 ? 0 : x > 15 ? 15 : x) << k * 4);
        }
        line[i] = v;
    }
}

/* a line with the player's colours instead of the game's: when it holds one of the game's rows (its own first, then the
   others, as the game puts some on other lines), and when it is its own row changed. The game's alpha stays, and so do
   the flashes, FLASHES of them for each body row */
static void take(uint16_t* line, int at, const HOST_FIGHTER* w, const COLORS* c) {
    const uint16_t *set = w->colors + w->pl_color * ROWS * ROW, *row, *flash = w->colors + SETS * ROWS * ROW;
    int k, i, how, same = 0;
    for (k = 0; k < ROWS; k++) {
        int r = (at + k) % ROWS;
        row = set + r * ROW;
        if ((how = is(line, row)) != 0) {
            for (i = 1; i < ROW && c->rows >> r & 1; i++) {
                uint16_t v = (uint16_t)(c->own[r][i] | (row[i] & 0xF000));
                line[i] = how == 2 ? dark(v) : v;
            }
            return;
        }
    }
    row = set + at * ROW;
    if ((c->rows >> at & 1) == 0 || at >= w->body_rows) {
        return;
    }
    for (i = 1, how = 1; i < ROW; i++) {
        same += line[i] == row[i];
        how = how && line[i] == line[1];
    }
    for (k = 0; k < FLASHES * w->body_rows && !how; k++) {
        how = is(line, flash + k * ROW);
    }
    if (how) {
        return;
    }
    if (same >= 8) {            /* most of the row's colours are there, as in Iceman's armour: just those */
        for (i = 1; i < ROW; i++) {
            if (line[i] == row[i]) {
                line[i] = (uint16_t)(c->own[at][i] | (row[i] & 0xF000));
            }
        }
    } else if (!shade(line, row, c->own[at])) {
        glow(line, row, c->own[at]);
    }
}

/* whether a side's own colours are shown: its own player's, and with all the other player's or the computer's */
static int wanted(int s, const HOST_TEAM* t) {
#ifdef MVC2_NETPLAY
    if (net_play() || net_watching()) {
        return shown == ALL || (net_play() && net_mine(s));
    }
#endif
    return shown == ALL || !t->cpu;
}

/* two of the same fighter in the same colours: player 2 keeps the game's, to tell them apart */
static int twin(int no) {
    int i;
    for (i = 0; no % SIDES == 1 && i < PLAYERS; i += SIDES) {
        if (player[i].who == player[no].who && player[i].rows == player[no].rows &&
            memcmp(player[i].own, player[no].own, sizeof player[i].own) == 0) {
            return 1;
        }
    }
    return 0;
}

/* the palettes about to be drawn, 16 colours a line */
static void show(uint16_t* lines) {
    const HOST_PROGRAM* p = board_program();
    HOST_FIGHT f;
    int i, r;
    if (shown == OFF || p == NULL || p->fight == NULL) {
        return;
    }
    p->fight(&f);
    if (!fighting(&f)) {
        for (i = 0; i < PLAYERS; i++) {
            player[i].who = -1;     /* the files are read again for the next fight */
        }
        return;
    }
#ifdef MVC2_NETPLAY
    if (theirs_new) {
        theirs_new = 0;
        for (i = 0; i < PLAYERS; i++) {
            if (net_watching() || !net_mine(i % SIDES)) {
                player[i].who = -1;     /* looked up again */
            }
        }
    }
#endif
    for (i = 0; i < PLAYERS; i++) {
        const HOST_TEAM* t = &f.team[i % SIDES];
        const HOST_FIGHTER* w = &t->pl[i / SIDES];
        int early = f.scene == HOST_SCENE_VERSUS;   /* read one a frame before the fight, each in its own frame */
        int who = early ? w->load_type : w->pl_type, color = early ? w->load_color : w->pl_color;
        if (!fighter_ok(who, color) || !wanted(i % SIDES, t)) {
            continue;
        }
        if (player[i].who != who || player[i].color != color) {
            load(i, who, color);
            if (early) {
                return;
            }
        }
    }
    for (i = 0; i < PLAYERS; i++) {
        const HOST_TEAM* t = &f.team[i % SIDES];
        const HOST_FIGHTER* w = &t->pl[i / SIDES];
        uintptr_t a = (uintptr_t)w->colors;
        if (a < NAOMI_RAM_BASE || a - NAOMI_RAM_BASE > host_ram_size - (SETS * ROWS + FLASHES * 2) * ROW * 2 || (a & 1) != 0 ||
            !fighter_ok(w->pl_type, w->pl_color) || w->body_rows > 2 || player[i].who != w->pl_type || player[i].color != w->pl_color ||
            player[i].rows == 0 || !wanted(i % SIDES, t) || twin(i)) {
            continue;
        }
        for (r = 0; r < ROWS; r++) {
            take(lines + (LINE + i * ROWS + r) * ROW, r, w, &player[i]);
        }
    }
}

void custom_color_start(void) {
    const char* v = config_get("custom_colors");
    int i;
    for (i = 0; v != NULL && i < WORDS; i++) {
        if (strcmp(v, words[i]) == 0) {
            shown = i;
        }
    }
    for (i = 0; i < PLAYERS; i++) {
        player[i].who = -1;
    }
    nl_palette_show = show;
}
