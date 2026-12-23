/*
 * state_undo.c  Memory kept once, live, with an undo log, for saves that cost the pages a frame writes rather than
 * the whole state (naomi_state.h). The log's zones (main RAM, and the program's data and bss) are read-only between
 * marks: a page's first write copies its old bytes into the log, as the platform's watch reports it (STATE_WATCH). A
 * mark closes the log's newest part, and going back to a mark puts the pages back from the newest part to that
 * mark's. A page written at each of HOT_AFTER marks in a row is hot: it stays writable and is copied at each mark
 * instead, until it goes COLD_AFTER marks unchanged, as one mark in LOOK_EVERY sees. In a zone the watch doesn't
 * fault (no protect, or faults_in says not there), the pages a part wrote are found at its mark by comparing with a
 * copy of the zone.
 */

#include <stdlib.h>
#include <string.h>

#include "naomi_host.h"
#include "naomi_state.h"

#define PARTS_MOST 64           /* the marks one can go back to, unless the watch says */
#define CHUNK 64                /* pages a piece of the log holds */
/* Spare log room kept ready at each mark (a fault handler can't allocate): enough for every page, since a part logs
   a page at most once. The game's first frame writes over half its RAM */
#define ZONES_MOST 4
#define HOT_AFTER 3
#define COLD_AFTER 8            /* unless the watch says */
#define LOOK_EVERY 4            /* a hot page compared at one mark in this many, counted as changed at the others: the
                                   compares are most of a mark's time where memory is slow */
#define WHOLE_AFTER 256         /* a load putting back more pages than this protects the zones in one call each */

typedef struct PIECE {
    struct PIECE* next;
    uint32_t n;
    uint32_t page[CHUNK];       /* the pages' numbers */
    unsigned char* bytes;       /* and their old bytes */
} PIECE;

typedef struct {
    uint32_t mark;              /* the mark it starts at */
    int lost;                   /* a page written in it wasn't logged: no going back past it */
    PIECE *first, *last;
} PART;

typedef struct {
    unsigned char* p;
    size_t n;
    uint32_t first;             /* its first page's number */
    int faults;                 /* the watch reports its writes; else it is compared at each mark */
    unsigned char* copy;        /* compared: the zone as at the last mark */
} ZONE;

static const STATE_WATCH* w;     /* NULL when no log runs */
static ZONE zone[ZONES_MOST];
static int nzones, ncompared;
static size_t page_n;
static uint32_t npages;
static unsigned char* written;  /* each page: written since the last mark (a hot page always is) */
static unsigned char* hot;
static unsigned char* streak;   /* marks in a row the page was written at; for a hot one, unchanged at */
static uint32_t* last_part;     /* the mark of the part it was last written in */
static uint32_t* hot_list;
static uint32_t nhot;
static PART* part;
static int parts_most, nparts;  /* the parts kept; the last is the one being written */
static PIECE* spare;
static int nspare, spare_want;
static int cold_after;
static uint32_t serial;
static volatile int overflow;
static volatile int busy;
static size_t pages_now;
static unsigned char* changed;  /* each page: changed since state_undo_changes last asked */
static uint32_t* changed_list;
static uint32_t nchanged;
static int changes_lost;        /* a page written while the log was full: its change may go unseen */
static STATE_UNDO_STATS st;

/* a fault on another thread waits for the game's thread to be done with the log */
static void lock(void) {
    while (__atomic_exchange_n(&busy, 1, __ATOMIC_ACQUIRE)) {
    }
}

static void unlock(void) {
    __atomic_store_n(&busy, 0, __ATOMIC_RELEASE);
}

static void change(uint32_t g) {
    if (!changed[g]) {
        changed[g] = 1;
        changed_list[nchanged++] = g;
    }
}

static int zone_of(uint32_t g) {
    int z = 0;
    while (z + 1 < nzones && g >= zone[z + 1].first) {
        z++;
    }
    return z;
}

static unsigned char* page_at(uint32_t g) {
    int z = zone_of(g);
    return zone[z].p + (size_t)(g - zone[z].first) * page_n;
}

/* a page of a zone the watch faults */
static int page_of(const void* at, uint32_t* g) {
    int z;
    for (z = 0; z < nzones; z++) {
        const unsigned char* a = at;
        if (zone[z].faults && a >= zone[z].p && a < zone[z].p + zone[z].n) {
            *g = zone[z].first + (uint32_t)((size_t)(a - zone[z].p) / page_n);
            return 1;
        }
    }
    return 0;
}

