/*
 * lobby_tv.c  Decomp-TV (lobby_tv.h). The host's game sends the match's replay to the server as it grows, some seconds
 * late so that nobody can coach from it, and the server passes it on to those watching. The other player's game sends
 * only a checksum now and then, which shows that the match is real. Neither ever connects to anyone who watches.
 */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lobby_link.h"
#include "lobby_tv.h"
#include "net_replay.h"

enum { LATE_S = 5, SECOND_MS = 1000, IDLE_MS = 30000 /* with nobody watching */, AGAIN_MS = 5000, END_MS = 8000,
       PIECE = 340 /* bytes a line, in base64 within LINK_LINE */, LINES_A_TICK = 8, SUM_EACH = 640, MOST_GAMES = 200 };

static const char letters[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

static void encode(char* to, const unsigned char* p, size_t n) {
    for (; n > 0; p += 3, n -= n < 3 ? n : 3) {
        uint32_t v = (uint32_t)p[0] << 16 | (n > 1 ? (uint32_t)p[1] << 8 : 0) | (n > 2 ? p[2] : 0);
        *to++ = letters[v >> 18];
        *to++ = letters[v >> 12 & 63];
        *to++ = n > 1 ? letters[v >> 6 & 63] : '=';
        *to++ = n > 2 ? letters[v & 63] : '=';
    }
    *to = 0;
}

/* how many bytes, or 0 when it isn't base64 */
static size_t decode(unsigned char* to, size_t most, const char* s) {
    size_t n = 0, len = strlen(s);
    uint32_t v = 0;
    int bits = 0;
    if (len % 4 != 0) {
        return 0;
    }
    for (; *s != 0 && *s != '='; s++) {
        const char* at = strchr(letters, *s);
        if (at == NULL) {
            return 0;
        }
        v = v << 6 | (uint32_t)(at - letters);
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            if (n == most) {
                return 0;
            }
            to[n++] = (unsigned char)(v >> bits);
        }
    }
    return n;
}

/* ---- a match told ---- */

static char id[24];             /* "" once it's all told, or can't be */
static int hosts, viewers;
static LINK* sock;
static int ready;               /* the other player allows it too: the server said where to go on */
static size_t sent, late[LATE_S];   /* the tape's bytes sent, and how long it was each of the last seconds */
static double retry_at, second_at, idle_at, end_at;
static size_t game_at[MOST_GAMES];   /* how long it was as each game was finished */
static int games, games_told;
static unsigned sum_told;
static int sums_told;

static void hang_up(void) {
    link_close(sock);
    sock = NULL;
    ready = viewers = 0;
}

void tv_match(const char* match, int host) {
    hang_up();
    snprintf(id, sizeof id, "%s", match);
    hosts = host;
    sent = 0;
    memset(late, 0, sizeof late);
    retry_at = second_at = idle_at = end_at = 0;
    games = games_told = sums_told = 0;
    replay_tape_ask();
}

void tv_game(void) {
    const unsigned char* tape;
    if (id[0] != 0 && games < MOST_GAMES) {
        game_at[games++] = replay_tape(&tape);
    }
}

int tv_viewers(void) {
    return viewers;
}

/* the tape's next records, up to there, a line at a time */
static void send_to(const unsigned char* tape, size_t to) {
    char line[LINK_LINE];
    int i;
    for (i = 0; i < LINES_A_TICK && sent < to; i++) {
        size_t n = sent == 0 ? REPLAY_HEAD_SIZE : 0;
        int k;
        size_t more;
        while (sent > 0 && (more = replay_record(tape + sent + n, to - sent - n)) != 0 && n + more <= PIECE) {
            n += more;
        }
        k = snprintf(line, sizeof line, "DATA %u ", (unsigned)sent);
        encode(line + k, tape + sent, n);
        link_say(sock, line);
        sent += n;
    }
}

static void tell_host(double now) {
    const unsigned char* tape;
    size_t n = replay_tape(&tape), to = late[0];
    char line[32];
    int due = 0;
    if (now >= second_at) {
        memmove(late, late + 1, sizeof late - sizeof late[0]);
        late[LATE_S - 1] = n;
        second_at = now + SECOND_MS;
        due = viewers > 0 || now >= idle_at;
        idle_at = due ? now + IDLE_MS : idle_at;
    }
    if (replay_tape_done()) {
        to = n;
    } else if (games_told < games && to < game_at[games_told]) {
        to = game_at[games_told];       /* a game that's over is no secret */
    }
    if (sent == 0 ? n >= REPLAY_HEAD_SIZE : due || replay_tape_done() || games_told < games) {
        send_to(tape, sent == 0 ? REPLAY_HEAD_SIZE : to);
    }
    while (games_told < games && sent >= game_at[games_told]) {
        snprintf(line, sizeof line, "GAME %d", ++games_told);
        link_say(sock, line);
    }
    if (replay_tape_done() && sent == n && end_at == 0) {
        link_say(sock, "END");
        end_at = now + END_MS;
    }
}

