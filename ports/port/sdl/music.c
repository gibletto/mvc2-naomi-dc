/*
 * music.c  The player's own songs in place of the game's: Ogg Vorbis files in the music folder, named as the Steam
 * collection names them (SELC.ogg, or .sngw; ADX_SELC.ogg too). The sound code asks for a song by that name each time
 * the game starts one (snd.h's SND_MUSIC), and leaves its own out when there is a file. A thread of its own reads and
 * decodes the file; the game's thread only mixes what is ready. Nothing here is seen by the game, so netplay's two
 * sides can have different songs.
 */

#include <ctype.h>
#include <dirent.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <pthread.h>
#include <strings.h>
#endif

#define OV_EXCLUDE_STATIC_CALLBACKS
#include <vorbis/vorbisfile.h>

#include "music.h"
#include "naomi_host.h"
#include "snd.h"

/* the songs' names, and whether the game's own goes round */
static const struct {
    const char* name;
    int loop;
} songs[] = {
    { "SELC", 1 }, { "S000", 1 }, { "S010", 1 }, { "S020", 1 }, { "S030", 1 }, { "S040", 1 }, { "S050", 1 },
    { "S060", 1 }, { "S070", 1 }, { "S080", 1 }, { "S090", 1 }, { "S0A0", 1 }, { "S0B0", 1 }, { "CAPL", 0 },
    { "OPEN", 0 }, { "STAF", 0 }, { "CONT", 1 }, { "HERE", 0 }, { "OVER", 0 }, { "RANK", 1 }, { "WINS", 1 },
    { "MENU", 1 },
};
enum { SONGS = sizeof songs / sizeof songs[0] };
static char files[SONGS][1200];     /* each one's file, "" for none */
static int n_files;

/* ---- the thread's lock and wake ---- */

#ifdef _WIN32
#define same_name _stricmp
static CRITICAL_SECTION lock;
static CONDITION_VARIABLE wake, made;
#define LOCK() EnterCriticalSection(&lock)
#define UNLOCK() LeaveCriticalSection(&lock)
#define WAKE() WakeConditionVariable(&wake)
#define SLEEP() SleepConditionVariableCS(&wake, &lock, INFINITE)
#define MADE() WakeConditionVariable(&made)
#define WAIT_MADE() SleepConditionVariableCS(&made, &lock, INFINITE)
#else
#define same_name strcasecmp
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t wake = PTHREAD_COND_INITIALIZER, made = PTHREAD_COND_INITIALIZER;
#define LOCK() pthread_mutex_lock(&lock)
#define UNLOCK() pthread_mutex_unlock(&lock)
#define WAKE() pthread_cond_signal(&wake)
#define SLEEP() pthread_cond_wait(&wake, &lock)
#define MADE() pthread_cond_signal(&made)
#define WAIT_MADE() pthread_cond_wait(&made, &lock)
#endif

/* ---- what the two threads share, under the lock ---- */

#define RING 32768                  /* the samples decoded ahead, 0.7 s */
static struct {
    unsigned turn;                  /* the song asked for: one more at each start and stop */
    int playing;
    int loop;
    char path[1200];
    int16_t ring[RING][2];
    uint32_t in, out;               /* the samples put in and taken, of this turn */
    int ended;                      /* no more to come */
    int failed;                     /* the file can't be played */
} now;

/* ---- the file, on the thread ---- */

#define TAPS 32
#define PHASES 256
#define CHUNK 1024

typedef struct {
    OggVorbis_File vf;
    int open, ch, section;
    long rate;
    ogg_int64_t at, from, to;       /* the next sample; the part that goes round */
    int loop, holes;
    int moved;                      /* samples read since it last went round */
    /* the resampler: the last samples in, and how far the next one out is into them */
    float in[2][CHUNK + TAPS];
    int have;
    double pos, step;
    float sinc[PHASES + 1][TAPS];
} SOURCE;

static SOURCE src;

/* a windowed sinc for each part of a sample, cut at the lower rate's top */
static void sinc_make(SOURCE* s) {
    double cut = s->rate > SND_RATE ? 0.95 * SND_RATE / (double)s->rate : 0.95;
    int p, i;
    for (p = 0; p <= PHASES; p++) {
        double sum = 0;
        for (i = 0; i < TAPS; i++) {
            double x = i - (TAPS / 2 - 1) - (double)p / PHASES, w = x / (TAPS / 2);
            double h = x == 0 ? cut : sin(M_PI * cut * x) / (M_PI * x);
            h *= w <= -1 || w >= 1 ? 0 : 0.42 + 0.5 * cos(M_PI * w) + 0.08 * cos(2 * M_PI * w);
            s->sinc[p][i] = (float)h;
            sum += h;
        }
        for (i = 0; i < TAPS; i++) {
            s->sinc[p][i] /= (float)sum;
        }
    }
}