/* once the log runs, a protect refused would leave a page the log can't follow */
static void protect_or_stop(void* p, size_t n, int read_only) {
    if (!w->protect(p, n, read_only)) {
        host_log("state: the undo log's pages at %p could not be made %s", p, read_only ? "read-only" : "writable");
        abort();
    }
}

static void protect_page(uint32_t g, int read_only) {
    protect_or_stop(page_at(g), page_n, read_only);
    st.protects++;
}

static void give_back(PIECE* p) {
    while (p != NULL) {
        PIECE* next = p->next;
        p->next = spare;
        spare = p;
        nspare++;
        p = next;
    }
}

static void top_up(void) {
    while (nspare < spare_want) {
        PIECE* p = malloc(sizeof *p);
        if (p == NULL || (p->bytes = malloc(CHUNK * page_n)) == NULL) {
            free(p);
            return;
        }
        p->next = NULL;
        give_back(p);
    }
}

/* a page's bytes as they are now into the newest part */
static void log_page(uint32_t g, const unsigned char* bytes) {
    PART* t = &part[nparts - 1];
    if (t->last == NULL || t->last->n == CHUNK) {
        PIECE* p = spare;
        if (p == NULL) {
            overflow = 1;
            changes_lost = 1;
            return;
        }
        spare = p->next, nspare--;
        p->next = NULL;
        p->n = 0;
        if (t->last != NULL) {
            t->last->next = p;
        } else {
            t->first = p;
        }
        t->last = p;
    }
    memcpy(t->last->bytes + (size_t)t->last->n * page_n, bytes, page_n);
    t->last->page[t->last->n++] = g;
    pages_now++;
}

/* a new part's start: the hot pages' bytes logged now, as no fault will */
static void open_part(void) {
    uint32_t k;
    for (k = 0; k < nhot; k++) {
        log_page(hot_list[k], page_at(hot_list[k]));
        written[hot_list[k]] = 1;
    }
    st.hot_copies += nhot;
}

int state_undo_start(const STATE_WATCH* watch, void* const* p, const size_t* n, int zones) {
    int z;
    w = watch;
    page_n = w->page;
    nzones = ncompared = 0;
    npages = 0;
    for (z = 0; z < zones && z < ZONES_MOST; z++) {
        zone[z].p = p[z];
        zone[z].n = n[z] / page_n * page_n;
        zone[z].first = npages;
        zone[z].faults = w->protect != NULL && (w->faults_in == NULL || w->faults_in(zone[z].p, zone[z].n));
        zone[z].copy = NULL;
        npages += (uint32_t)(zone[z].n / page_n);
        if (!zone[z].faults) {
            if ((zone[z].copy = malloc(zone[z].n)) == NULL) {
                return 0;
            }
            memcpy(zone[z].copy, zone[z].p, zone[z].n);
            ncompared++;
            st.compare_bytes += zone[z].n;
        }
        nzones++;
    }
    parts_most = w->parts > 0 ? w->parts : PARTS_MOST;
    cold_after = w->cold_after > 0 ? w->cold_after : COLD_AFTER;
    spare_want = (int)(w->spare > 0 ? w->spare / (CHUNK * page_n) : (npages + CHUNK - 1) / CHUNK);
    spare_want = spare_want > 0 ? spare_want : 1;
    written = calloc(npages, 1);
    hot = calloc(npages, 1);
    streak = calloc(npages, 1);
    last_part = calloc(npages, sizeof *last_part);
    hot_list = malloc(npages * sizeof *hot_list);
    changed = calloc(npages, 1);
    changed_list = malloc(npages * sizeof *changed_list);
    part = calloc((size_t)parts_most + 1, sizeof *part);
    if (written == NULL || hot == NULL || streak == NULL || last_part == NULL || hot_list == NULL || changed == NULL ||
        changed_list == NULL || part == NULL) {
        return 0;
    }
    top_up();
    part[0].mark = serial = 1;
    nparts = 1;
    if (nspare < spare_want) {
        return 0;
    }
    for (z = 0; z < nzones; z++) {
        if (zone[z].faults && !w->protect(zone[z].p, zone[z].n, 1)) {
            return 0;
        }
    }
    return 1;
}

static void pieces_let_go(PIECE* p) {
    while (p != NULL) {
        PIECE* next = p->next;
        free(p->bytes);
        free(p);
        p = next;
    }
}