static void tell_joiner(double now) {
    unsigned frame;
    uint32_t sum;
    char line[48];
    if (replay_tape_sum(&frame, &sum) && frame % SUM_EACH == 0 && (!sums_told || frame != sum_told)) {
        snprintf(line, sizeof line, "SUM %u %u", frame, (unsigned)sum);
        link_say(sock, line);
        sum_told = frame, sums_told = 1;
    }
    if (replay_tape_done() && end_at == 0) {
        end_at = now + 1;
    }
}

void tv_tick(double now, const char* server, const char* game, const char* token) {
    char line[LINK_LINE];
    const unsigned char* tape;
    if (id[0] == 0 || replay_tape(&tape) == 0) {
        return;
    }
    if (sock == NULL) {
        if (now < retry_at) {
            return;
        }
        retry_at = now + AGAIN_MS;
        snprintf(line, sizeof line, "/api/tv?game=%s&id=%s", game, id);
        sock = link_open(server, line, token);
        if (sock == NULL) {
            id[0] = 0;
            return;
        }
    }
    while (link_read(sock, line)) {
        if (strncmp(line, "AT ", 3) == 0 && !ready) {
            size_t at = (size_t)strtoul(line + 3, NULL, 10);
            sent = at <= replay_tape(&tape) ? at : sent;
            ready = 1;
        } else if (strncmp(line, "WATCHING ", 9) == 0) {
            viewers = atoi(line + 9);
            ready |= !hosts;
        }
    }
    if (ready && link_state(sock) == LINK_OPEN) {
        hosts ? tell_host(now) : tell_joiner(now);
    }
    if (link_state(sock) == LINK_OVER || (end_at != 0 && now >= end_at) || (replay_tape_done() && !ready)) {
        int status = link_status(sock);
        /* refused, or the server let go of it: it's over. A lost connection is tried again */
        if (end_at != 0 || replay_tape_done() || (status >= 400 && status < 500 && status != 429)) {
            id[0] = 0;
        }
        hang_up();
        games_told = 0;
        retry_at = now + AGAIN_MS;
    }
}

/* ---- a match watched ---- */

static LINK* watch;
static TV_SCREEN screen;
static char names[2][20];
static int live, others, no_key;

void tv_watch_close(void) {
    link_close(watch);
    watch = NULL;
    names[0][0] = names[1][0] = 0;
    live = others = 0;
}

static void watch_over(const char* why) {
    link_close(watch);
    watch = NULL;
    screen.end(why);
}

void tv_watch(const char* server, const char* game, const char* token, const char* code, const TV_SCREEN* to) {
    char path[96];
    int n = (int)strcspn(code, "/");
    tv_watch_close();
    screen = *to;
    snprintf(path, sizeof path, "/api/watch?game=%s&code=%.*s&n=%d", game, n, code, code[n] != 0 ? atoi(code + n + 1) : 0);
    no_key = token[0] == 0;
    watch = !no_key ? link_open(server, path, token) : NULL;
}

static void refused(int status) {
    watch_over(status == 404   ? "This match can't be watched any more."
               : status == 401 ? "Sign in first: choose PLAY ONLINE, then try again."
               : status == 503 ? "Too many are watching this match."
               : status == 429 ? "Too many tries. Wait a few minutes."
               : status == 403 ? "This account is banned."
                               : "The server couldn't be reached.");
}

void tv_watch_tick(void) {
    char line[LINK_LINE];
    unsigned char bytes[LINK_LINE];
    int ok = 1;
    if (watch == NULL) {
        if (no_key) {
            no_key = 0;
            refused(401);
        }
        return;
    }
    while (ok && link_read(watch, line)) {
        if (strncmp(line, "NAMES ", 6) == 0) {
            sscanf(line + 6, "%16s %16s", names[0], names[1]);
        } else if (strncmp(line, "HEAD ", 5) == 0) {
            ok = screen.head(bytes, decode(bytes, sizeof bytes, line + 5));
        } else if (strncmp(line, "DATA ", 5) == 0) {
            ok = screen.data(bytes, decode(bytes, sizeof bytes, line + 5));
        } else if (strncmp(line, "FROM ", 5) == 0) {
            live = strcmp(line + 5, "LIVE") == 0;
            screen.from(live ? 0xFFFFFFFFu : (unsigned)strtoul(line + 5, NULL, 10));
        } else if (strncmp(line, "WATCHING ", 9) == 0) {
            others = atoi(line + 9);
        } else if (strncmp(line, "END", 3) == 0) {
            watch_over(line[3] != 0 ? "This match can't be watched any more." : live ? "The match is over." : "The replay has ended.");
            return;
        }
    }
    if (!ok) {
        watch_over("This match couldn't be read.");
    } else if (link_state(watch) == LINK_OVER) {
        if (names[0][0] == 0) {
            refused(link_status(watch));
        } else {
            watch_over("The connection was lost.");
        }
    }
}

const char* tv_name(int side) {
    return strcmp(names[side], "-") == 0 ? "" : names[side];
}

int tv_live(void) {
    return live;
}

int tv_others(void) {
    return others;
}
