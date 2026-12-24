/*
 * test_music.c  music.c on its own, by tools/maint/test_music.sh: a file played through it into raw samples, or
 * broken copies of it, for the memory checks to watch
 *   test_music play FILE.ogg SECONDS OUT.raw
 *   test_music break FILE.ogg FROM COUNT
 */

#include <stdarg.h>
#include <string.h>

#include "music.c"

static int quiet, started_again;
const char* config_get(const char* key) { (void)key; return NULL; }
void config_set(const char* key, const char* value) { (void)key; (void)value; }
void snd_music_again(void) { started_again++; music_stop(MUSIC_STREAM); }
const SND_MUSIC* snd_music;
void snd_set_music(const SND_MUSIC* m) { snd_music = m; }
void host_log(const char* f, ...) {
    va_list a;
    if (!quiet) {
        va_start(a, f);
        vprintf(f, a);
        va_end(a);
        printf("\n");
    }
}

/* the folder has one song, whatever the file's name */
static void with(const char* path) {
    music_open("");
    snprintf(files[0], sizeof files[0], "%s", path);
    n_files = 1;
    all = 1;
}

static unsigned next(unsigned* r) {
    *r = *r * 1664525u + 1013904223u;
    return *r >> 8;
}

int main(int n, char** v) {
    static int16_t buf[735 * 2];
    int i, k;
    if (n == 5 && strcmp(v[1], "play") == 0) {
        FILE* out = fopen(v[4], "wb");
        with(v[2]);
        if (!music_start(MUSIC_STREAM, "SELC")) {
            return 1;
        }
        for (i = 0; i < atoi(v[3]) * 60; i++) {
            memset(buf, 0, sizeof buf);
            music_mix(buf, 735);
            fwrite(buf, 1, sizeof buf, out);
        }
        fclose(out);
        return started_again;
    }
    if (n == 5 && strcmp(v[1], "break") == 0) {
        static unsigned char file[1 << 20], bad[1 << 20];
        FILE* f = fopen(v[2], "rb");
        size_t size = fread(file, 1, sizeof file, f);
        int from = atoi(v[3]), count = atoi(v[4]), refused = 0;
        char path[64];
        fclose(f);
        snprintf(path, sizeof path, "/dev/shm/bad%d.ogg", from);
        quiet = 1;
        for (i = from; i < from + count; i++) {
            unsigned r = (unsigned)i * 7919u + 1;
            size_t len = size, at, page, body;
            memcpy(bad, file, size);
            for (k = (int)(next(&r) % 12) + 1; k > 0; k--) {    /* half of them in the headers */
                bad[next(&r) % (next(&r) & 1 ? size : 5000 < size ? 5000 : size)] = (unsigned char)next(&r);
            }
            if (next(&r) % 8 == 0) {
                len = next(&r) % size;
            }
            for (at = 0; at + 27 < len && memcmp(bad + at, "OggS", 4) == 0; at += page) {   /* the pages' sums put right */
                ogg_page og;
                for (page = 27 + bad[at + 26], body = 0, k = 0; k < bad[at + 26] && at + 27 + (size_t)k < len; k++) {
                    body += bad[at + 27 + k];
                }
                if (at + page + body > len) {
                    break;
                }
                og.header = bad + at;
                og.header_len = (long)page;
                og.body = bad + at + page;
                og.body_len = (long)body;
                ogg_page_checksum_set(&og);
                page += body;
            }
            f = fopen(path, "wb");
            fwrite(bad, 1, len, f);
            fclose(f);
            with(path);
            started_again = 0;
            music_start(MUSIC_STREAM, "SELC");
            for (k = 0; k < 300 && !started_again; k++) {
                memset(buf, 0, sizeof buf);
                music_mix(buf, 735);
            }
            refused += started_again;
            music_stop(MUSIC_STREAM);
        }
        remove(path);
        printf("%d broken files, %d refused\n", count, refused);
        return 0;
    }
    return 2;
}