/* the log over: its zones writable again and its memory let go, so that another can start */
void state_undo_stop(void) {
    int i;
    if (w == NULL) {
        return;
    }
    lock();
    for (i = 0; i < nzones; i++) {
        if (zone[i].faults) {
            protect_or_stop(zone[i].p, zone[i].n, 0);
        }
        free(zone[i].copy);
        zone[i].copy = NULL;
    }
    for (i = 0; i < nparts; i++) {
        pieces_let_go(part[i].first);
    }
    pieces_let_go(spare);
    free(written);
    free(hot);
    free(streak);
    free(last_part);
    free(hot_list);
    free(changed);
    free(changed_list);
    free(part);
    written = hot = streak = changed = NULL;
    last_part = hot_list = changed_list = NULL;
    part = NULL, spare = NULL;
    nparts = nspare = overflow = changes_lost = 0;
    nhot = nchanged = 0;
    pages_now = 0;
    memset(&st, 0, sizeof st);
    w = NULL;
    unlock();
}

/* the watch's report of a write, before it goes ahead: 0 when the address isn't the log's */
int state_undo_written(void* at) {
    uint32_t g;
    if (!page_of(at, &g)) {
        return 0;
    }
    lock();
    if (w == NULL) {
        unlock();
        return 1;       /* another thread's, as the log stopped: the page is writable now */
    }
    if (!written[g]) {
        if (!overflow) {
            log_page(g, page_at(g));
        }
        change(g);
        written[g] = 1;
        st.faults++;
        protect_page(g, 0);
    }
    unlock();
    return 1;
}

/* before the kernel writes there (a file read into main RAM), which no watch sees */
void state_undo_touch(void* p, size_t n) {
    unsigned char* a = p;
    int z;
    if (w == NULL || w->protect == NULL || n == 0) {
        return;
    }
    for (z = 0; z < nzones; z++) {
        unsigned char* lo = a > zone[z].p ? a : zone[z].p;
        unsigned char* hi = a + n < zone[z].p + zone[z].n ? a + n : zone[z].p + zone[z].n;
        size_t i;
        if (!zone[z].faults) {
            continue;           /* the compare sees it */
        }
        for (i = (size_t)(lo - zone[z].p) / page_n; lo < hi && zone[z].p + i * page_n < hi; i++) {
            state_undo_written(zone[z].p + i * page_n);
        }
    }
}

/* the compared zones: the pages that differ from the copy logged with the copy's bytes, and the copy brought up */
static void compare_all(void) {
    uint64_t t = state_ticks();
    int z;
    for (z = 0; z < nzones; z++) {
        size_t i;
        for (i = 0; !zone[z].faults && i < zone[z].n; i += page_n) {
            if (memcmp(zone[z].p + i, zone[z].copy + i, page_n) != 0) {
                if (!overflow) {
                    log_page(zone[z].first + (uint32_t)(i / page_n), zone[z].copy + i);
                }
                change(zone[z].first + (uint32_t)(i / page_n));
                memcpy(zone[z].copy + i, zone[z].p + i, page_n);
                st.compare_pages++;
            }
        }
    }
    st.compares++;
    st.compare_ticks += state_ticks() - t;
}

/* a save: the pages written since the last mark read-only again (or kept hot), and a token for going back here */
uint32_t state_undo_mark(void) {
    PART* t;
    PIECE* p;
    uint32_t prev, k;
    lock();
    if (ncompared > 0) {
        compare_all();
    }
    t = &part[nparts - 1];
    prev = nparts >= 2 ? part[nparts - 2].mark : 0;
    for (p = t->first; p != NULL; p = p->next) {
        for (k = 0; k < p->n; k++) {
            uint32_t g = p->page[k];
            if (!zone[zone_of(g)].faults) {
                continue;
            }
            if (hot[g]) {
                /* logged at the part's start: was it written since? */
                if ((g + serial) % LOOK_EVERY != 0) {
                    change(g);
                } else if (memcmp(p->bytes + (size_t)k * page_n, page_at(g), page_n) == 0) {
                    streak[g]++;
                } else {
                    streak[g] = 0;
                    change(g);
                }
                continue;
            }
            streak[g] = last_part[g] == prev && streak[g] < 255 ? streak[g] + 1 : 1;
            last_part[g] = t->mark;
            written[g] = 0;
            if (streak[g] >= HOT_AFTER) {
                hot[g] = 1, streak[g] = 0;
                hot_list[nhot++] = g;
                st.promoted++;
            } else {
                protect_page(g, 1);
            }
        }
    }
    /* hot pages unchanged long enough go back to the watch */
    for (k = 0; k < nhot;) {
        uint32_t g = hot_list[k];
        if (streak[g] >= (cold_after + LOOK_EVERY - 1) / LOOK_EVERY) {
            hot[g] = 0, streak[g] = 0, written[g] = 0;
            protect_page(g, 1);
            hot_list[k] = hot_list[--nhot];
            st.demoted++;
        } else {
            k++;
        }
    }
    /* pages written while the log was full are in no part: read-only again, so that their next write is logged */
    for (k = 0; overflow && k < npages; k++) {
        if (written[k] && !hot[k] && zone[zone_of(k)].faults) {
            written[k] = 0;
            protect_page(k, 1);
        }
    }
    t->lost = overflow;
    overflow = 0;
    st.marks++;
    st.pages_most = pages_now > st.pages_most ? pages_now : st.pages_most;
    st.hot = nhot;
    st.hot_most = nhot > st.hot_most ? nhot : st.hot_most;
    pages_now = 0;
    if (nparts == parts_most + 1) {
        give_back(part[0].first);
        memmove(part, part + 1, (size_t)(nparts - 1) * sizeof *part);
        nparts--;
    }
    top_up();
    t = &part[nparts++];
    t->mark = ++serial;
    t->lost = 0;
    t->first = t->last = NULL;
    open_part();
    unlock();
    return serial;
}