/* a whole number from a comment; -1 when it isn't one */
static ogg_int64_t tag(vorbis_comment* c, const char* name) {
    const char* v = vorbis_comment_query(c, name, 0);
    ogg_int64_t n = 0;
    int i;
    if (v == NULL || v[0] == 0) {
        return -1;
    }
    for (i = 0; v[i] != 0; i++) {
        if (!isdigit((unsigned char)v[i]) || i > 11) {
            return -1;
        }
        n = n * 10 + (v[i] - '0');
    }
    return n;
}

static void source_close(SOURCE* s) {
    if (s->open) {
        ov_clear(&s->vf);
        s->open = 0;
    }
}

/* LoopStart and LoopEnd are the Steam collection's, LOOPSTART and LOOPLENGTH what other games use; without either the
   whole file goes round */
static int source_open(SOURCE* s, const char* path, int loop) {
    const char* name = strrchr(path, '/') != NULL ? strrchr(path, '/') + 1 : path;
    vorbis_info* vi;
    vorbis_comment* vc;
    ogg_int64_t total, a, b;
    FILE* f = fopen(path, "rb");
    if (f == NULL) {
        host_log("music: %s can't be opened", name);
        return 0;
    }
    if (ov_open(f, &s->vf, NULL, 0) != 0) {
        fclose(f);
        host_log("music: %s isn't an Ogg Vorbis file", name);
        return 0;
    }
    s->open = 1;
    vi = ov_info(&s->vf, -1);
    vc = ov_comment(&s->vf, -1);
    total = ov_pcm_total(&s->vf, -1);
    if (vi == NULL || vi->channels < 1 || vi->channels > 2 || vi->rate < 8000 || vi->rate > 192000 || total <= 0) {
        host_log("music: %s must be mono or stereo, at 8000 to 192000 Hz", name);
        source_close(s);
        return 0;
    }
    s->ch = vi->channels;
    s->rate = vi->rate;
    s->from = 0;
    s->to = total;
    if (vc != NULL) {
        a = tag(vc, "LoopStart");
        b = tag(vc, "LoopEnd");
        if (b < 0 && a >= 0 && tag(vc, "LoopLength") >= 0) {
            b = a + tag(vc, "LoopLength");
        }
        b = b < 0 || b > total ? total : b;
        a = a < 0 ? 0 : a;
        if (b - a >= s->rate / 10) {
            s->from = a;
            s->to = loop ? b : total;
        }
    }
    s->loop = loop;
    s->at = 0;
    s->section = -1;
    s->holes = s->moved = 0;
    memset(s->in, 0, sizeof s->in);
    s->have = TAPS / 2 - 1;         /* silence before the first */
    s->pos = 0;
    s->step = (double)s->rate / SND_RATE;
    if (s->rate != SND_RATE) {
        sinc_make(s);
    }
    host_log("music: %s, %ld Hz, %d channels, %.1f s%s", name, s->rate, s->ch, (double)total / s->rate,
             !loop ? ", once" : "");
    if (loop) {
        host_log("music: %s goes round from %.3f s to %.3f s", name, (double)s->from / s->rate, (double)s->to / s->rate);
    }
    return 1;
}

/* up to n samples of the file into l and r, going round; 0 at its end */
static int source_read(SOURCE* s, float* l, float* r, int n) {
    for (;;) {
        float** pcm;
        vorbis_info* vi;
        long got = 0;
        int section = s->section;
        if (s->at < s->to) {
            got = ov_read_float(&s->vf, &pcm, s->to - s->at < n ? (int)(s->to - s->at) : n, &section);
            if (got == OV_HOLE && s->holes++ < 100) {
                continue;
            }
            if (got < 0) {
                return 0;
            }
        }
        if (got == 0) {
            if (!s->loop || s->moved < s->rate / 10 || ov_pcm_seek(&s->vf, s->from) != 0) {
                return 0;
            }
            s->at = s->from;
            s->moved = 0;
            continue;
        }
        if (section != s->section) {
            vi = ov_info(&s->vf, section);
            if (vi == NULL || vi->channels != s->ch || vi->rate != s->rate) {
                return 0;           /* another stream after the first, of another kind */
            }
            s->section = section;
        }
        memcpy(l, pcm[0], (size_t)got * sizeof *l);
        memcpy(r, pcm[s->ch - 1], (size_t)got * sizeof *r);
        s->at += got;
        s->moved = s->moved > 1 << 30 ? s->moved : s->moved + (int)got;
        return (int)got;
    }
}

/* never past 16 bits, whatever a broken file decodes to (not a number: silence) */
static int16_t to_16(float v) {
    v *= 32767.0f;
    return v != v ? 0 : v >= 32767.0f ? 32767 : v <= -32768.0f ? -32768 : (int16_t)lrintf(v);
}

/* up to CHUNK samples at the output's rate; 0 at the end */
static int source_make(SOURCE* s, int16_t (*out)[2]) {
    int n = 0, got, i, c;
    if (s->rate == SND_RATE) {
        got = source_read(s, s->in[0], s->in[1], CHUNK);
        for (i = 0; i < got; i++) {
            out[i][0] = to_16(s->in[0][i]);
            out[i][1] = to_16(s->in[1][i]);
        }
        return got;
    }
    while (n == 0) {
        int used;
        if ((int)s->pos + TAPS > s->have) {
            got = source_read(s, s->in[0] + s->have, s->in[1] + s->have, CHUNK + TAPS - s->have);
            if (got == 0) {
                return 0;
            }
            s->have += got;
        }
        while (n < CHUNK && (int)s->pos + TAPS <= s->have) {
            int at = (int)s->pos;
            double part = (s->pos - at) * PHASES;
            int p = (int)part;
            float f = (float)(part - p);
            const float *h0 = s->sinc[p], *h1 = s->sinc[p + 1];
            for (c = 0; c < 2; c++) {
                const float* x = s->in[c] + at;
                float v = 0;
                for (i = 0; i < TAPS; i++) {
                    v += x[i] * (h0[i] + (h1[i] - h0[i]) * f);
                }
                out[n][c] = to_16(v);
            }
            n++;
            s->pos += s->step;
        }
        used = (int)s->pos < s->have ? (int)s->pos : s->have;
        for (c = 0; c < 2; c++) {
            memmove(s->in[c], s->in[c] + used, (size_t)(s->have - used) * sizeof(float));
        }
        s->have -= used;
        s->pos -= used;
    }
    return n;
}