/* a load: the zones as at that mark; 0 when the log no longer goes back so far */
int state_undo_back(uint32_t mark) {
    int k, i, z, whole;
    size_t count = 0, faulted = 0;
    PIECE* p;
    lock();
    /* the compared zones' writes since the last mark, logged as a fault would have */
    if (ncompared > 0) {
        compare_all();
    }
    for (k = nparts - 1; k >= 0 && part[k].mark != mark; k--) {
    }
    for (i = k; i >= 0 && i < nparts; i++) {
        if (part[i].lost || (i == nparts - 1 && overflow)) {
            unlock();
            return 0;
        }
    }
    if (k < 0) {
        unlock();
        return 0;
    }
    for (i = nparts - 1; i >= k; i--) {
        for (p = part[i].first; p != NULL; p = p->next) {
            uint32_t j;
            for (j = 0; j < p->n; j++) {
                faulted += (size_t)zone[zone_of(p->page[j])].faults;
            }
            count += p->n;
        }
    }
    whole = faulted > WHOLE_AFTER;
    for (z = 0; whole && z < nzones; z++) {
        if (zone[z].faults) {
            protect_or_stop(zone[z].p, zone[z].n, 0);
        }
    }
    for (i = nparts - 1; i >= k; i--) {
        /* a part's pieces in order, each page logged once in it: any order puts them back */
        for (p = part[i].first; p != NULL; p = p->next) {
            uint32_t j;
            for (j = 0; j < p->n; j++) {
                uint32_t g = p->page[j];
                unsigned char* at = page_at(g);
                int y = zone_of(g);
                if (zone[y].faults && !whole && !written[g] && !hot[g]) {
                    protect_page(g, 0);
                    written[g] = 2;
                }
                memcpy(at, p->bytes + (size_t)j * page_n, page_n);
                change(g);
                if (!zone[y].faults) {
                    memcpy(zone[y].copy + (size_t)(g - zone[y].first) * page_n, at, page_n);
                }
            }
        }
    }
    /* the pages put back read-only again, but the hot ones */
    for (i = nparts - 1; i >= k && nzones > ncompared; i--) {
        for (p = part[i].first; p != NULL; p = p->next) {
            uint32_t j;
            for (j = 0; j < p->n; j++) {
                uint32_t g = p->page[j];
                if (zone[zone_of(g)].faults && !hot[g] && (written[g] || whole)) {
                    written[g] = 0;
                    if (!whole) {
                        protect_page(g, 1);
                    }
                }
            }
        }
    }
    for (z = 0; whole && z < nzones; z++) {
        if (zone[z].faults) {
            protect_or_stop(zone[z].p, zone[z].n, 1);
        }
    }
    for (i = 0; whole && i < (int)nhot; i++) {
        protect_page(hot_list[i], 0);
    }
    for (i = nparts - 1; i >= k; i--) {
        give_back(part[i].first);
        part[i].first = part[i].last = NULL;
    }
    nparts = k + 1;
    pages_now = 0;
    overflow = 0;
    st.loads++;
    st.load_pages += count;
    open_part();
    unlock();
    return 1;
}

/* the pages changed since the last call (written, or put back by a load), each once; 0 when some may have gone
   unseen (the log ran out), so that all have to be taken as changed */
int state_undo_changes(void (*each)(const void* page)) {
    uint32_t k;
    int seen;
    if (w == NULL) {
        return 0;
    }
    lock();
    for (k = 0; k < nchanged; k++) {
        changed[changed_list[k]] = 0;
        each(page_at(changed_list[k]));
    }
    nchanged = 0;
    seen = !changes_lost;
    changes_lost = 0;
    unlock();
    return seen;
}

void state_undo_stats(STATE_UNDO_STATS* s) {
    *s = st;
}