#ifdef _WIN32
static DWORD WINAPI music_thread(void* arg) {
#else
static void* music_thread(void* arg) {
#endif
    static int16_t part[CHUNK][2];
    static char path[1200];
    unsigned turn = 0;
    (void)arg;
    LOCK();
    for (;;) {
        int n, loop, i;
        if (turn != now.turn) {
            turn = now.turn;
            n = now.playing;
            loop = now.loop;
            snprintf(path, sizeof path, "%s", now.path);
            UNLOCK();
            source_close(&src);
            n = n && !source_open(&src, path, loop);
            LOCK();
            if (n && turn == now.turn) {
                now.failed = now.ended = 1;
                MADE();
            }
            continue;
        }
        if (!now.playing || now.ended || now.in - now.out > RING - CHUNK) {
            SLEEP();
            continue;
        }
        UNLOCK();
        n = source_make(&src, part);
        LOCK();
        if (turn != now.turn) {
            continue;
        }
        for (i = 0; i < n; i++) {
            memcpy(now.ring[(now.in + (uint32_t)i) % RING], part[i], sizeof part[i]);
        }
        now.in += (uint32_t)n;
        now.ended = n == 0;
        MADE();
    }
    return 0;
}

static int thread_start(void) {
    static int state;
    if (state == 0) {
#ifdef _WIN32
        HANDLE t;
        InitializeCriticalSection(&lock);
        InitializeConditionVariable(&wake);
        InitializeConditionVariable(&made);
        t = CreateThread(NULL, 0, music_thread, NULL, 0, NULL);
        state = t != NULL ? 1 : -1;
        if (t != NULL) {
            CloseHandle(t);
        }
#else
        pthread_t t;
        state = pthread_create(&t, NULL, music_thread, NULL) == 0 ? 1 : -1;
        if (state == 1) {
            pthread_detach(t);
        }
#endif
    }
    return state == 1;
}

/* ---- the game's side ---- */

static int on = -1, volume = -1;
static int owner = -1, song;        /* who started the song playing: MUSIC_STREAM or MUSIC_SEQ */
static int paused;
static int level[2] = { 0, 0 };     /* each one's level, in tenths of a decibel */
static double fade[2];              /* and its fade: how far down in decibels, and by how much each sample */
static double fade_step[2];
static int all;                     /* a test run: every sample waited for, so that it hears the same each time */
static float gain;                  /* the last sample's, so that a change is smooth */

int music_songs(void) {
    return n_files;
}

int music_on(void) {
    if (on < 0) {
        const char* v = config_get("music");
        on = v == NULL || same_name(v, "off") != 0;
    }
    return on;
}

int music_volume(void) {
    if (volume < 0) {
        const char* v = config_get("music_volume");
        volume = v != NULL ? atoi(v) : 100;
        volume = volume < 0 ? 0 : volume > 200 ? 200 : volume;
    }
    return volume;
}

void music_save_volume(int percent) {
    char text[8];
    volume = percent < 0 ? 0 : percent > 200 ? 200 : percent;
    snprintf(text, sizeof text, "%d", volume);
    config_set("music_volume", text);
}

static void turn(int playing) {
    LOCK();
    now.turn++;
    now.playing = playing;
    now.in = now.out = 0;
    now.ended = now.failed = 0;
    if (playing) {
        now.loop = songs[song].loop;
        snprintf(now.path, sizeof now.path, "%s", files[song]);
    }
    WAKE();
    UNLOCK();
}

static void music_stop(int who) {
    if (owner == who) {
        owner = -1;
        turn(0);
    }
}

static int music_start(int who, const char* name) {
    int i;
    for (i = 0; i < SONGS && strcmp(songs[i].name, name) != 0; i++) {
    }
    if (i == SONGS || files[i][0] == 0 || !music_on() || !thread_start()) {
        music_stop(who);
        return 0;
    }
    owner = who;
    song = i;
    paused = 0;
    fade[who] = fade_step[who] = 0;
    gain = 0;
    turn(1);
    return 1;
}

static void music_level(int who, int tenths) {
    level[who] = tenths;
}

static void music_fade(int who, double decibels) {
    fade_step[who] = decibels / SND_RATE;
}

static void music_pause(int yes) {
    paused = yes;
}

static void music_mix(int16_t* buf, int n) {
    int i, c, have, bad;
    float want, step;
    if (owner < 0 || paused) {
        return;
    }
    want = powf(10.0f, ((float)level[owner] / 10.0f - (float)fade[owner]) / 20.0f) * (float)music_volume() / 100.0f;
    step = (want - gain) / (float)n;
    fade[owner] += fade_step[owner] * n;
    fade[owner] = fade[owner] > 200 ? 200 : fade[owner];
    LOCK();
    if (all) {
        WAKE();
        while (now.in - now.out < (uint32_t)n && !now.ended) {
            WAIT_MADE();
        }
    }
    bad = now.failed;
    have = (int)(now.in - now.out);
    have = have < n ? have : n;
    for (i = 0; i < have; i++) {
        const int16_t* s = now.ring[(now.out + (uint32_t)i) % RING];
        gain += step;
        for (c = 0; c < 2; c++) {
            float v = (float)buf[i * 2 + c] + (float)s[c] * gain;
            buf[i * 2 + c] = (int16_t)(v > 32767.0f ? 32767 : v < -32768.0f ? -32768 : (int)v);
        }
    }
    now.out += (uint32_t)have;
    WAKE();
    UNLOCK();
    gain = want;
    if (bad) {
        /* the game's own song after all, now and the next times */
        files[song][0] = 0;
        n_files--;
        snd_music_again();
    }
}

void music_set_on(int yes) {
    on = yes != 0;
    config_set("music", on ? "on" : "off");
    snd_music_again();
}

static const SND_MUSIC player = { music_start, music_stop, music_level, music_fade, music_pause, music_mix };

void music_open(const char* folder) {
    DIR* d;
    struct dirent* e;
    all = getenv("MVC2_WAV") != NULL;
    if (owner >= 0) {
        owner = -1;
        turn(0);
    }
    level[0] = level[1] = 0;
    memset(files, 0, sizeof files);
    n_files = 0;
    if ((d = opendir(folder)) != NULL) {
        while ((e = readdir(d)) != NULL) {
            char name[16];
            const char* dot = strrchr(e->d_name, '.');
            const char* s = e->d_name;
            size_t len;
            int i;
            if (dot == NULL || (same_name(dot, ".ogg") != 0 && same_name(dot, ".sngw") != 0)) {
                continue;
            }
            len = (size_t)(dot - s);
            if (len >= sizeof name) {
                continue;
            }
            memcpy(name, s, len);
            name[len] = 0;
            for (i = 0; name[i] != 0; i++) {
                name[i] = (char)toupper((unsigned char)name[i]);
            }
            s = strncmp(name, "ADX_", 4) == 0 ? name + 4 : name;
            for (i = 0; i < SONGS && strcmp(songs[i].name, s) != 0; i++) {
            }
            if (i < SONGS) {
                n_files += files[i][0] == 0;
                snprintf(files[i], sizeof files[i], "%s/%s", folder, e->d_name);
            } else {
                host_log("music: %s isn't one of the songs' names", e->d_name);
            }
        }
        closedir(d);
    }
    if (n_files > 0) {
        host_log("music: %d songs of your own in %s%s", n_files, folder, music_on() ? "" : " (off)");
    }
    snd_set_music(n_files > 0 ? &player : NULL);
}
