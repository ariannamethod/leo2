/* Leo, first island. AGPL-3.0. Adapted 2026-12-14 from Arianna Method
 * Netta's netta_mouth.c (896a7686dbe9027c26e975a446398e854dda6a72).
 * The merge frontier, packed support and corridor exit come from Netta.
 * Changes: fenced tapes, a dialogue field, whole-turn play and a blind court.
 * Build and run in leolog.md.
 */
#include <errno.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BASE_UNITS 256
#define PACK 16
#define PACK_MASK 65535u
#define MERGES 8192u
#define MIN_PAIR 4
#define FENCE (UINT32_MAX - 1u)
#define EOS (BASE_UNITS + MERGES)
#define ORDER 4
#define MAX_TURN 65536
#define MAX_ROWS 32000
#define MAX_BYTES (16u << 20)
static int rounds = 64;
static int original, families, hearing_only, no_replay, sequence, no_history;
static int no_echo, final_only, trace;
static int previous, whole_tape, no_link, unit_forks, third_credit;
static int local_only, defer_all, half_credit, fresh_panel;
static int v005, flat_heard, fixed_carry, no_carry, no_said, exact_only;
static int v006, first_only, same_exit, no_taper, quarter_credit;
static int v007, short_view, no_steer, no_shortcut, last_half;
static int v008, no_lead, no_pauses, allow_cross, no_landing;
static int v009, no_exchange, no_unfold, uniform_cut;
static int v010, hard_contrast, no_span_pairs, no_revisit;
static int v011, no_pickup, no_restart, no_reverse, quarter_return;
static int no_joint, no_neighbor, no_follow_credit;
static int v013, no_endings, no_prefix, no_contrast;
static int no_tail, no_entrance, no_closing, no_gather, no_pair_credit, no_rejoin;
static int no_reprise, no_cadence, whole_credit, no_return_credit;
static int cut_echo, restore_price, no_bridge;
static int short_read, read_028, read_029, read_030, no_episode_credit;
static int no_subject_return;
/* --refer: a call that points back with a pronoun also hears the previous call. */
static int refer;
static int no_recall, no_archive, no_detour, no_confluence;
static size_t lone_exits, deferred;
static uint64_t first_seed = 7;
#define MAX_STEPS 96
#define COURT 10

static void die(const char *why) {
    fprintf(stderr, "leo: %s\n", why);
    exit(1);
}

static void *alloc(size_t n, size_t width) {
    void *p = calloc(n ? n : 1, width);
    if (!p) die("out of memory");
    return p;
}

/* Strict two-message JSONL subset. The transport never enters the tapes. */
static const unsigned char *cur;
static size_t row;
static void malformed(void) {
    fprintf(stderr, "leo: invalid dialogue on line %zu\n", row);
    exit(2);
}

static int peek(void) {
    while (*cur == ' ' || *cur == '\t' || *cur == '\r' || *cur == '\n') cur++;
    return *cur;
}

static void expect(int c) {
    if (peek() != c) malformed();
    cur++;
}

static unsigned hex4(void) {
    unsigned n = 0;
    for (int i = 0; i < 4; i++) {
        int c = *cur++;
        if (c >= '0' && c <= '9') c -= '0';
        else if (c >= 'a' && c <= 'f') c -= 'a' - 10;
        else if (c >= 'A' && c <= 'F') c -= 'A' - 10;
        else malformed();
        n = n * 16 + c;
    }
    return n;
}

static int utf8(const unsigned char *s) {
    while (*s) {
        unsigned c = *s++;
        if (c < 128) continue;
        if (c < 194 || c > 244) return 0;
        if ((c == 224 && *s < 160) || (c == 237 && *s >= 160) ||
            (c == 240 && *s < 144) || (c == 244 && *s >= 144)) return 0;
        int n = 1 + (c >= 224) + (c >= 240);
        while (n--) if ((*s++ & 192) != 128) return 0;
    }
    return 1;
}

static char *string(void) {
    unsigned char buf[MAX_TURN + 4];
    size_t n = 0;
    expect('"');
    while (*cur != '"') {
        unsigned c = *cur++;
        if (c < 32 || n >= MAX_TURN) malformed();
        if (c != '\\') { buf[n++] = c; continue; }
        c = *cur++;
        if (c == 'u') {
            c = hex4();
            if (c >= 0xd800 && c <= 0xdbff) {
                if (*cur++ != '\\' || *cur++ != 'u') malformed();
                unsigned low = hex4();
                if (low < 0xdc00 || low > 0xdfff) malformed();
                c = 65536 + (c - 0xd800) * 1024 + low - 0xdc00;
            }
            if (!c || (c >= 0xdc00 && c <= 0xdfff)) malformed();
            if (c < 128) buf[n++] = c;
            else {
                if (c < 2048) buf[n++] = 192 | (c >> 6);
                else {
                    if (c < 65536) buf[n++] = 224 | (c >> 12);
                    else {
                        buf[n++] = 240 | (c >> 18);
                        buf[n++] = 128 | ((c >> 12) & 63);
                    }
                    buf[n++] = 128 | ((c >> 6) & 63);
                }
                buf[n++] = 128 | (c & 63);
            }
        } else {
            const char *esc = "\"\\/bfnrt";
            const char *p = c ? strchr(esc, c) : NULL;
            if (!p) malformed();
            buf[n++] = "\"\\/\b\f\n\r\t"[p - esc];
        }
    }
    cur++;
    buf[n] = 0;
    if (!n || n > MAX_TURN || !utf8(buf)) malformed();
    char *s = alloc(n + 1, 1);
    memcpy(s, buf, n);
    return s;
}

static char *message(const char *role) {
    char *who = NULL, *body = NULL;
    expect('{');
    for (int i = 0; i < 2; i++) {
        if (i) expect(',');
        char *key = string();
        expect(':');
        if (!strcmp(key, "role") && !who) who = string();
        else if (!strcmp(key, "content") && !body) body = string();
        else malformed();
        free(key);
    }
    expect('}');
    if (!who || strcmp(who, role) || !body) malformed();
    free(who);
    return body;
}

typedef struct {
    char *q, *a;
    uint32_t *tape;
    size_t n, source;
    double norm;
} Pair;
static Pair train[MAX_ROWS], test[MAX_ROWS];
static size_t nt, nv, excluded, bytes;
static size_t rival[MAX_ROWS], groups;

/* Evaluation only. Identify repeated frames by the outside bytes of the
 * input. The speaker never gets the frame, group ID or rival. */
typedef struct { char edge[22]; size_t index; } Frame;
static int frame_order(const void *x, const void *y) {
    const Frame *a = x, *b = y;
    int order = memcmp(a->edge, b->edge, sizeof a->edge);
    if (order) return order;
    return (a->index > b->index) - (a->index < b->index);
}

static void hold_families(void) {
    Frame *frames = alloc(nt, sizeof *frames);
    unsigned char *held = alloc(nt, 1);
    size_t nf = 0;
    for (size_t i = 0; i < nt; i++) {
        const char *q = train[i].q;
        size_t n = strlen(q);
        if (n < 28) continue;
        Frame *f = &frames[nf++];
        f->index = i;
        memcpy(f->edge, q, 13);
        memcpy(f->edge+13, q+n-9, 9);
    }
    qsort(frames, nf, sizeof *frames, frame_order);
    for (size_t i = 0, j; i < nf; i = j) {
        j = i+1;
        while (j < nf && !memcmp(frames[i].edge, frames[j].edge, 22)) j++;
        if (j-i < 5) continue;
        size_t first = nv;
        for (size_t k = i; k < j; k++) {
            size_t ix = frames[k].index;
            held[ix] = 1;
            /* Exclude the 001 probes from both sides of this panel. */
            if ((ix+1) % COURT) test[nv++] = train[ix];
            else { free(train[ix].q); free(train[ix].a); excluded++; }
        }
        if (nv-first < 2) {
            if (nv > first) {
                nv--;
                free(test[nv].q); free(test[nv].a); excluded++;
            }
            continue;
        }
        groups++;
        for (size_t k = first; k < nv; k++) rival[k] = k+1 < nv ? k+1 : first;
    }
    if (fresh_panel) {
        for (size_t i = 0; i < nv; i++) { free(test[i].q); free(test[i].a); }
        excluded += nv;
        nv = groups = 0;
    }
    size_t w = 0, eligible = 0;
    bytes = 0;
    for (size_t i = 0; i < nt; i++) if (!held[i]) {
        if (!((i+1) % COURT)) {
            free(train[i].q); free(train[i].a); excluded++;
            continue;
        }
        if (fresh_panel && ++eligible % 11 == 0) {
            test[nv++] = train[i];
            continue;
        }
        bytes += strlen(train[i].q) + strlen(train[i].a) + 2;
        train[w++] = train[i];
    }
    nt = w;
    free(frames); free(held);
}

static void read_pairs(const char *file, int court, int keep_all) {
    FILE *f = fopen(file, "rb");
    if (!f) die("cannot open JSONL");
    static char line[MAX_TURN * 4];
    size_t total = 0, eligible = 0;
    for (;;) {
        int c;
        size_t len = 0;
        while ((c = fgetc(f)) != EOF && c != '\n') {
            if (!c || len + 1 >= sizeof line) die("NUL or oversized JSONL row");
            line[len++] = c;
        }
        if (!len && c == EOF) break;
        line[len] = 0;
        if (++row > MAX_ROWS || (total += len) > MAX_BYTES) die("island too large");
        cur = (unsigned char *)line;
        expect('{');
        char *key = string();
        if (strcmp(key, "messages")) malformed();
        free(key);
        expect(':'); expect('[');
        Pair p = {0};
        p.q = message("user");
        expect(',');
        p.a = message("assistant");
        expect(']'); expect('}');
        if (peek()) malformed();
        p.source = row;
        /* Corpus split only. No such rule in speech or inference. */
        if (!keep_all && !strncmp(p.q, "Tell me: ", 9) &&
            !strncmp(p.a, p.q + 9, strlen(p.q + 9))) {
            free(p.q); free(p.a); excluded++;
        } else if (court && !families && !fresh_panel && ++eligible % COURT == 0) test[nv++] = p;
        else {
            bytes += strlen(p.q) + strlen(p.a) + 2;
            train[nt++] = p;
        }
    }
    if (ferror(f)) die("read error");
    fclose(f);
    if (families || fresh_panel) hold_families();
    if (!families) for (size_t i = 0; i < nv; i++) rival[i] = (i+1)%nv;
    if (!nt || (!keep_all && nt < 2) || (court && nv < 2)) die("too few dialogues");
}

/* The README has one introductory line, version headings, bold questions
 * and one raw line per answer. Search each decoded message separately,
 * including rows excluded from growth. This mode never grows an island. */
static int audit_quotes(const char *file) {
    FILE *f = fopen(file, "rb");
    if (!f) die("cannot open quotes");
    char line[MAX_TURN+8];
    size_t lineno = 0, count = 0, found = 0;
    int version = 0, pending = 0;
    while (fgets(line, sizeof line, f)) {
        lineno++;
        size_t n = strcspn(line, "\r\n");
        if (n == sizeof line-1) die("oversized quote line");
        line[n] = 0;
        if (!n) continue;
        if (!pending && !strncmp(line, "## Leo ", 7)) {
            version = 1;
        } else if (!version && lineno == 1) {
            continue;
        } else if (version && n > 4 && !strncmp(line, "**", 2) && !strcmp(line+n-2, "**")) {
            if (pending) die("missing quoted answer");
            pending = 1;
        } else {
            if (!pending || !strncmp(line, "## ", 3)) die("unexpected quote format");
            pending = 0;
            count++;
            for (size_t i = 0; i < nt; i++) {
                if (strstr(train[i].q, line) || strstr(train[i].a, line)) {
                    fprintf(stderr, "line %zu matches corpus row %zu\n", lineno, train[i].source);
                    found++;
                    break;
                }
            }
        }
    }
    if (ferror(f) || pending || !count) die("incomplete quotes");
    fclose(f);
    printf("%zu answers, %zu corpus pairs, %zu verbatim matches\n", count, nt, found);
    return found != 0;
}

/* ── rng (pinned xorshift64, Body 0's rule) ── */
static uint64_t rng_state;
static uint64_t rng_next(void) {
    uint64_t x = rng_state;
    x ^= x << 13; x ^= x >> 7; x ^= x << 17;
    return rng_state = x;
}
static size_t rng_below(size_t n) { return (size_t)(rng_next() % (uint64_t)n); }
static double rng_double(void) { return (double)(rng_next() >> 11) / (double)(1ull << 53); }

/* Netta grows units on this island, starting from bytes. Each merge
 * joins a frequent adjacent pair inside the current fences. */
static uint32_t *merge_left, *merge_right;
static uint32_t nmerges, max_units;
static uint8_t *exp_pool;
static size_t exp_pool_cap, exp_pool_len;
static size_t *exp_off;
static uint32_t *exp_lenv;
static uint32_t nunits;

static void exp_append(uint32_t id, const uint8_t *b, uint32_t len) {
    if ((size_t)len > SIZE_MAX - exp_pool_len) die("unit expansion pool overflow");
    if (exp_pool_len + len > exp_pool_cap) {
        if (!exp_pool_cap) exp_pool_cap = 1u << 20;
        while (exp_pool_len + len > exp_pool_cap) {
            if (exp_pool_cap > SIZE_MAX / 2) die("unit expansion pool overflow");
            exp_pool_cap *= 2;
        }
        exp_pool = realloc(exp_pool, exp_pool_cap);
        if (!exp_pool) die("oom pool");
    }
    exp_off[id] = exp_pool_len;
    exp_lenv[id] = len;
    memcpy(exp_pool + exp_pool_len, b, len);
    exp_pool_len += len;
}

/* The merge rule is unchanged, but its evidence is kept instead of recounted.
   Positions never move: a replacement lives at its left byte position and the
   right position leaves the linked stream.  Pair occurrence vectors are lazy;
   stale positions are rejected when their pair next reaches the frontier. */
typedef struct {
    uint64_t key;
    uint32_t count;
    size_t *pos;
    size_t npos, cap;
    int used;
} PairState;

typedef struct {
    uint64_t key;
    uint32_t count;
} PairHeapEntry;

static PairState *pair_tab;
static size_t pair_cap, pair_used;
static PairHeapEntry *pair_heap;
static size_t pair_heap_n, pair_heap_cap;
static uint32_t *link_sym;
static size_t *link_prev, *link_next;
static size_t link_n;

static uint64_t pair_hash(uint64_t x) {
    x ^= x >> 30;
    x *= 0xbf58476d1ce4e5b9ull;
    x ^= x >> 27;
    x *= 0x94d049bb133111ebull;
    return x ^ (x >> 31);
}

static int heap_better(PairHeapEntry a, PairHeapEntry b) {
    return a.count > b.count || (a.count == b.count && a.key < b.key);
}

static void heap_push(uint64_t key, uint32_t count) {
    if (!count) return;
    if (pair_heap_n == pair_heap_cap) {
        size_t nc = pair_heap_cap ? pair_heap_cap * 2u : 4096u;
        if (nc < pair_heap_cap || nc > SIZE_MAX / sizeof *pair_heap) die("pair heap overflow");
        pair_heap = realloc(pair_heap, nc * sizeof *pair_heap);
        if (!pair_heap) die("oom pair heap");
        pair_heap_cap = nc;
    }
    size_t i = pair_heap_n++;
    PairHeapEntry e = {key, count};
    while (i) {
        size_t p = (i - 1u) / 2u;
        if (!heap_better(e, pair_heap[p])) break;
        pair_heap[i] = pair_heap[p];
        i = p;
    }
    pair_heap[i] = e;
}

static PairHeapEntry heap_pop(void) {
    if (!pair_heap_n) die("empty pair heap");
    PairHeapEntry top = pair_heap[0];
    PairHeapEntry tail = pair_heap[--pair_heap_n];
    if (pair_heap_n) {
        size_t i = 0;
        for (;;) {
            size_t left = i * 2u + 1u;
            if (left >= pair_heap_n) break;
            size_t right = left + 1u;
            size_t child = right < pair_heap_n && heap_better(pair_heap[right], pair_heap[left])
                         ? right : left;
            if (!heap_better(pair_heap[child], tail)) break;
            pair_heap[i] = pair_heap[child];
            i = child;
        }
        pair_heap[i] = tail;
    }
    return top;
}

static size_t pair_slot_in(PairState *tab, size_t cap, uint64_t key) {
    size_t h = (size_t)pair_hash(key) & (cap - 1u);
    while (tab[h].used && tab[h].key != key) h = (h + 1u) & (cap - 1u);
    return h;
}

static void pair_rehash(size_t cap) {
    PairState *old = pair_tab;
    size_t old_cap = pair_cap;
    pair_tab = calloc(cap, sizeof *pair_tab);
    if (!pair_tab) die("oom pair table");
    pair_cap = cap;
    for (size_t i = 0; i < old_cap; i++) if (old[i].used) {
        size_t h = pair_slot_in(pair_tab, pair_cap, old[i].key);
        pair_tab[h] = old[i];
    }
    free(old);
}

static PairState *pair_get(uint64_t key, int create) {
    if (!pair_cap) pair_rehash(1u << 17);
    if (create && (pair_used + 1u) * 10u >= pair_cap * 7u) pair_rehash(pair_cap * 2u);
    size_t h = pair_slot_in(pair_tab, pair_cap, key);
    if (!pair_tab[h].used) {
        if (!create) return NULL;
        pair_tab[h].used = 1;
        pair_tab[h].key = key;
        pair_used++;
    }
    return &pair_tab[h];
}

static void pair_position(PairState *p, size_t pos) {
    if (p->npos == p->cap) {
        size_t nc = p->cap ? p->cap * 2u : 4u;
        if (nc < p->cap || nc > SIZE_MAX / sizeof *p->pos) die("pair positions overflow");
        p->pos = realloc(p->pos, nc * sizeof *p->pos);
        if (!p->pos) die("oom pair positions");
        p->cap = nc;
    }
    p->pos[p->npos++] = pos;
}

static void pair_seed(uint64_t key, size_t pos) {
    PairState *p = pair_get(key, 1);
    if (p->count == UINT32_MAX) die("pair count overflow");
    p->count++;
    pair_position(p, pos);
}

static void pair_add(uint64_t key, size_t pos) {
    PairState *p = pair_get(key, 1);
    if (p->count == UINT32_MAX) die("pair count overflow");
    p->count++;
    pair_position(p, pos);
    heap_push(key, p->count);
}

static void pair_remove(uint64_t key) {
    PairState *p = pair_get(key, 0);
    if (!p || !p->count) die("pair frontier underflow");
    p->count--;
}

static int cmp_size(const void *va, const void *vb) {
    size_t a = *(const size_t *)va, b = *(const size_t *)vb;
    return (a > b) - (a < b);
}

static PairState *pair_best(uint64_t *key, uint32_t *count) {
    while (pair_heap_n) {
        PairHeapEntry e = heap_pop();
        PairState *p = pair_get(e.key, 0);
        if (!p) die("pair heap lost its key");
        if (p->count == e.count) {
            *key = e.key;
            *count = e.count;
            return p;
        }
        heap_push(e.key, p->count);
    }
    return NULL;
}

static void pair_frontier_free(void) {
    for (size_t i = 0; i < pair_cap; i++) if (pair_tab[i].used) free(pair_tab[i].pos);
    free(pair_tab); pair_tab = NULL; pair_cap = pair_used = 0;
    free(pair_heap); pair_heap = NULL; pair_heap_n = pair_heap_cap = 0;
    free(link_prev); link_prev = NULL;
    free(link_next); link_next = NULL;
    link_sym = NULL; link_n = 0;
}

/* Two ablations keep the first failed run reproducible. */
static int split_sentences = 1, exit_order = 3;
static int boundary(uint32_t u) {
    return u == FENCE || (split_sentences &&
           (u == '.' || u == '!' || u == '?' || u == '\n'));
}

static void grow_units(uint32_t *t, size_t *pn) {
    const size_t none = SIZE_MAX;
    link_sym = t;
    link_n = *pn;
    link_prev = malloc(link_n * sizeof *link_prev);
    link_next = malloc(link_n * sizeof *link_next);
    if (!link_prev || !link_next) die("oom unit links");
    for (size_t i = 0; i < link_n; i++) {
        link_prev[i] = i && t[i] != FENCE && !boundary(t[i-1]) ? i - 1u : none;
        link_next[i] = i + 1u < link_n && !boundary(t[i]) && t[i+1] != FENCE ? i + 1u : none;
    }
    for (size_t i = 0; i + 1u < link_n; i++)
        if (link_next[i] != none) pair_seed(((uint64_t)link_sym[i] << 32) | link_sym[i + 1u], i);
    for (size_t i = 0; i < pair_cap; i++) if (pair_tab[i].used && pair_tab[i].count)
        heap_push(pair_tab[i].key, pair_tab[i].count);

    size_t live = link_n;
    while (nmerges < MERGES) {
        uint64_t best_key = 0;
        uint32_t best_count = 0;
        PairState *best = pair_best(&best_key, &best_count);
        if (!best || best_count < MIN_PAIR) break;
        uint32_t a = (uint32_t)(best_key >> 32), b = (uint32_t)best_key;

        qsort(best->pos, best->npos, sizeof *best->pos, cmp_size);
        size_t valid = 0, previous = none;
        for (size_t k = 0; k < best->npos; k++) {
            size_t i = best->pos[k];
            if (i == previous) continue;
            previous = i;
            size_t j = link_next[i];
            if (link_sym[i] == a && j != none && link_sym[j] == b)
                best->pos[valid++] = i;
        }
        best->npos = valid;
        if (valid != best_count) die("pair frontier count drift");
        size_t *positions = best->pos;

        uint32_t id = nunits++;
        merge_left[nmerges] = a;
        merge_right[nmerges] = b;
        nmerges++;
        {
            uint32_t la = exp_lenv[a], lb = exp_lenv[b];
            uint8_t *tmp = malloc((size_t)la + lb);
            if (!tmp) die("oom");
            memcpy(tmp, exp_pool + exp_off[a], la);
            memcpy(tmp + la, exp_pool + exp_off[b], lb);
            exp_append(id, tmp, la + lb);
            free(tmp);
        }

        for (size_t k = 0; k < valid; k++) {
            size_t i = positions[k];
            size_t j = link_next[i];
            if (link_sym[i] != a || j == none || link_sym[j] != b) continue;
            size_t left = link_prev[i], right = link_next[j];
            uint32_t sl = left != none ? link_sym[left] : 0;
            uint32_t sr = right != none ? link_sym[right] : 0;

            pair_remove(best_key);
            if (left != none) pair_remove(((uint64_t)sl << 32) | a);
            if (right != none) pair_remove(((uint64_t)b << 32) | sr);

            link_sym[i] = id;
            link_sym[j] = UINT32_MAX;
            link_next[i] = right;
            if (right != none) link_prev[right] = i;
            link_prev[j] = link_next[j] = none;
            live--;

            if (left != none) pair_add(((uint64_t)sl << 32) | id, left);
            if (right != none) pair_add(((uint64_t)id << 32) | sr, i);
        }
    }

    size_t w = 0;
    for (size_t i = 0; i < link_n; i++)
        if (link_sym[i] != UINT32_MAX) t[w++] = link_sym[i];
    if (w != live) die("linked stream length drift");
    *pn = w;
    pair_frontier_free();
}

/* ── lived tables: uni, bi, tri, quad over the lived stream ── */
static uint64_t *tbl_bi, *tbl_tri, *tbl_quad;
static uint64_t *across;
static size_t n_bi, n_tri, n_quad;
static uint32_t *n1;
static uint32_t *alive; static size_t nalive;

static int cmp_u64(const void *x, const void *y) {
    uint64_t a = *(const uint64_t *)x, b = *(const uint64_t *)y;
    return (a > b) - (a < b);
}

static double idf[EOS + 1], field[EOS + 1];
static uint32_t *stream;

static void grow(void) {
    max_units = EOS;
    exp_off = alloc(max_units, sizeof *exp_off);
    exp_lenv = alloc(max_units, sizeof *exp_lenv);
    merge_left = alloc(MERGES, sizeof *merge_left);
    merge_right = alloc(MERGES, sizeof *merge_right);
    for (nunits = 0; nunits < BASE_UNITS; nunits++) {
        uint8_t b = nunits;
        exp_append(nunits, &b, 1);
    }
    stream = alloc(bytes, sizeof *stream);
    size_t n = 0;
    for (size_t i = 0; i < nt; i++) {
        for (int side = 0; side < 2; side++) {
            const unsigned char *p = (unsigned char *)(side ? train[i].a : train[i].q);
            while (*p) stream[n++] = *p++;
            stream[n++] = FENCE;
        }
    }
    grow_units(stream, &n);
    tbl_bi = alloc(n, sizeof *tbl_bi);
    tbl_tri = alloc(n, sizeof *tbl_tri);
    tbl_quad = alloc(n, sizeof *tbl_quad);
    n1 = alloc(nunits, sizeof *n1);
    alive = alloc(nunits, sizeof *alive);
    size_t seen[EOS] = {0}, pos = 0;
    for (size_t i = 0; i < nt; i++) {
        while (pos < n && stream[pos] != FENCE) pos++;
        if (pos == n) die("lost input fence");
        uint32_t *t = train[i].tape = stream + ++pos;
        size_t start = pos;
        while (pos < n && stream[pos] != FENCE) pos++;
        if (pos == n || pos == start) die("lost response fence");
        size_t len = train[i].n = pos - start;
        stream[pos++] = EOS;
        /* Only the response voice contributes speech transitions. */
        uint64_t key = 0;
        for (size_t j = 0; j <= len; j++) {
            uint32_t u = t[j];
            if (j < len) {
                n1[u]++;
                if (seen[u] != i + 1) { idf[u]++; seen[u] = i + 1; }
            }
            key = (key << PACK) | u;
            if (j >= 1) tbl_bi[n_bi++] = (uint32_t)key;
            if (j >= 2) tbl_tri[n_tri++] = key & 0xffffffffffffULL;
            if (j >= 3) tbl_quad[n_quad++] = key;
        }
    }
    if (pos != n) die("stray tape");
    for (uint32_t u = 0; u < nunits; u++) {
        if (n1[u]) alive[nalive++] = u;
        idf[u] = log((nt + 1.0) / (idf[u] + 1.0));
    }
    qsort(tbl_bi, n_bi, sizeof *tbl_bi, cmp_u64);
    qsort(tbl_tri, n_tri, sizeof *tbl_tri, cmp_u64);
    qsort(tbl_quad, n_quad, sizeof *tbl_quad, cmp_u64);
    if (!original && !local_only && !defer_all) {
        across = alloc(n_quad, sizeof *across);
        for (size_t i = 0; i < n_quad; i++)
            across[i] = ((tbl_quad[i] >> (3*PACK)) << PACK) | (tbl_quad[i] & PACK_MASK);
        qsort(across, n_quad, sizeof *across, cmp_u64);
    }
}

/* The inverse of the mouth's three-unit table. For each A B keep
 * the distinct X that led to it, including a tape start. There are
 * n-1 such pairs and n-1 triples including EOS on a tape of length n. */
static uint64_t *entrance;
static size_t nentrance;

static void map_entrances(void) {
    entrance = alloc(n_tri, sizeof *entrance);
    size_t n = 0;
    for (size_t i = 0; i < nt; i++) {
        const Pair *p = train+i;
        for (size_t j = 1; j < p->n; j++)
            entrance[n++] = ((uint64_t)p->tape[j-1] << (2*PACK)) |
                            ((uint64_t)p->tape[j] << PACK) |
                            (j > 1 ? p->tape[j-2] : EOS);
    }
    qsort(entrance,n,sizeof *entrance,cmp_u64);
    nentrance = 0;
    for (size_t i = 0; i < n; i++)
        if (!nentrance || entrance[i] != entrance[nentrance-1])
            entrance[nentrance++] = entrance[i];
}

static void key_range(const uint64_t *keys, size_t n, uint64_t prefix, unsigned shift,
                      size_t *lo_out, size_t *hi_out) {
    uint64_t lo_key = prefix << shift, hi_key = (prefix + 1) << shift;
    size_t lo = 0, hi = n;
    while (lo < hi) { size_t m = lo + (hi - lo) / 2; if (keys[m] < lo_key) lo = m + 1; else hi = m; }
    *lo_out = lo;
    size_t lo2 = lo, hi2 = n;
    while (lo2 < hi2) { size_t m = lo2 + (hi2 - lo2) / 2; if (keys[m] < hi_key) lo2 = m + 1; else hi2 = m; }
    *hi_out = lo2;
}

typedef struct { uint32_t tok; uint32_t cnt; } CC;
#define MAX_CAND 65536
static CC ccbuf[MAX_CAND];

static size_t collect(const uint64_t *keys, size_t lo, size_t hi) {
    size_t n = 0, i = lo;
    while (i < hi && n < MAX_CAND) {
        uint32_t tok = (uint32_t)(keys[i] & PACK_MASK);
        size_t j = i;
        while (j < hi && (uint32_t)(keys[j] & PACK_MASK) == tok) j++;
        ccbuf[n].tok = tok;
        ccbuf[n].cnt = (uint32_t)(j - i);
        n++;
        i = j;
    }
    return n;
}
static uint8_t last_byte(uint32_t id) {
    return exp_pool[exp_off[id] + exp_lenv[id] - 1];
}
static int ends_sentence(uint32_t id) {
    uint8_t c = last_byte(id);
    return c == '.' || c == '!' || c == '?' || c == '\n';
}
static size_t support_collect(const uint32_t *em, size_t nem, int level) {
    size_t lo, hi;
    if (level == 4) {
        if (ORDER < 4 || !n_quad || nem < 3) return 0;
        uint64_t ctx = ((uint64_t)em[nem - 3] << (2 * PACK)) |
                       ((uint64_t)em[nem - 2] << PACK) | em[nem - 1];
        key_range(tbl_quad, n_quad, ctx, PACK, &lo, &hi);
        return hi > lo ? collect(tbl_quad, lo, hi) : 0;
    }
    if (level == 3) {
        if (nem < 2) return 0;
        uint64_t ctx = ((uint64_t)em[nem - 2] << PACK) | em[nem - 1];
        key_range(tbl_tri, n_tri, ctx, PACK, &lo, &hi);
        return hi > lo ? collect(tbl_tri, lo, hi) : 0;
    }
    if (level == 2) {
        key_range(tbl_bi, n_bi, em[nem - 1], PACK, &lo, &hi);
        return hi > lo ? collect(tbl_bi, lo, hi) : 0;
    }
    size_t k;
    for (k = 0; k < nalive && k < MAX_CAND; k++) {
        ccbuf[k].tok = alive[k];
        ccbuf[k].cnt = n1[alive[k]];
    }
    return k;
}

/* Amendment 3: close the one token that would keep walking the higher
   singleton corridor.  Candidate types are unique inside ccbuf. */
static size_t support_close_token(size_t n, uint32_t token, int *closed) {
    size_t w = 0;
    *closed = 0;
    for (size_t i = 0; i < n; i++) {
        if (ccbuf[i].tok == token) {
            *closed = 1;
            continue;
        }
        ccbuf[w++] = ccbuf[i];
    }
    return w;
}

/* Dialogue field. Byte neighbourhoods measure resemblance without word
 * boundaries. Each input casts a vote through the response units it has
 * lived with. Only the pooled field crosses into play, never a row index.
 * The control permutes the association while keeping all tapes fixed. */
#define BINS 65536
static uint32_t df[BINS], marks[BINS];
static double rarity[BINS];
static double credit[2][BINS], norm[2][MAX_ROWS];
static size_t shuffled[MAX_ROWS];

static unsigned lower_byte(unsigned char c) {
    return c >= 'A' && c <= 'Z' ? c + 32 : c;
}

static unsigned gram(const char *s) {
    uint32_t h = 0;
    for (int i = 0; i < 3 && s[i]; i++) {
        h = (h << 8) | lower_byte(s[i]);
    }
    return pair_hash(h) % BINS;
}
/* A bet for each heard neighbourhood. Does it resurface across the
 * boundary more often than in an unrelated reply? One trial per pair.
 * Both players earn their own evidence, including the shuffled player.
 * The forecast affects hearing, never the continuation table. */
static void learn(int control) {
    static uint32_t seen[BINS], heard[BINS], wins[BINS], base[BINS];
    memset(seen, 0, sizeof seen);
    memset(heard, 0, sizeof heard);
    memset(wins, 0, sizeof wins);
    memset(base, 0, sizeof base);
    for (size_t i = 0; i < nt; i++) {
        const char *a = train[control ? shuffled[i] : i].a;
        for (const char *s = a; *s; s++) {
            unsigned h = gram(s);
            if (seen[h] != i+1) { base[h]++; seen[h] = i+1; }
        }
        for (const char *s = train[i].q; *s; s++) {
            unsigned h = gram(s);
            if (heard[h] != i+1 && seen[h] == i+1) wins[h]++;
            heard[h] = i+1;
        }
    }
    for (int h = 0; h < BINS; h++) {
        double gain = (wins[h] - (double)df[h]*base[h]/nt) / (df[h]+1.0);
        credit[control][h] = rarity[h] * (0.05 + fmax(0, gain));
    }
    for (size_t i = 0; i < nt; i++) {
        double total = 0;
        for (const char *s = train[i].q; *s; s++) total += credit[control][gram(s)];
        norm[control][i] = total + 1e-9;
    }
}

static void prepare(void) {
    rng_state = 0x3243f6a8885a308dULL;
    for (size_t i = 0; i < nt; i++) {
        shuffled[i] = i;
        for (char *s = train[i].q; *s; s++) {
            unsigned h = gram(s);
            if (marks[h] != i+1) { df[h]++; marks[h] = i+1; }
        }
    }
    for (size_t i = nt-1; i; i--) {
        size_t j = rng_below(i); /* Sattolo's cycle, no fixed points */
        size_t tmp = shuffled[i]; shuffled[i] = shuffled[j]; shuffled[j] = tmp;
    }
    for (int i = 0; i < BINS; i++) rarity[i] = log((nt+1.0)/(df[i]+1.0));
    for (size_t i = 0; i < nt; i++) {
        double total = 0;
        for (char *s = train[i].q; *s; s++) total += rarity[gram(s)];
        train[i].norm = total + 1e-9;
    }
    if (!original) { learn(0); learn(1); }
}

static uint64_t hash_text(const char *text, int ignore_case) {
    uint64_t h = 1;
    for (const unsigned char *p = (const unsigned char *)text; *p; p++)
        h = (h ^ (ignore_case ? lower_byte(*p) : *p)) * 1099511628211ULL;
    return h;
}

static uint64_t identity(const char *text) {
    return hash_text(text, 0);
}

/* Only a completed winner leaves a trace. Pack its actual opening units
 * and fingerprint the whole string, independently of its source rows. */
#define SAID 256
typedef struct { uint64_t path, opening; } Spoken;
typedef struct {
    Spoken recent[SAID];
    uint64_t named[SAID]; /* Fingerprint through a witnessed predicate. */
    size_t next, used;
} Voice;

static uint64_t opening_key(const uint32_t *unit, size_t n) {
    uint64_t key = 0;
    for (size_t i = 0; i < 3; i++)
        key = (key << PACK) | (i < n ? unit[i] : EOS);
    return key;
}

static void remember(Voice *voice, Spoken spoken) {
    voice->named[voice->next] = 0;
    voice->recent[voice->next] = spoken;
    voice->next = (voice->next+1) % SAID;
    if (voice->used < SAID) voice->used++;
}

static const double familiar_price = 0.25;

/* Charge each kind of return once. A frequently needed opening can still
 * win without accumulating an exponential penalty over a conversation. */
static double return_credit(const Voice *voice, Spoken candidate) {
    int same = 0, familiar = 0;
    for (size_t i = 0; i < voice->used; i++) {
        same |= voice->recent[i].path == candidate.path;
        familiar |= voice->recent[i].opening == candidate.opening;
    }
    double price = quarter_return ? 0.25 : 1.0/64;
    return (same ? price : 1) * (familiar && !exact_only ? familiar_price : 1);
}

/* One draw ticket per tape. Pick an unspent opening before hearing the
 * next input. Decimals and punctuation inside a unit stay intact. */
static size_t start_at[MAX_ROWS], lead[2][MAX_ROWS];

static int spacing(unsigned char c) {
    return c == ' ' || c == '\n' || c == '\t' || c == '\r';
}

static size_t after_sentence(const Pair *p, size_t i) {
    do {
        i++;
    } while (i < p->n && !(ends_sentence(p->tape[i-1]) &&
                           (spacing(exp_pool[exp_off[p->tape[i]]]) ||
                            (!v007 && last_byte(p->tape[i-1]) == '\n'))));
    while (i < p->n && exp_lenv[p->tape[i]] == 1 &&
           spacing(exp_pool[exp_off[p->tape[i]]])) i++;
    return i;
}

static uint64_t tape_opening(const Pair *p, size_t i) {
    size_t n = 0;
    while (n < 3 && i+n < p->n) {
        n++;
        if (ends_sentence(p->tape[i+n-1])) break;
    }
    return opening_key(p->tape+i,n);
}

static int spent(const Pair *p, size_t i, const Voice *voice) {
    uint64_t key = tape_opening(p,i);
    for (size_t j = 0; j < voice->used; j++)
        if (voice->recent[j].opening == key) return 1;
    return 0;
}

static size_t next_opening(const Pair *p, const Voice *voice, size_t preferred) {
    if (!voice->used || !spent(p, preferred, voice)) return preferred;
    for (size_t i = 0; i < p->n; i = after_sentence(p,i))
        if (i != preferred && !spent(p,i,voice)) return i;
    return 0;
}

/* The path of a winning play, with one bit per rendered position for
 * what Leo introduced. Older turns need neither the caller's words
 * nor the row that supplied an opening. */
typedef struct {
    uint32_t unit[MAX_STEPS];
    size_t n, len;
    uint8_t novel[(MAX_TURN+7)/8];
} Spore;

typedef struct {
    Spore path;
    char text[MAX_TURN+1];
} Utterance;

static int introduced(const Utterance *answer, size_t i) {
    return (answer->path.novel[i/8] >> (i%8)) & 1;
}

/* The two clocks reset together. The live answer and seven older
 * paths span the same eight turns as the heard layer. */
enum { HISTORY = 8, OLDER = HISTORY-1 };
typedef struct {
    uint8_t past[BINS];
    uint64_t identity[HISTORY];
    double state[EOS];
    Voice said;
    Utterance last;
    Spore older[OLDER];
    size_t next;
    double pickup;
    int followed, recalled;
} Dialogue;
static Dialogue dialogue[2];

/* Advance even through silence. A path with zero units is empty. */
static void archive(Dialogue *ear) {
    ear->older[ear->next] = ear->last.path;
    ear->next = (ear->next+1) % OLDER;
}

/* Rendering may drop a separator at a sentence opening. Recover
 * exactly the spoken suffix, even if that cut was inside a unit. */
static void recover(Utterance *answer, const Spore *s) {
    answer->path = *s;
    size_t left = s->len;
    answer->text[left] = 0;
    for (size_t i = s->n; i && left;) {
        uint32_t u = s->unit[--i];
        size_t n = exp_lenv[u], take = left < n ? left : n;
        left -= take;
        memcpy(answer->text+left,exp_pool+exp_off[u]+(n-take),take);
    }
    if (left) die("short spoken path");
}

static double heard_divisor(unsigned count, size_t frequency, size_t total) {
    /* Common frames weaken faster than the rare subject of a follow-up. */
    return 1 + count * (flat_heard ? 1.0 : (double)frequency / total);
}

/* Compare the incoming response field with the one that survived the
 * last turn. With no new evidence, leave the old field to decay alone. */
static double carry_over(const double *past, const double *incoming, size_t n) {
    if (no_carry) return 0;
    if (fixed_carry) return 0.25;
    double a = 0, b = 0, dot = 0;
    for (size_t i = 0; i < n; i++) {
        a += past[i]*past[i];
        b += incoming[i]*incoming[i];
        dot += past[i]*incoming[i];
    }
    return a && b ? 0.25 * (dot/sqrt(a*b)) : 0.25;
}

static void check_memory(void) {
    const double a[] = {1,0}, b[] = {0,1}, c[] = {3,4}, zero[] = {0,0};
    if (carry_over(a,a,2) != 0.25) die("lost aligned field");
    if (carry_over(a,b,2) != 0) die("unrelated field carried");
    if (carry_over(a,c,2) != 0.15) die("field scale changed carry");
    if (carry_over(a,zero,2) != 0.25) die("silent turn erased field");
    if (heard_divisor(0,8,8) != 1) die("first hearing discounted");
    if (heard_divisor(2,8,8) != 3) die("lost frame contrast");
    if (heard_divisor(2,1,8) != 1.25) die("lost rare subject");

    const uint32_t units[] = {1, 2, 3, 4};
    if (opening_key(units,2) == opening_key(units,3)) die("lost short opening");
    if (opening_key(units,3) != opening_key(units,4)) die("opening overrun");
    Voice *v = &dialogue[0].said;
    Spoken first = {0,0}, other = {1,1};
    if (return_credit(v,first) != 1) die("empty slots counted");
    remember(v,first);
    if (return_credit(v,first) != 1.0/256 || return_credit(&dialogue[1].said,first) != 1)
        die("spoken memory crossed players");
    if (return_credit(v,(Spoken){1,0}) != 0.25) die("lost opening");
    if (return_credit(v,(Spoken){0,1}) != 1.0/64) die("lost path");
    quarter_return = 1;
    if (return_credit(v,first) != 0.0625) die("lost earlier return price");
    quarter_return = 0;
    remember(v,first);
    if (return_credit(v,first) != 1.0/256) die("compounded charge");
    for (unsigned i = 0; i < SAID-2; i++) remember(v,other);
    if (return_credit(v,first) != 1.0/256) die("early eviction");
    remember(v,other);
    if (return_credit(v,first) != 1.0/256) die("wrong eviction");
    remember(v,other);
    if (return_credit(v,first) != 1) die("stale spoken path");
    memset(dialogue, 0, sizeof dialogue);
    puts("18 memory checks passed");
}

/* A bet can pay off after the mouth has finished. Build the background
 * from answers alone. Five bytes span three adjacent hearing windows.
 * Fold ASCII case and let punctuation share a space with the turn edges. */
static uint64_t *background;
static size_t nbackground;
typedef struct { uint64_t key; double strength; size_t first; } Echo;
static Echo active[2*MAX_TURN];
static size_t touched[MAX_TURN], nactive;
static double ceiling;

static unsigned fold(unsigned char c) {
    if (c >= 'A' && c <= 'Z') return c+32;
    return c >= 128 || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ? c : ' ';
}

/* Pad the selected span on both sides. A sentence may end before
 * the input string's NUL, even in the middle of a decimal number. */
static uint64_t window(const char *s, size_t i, size_t n) {
    uint64_t key = i ? fold(s[i-1]) : ' ';
    for (size_t j = 0; j < 4; j++)
        key = (key<<8) | (i+j < n ? fold(s[i+j]) : ' ');
    return key;
}

static void map_echoes(void) {
    background = alloc(bytes, sizeof *background);
    for (size_t i = 0; i < nt; i++) {
        const char *s = train[i].a;
        size_t n = strlen(s);
        for (size_t j = 0; j+3 <= n; j++)
            background[nbackground++] = (window(s,j,n)<<PACK) | i;
    }
    qsort(background, nbackground, sizeof *background, cmp_u64);
    size_t w = 0;
    for (size_t i = 0; i < nbackground; i++)
        if (!w || background[w-1] != background[i]) background[w++] = background[i];
    nbackground = w;
    double rare = log((nt+1.0)/2);
    ceiling = rare*rare*rare;
}

static Echo *lookup(Echo *table, uint64_t key) {
    size_t mask = 2*MAX_TURN-1, i = pair_hash(key) & mask;
    while (table[i].key && table[i].key != key) i = (i+1) & mask;
    return table+i;
}

static size_t echo_slot(uint64_t key) {
    return (size_t)(lookup(active,key)-active);
}

/* Learn which short continuations occur after many different four-byte
 * contexts that also end here. Only acquired replies take part. Every
 * run of L non-space bytes contributes at most L-4 entries. */
static uint64_t *endings;
static size_t nendings;

static void learn_endings(void) {
    uint64_t *pairs = alloc(bytes,sizeof *pairs);
    size_t n = 0;
    for (size_t r = 0; r < nt; r++) {
        const char *s = train[r].a;
        size_t len = strlen(s), run = 0;
        for (size_t i = 0; i <= len; i++) {
            if (i < len && fold(s[i]) != ' ') { run++; continue; }
            uint64_t tail = 0;
            for (size_t j = 1; j <= 4 && j+4 <= run; j++) {
                tail |= (uint64_t)fold(s[i-j]) << (8*(j-1));
                /* Ask the reply index for the same left context
                 * followed immediately by a folded boundary. */
                uint64_t key = window(s,i-j-3,i-j);
                size_t lo, hi;
                key_range(background,nbackground,key,PACK,&lo,&hi);
                if (lo < hi) pairs[n++] = (tail<<32) | (key>>8);
            }
            run = 0;
        }
    }
    qsort(pairs,n,sizeof *pairs,cmp_u64);
    nendings = 0;
    for (size_t i = 0; i < n;) {
        size_t j = i;
        uint64_t tail = pairs[i]>>32, count = 0;
        while (j < n && (pairs[j]>>32) == tail) {
            if (j == i || pairs[j] != pairs[j-1]) count++;
            j++;
        }
        if (count >= MIN_PAIR && count*count >= nt) pairs[nendings++] = tail;
        i = j;
    }
    endings = alloc(nendings,sizeof *endings);
    memcpy(endings,pairs,nendings*sizeof *endings);
    free(pairs);
}

enum { INSIDE_RUN, BOUNDARY, EXTENSION };
static unsigned edge(const char *s, size_t n, size_t at) {
    if (at >= n || fold(s[at]) == ' ') return BOUNDARY;
    if (!nendings || no_endings) return INSIDE_RUN;
    uint64_t tail = 0;
    while (at < n && fold(s[at]) != ' ') {
        if (tail>>24) return INSIDE_RUN;
        tail = (tail<<8) | fold(s[at++]);
    }
    return bsearch(&tail,endings,nendings,sizeof *endings,cmp_u64) ?
           EXTENSION : INSIDE_RUN;
}

/* Scratch indexed by the first position of each charged window. */
_Static_assert(MAX_TURN-2 <= UINT16_MAX, "cue index overflow");
typedef struct {
    double extra;
    uint16_t width, number;
    unsigned char end, repeated;
} Cue;
static Cue cue[MAX_TURN];

/* A new turn replaces the previous bet. Neither player can charge the
 * other player's field. The eight-turn history has already shaped focus. */
static void charge(const char *q, const double *focus) {
    while (nactive) active[touched[--nactive]] = (Echo){0};
    size_t n = strlen(q);
    for (size_t i = 0; i+3 <= n; i++) {
        uint64_t key = window(q,i,n);
        size_t lo, hi;
        key_range(background, nbackground, key, PACK, &lo, &hi);
        if (lo == hi) continue;
        double rare = log((nt+1.0)/(hi-lo+1.0));
        double v = rare*rare*rare;
        if (focus) v *= focus[gram(q + (i ? i-1 : 0))];
        if (!v) continue;
        size_t slot = echo_slot(key);
        if (!active[slot].key) {
            touched[nactive++] = slot;
            active[slot] = (Echo){key,v,i};
            if (!v013) cue[i] = (Cue){.end=edge(q,n,i+4)};
        } else if (v > active[slot].strength) active[slot].strength = v;
    }
}

/* Only the strongest return counts. Repeating it earns nothing more. */
static double resound(const char *s) {
    double hit = 0;
    size_t n = strlen(s);
    for (size_t i = 0; i+3 <= n; i++)
        hit = fmax(hit,active[echo_slot(window(s,i,n))].strength);
    return hit/ceiling;
}

/* Mark the windows Leo contributed himself, while the human call is
 * still charged. No rejected play or source row enters this memory. */
static void leave_voice(Utterance *last, const char *text, const uint32_t *unit, size_t n) {
    last->path.len = strlen(text);
    last->path.n = n;
    memset(last->path.novel,0,(last->path.len+7)/8);
    memcpy(last->text, text, last->path.len+1);
    memcpy(last->path.unit, unit, n*sizeof *unit);
    for (size_t i = 0; i+3 <= last->path.len; i++) {
        uint64_t key = window(text,i,last->path.len);
        if (!active[echo_slot(key)].key) last->path.novel[i/8] |= 1u << (i%8);
    }
}

/* If the listener picks up two adjacent windows in that utterance,
 * the weaker of the two limits both. Pay only the strongest pair.
 * Start each run at a folded space so shared endings cannot wake it.
 * The rarity floor is the one used when a later sentence earns a lead. */
static double pickup_from(const Utterance *last, size_t start) {
    double prior = 0, best = 0;
    int anchored = 0;
    for (size_t i = start; i+3 <= last->path.len; i++) {
        uint64_t key = window(last->text,i,last->path.len);
        double v = introduced(last,i) ? active[echo_slot(key)].strength / ceiling : 0;
        if (!v) {
            anchored = 0;
            prior = 0;
            continue;
        }
        if ((key >> 32) == ' ') anchored = 1;
        if (!anchored) continue;
        best = fmax(best, fmin(prior,v));
        prior = v;
    }
    return best < 0.125 ? 0 : best;
}

static double hear_voice(const Utterance *last, double mass, double *pool) {
    if (!last->path.n || !mass) return 0;
    double best = pickup_from(last,0);
    if (!best) return 0;
    double hit = 2 * mass * best;
    double vote = hit*hit / sqrt((double)last->path.n);
    for (size_t i = 0; i < last->path.n; i++) pool[last->path.unit[i]] += vote;
    return best;
}

static void check_echoes(void) {
    static double focus[BINS];
    for (size_t i = 0; i < BINS; i++) focus[i] = 1;
    train[0].a = "Rain rain. Sea. Flames.";
    train[1].a = "Sea.";
    nt = 2;
    bytes = strlen(train[0].a) + strlen(train[1].a) + 2;
    map_echoes();
    charge("RAIN?", focus);
    if (resound("rain") != 1) die("repeated evidence inside a single reply");
    if (resound("Rain, rain!") != 1) die("repeated return");
    if (resound("trainers")) die("partial neighbourhood");
    charge("sea", focus);
    if (resound("sea")) die("background evidence");
    if (resound("rain")) die("stale charge");
    charge("wind", focus);
    if (resound("wind")) die("unlived return");
    focus[gram("rai")] = 0.5;
    charge("rain", focus);
    if (resound("rain") != 0.5) die("lost hearing contrast");
    charge("ra", focus);
    if (nactive || resound("ra")) die("short turn");
    uint32_t units[] = {1,2,3,4};
    double pool[5] = {0};
    Utterance *last = &dialogue[0].last;
    charge("sea", NULL);
    leave_voice(last, "Rain.", units, 4);
    charge("rain", NULL);
    if (hear_voice(&dialogue[1].last, 1, pool)) die("voice crossed players");
    if (hear_voice(last, 1, pool) != 1 || pool[1] != 2 || pool[4] != 2)
        die("lost the returned voice");
    leave_voice(last, "Rain.", units, 4);
    charge("RAIN!", NULL);
    if (hear_voice(last, 1, pool)) die("borrowed evidence sounded new");
    charge("", NULL);
    leave_voice(last, "Rain.", units, 4);
    charge("rains", NULL);
    if (hear_voice(last, 1, pool)) die("single window woke a voice");
    leave_voice(last, "Sea.", units, 4);
    charge("rain", NULL);
    if (hear_voice(last, 1, pool)) die("expired voice returned");
    charge("", NULL);
    leave_voice(last, "Flames.", units, 4);
    charge("Names?", NULL);
    if (hear_voice(last, 1, pool)) die("shared ending woke a voice");
    charge("flames", NULL);
    if (!hear_voice(last, 1, pool)) die("lost whole echo");
    charge("", NULL);
    memset(dialogue, 0, sizeof dialogue);
    free(background);
    background = NULL;
    nbackground = 0;
    puts("15 return checks passed");
}

enum { FIRST_SENTENCE = 1, PAIRED_CALL = 2, SHUFFLED_CALL = 4 };
static unsigned char *side;
static double confirmed[MAX_ROWS], added[MAX_ROWS];

/* A window has one background entry per reply. Mark which side of
 * each dialogue knows it. The control keeps its own association. */
static void note(const char *s, size_t n, size_t reply, unsigned flag) {
    for (size_t i = 0; i+3 <= n; i++) {
        size_t lo, hi;
        uint64_t k = (window(s,i,n)<<PACK) | reply;
        key_range(background, nbackground, k, 0, &lo, &hi);
        if (lo < hi) side[lo] |= flag;
    }
}

static void map_sides(void) {
    side = alloc(nbackground, sizeof *side);
    for (size_t i = 0; i < nt; i++) {
        Pair *p = train+i;
        size_t end = 0;
        for (size_t j = 0; j < p->n; j++) {
            end += exp_lenv[p->tape[j]];
            if (ends_sentence(p->tape[j])) break;
        }
        note(p->a, end, i, FIRST_SENTENCE);
        note(p->q, strlen(p->q), i, PAIRED_CALL);
        note(p->q, strlen(p->q), shuffled[i], SHUFFLED_CALL);
    }
}

/* First occurrences arrive in input order. Overlapping five-byte
 * windows belong to one span. Accumulate the products of strengths
 * across separate spans in a single pass, once per distinct pair. */
typedef struct {
    size_t last;
    double earlier, current, pairs;
} Spans;
static Spans reply_spans[MAX_ROWS];

static void add_window(Spans *s, size_t pos, double strength) {
    if (pos >= s->last + 5) {
        s->earlier += s->current;
        s->current = 0;
    }
    s->last = pos;
    s->pairs += s->earlier * strength;
    s->current += strength;
}

/* Two contributions can meet only in one reply's first sentence.
 * Count a window once even if either speaker repeats it. */
static void coincide(int control) {
    memset(confirmed, 0, nt*sizeof *confirmed);
    memset(added, 0, nt*sizeof *added);
    if (!no_span_pairs) memset(reply_spans, 0, nt*sizeof *reply_spans);
    unsigned known = control ? SHUFFLED_CALL : PAIRED_CALL;
    for (size_t i = 0; i < nactive; i++) {
        Echo e = active[touched[i]];
        size_t lo, hi;
        key_range(background, nbackground, e.key, PACK, &lo, &hi);
        for (size_t j = lo; j < hi; j++) if (side[j] & FIRST_SENTENCE) {
            size_t reply = background[j] & PACK_MASK;
            double v = e.strength/ceiling;
            if (side[j] & known) confirmed[reply] += v;
            else added[reply] += v;
            if (!no_span_pairs) add_window(&reply_spans[reply], e.first, v);
        }
    }
}

/* At acquisition, listen for two adjacent echoes of the training call.
 * Even a weak pair keeps the original opening. To move later, both
 * echoes must have at least half the maximum rarity before cubing. */
static size_t learn_lead(const Pair *p) {
    size_t winner = 0, pos = 0;
    double best = 0;
    for (size_t i = 0; i < p->n;) {
        size_t n = 0;
        for (size_t j = i; j < p->n; j++) {
            n += exp_lenv[p->tape[j]];
            if (ends_sentence(p->tape[j])) break;
        }
        double prior = 0;
        for (size_t k = 0; k+3 <= n; k++) {
            double v = active[echo_slot(window(p->a+pos,k,n))].strength;
            double hit = fmin(prior, v);
            if (!i && hit) return 0;
            if (hit > best && hit >= ceiling/8) {
                best = hit;
                winner = i;
            }
            prior = v;
        }
        size_t next = after_sentence(p,i);
        while (i < next) pos += exp_lenv[p->tape[i++]];
    }
    return winner;
}

static void map_leads(void) {
    for (size_t i = 0; i < nt; i++) {
        charge(train[i].q, NULL);
        lead[0][i] = learn_lead(train+i);
        lead[1][shuffled[i]] = learn_lead(train+shuffled[i]);
    }
    charge("", NULL);
}

/* One pair at full rarity carries the mass of one complete learned
 * call. The vote belongs to the sentence where the evidence met. */
static double span_vote(size_t reply, double mass) {
    if (no_span_pairs || (no_revisit && start_at[reply])) return 0;
    if (reply_spans[reply].pairs < 1) return 0;
    return mass * reply_spans[reply].pairs;
}

static void check_links(void) {
    static double focus[BINS];
    for (size_t i = 0; i < BINS; i++) focus[i] = 1;
    uint8_t pool[] = "blue river. Frost.wind.";
    uint32_t tape[] = {0,1,2}, lengths[] = {11,7,5};
    size_t offsets[] = {0,11,18};
    exp_pool = pool; exp_off = offsets; exp_lenv = lengths;
    nt = 2;
    train[0] = (Pair){.q="blue", .a="blue river. Frost.", .tape=tape, .n=2};
    train[1] = (Pair){.q="wind", .a="wind.", .tape=tape+2, .n=1};
    shuffled[0] = 1; shuffled[1] = 0;
    bytes = strlen(train[0].a) + strlen(train[1].a) + 2;
    map_echoes();
    map_sides();
    charge("blue", focus);
    coincide(0);
    if (!confirmed[0] || added[0]) die("a single cue became a link");
    charge("blue river", focus);
    coincide(0);
    if (!confirmed[0] || !added[0]) die("lost joint evidence");
    double total = confirmed[0]+added[0];
    coincide(1);
    if (confirmed[0] || fabs(added[0]-total) > 1e-9) die("shuffled call leaked");
    if (span_vote(0, 1)) die("one contiguous span voted twice");
    charge("BLUE and river", focus);
    coincide(0);
    double vote = span_vote(0, 1);
    if (!vote || span_vote(1, 1)) die("lost or misplaced separated spans");
    start_at[0] = 1;
    if (span_vote(0, 1) != vote) die("lost a familiar sentence");
    no_revisit = 1;
    if (span_vote(0, 1)) die("disabled revisit crossed a sentence");
    no_revisit = 0;
    start_at[0] = 0;
    charge("blue and river and blue", focus);
    coincide(0);
    if (span_vote(0, 1) != vote) die("repeated span gained mass");
    charge("river and frost", focus);
    coincide(0);
    if (span_vote(0, 1)) die("spans crossed a sentence boundary");
    charge("frost", focus);
    coincide(0);
    if (confirmed[0] || added[0] || span_vote(0, 1)) die("sentence fence leaked");
    charge("river", focus);
    coincide(0);
    if (confirmed[0] || !added[0]) die("unconfirmed evidence became a link");
    if (window("13.9",0,3) != window("13.",0,3)) die("window overran span");
    charge("", focus);
    train[0].q = "frost";
    map_leads();
    if (lead[0][0] != 1 || lead[1][0] || nactive) die("lead crossed between players");
    train[0].q = "blue frost";
    map_leads();
    if (lead[0][0]) die("lost a supported first sentence");
    train[0].q = "fros";
    map_leads();
    if (lead[0][0]) die("one echo moved an opening");
    train[0].q = "frost";
    pool[11] = '5';
    map_leads();
    if (lead[0][0]) die("opened after an internal dot");
    free(side); free(background);
    side = NULL; background = NULL; nbackground = 0;
    exp_pool = NULL; exp_off = NULL; exp_lenv = NULL;
    puts("16 link checks passed");
}

/* A lived call competes in proportion to its unexplained part.
 * Use the same fourth power as the vote below. Full coverage leaves
 * the evidence intact even with more material around the call. */
static double contrast_of(size_t shared, size_t m, size_t n) {
    double overlap = (double)shared / (m > n ? m : n);
    if (hard_contrast) return 1 - overlap*overlap;
    double coverage = (double)shared / m;
    double square = coverage * coverage;
    return 1 - overlap*overlap * (1 - square*square);
}

static void check_contrast(void) {
    if (contrast_of(8,8,8) != 1 || contrast_of(8,8,12) != 1) die("self suppression");
    double partial = contrast_of(7,8,8);
    if (!(partial > 0 && partial < 1) || contrast_of(0,8,8) != 1) die("lost contrast");
    if (hash_text("Rain?",1) != hash_text("RAIN?",1) ||
        identity("Rain?") == identity("RAIN?")) die("case crossed the dialogue boundary");
    Spans test = {0};
    add_window(&test, 0, 1);
    add_window(&test, 4, 1);
    add_window(&test, 8, 1);
    if (test.pairs) die("overlap chain split");
    add_window(&test, 13, 0.5);
    add_window(&test, 18, 1);
    if (test.pairs != 5) die("lost a pair of spans");
    puts("5 contrast checks passed");
}

static void cast_vote(double *pool, const Pair *a, size_t start, double w, int whole) {
    for (size_t j = start; j < a->n; j++) {
        pool[a->tape[j]] += w;
        if (!whole && ends_sentence(a->tape[j])) break;
    }
}

/* Each span can belong to the new call, Leo's last utterance, or both.
 * The second table is scratch. Rebuild it from this player's winner.
 * The background index also tells us which tapes can contain both sides. */
enum { CALL = 1, SPOKEN = 2, BOTH = CALL | SPOKEN, EDGE = 4 };
static Echo spoken[2*MAX_TURN];
static size_t marked[MAX_TURN], nmarked;
static unsigned char evidence[MAX_ROWS];

static void listen_back(const Utterance *last) {
    while (nmarked) spoken[marked[--nmarked]] = (Echo){0};
    memset(evidence, 0, nt*sizeof *evidence);
    for (size_t i = 0; i+3 <= last->path.len; i++) {
        uint64_t key = window(last->text,i,last->path.len);
        Echo *e = lookup(spoken,key);
        if (e->key) continue;
        size_t lo, hi;
        key_range(background,nbackground,key,PACK,&lo,&hi);
        if (lo == hi) continue;
        double rare = log((nt+1.0)/(hi-lo+1.0));
        *e = (Echo){key,rare*rare*rare,i};
        marked[nmarked++] = (size_t)(e-spoken);
        if ((key>>32) == ' ')
            for (size_t j = lo; j < hi; j++)
                evidence[background[j]&PACK_MASK] |= SPOKEN;
    }
    for (size_t i = 0; i < nactive; i++) {
        uint64_t key = active[touched[i]].key;
        if ((key>>32) != ' ' || lookup(spoken,key)->key) continue;
        size_t lo, hi;
        key_range(background,nbackground,key,PACK,&lo,&hi);
        for (size_t j = lo; j < hi; j++)
            evidence[background[j]&PACK_MASK] |= CALL;
    }
}

typedef struct { double peak[4]; size_t matched; } Contact;

/* Require a folded left boundary and consecutive positions on each
 * participating side. Caller-only runs must also agree at the right
 * edge, allowing one learned extension after four shared bytes. */
static Contact bounded_contact(const char *s, size_t n, size_t limit) {
    Contact c = {0};
    unsigned last = 0, fresh = 0;
    size_t ax = 0, bx = 0;
    size_t length = 0;
    double run = 0;
    for (size_t i = 0; i+3 <= n; i++) {
        uint64_t key = window(s,i,n);
        Echo *a = lookup(active,key), *b = lookup(spoken,key);
        if (b->key) c.matched++;
        unsigned who = (a->key ? CALL : 0) | (b->key ? SPOKEN : 0);
        if (who != last || (a->key && a->first != ax) || (b->key && b->first != bx)) {
            if ((key>>32) != ' ') who = 0;
            run = 0;
            length = fresh = 0;
        }
        last = who;
        if (!who) continue;
        ax = a->first + 1;
        bx = b->first + 1;
        run += (a->key ? a : b)->strength / ceiling;
        ++length;
        int space = (key&255) == ' ';
        if (who != CALL || v013) {
            if ((!b->key || b->first+4 <= limit) && length >= 2 &&
                (space || i+4 >= n || fold(s[i+4]) == ' '))
                c.peak[who] = fmax(c.peak[who],run);
            continue;
        }
        const Cue *q = cue+a->first;
        if (!q->repeated) fresh = 1;
        if (!fresh) continue;
        unsigned x = space ? BOUNDARY : edge(s,n,i+4);
        unsigned y = space ? BOUNDARY : q->end;
        if (x == BOUNDARY && y == BOUNDARY && length >= 2)
            c.peak[CALL] = fmax(c.peak[CALL],run);
        /* Exactly one side continues. The extension needs four
         * shared bytes and a second charged window of its own. */
        if (((x == BOUNDARY && y == EXTENSION) || (x == EXTENSION && y == BOUNDARY)) &&
            q->extra && fold(s[i]) != ' ' && fold(s[i+1]) != ' ' && fold(s[i+2]) != ' ')
            c.peak[CALL] = fmax(c.peak[CALL],run+q->extra);
    }
    return c;
}

static Contact contact(const char *s, size_t n) {
    return bounded_contact(s,n,SIZE_MAX);
}

/* Like the hearing windows, valid only from hear to speak. */
static size_t follow_limit = SIZE_MAX;

/* Pay the finished play for carrying context and fresh evidence
 * together, whatever opening the field actually drew. */
static double follow_credit(const char *s) {
    Contact c = bounded_contact(s,strlen(s),follow_limit);
    double old = fmax(c.peak[SPOKEN],c.peak[BOTH]);
    return 1 + 9*fmin(1,c.peak[CALL]*fmin(old,1));
}

/* A familiar frame can surround a much stronger new cue. Compare
 * complete runs, keeping only consecutive first positions. For an
 * alternate ending charge at most its four bytes and the boundary. */
static double competition(int whole) {
    double best = 0, sum = 0;
    size_t next = 0;
    for (size_t i = 0; i < nactive; i++) {
        const Echo *e = active+touched[i];
        Cue *q = cue+e->first;
        if (!whole) q->extra = 0;
        /* A new start can share an interior window with a different
         * run in the last answer. Keep that run whole for recall. */
        if ((!whole || (e->key>>32) == ' ') && lookup(spoken,e->key)->key) {
            next = 0;
            continue;
        }
        if (!whole && q->end && nendings && !no_endings) {
            for (size_t j = i+1; j < nactive && j <= i+5; j++) {
                const Echo *v = active+touched[j];
                if (v->first != e->first+(j-i) || lookup(spoken,v->key)->key) break;
                q->extra += v->strength/ceiling;
                if ((v->key&255) == ' ') break;
            }
        }
        if ((e->key>>32) == ' ' || e->first != next) {
            sum = 0;
            if ((e->key>>32) != ' ') continue;
        }
        next = e->first+1;
        sum += e->strength/ceiling;
        if ((e->key&255) == ' ') {
            best = fmax(best,sum);
            next = 0;
        }
    }
    return no_contrast ? 0 : best;
}

/* A rendered turn can start inside a unit. Count back from its
 * known end to keep the hearing boundary in spoken bytes. */
static size_t common_width(const Spore *s, size_t count) {
    size_t width = s->len;
    for (size_t i = s->n; i > count; i--) {
        size_t n = exp_lenv[s->unit[i-1]];
        if (n >= width) return 0;
        width -= n;
    }
    return width;
}

static size_t common_units(const Spore *s, const uint32_t *u, size_t n) {
    size_t k = 0;
    while (k < s->n && k < n && u[k] == s->unit[k]) k++;
    return k;
}

/* The mouth inherits up to three opening units. Require at least
 * one move it actually made beyond them, and eight matching windows.
 * A branch may have shortened either side of the comparison. */
static double played_prefix(const Utterance *last, const uint32_t *u,
                            size_t n, size_t matched) {
    if (no_prefix || matched < 8) return 0;
    size_t limit = n < last->path.n ? n : last->path.n;
    size_t common = common_units(&last->path,u,n);
    return common >= ORDER ? (double)common/limit : 0;
}

/* A move can enter a different sentence halfway through the play.
 * Require a proper suffix of what Leo said, at least one order-four
 * transition and eight five-byte windows in the shared ending itself. */
static double played_tail(const Utterance *last, const uint32_t *u, size_t n) {
    if (no_tail) return 0;
    size_t limit = n < last->path.n ? n : last->path.n, common = 0, width = 0;
    while (common < limit && u[n-1-common] == last->path.unit[last->path.n-1-common]) {
        width += exp_lenv[u[n-1-common]];
        common++;
    }
    if (common < ORDER || common == last->path.n || width < 12) return 0;
    return (double)common/limit;
}

static void mark_edges(const Utterance *last);

/* A learned sentence can join a returned cue to material belonging
 * separately to each speaker. Its neighbour can also take the turn
 * when Leo has already said most of the preceding sentence. In either
 * case the sentence must carry something new from the listener. */
static int follow_path(const Utterance *last, double pickup, double mass,
                       double *fresh, size_t trace_row, const Voice *past, size_t age) {
    if (!last->path.n || !mass || !nactive || (no_joint && no_neighbor)) return 0;
    listen_back(last);
    double strongest = v013 ? 0 : competition(0);
    double minimum = fmax(0.125,strongest/4);
    /* An older voice needs a played edge. Allow half the strongest
     * fresh run on a prefix, the full run on a borrowed ending. */
    if (past) {
        mark_edges(last);
        strongest = fmax(strongest,competition(1));
        minimum = fmax(0.125,strongest/2);
    }
    unsigned required = past ? BOTH | EDGE : BOTH;
    int found = 0;
    for (size_t r = 0; r < nt; r++) {
        if (evidence[r] != required) continue;
        const Pair *p = train+r;
        size_t pos = 0, win = 0;
        double best = 0, cover = 0, returned = 0;
        double played = 0, tail = 0;
        size_t prior = 0, limit = SIZE_MAX;
        const char *route = "joint";
        for (size_t i = 0; i < p->n;) {
            size_t n = 0, units = 0;
            do {
                uint32_t u = p->tape[i+units++];
                n += exp_lenv[u];
                if (ends_sentence(u)) break;
            } while (i+units < p->n);
            Contact c = contact(p->a+pos,n);
            double joint = !no_joint && pickup && c.peak[SPOKEN] >= 0.125 ?
                           c.peak[BOTH] * fmin(1,c.peak[SPOKEN]) : 0;
            double old = fmax(c.peak[SPOKEN],c.peak[BOTH]);
            /* Either side of the break can carry the topic. When
             * the listener echoes both, half coverage is enough. */
            double threshold = fmin(returned,c.peak[BOTH]) >= 0.125 ? 0.5 : 2.0/3;
            double next_score = !no_neighbor && fmax(old,returned) >= 0.125 &&
                                cover >= threshold ? cover : 0;
            double support = past ? played : fmax(played,fmax(joint,next_score));
            /* A borrowed ending can change the subject. Require the
             * caller's strongest complete new run to support the turn. */
            if (c.peak[CALL] < strongest) tail = 0;
            double score = c.peak[CALL] * fmax(tail,support);
            if (c.peak[CALL] >= minimum && score > best && (!past || !spent(p,i,past))) {
                best = score;
                win = i;
                /* A prefix can survive a turn whose ending came from
                 * elsewhere. Only that shared prefix supported this vote. */
                limit = SIZE_MAX;
                if (!whole_credit && !past && tail <= support &&
                    played > fmax(joint,next_score)) {
                    size_t k = common_units(&last->path,p->tape+prior,i-prior);
                    limit = common_width(&last->path,k);
                }
                route = tail > support ? "tail" :
                        (past || played > fmax(joint,next_score)) ? "prefix" :
                        next_score > joint ? "neighbor" : "joint";
            }
            if (first_only) break;
            /* Compare with the longer side. A short fragment alone
             * cannot account for a long sentence in either direction. */
            size_t span = n > last->path.len ? n : last->path.len;
            cover = c.matched >= 8 ? (double)c.matched/(span-2) : 0;
            if (!no_neighbor) {
                prior = i;
                played = played_prefix(last,p->tape+i,units,c.matched);
                tail = played_tail(last,p->tape+i,units);
            }
            returned = c.peak[BOTH];
            size_t next = after_sentence(p,i);
            while (i < next) pos += exp_lenv[p->tape[i++]];
        }
        /* One eighth of a rare window per turn of distance. Only
         * the right to vote decays. The path and its payout stay intact. */
        if (best < age*0.125) continue;
        /* One opening per tape. The vote competes in the pooled field
         * with the 012 pickup, which can still bring the first line back. */
        double scale = 2*mass*fmax(4*pickup,1);
        size_t n = after_sentence(p,win)-win;
        cast_vote(fresh,p,win,scale*scale*fmin(1,best)/sqrt((double)n),0);
        start_at[r] = win;
        if (!past && !whole_credit) follow_limit = found ? SIZE_MAX : limit;
        found = 1;
        if (trace_row)
            fprintf(stderr,"follow %zu row=%zu offset=%zu via=%s score=%.6f\n",
                    trace_row,p->source,win,route,best);
    }
    return found;
}

static int follow(const Utterance *last, double pickup, double mass,
                  double *fresh, size_t trace_row) {
    return follow_path(last,pickup,mass,fresh,trace_row,NULL,1);
}

/* Only after the live routes and the return of a spoken phrase
 * have fallen silent. A shared run can still belong to the last
 * turn even if its individual windows missed the pickup floor.
 * Leave the winning voice in the scratch index for follow_credit. */
static int detour(const Dialogue *ear, double mass, double *fresh, size_t trace_row) {
    if (!mass || !nactive || ear->pickup) return 0;
    int checked = 0;
    Utterance u;
    for (size_t i = 1; i <= OLDER; i++) {
        const Spore *s = &ear->older[(ear->next+OLDER-i)%OLDER];
        if (s->n < ORDER || s->len < 12) continue;
        if (!checked && ear->last.path.n) {
            listen_back(&ear->last);
            if (contact(ear->last.text,ear->last.path.len).peak[BOTH] >= 0.125) return 0;
            checked = 1;
        }
        recover(&u,s);
        if (follow_path(&u,0,mass,fresh,trace_row,&ear->said,i+1)) {
            if (trace_row) fprintf(stderr,"detour %zu age=%zu\n",trace_row,i+1);
            return 1;
        }
    }
    return 0;
}

static void check_follow(void) {
    uint8_t pool[] = "Silver sings softly. Silver scatters daylight."
                     "Violet glass catches sunbeams. The ratio remains.";
    uint32_t tape[] = {0,1,2,3};
    uint32_t lengths[] = {sizeof "Silver sings softly."-1, sizeof " Silver scatters daylight."-1,
                          sizeof "Violet glass catches sunbeams."-1, sizeof " The ratio remains."-1};
    size_t offsets[4] = {0};
    for (size_t i = 1; i < 4; i++) offsets[i] = offsets[i-1]+lengths[i-1];
    exp_pool = pool; exp_lenv = lengths; exp_off = offsets;
    train[0] = (Pair){.a="Silver sings softly. Silver scatters daylight.",.tape=tape,.n=2};
    train[1] = (Pair){.a="Violet glass catches sunbeams. The ratio remains.",.tape=tape+2,.n=2};
    nt = 2;
    bytes = sizeof pool;
    map_echoes();
    double votes[4] = {0};
    Utterance *last = &dialogue[0].last;
    leave_voice(last,"Silver sings softly.",tape,1);
    charge("DAYLIGHT?",NULL);
    if (hear_voice(last,1,votes)) die("unexpected explicit pickup");
    if (!follow(last,0,1,votes,0) || start_at[0] != 1 || !votes[1] || votes[0])
        die("lost neighboring sentence");
    if (follow_credit("Silver scatters daylight.") <= 1 ||
        follow_credit("Silver sings softly.") != 1 || follow_credit("Daylight.") != 1)
        die("lost the two sides of a finished play");
    follow_limit = 0;
    if (follow_credit("Silver scatters daylight.") != 1) die("paid for a foreign ending");
    follow_limit = SIZE_MAX;
    start_at[0] = 0;
    first_only = 1;
    if (follow(last,0,1,votes,0)) die("opened past the first sentence");
    first_only = 0;
    no_neighbor = 1;
    if (follow(last,0,1,votes,0)) die("neighbor control");
    no_neighbor = 0;
    if (follow(&dialogue[1].last,0,1,votes,0)) die("follow crossed players");
    leave_voice(last,"Silver.",tape,1);
    if (follow(last,0,1,votes,0)) die("fragment claimed a whole sentence");
    charge("",NULL);
    leave_voice(last,"Violet glass.",tape+2,1);
    charge("Glass sunbeams.",NULL);
    if (!follow(last,1,1,votes,0) || !votes[2]) die("lost three-way contact");
    if (follow(last,0,1,votes,0)) die("joint vote without pickup");
    no_joint = 1;
    if (follow(last,1,1,votes,0)) die("joint control");
    no_joint = 0;
    charge("Glass.",NULL);
    if (follow(last,1,1,votes,0)) die("no new evidence");
    charge("the rain",NULL);
    if (contact("The ratio remains.",strlen("The ratio remains.")).peak[CALL])
        die("short overhang counted");
    charge("daylight",NULL);
    if (follow(last,0,1,votes,0)) die("expired context returned");
    charge("",NULL);
    leave_voice(last,"Violet glass catches sunbeams.",tape+2,1);
    charge("Ratio?",NULL);
    if (follow(last,0,1,votes,0)) die("new cue alone advanced the topic");
    charge("Violet ratio?",NULL);
    if (!follow(last,0,1,votes,0) || start_at[1] != 1 || !votes[3])
        die("lost topic across sentence break");
    start_at[1] = 0;
    charge("",NULL);
    memset(dialogue,0,sizeof dialogue);
    listen_back(last);
    free(background);
    background = NULL; nbackground = 0;
    exp_pool = NULL; exp_lenv = NULL; exp_off = NULL;
    puts("16 follow-up checks passed");
}

static void check_ending(void) {
    /* A made-up extension with four distinct contexts. Repeating
     * the other one on a single context must never license it. */
    train[0] = (Pair){.a="Gold goldz ruby rubyz onyx onyxz jade jadez."};
    train[1] = (Pair){.a="Dune duneqq duneqq duneqq duneqq. Mount mountain."};
    nt = 2;
    bytes = strlen(train[0].a) + strlen(train[1].a) + 2;
    map_echoes();
    learn_endings();
    if (nendings != 1 || edge("GoldZ!",6,4) != EXTENSION) die("lost learned ending");
    if (edge("Duneqq",6,4) != INSIDE_RUN) die("repetitions invented support");
    if (edge("Goldz",4,4) != BOUNDARY) die("looked past the span");
    if (edge("Goldzzzzz",9,4) != INSIDE_RUN) die("truncated long ending");

    Utterance *last = &dialogue[0].last;
    charge("Goldz?",NULL);
    listen_back(last);
    double minimum = competition(0);
    if (!minimum || contact("Gold.",5).peak[CALL] < minimum) die("lost shorter form");
    double first = cue[0].extra;
    if (competition(0) != minimum || cue[0].extra != first) die("counted ending twice");
    no_endings = 1;
    charge("Goldz?",NULL);
    listen_back(last);
    competition(0);
    if (contact("Gold.",5).peak[CALL]) die("extension control");
    no_endings = 0;
    charge("Gold!",NULL);
    listen_back(last);
    competition(0);
    if (!contact("Goldz.",6).peak[CALL]) die("lost longer form");
    charge("Mountain.",NULL);
    listen_back(last);
    minimum = competition(0);
    if (contact("Mount.",6).peak[CALL]) die("unlearned partial ending");
    if (contact("Mountain.",9).peak[CALL] < minimum) die("lost exact edge");
    for (size_t i = 0; i < nactive; i++) cue[active[touched[i]].first].repeated = 1;
    if (contact("Mountain.",9).peak[CALL]) die("previous frame counted as new");
    charge("Mountain.",NULL);
    if (!contact("Mountain.",9).peak[CALL]) die("frame marks survived a turn");

    uint32_t units[] = {4,9,3,2,7,1};
    memcpy(last->path.unit,units,sizeof units);
    last->path.n = 5;
    if (played_prefix(last,units,3,20)) die("inherited opening counted as a move");
    if (played_prefix(last,units,6,7)) die("short echo claimed a prefix");
    if (played_prefix(last,units,6,20) != 1) die("lost shorter spoken path");
    units[4] = 8;
    if (played_prefix(last,units,6,20) != 0.8) die("lost branch point");
    no_prefix = 1;
    if (played_prefix(last,units,6,20)) die("prefix control");
    no_prefix = 0;
    units[3] = 8;
    if (played_prefix(last,units,6,20)) die("credited an unplayed move");
    charge("",NULL);
    memset(dialogue,0,sizeof dialogue);
    free(endings); endings = NULL; nendings = 0;
    free(background); background = NULL; nbackground = 0;
    puts("18 ending and prefix checks passed");
}

/* Like the active windows, this belongs to a single hear/speak pair. */
static size_t linked_cues;

/* The last window of each selected run carries its width in windows.
 * Match every run from edge to edge in any order. A repeat counts once. */
static int carries(const char *s, size_t n, size_t count) {
    unsigned char seen[MAX_TURN/8+1];
    memset(seen,0,count/8+1);
    size_t next = 0, run = 0, hits = 0;
    for (size_t k = 0; k+3 <= n; k++) {
        const Echo *e = lookup(active,window(s,k,n));
        if (!e->key) { run = 0; continue; }
        run = next == e->first ? run+1 : 1;
        next = e->first+1;
        const Cue *a = cue+e->first;
        if (!a->number || a->number > count || run < a->width) continue;
        unsigned bit = 1u << (a->number%8);
        if (seen[a->number/8] & bit) continue;
        seen[a->number/8] |= bit;
        if (++hits == count) return 1;
    }
    return 0;
}

static int run_start(uint64_t key) {
    return (key>>32) == ' ' && (key&255) != ' ' && (key>>8 & 255) != ' ' &&
           (key>>16 & 255) != ' ' && (key>>24 & 255) != ' ';
}

/* First occurrences arrive in input order. A complete run must have
 * four non-space bytes, the same minimum strength as a follow-up and
 * a trigram with learned credit across the question/answer boundary.
 * charge() clears the marks on every newly activated window. */
static size_t gather(const char *q, int control, double *fresh, double mass, size_t trace_row) {
    size_t next = 0, width = 0, count = 0, lo = 0, hi = nbackground;
    double strength = 0, peak = 0, strongest = 0;
    for (size_t i = 0; i < nactive; i++) {
        const Echo *e = active+touched[i];
        uint64_t key = e->key;
        if ((key>>32) == ' ') {
            width = run_start(key);
            strength = peak = 0;
        } else if (width && e->first == next) width++;
        else width = 0;
        next = e->first+1;
        if (!width) continue;
        strength += e->strength/ceiling;
        peak = fmax(peak,credit[control][gram(q+e->first)]);
        if ((key&255) != ' ') continue;
        if (strength >= 0.125 && peak >= 1) {
            strongest = fmax(strongest,strength);
            cue[e->first].width = (uint16_t)width;
            cue[e->first].number = (uint16_t)++count;
            size_t l,h;
            key_range(background,nbackground,key,PACK,&l,&h);
            if (h-l < hi-lo) { lo=l; hi=h; }
        }
        width = 0;
    }
    /* At least one run must carry as much evidence as a single
     * maximally rare window. Leave weak coincidences to the field. */
    if (count < 2 || strongest < 1) return 0;
    /* If Leo just used every cue together, the existing pickup
     * already handles their return. Keep the ordinary field. */
    const Utterance *last = &dialogue[control].last;
    if (last->path.n && carries(last->text,last->path.len,count)) return 0;
    int found = 0;
    /* Intersect on the rarest ending. Confirm every complete run in
     * the same sentence, in any order, before voting for its opening. */
    for (size_t j = lo; j < hi; j++) {
        size_t r = background[j] & PACK_MASK;
        const Pair *p = train+r;
        size_t pos = 0;
        for (size_t i = 0; i < p->n;) {
            size_t k = i, n = 0;
            do {
                n += exp_lenv[p->tape[k++]];
            } while (k < p->n && !ends_sentence(p->tape[k-1]));
            if (carries(p->a+pos,n,count)) {
                /* coincide() already hears the first sentence. Give
                 * this tape a vote only for a later first meeting. */
                if (!i) break;
                found = 1;
                start_at[r] = i;
                cast_vote(fresh,p,i,mass*mass/sqrt((double)(k-i)),0);
                if (trace_row)
                    fprintf(stderr,"together %zu row=%zu offset=%zu cues=%zu\n",
                            trace_row,p->source,i,count);
                break;
            }
            size_t end = after_sentence(p,i);
            while (i < end) pos += exp_lenv[p->tape[i++]];
        }
    }
    return found ? count : 0;
}

static void check_together(void) {
    uint8_t pool[] = "Dusk." " Silver glass." "Glass." " Silver." "Amber stone." "Silver glass.";
    uint32_t lengths[] = {5,14,6,8,12,13};
    size_t offsets[6] = {0};
    for (size_t i = 1; i < 6; i++) offsets[i] = offsets[i-1]+lengths[i-1];
    exp_pool = pool; exp_off = offsets; exp_lenv = lengths;
    train[0] = (Pair){.a="Dusk. Silver glass.",.tape=(uint32_t[]){0,1},.n=2};
    train[1] = (Pair){.a="Glass. Silver.",.tape=(uint32_t[]){2,3},.n=2};
    train[2] = (Pair){.a="Amber stone.",.tape=(uint32_t[]){4},.n=1};
    train[3] = (Pair){.a="Silver glass. Silver glass.",.tape=(uint32_t[]){5,1},.n=2};
    nt = 16;
    for (size_t i = 4; i < nt; i++) train[i] = train[2];
    bytes = sizeof pool+lengths[1]+(nt-4)*lengths[4];
    map_echoes();
    double votes[6] = {0};
    memset(credit,0,sizeof credit);
    for (size_t h = 0; h < BINS; h++) credit[0][h] = 2;
    start_at[3] = 0;
    Utterance *last = &dialogue[0].last;
    memset(last,0,sizeof *last);
    const char *q = "GLASS, silver?";
    charge(q,NULL);
    if (gather(q,0,votes,1,0) != 2 || start_at[0] != 1 || !votes[1] || votes[0])
        die("lost the later sentence");
    if (votes[2] || votes[3] || votes[4]) die("joined across a sentence boundary");
    if (votes[5] || start_at[3] || votes[1] != 1) die("reweighted a first sentence");
    if (!carries("Silver, GLASS!",14,2)) die("lost reversed cues");
    if (carries("Silver silver.",14,2)) die("one cue counted twice");
    if (carries("Silver glassy.",14,2)) die("partial right edge");
    if (carries("Quicksilver glass.",18,2)) die("partial left edge");
    if (carries("Silver glass.",11,2)) die("read beyond the supplied span");
    leave_voice(last,"Silver glass.",train[3].tape,1);
    charge(q,NULL);
    if (gather(q,0,votes,1,0) || votes[1] != 1) die("paid twice for a returned pair");
    leave_voice(last,"Glass.",train[1].tape,1);
    charge(q,NULL);
    if (gather(q,0,votes,1,0) != 2) die("one shared cue erased a new pair");
    memset(last,0,sizeof *last);
    charge(q,NULL);
    if (gather(q,1,votes,1,0)) die("borrowed another player's evidence");
    q = "Silver glass dusk?";
    charge(q,NULL);
    if (gather(q,0,votes,1,0)) die("ignored a third cue");
    q = "Glass silver?";
    double focus[BINS];
    for (size_t h = 0; h < BINS; h++) focus[h] = 0.5;
    charge(q,focus);
    if (gather(q,0,votes,1,0)) die("weak echoes displaced a voice");
    q = "Glass glass?";
    charge(q,NULL);
    if (gather(q,0,votes,1,0)) die("repetition made a pair");
    charge("",NULL);
    if (carries("Silver glass.",13,2)) die("cues survived another call");
    free(background); background = NULL; nbackground = 0;
    exp_pool = NULL; exp_off = NULL; exp_lenv = NULL;
    puts("15 shared sentence checks passed");
}

static size_t revisit(const Pair *p, size_t current);

typedef struct { size_t row, n, opening[4]; } Recall;
static void recall(const Dialogue *ear, double mass, double *pool, Recall *region,
                   size_t trace_row);
static void place_recall(const Recall *region, size_t trace_row);

/* The previous call of each dialogue, kept only for --refer. */
static char prior_call[2][MAX_TURN+2];

/* Does the call point back with a third-person pronoun? Whole words only.
 * The pronoun names nothing itself, so its subject must already have been heard.
 * Possessives stay out: in "How do birds find their way?" the owner is named. */
static int refers(const char *q) {
    static const char *word[] = {"it","they","them"};
    for (const char *s = q; *s; ) {
        while (*s && !(((unsigned char)*s|32) >= 'a' && ((unsigned char)*s|32) <= 'z')) s++;
        const char *b = s;
        while (((unsigned char)*s|32) >= 'a' && ((unsigned char)*s|32) <= 'z') s++;
        size_t n = (size_t)(s - b);
        for (size_t w = 0; w < sizeof word / sizeof *word; w++) {
            size_t j = 0;
            if (n != strlen(word[w])) continue;
            while (j < n && (((unsigned char)b[j])|32) == (unsigned char)word[w][j]) j++;
            if (j == n) return 1;
        }
    }
    return 0;
}

/* One clause only. A call that first names something ("Back to the clock.
 * Does it still tick?", "And the rain, why does it fall?") has already said
 * what the pronoun means, and the previous call may be about something else. */
static int one_clause(const char *q) {
    size_t n = strlen(q);
    while (n && (q[n-1] == ' ' || q[n-1] == '.' || q[n-1] == '?' || q[n-1] == '!')) n--;
    for (size_t i = 0; i < n; i++)
        if (strchr(".!?,;:", q[i])) return 0;
    return 1;
}

static void hear(const char *q, int control, int continuous, size_t trace_row) {
    static double fresh[EOS], focus[BINS];
    Dialogue *ear = &dialogue[control];
    if (!continuous) memset(ear, 0, sizeof *ear);
    for (size_t i = 0; i < nt; i++)
        start_at[i] = first_only ? 0 : next_opening(train+i, &ear->said, lead[control][i]);
    memset(marks, 0, sizeof marks);
    memset(fresh, 0, sizeof fresh);
    double mass_now = 0;
    for (const char *s = q; *s; s++) {
        unsigned h = gram(s);
        if (!marks[h]) mass_now += credit[control][h];
        marks[h] = 1;
        focus[h] = 1;
    }
    /* A pronoun names nothing. Hear the previous call again beside it, so
     * the subject both sides already know can still choose the tapes.
     * Carried neighbourhoods are heard, never spoken: no seed from prompt. */
    static uint8_t carried[BINS];
    memset(carried, 0, sizeof carried);
    const char *before = continuous && refer && prior_call[control][0] && refers(q) && one_clause(q)
                         ? prior_call[control] : NULL;
    if (before) {
        for (const char *s = before; *s; s++) {
            unsigned h = gram(s);
            if (marks[h]) continue;
            mass_now += credit[control][h];
            marks[h] = carried[h] = 1;
            focus[h] = 1;
        }
        if (trace_row) fprintf(stderr, "refer %zu carried=\"%s\"\n", trace_row, before);
    }
    /* Listen for contrast. Shared evidence in two nearly identical calls
     * has little power to tell those calls apart. Compare with lived
     * inputs only. A repeated observation of the same call is no rival. */
    if (!original) {
        size_t n = strlen(q);
        for (size_t i = 0; i < nt; i++) {
            const char *other = train[i].q;
            size_t shared = 0, m = strlen(other);
            if (hard_contrast && !strcmp(q, other)) continue;
            for (const char *s = other; *s; s++) shared += marks[gram(s)];
            double contrast = contrast_of(shared, m, n);
            for (const char *s = other; *s; s++) {
                unsigned h = gram(s);
                if (marks[h] && focus[h] > contrast) focus[h] = contrast;
            }
        }
        if (continuous && !no_history) {
            uint64_t id = hash_text(q, !hard_contrast);
            for (unsigned h = 0; h < BINS; h++) {
                unsigned count = 0;
                for (unsigned j = 0; j < HISTORY && marks[h]; j++)
                    if ((ear->past[h] & (1u<<j)) && ear->identity[j] != id) count++;
                if (count && !carried[h]) focus[h] /= heard_divisor(count, df[h], nt);
                ear->past[h] = (uint8_t)((ear->past[h]<<1) | (marks[h] && !carried[h]));
            }
            memmove(ear->identity+1, ear->identity, (HISTORY-1)*sizeof id);
            ear->identity[0] = id;
        }
    }
    if (!no_echo) charge(q, focus);
    if (!no_link) coincide(control);
    int reconsider = 0;
    for (size_t i = 0; i < nt; i++) {
        double hit = 0;
        for (char *s = train[i].q; *s; s++) {
            unsigned h = gram(s);
            if (marks[h]) hit += original ? rarity[h] : credit[control][h]*focus[h]*focus[h];
        }
        size_t r = control ? shuffled[i] : i;
        double mass = original ? train[i].norm : norm[control][i];
        double pair = no_link ? 0 : span_vote(r, mass);
        if (!hit && !pair) continue;
        double w = hit * hit / mass;
        const Pair *a = train+r;
        double length = sqrt((double)a->n);
        w = w*w / length;
        /* Give the joint evidence the same fourth power as hit.
         * Each vote ends at the boundary the mouth itself observes. */
        if (!no_link) {
            double lift = 1 + confirmed[r]*added[r];
            for (int k = 0; k < 4; k++) w *= lift;
            if (pair) {
                double vote = pair*pair / length;
                if (!start_at[r] && !whole_tape) w += vote;
                else {
                    cast_vote(fresh, a, 0, vote, 0);
                    if (start_at[r]) reconsider = 1;
                }
            }
        }
        if (w) cast_vote(fresh, a, start_at[r], w, whole_tape);
    }
    ear->pickup = no_pickup ? 0 : hear_voice(&ear->last, mass_now, fresh);
    if (ear->pickup && !no_revisit) reconsider = 1;
    /* Bit zero now holds this call. A whole stretch shared with
     * the preceding question cannot count as its new contribution. */
    if (ear->last.path.n && !no_contrast)
        for (size_t j = 0; j < nactive; j++) {
            size_t i = active[touched[j]].first;
            cue[i].repeated = !!(ear->past[gram(q+i)] & 2);
        }
    follow_limit = SIZE_MAX;
    ear->followed = !no_revisit && follow(&ear->last,ear->pickup,mass_now,fresh,trace_row);
    linked_cues = 0;
    if (!ear->followed && !no_gather && mass_now)
        linked_cues = gather(q,control,fresh,mass_now,trace_row);
    Recall region = {0};
    if (!no_recall && !ear->followed && !linked_cues)
        recall(ear,mass_now,fresh,&region,trace_row);
    ear->recalled = region.n != 0;
    if (!no_detour && !no_archive && !ear->followed && !linked_cues && !ear->recalled)
        ear->followed = detour(ear,mass_now,fresh,trace_row);
    double peak = 0;
    for (size_t u = 0; u < nunits; u++) {
        fresh[u] *= idf[u] * idf[u];
        if (fresh[u] > peak) peak = fresh[u];
    }
    double carry = continuous ? carry_over(ear->state, fresh, nunits) : 0;
    for (size_t u = 0; u < nunits; u++)
        field[u] = ear->state[u] = carry * ear->state[u] + (peak ? fresh[u] / peak : 0);
    if (ear->recalled) place_recall(&region,trace_row);
    /* A displaced first sentence spoke into the field. Let every tape
     * reconsider its opening against that same pooled field. */
    if (reconsider)
        for (size_t i = 0; i < nt; i++)
            start_at[i] = revisit(train+i, start_at[i]);
    if (refer) {
        if (continuous) snprintf(prior_call[control], sizeof prior_call[control], "%s", q);
        else prior_call[control][0] = 0;
    }
}

/* A forced exit drops X from X A B and borrows Y from A B Y.
 * If Y is the only alternative, ask whether X _ _ Y has survived
 * anywhere on this island. No words or reply identities enter the test. */
static int witnessed(uint32_t x, uint32_t y) {
    uint64_t edge = ((uint64_t)x << PACK) | y;
    return bsearch(&edge, across, n_quad, sizeof *across, cmp_u64) != NULL;
}

/* Multiple unit IDs can still force the same move. Check whether
 * the shortest alternative is a complete byte prefix of every other
 * alternative. EOS is an independent choice. */
static size_t prefix_exits, prefix_deferred;
static int forced_prefix(size_t n, uint32_t x) {
    uint32_t head = ccbuf[0].tok;
    if (head == EOS) return 0;
    for (size_t i = 1; i < n; i++) {
        uint32_t u = ccbuf[i].tok;
        if (u == EOS) return 0;
        if (exp_lenv[u] < exp_lenv[head]) head = u;
    }
    for (size_t i = 0; i < n; i++) {
        uint32_t u = ccbuf[i].tok;
        if (memcmp(exp_pool+exp_off[u], exp_pool+exp_off[head], exp_lenv[head])) return 0;
    }
    prefix_exits++;
    for (size_t i = 0; i < n; i++)
        if (witnessed(x, ccbuf[i].tok)) return 0;
    prefix_deferred++;
    return 1;
}

/* After closing the only X A B continuation, every alternative
 * might come through just one other entrance Z A B. Inside a run
 * this is a single jump, even when Z A B has several exits. Apply
 * the usual outside-witness test. An independent stop stays open. */
static int single_entry(const uint32_t *ctx, size_t n) {
    if (!nentrance) return 0;
    uint32_t x = ctx[0], a = ctx[1], b = ctx[2];
    uint64_t ab = ((uint64_t)a << PACK) | b;
    size_t lo, hi;
    key_range(entrance,nentrance,ab,PACK,&lo,&hi);
    if (hi-lo != 2) return 0;
    uint32_t other = (uint32_t)(entrance[lo] & PACK_MASK);
    if (other == x) other = (uint32_t)(entrance[lo+1] & PACK_MASK);
    if (other == EOS || fold(last_byte(x)) == ' ' || fold(last_byte(other)) == ' ' ||
        fold(exp_pool[exp_off[a]]) == ' ') return 0;
    for (size_t j = 0; j < n; j++)
        if (ccbuf[j].tok == EOS || witnessed(x,ccbuf[j].tok)) return 0;
    return 1;
}

enum { TAKE_EXIT, PASS_ONCE, PASS_MORE, KEEP_END };

static uint32_t step(const uint32_t *em, size_t n, unsigned *run, int *wait,
                     int following) {
    int level = 4;
    size_t nc = 0;
    while (level && !(nc = support_collect(em, n, level))) level--;
    if (!nc) die("no lived continuation");
    if (nc > 1) *run = 0;
    else if (++*run > 3 && ccbuf[0].tok != EOS) {
        uint32_t close = ccbuf[0].tok;
        while (--level >= exit_order) {
            size_t alt = support_collect(em, n, level);
            if (alt < 2) continue;
            int closed;
            nc = support_close_token(alt, close, &closed);
            if (!closed) die("lost corridor");
            /* Removing the lived continuation can leave a second forced
             * move. With no evidence for that move, let the current path
             * survive. Keep the run open and ask again at the next fork. */
            if (!original && level == 3 && nc == 1) {
                lone_exits++;
                if (defer_all || (!local_only && !witnessed(em[n-3], ccbuf[0].tok))) {
                    deferred++;
                    return close;
                }
            }
            if (level == 3 && nc > 1 && !unit_forks &&
                (forced_prefix(nc,em[n-3]) || (following && single_entry(em+n-3,nc))))
                return close;
            /* Some replays keep the higher-order path through every
             * forced exit. Natural forks stay open in every mode. */
            if (*wait == KEEP_END || (*wait == PASS_MORE && rng_double() < 0.5))
                return close;
            if (*wait) {
                *wait = TAKE_EXIT;
                return close;
            }
            *run = 0;
            break;
        }
        if (level < exit_order) return close;
    }
    double sum = 0;
    static double mass[MAX_CAND];
    for (size_t i = 0; i < nc; i++) {
        unsigned freq = 0;
        for (size_t j = n > 12 ? n-12 : 0; j < n; j++)
            freq += em[j] == ccbuf[i].tok;
        double w = ccbuf[i].cnt / (1 + 0.5*freq);
        double pressure = no_steer ? 1 : 1 + 16 * field[ccbuf[i].tok];
        sum += mass[i] = pow(w, 1.25) * pressure;
    }
    double r = rng_double() * sum;
    for (size_t i = 0; i < nc; i++) if ((r -= mass[i]) <= 0) return ccbuf[i].tok;
    return ccbuf[nc-1].tok;
}

typedef struct {
    uint32_t unit[MAX_STEPS];
    size_t n, cut, skipped;
    int exchanged, unfolded;
    size_t dropped;
    double reward;
    char text[MAX_TURN+1];
} Turn;

static double measure(const uint32_t *em, size_t n, const float *past) {
    double credit = 0;
    uint64_t seen[EOS/64+1] = {0};
    for (size_t i = 0; i < n; i++) {
        uint32_t u = em[i];
        uint64_t bit = UINT64_C(1) << (u%64);
        if (!(seen[u/64] & bit)) credit += past ? past[u] : field[u];
        seen[u/64] |= bit;
    }
    return credit;
}

static double unit_mass(const uint32_t *em, size_t n) {
    return measure(em,n,NULL);
}

static double reward(const uint32_t *em, size_t n) {
    return unit_mass(em,n) / sqrt((double)n);
}

/* A shortcut keeps the last unit. Test how much of the field still
 * reaches the last three positions, relative to the whole play. */
static double landing(const Turn *t) {
    if (!t->reward) return 1;
    size_t n = t->n < 3 ? t->n : 3;
    double end = reward(t->unit + t->n - n, n);
    return 1 + fmin(2, end / t->reward * sqrt((double)t->n / n));
}

/* The field gets to hear as far as a play can go. Only the opening
 * enters the emission history. The rest of the tape stays here. */
static double forecast(const uint32_t *u, size_t n) {
    if (short_view) return reward(u, n < 3 ? n : 3);
    size_t j = 0;
    while (j < n && j < MAX_STEPS)
        if (ends_sentence(u[j++])) break;
    return reward(u, j);
}

/* Keep the current opening on a tie. The first sentence must still
 * win on squared forecast after a fourfold discount for returning.
 * Spoken memory will charge the actual draft in the usual way. */
static size_t revisit(const Pair *p, size_t current) {
    if (!current) return 0;
    double first = forecast(p->tape, p->n);
    double next = forecast(p->tape+current, p->n-current);
    return first > 2*next ? 0 : current;
}

static int lived_three(uint32_t x, uint32_t y, uint32_t z) {
    uint64_t key = ((uint64_t)x << (2*PACK)) | ((uint64_t)y << PACK) | z;
    return bsearch(&key, tbl_tri, n_tri, sizeof *tbl_tri, cmp_u64) != NULL;
}

/* Decode one scalar at an exclusive boundary in validated UTF-8.
 * A learned unit can start halfway through a character. */
static uint32_t preceding(const uint8_t *start, const uint8_t *end) {
    const uint8_t *p = end-1;
    while (p > start && (*p & 192) == 128) p--;
    if ((*p & 192) == 128) return 0;
    if (*p < 128) return *p;
    uint32_t c = *p & (127u >> (end-p));
    while (++p < end) c = (c << 6) | (*p & 63);
    return c;
}

/* Learn marks that reliably precede whitespace on the answer tapes.
 * A unit carrying both the mark and the space can hand off a clause. */
static uint8_t pause_after[EOS];
/* First pause in each expansion. A terminal stop can close an arm.
 * An internal pause can be opened immediately after its whitespace. */
static uint32_t stop_at[EOS], split_at[EOS];
static void learn_pauses(void) {
    typedef struct { uint32_t count, spaced; } Mark;
    Mark *marks = alloc(0x110000, sizeof *marks);
    for (size_t i = 0; i < nt; i++) {
        const uint8_t *a = (const uint8_t *)train[i].a;
        for (const uint8_t *p = a; *p; p++) {
            if ((p[1] & 192) == 128 || spacing(*p)) continue;
            Mark *m = marks + preceding(a,p+1);
            m->count++;
            if (spacing(p[1])) m->spaced++;
        }
    }
    for (uint32_t u = 0; u < nunits; u++) {
        size_t n = exp_lenv[u];
        const uint8_t *s = exp_pool + exp_off[u];
        stop_at[u] = n - ends_sentence(u);
        split_at[u] = pause_after[u] = 0;
        for (size_t k = 1; k < n; k++) {
            if (!spacing(s[k])) continue;
            Mark m = marks[preceding(s,s+k)];
            if (m.spaced < MIN_PAIR || 10*m.spaced < 9*m.count) continue;
            if (k+1 == n) pause_after[u] = 1;
            if (split_at[u]) continue;
            size_t first = k-1;
            while (first && (s[first] & 192) == 128) first--;
            stop_at[u] = first;
            if (k+1 < n) split_at[u] = k+1;
        }
    }
    free(marks);
}

/* In L a R x ... L b R y a cut across R would give a the ending of b.
 * Find the entire repeated run even when the cut slides inside it. */
static int opposition(const uint32_t *a, size_t n, size_t i, size_t j) {
    size_t x = i, y = j;
    while (x && a[x-1] == a[y-1]) { x--; y--; }
    while (j < n && a[i] == a[j]) { i++; j++; }
    return x < i && x >= 2 && a[x-2] == a[y-2] && j < n;
}

/* Open only the merges straddling a boundary. Every emitted piece is
 * a node of the original merge tree. Build off to the side so overflow
 * leaves the play intact. */
typedef struct { uint32_t unit[MAX_STEPS]; size_t n; } Draft;

static int piece(Draft *d, uint32_t u, size_t lo, size_t hi) {
    if (lo >= hi) return 1;
    if (!lo && hi == exp_lenv[u]) {
        if (d->n == MAX_STEPS) return 0;
        d->unit[d->n++] = u;
        return 1;
    }
    uint32_t l = merge_left[u-BASE_UNITS], r = merge_right[u-BASE_UNITS];
    size_t mid = exp_lenv[l];
    if (lo < mid && !piece(d,l,lo,hi < mid ? hi : mid)) return 0;
    return hi <= mid || piece(d,r,lo > mid ? lo-mid : 0,hi-mid);
}

static int append_units(Draft *d, const uint32_t *a, size_t i, size_t end) {
    if (end-i > MAX_STEPS-d->n) return 0;
    memcpy(d->unit+d->n,a+i,(end-i)*sizeof *a);
    d->n += end-i;
    return 1;
}

static size_t next_pause(const uint32_t *a, size_t i, size_t end) {
    while (i < end && stop_at[a[i]] == exp_lenv[a[i]]) i++;
    return i;
}

/* L a R x, L b R y.  ->  L b R y, L a R x.
 * Move each contrast with its own continuation. Both copies of L and
 * the punctuation stay in place, even when merged with the endings. */
static int exchange(Turn *t, int reverse) {
    uint32_t *a = t->unit;
    size_t n = t->n;
    for (size_t k = 4; k+3 < n; k++) {
        size_t i = reverse ? n-k : k;
        uint32_t left = a[i-2];
        if (!spacing(last_byte(left)) || stop_at[left] < exp_lenv[left]) continue;
        for (size_t j = i+3; j+1 < n; j++) {
            if (left != a[j-2] || a[i-1] == a[j-1] || a[i] != a[j] ||
                !opposition(a,n,i,j)) continue;
            size_t x = next_pause(a,i,j-2), y = next_pause(a,j,n);
            if (x == i || x+1 != j-2 || y == j || y == n) continue;
            Draft d = {0};
            if (!append_units(&d,a,0,i-1) ||
                !append_units(&d,a,j-1,y) || !piece(&d,a[y],0,stop_at[a[y]]) ||
                !piece(&d,a[x],stop_at[a[x]],exp_lenv[a[x]]) ||
                !append_units(&d,a,x+1,j-1) ||
                !append_units(&d,a,i-1,x) || !piece(&d,a[x],0,stop_at[a[x]]) ||
                !piece(&d,a[y],stop_at[a[y]],exp_lenv[a[y]]) ||
                !append_units(&d,a,y+1,n)) continue;
            memcpy(a,d.unit,d.n*sizeof *a);
            t->n = d.n;
            t->exchanged = 1;
            return 1;
        }
    }
    return 0;
}

/* Expose pauses hidden inside a merge. Leave the opening and final
 * unit alone. Only commit the expanded view if a cut succeeds. */
static int unfold(const Turn *t, Draft *d) {
    for (size_t i = 0; i < t->n; i++) {
        uint32_t u = t->unit[i];
        size_t k = i >= 3 && i+1 < t->n ? split_at[u] : 0;
        if (!piece(d,u,0,k) || !piece(d,u,k,exp_lenv[u])) return 0;
    }
    return d->n > t->n;
}

/* Identify a complete run by the final charged window's position in
 * the call. A repeated occurrence gets the same ID. No partial edges. */
static size_t complete_run(const Echo *e, size_t *next) {
    if (e->strength <= 0 || (!run_start(e->key) && (!*next || e->first != *next))) {
        *next = 0;
        return 0;
    }
    if ((e->key&255) == ' ') {
        *next = 0;
        return e->first+1;
    }
    *next = e->first+1;
    return 0;
}

/* resound() pays for the strongest echo. When two distinct complete
 * runs answer the question, that maximum can hide the loss of the other.
 * Require consecutive charged windows between two folded spaces, as
 * in gather(). Take only the evidence already present before the cut.
 * Store the first end and last start in the original draft, without
 * its delimiters. Deleting one of two copies is legal. Joining
 * fragments into a new copy cannot replace an intact one. */
typedef struct {
    size_t at[MAX_STEPS+1], count;
    char text[MAX_TURN];
    struct { uint32_t end, start; } run[MAX_TURN/5+1];
} CutEcho;

static void cut_echoes(CutEcho *c, const uint32_t *a, size_t n) {
    /* A charged window has one first position in the call. Use it
     * to identify the final window of each matched run. */
    static uint16_t slot[MAX_TURN];
    _Static_assert(MAX_TURN/5+1 <= UINT16_MAX, "too many complete runs");
    c->count = c->at[0] = 0;
    if (cut_echo || !nactive || n < 5) return;
    for (size_t k = 0; k < n; k++) {
        size_t w = exp_lenv[a[k]];
        if (w > sizeof c->text - c->at[k]) {
            /* Leave an oversized draft intact for render() to reject. */
            c->count = SIZE_MAX;
            return;
        }
        memcpy(c->text+c->at[k],exp_pool+exp_off[a[k]],w);
        c->at[k+1] = c->at[k]+w;
    }
    for (size_t k = 0; k < nactive; k++) slot[active[touched[k]].first] = 0;
    size_t len = c->at[n], begin = 0, next = 0;
    for (size_t p = 0; p+3 <= len; p++) {
        const Echo *e = lookup(active,window(c->text,p,len));
        if (run_start(e->key)) begin = p;
        if (!complete_run(e,&next)) continue;
        /* A run has at least four bytes and a separator. The last
         * separator may be the virtual space at the end. */
        if (!slot[e->first]) {
            slot[e->first] = (uint16_t)++c->count;
            c->run[c->count-1].end = (uint32_t)(p+3);
        }
        c->run[slot[e->first]-1].start = (uint32_t)begin;
    }
}

static int drops_echo(const CutEcho *c, size_t i, size_t j) {
    if (c->count < 2) return 0;
    if (c->count == SIZE_MAX) return 1;
    size_t lo = c->at[i], hi = c->at[j];
    /* Joining two non-spaces also destroys any run boundary directly
     * beside the cut. A surviving delimiter may come from either side. */
    if (fold(c->text[lo-1]) != ' ' && fold(c->text[hi]) != ' ') {
        lo--;
        hi++;
    }
    for (size_t k = 0; k < c->count; k++)
        if (c->run[k].end > lo && c->run[k].start < hi) return 1;
    return 0;
}

/* Prefer the interval that loses the least field support. A surviving
 * side shorter than an eighth of the result costs one extra field unit.
 * Use the same random draw per legal interval as in 009 to break ties. */
static void shortcut(Turn *t) {
    Draft d = {0};
    int expanded = !no_unfold && !no_pauses && unfold(t,&d);
    const uint32_t *a = expanded ? d.unit : t->unit;
    size_t n = expanded ? d.n : t->n, choices = 0;
    static CutEcho guard;
    cut_echoes(&guard,a,n);
    double least = 0, mass[MAX_STEPS+1] = {0};
    for (size_t i = 0; i < n; i++) mass[i+1] = mass[i] + field[a[i]];
    for (size_t i = 3; i+1 < n; i++) {
        for (size_t j = i+1; j < n; j++) {
            if (!allow_cross && opposition(a,n,i,j)) continue;

            int seam = pause_after[a[i-1]] && pause_after[a[j-1]];
            int pivot = seam || (a[i] == a[j] && exp_lenv[a[i]] >= 5);
            if (!pivot && !(lived_three(a[i-2], a[i-1], a[j]) &&
                            lived_three(a[i-1], a[j], j+1 < n ? a[j+1] : EOS)))
                continue;
            size_t shorter = i < n-j ? i : n-j;
            double cost = uniform_cut ? 0 : mass[j]-mass[i] + (8*shorter < i+n-j);
            uint64_t draw = rng_next();
            /* Veto a cut only after its usual draw. A rejected splice
             * must not shift the next replay's random numbers. */
            if (drops_echo(&guard,i,j)) continue;
            if (!choices || cost < least) {
                least = cost;
                choices = 0;
            }
            if (cost > least) continue;
            choices++;
            if (draw % choices == 0) {
                t->cut = i;
                t->skipped = j-i;
            }
        }
    }
    if (choices) {
        t->n = n-t->skipped;
        t->unfolded = expanded;
        if (expanded) memcpy(t->unit,a,t->cut*sizeof *a);
        memmove(t->unit+t->cut,a+t->cut+t->skipped,(t->n-t->cut)*sizeof *a);
    }
}

static int surface(Turn *t, size_t start) {
    size_t len = 0;
    for (size_t i = 0; i < t->n; i++) {
        uint32_t u = t->unit[i];
        if (len + exp_lenv[u] > MAX_TURN) return 0;
        memcpy(t->text+len, exp_pool + exp_off[u], exp_lenv[u]);
        len += exp_lenv[u];
    }
    t->text[len] = 0;
    /* A merge can hold both a sentence separator and the first letters.
     * Keep the acquired unit in play and drop the separator in speech. */
    if (start) {
        size_t pad = 0;
        while (pad < len && spacing((unsigned char)t->text[pad])) pad++;
        if (pad == len) return 0;
        if (pad) memmove(t->text,t->text+pad,len-pad+1);
    }
    return utf8((unsigned char *)t->text);
}

static int render(Turn *t, size_t start) {
    if (!surface(t,start)) return 0;
    t->reward = reward(t->unit, t->n);
    return 1;
}

/* Play from up to three acquired units at a lived sentence opening. */
static int play(Turn *t, const Pair *opening, size_t start, int wait, int reverse,
                int following) {
    unsigned run = 0;
    t->n = t->cut = t->skipped = 0;
    t->exchanged = t->unfolded = 0;
    t->dropped = 0;
    while (t->n < MAX_STEPS) {
        if (t->n < 3 && start+t->n == opening->n) break;
        uint32_t u = t->n < 3 ? opening->tape[start+t->n] :
                     step(t->unit,t->n,&run,&wait,following);
        if (u == EOS) break;
        t->unit[t->n++] = u;
        if (ends_sentence(u)) break;
    }
    if (t->n == MAX_STEPS && !ends_sentence(t->unit[t->n-1])) return 0;
    if (wait == KEEP_END && !no_shortcut &&
        (no_exchange || no_pauses || !exchange(t,reverse))) shortcut(t);
    return render(t,start);
}

/* Byte evidence, separate from the mouth. Index the response side only.
 * Raw bytes verify each hash hit. No match ever crosses a turn. */
typedef struct { uint32_t next; uint16_t row, pos; } Occurrence;
static Occurrence *index8;
static uint32_t head[1<<18];

static unsigned fingerprint(const char *p) {
    uint64_t key;
    memcpy(&key, p, 8);
    return pair_hash(key) & ((1<<18)-1);
}

static void index_replies(void) {
    index8 = alloc(bytes+1, sizeof *index8);
    uint32_t n = 0;
    for (size_t i = 0; i < nt; i++) {
        size_t len = strlen(train[i].a);
        for (size_t j = 0; j+8 <= len; j++) {
            unsigned h = fingerprint(train[i].a+j);
            index8[++n] = (Occurrence){head[h], (uint16_t)i, (uint16_t)j};
            head[h] = n;
        }
    }
}

/* Use the existing eight-byte index to shortlist tapes containing
 * twelve actual bytes at either end of the spore. A hit alone cannot
 * vote. The adjacent sentence and the ordered units must agree. */
static void mark_edges(const Utterance *last) {
    for (int end = 0; end < 2; end++) {
        const char *p = last->text + (end ? last->path.len-12 : 0);
        for (uint32_t j = head[fingerprint(p)]; j; j = index8[j].next) {
            size_t r = index8[j].row;
            if (evidence[r] == BOTH && !strncmp(train[r].a+index8[j].pos,p,12))
                evidence[r] |= EDGE;
        }
    }
}

/* Listen for a phrase the caller has just handed back. Align the
 * charged windows with the winner, in order and at both boundaries.
 * Two starts need four following bytes each. At least one of those
 * starts must have been Leo's contribution when he said it. */
typedef struct { size_t at, width; double strength; } Phrase;

static Phrase returned_phrase(const Utterance *last) {
    Phrase best = {0};
    size_t start = 0, next = 0, length = 0, starts = 0;
    int fresh = 0;
    double weight = 0;
    for (size_t i = 0; i+3 <= last->path.len; i++) {
        uint64_t key = window(last->text,i,last->path.len);
        const Echo *e = lookup(active,key);
        if (!e->key || e->first != next) {
            length = starts = 0;
            weight = 0;
            fresh = 0;
        }
        if (!e->key) continue;
        next = e->first+1;
        if (!length) {
            if ((key>>32) != ' ') continue;
            start = i;
        }
        if (run_start(key)) {
            starts++;
            if (introduced(last,i)) fresh = 1;
        }
        weight += e->strength/ceiling;
        length++;
        if ((key&255) == ' ' && (key>>8 & 255) != ' ' && length >= 8 &&
            starts >= 2 && fresh && weight > best.strength)
            best = (Phrase){start,length+2,weight};
    }
    return best;
}

/* Give the last turn first refusal. Among older voices the strongest
 * ordered return wins, the most recent on an exact tie. */
static size_t earlier_phrase(const Dialogue *ear, Utterance *answer, Phrase *best) {
    size_t age = 0;
    const Spore *chosen = NULL;
    for (size_t i = 1; i <= OLDER; i++) {
        const Spore *s = &ear->older[(ear->next+OLDER-i)%OLDER];
        if (!s->n) continue;
        recover(answer,s);
        Phrase p = returned_phrase(answer);
        if (p.strength > best->strength) {
            *best = p;
            chosen = s;
            age = i+1;
        }
    }
    if (chosen) recover(answer,chosen);
    return age;
}

/* Recover one place from the actual spoken bytes. Neither the opening
 * row nor the origin of a borrowed ending was stored in memory. */
static void recall(const Dialogue *ear, double mass, double *pool, Recall *region,
                   size_t trace_row) {
    if (!mass || !nactive) return;
    const Utterance *last = &ear->last;
    Phrase a = last->path.n ? returned_phrase(last) : (Phrase){0};
    Utterance earlier;
    size_t age = 1;
    if (!a.width && !no_archive) {
        age = earlier_phrase(ear,&earlier,&a);
        if (!age) return;
        /* Judge competing new material against the answer actually
         * being revisited. Leave the live last turn intact. */
        last = &earlier;
        listen_back(last);
    }
    /* A fresh cue with a quarter of the strength still has the floor,
     * as in follow(). The ordinary hearing paths have first refusal. */
    if (!a.width || a.strength <= 4*competition(1)) return;
    const char *text = last->text+a.at;
    size_t r = nt, at = 0;
    for (uint32_t j = head[fingerprint(text)]; j; j = index8[j].next) {
        const char *s = train[index8[j].row].a;
        size_t pos = index8[j].pos;
        if ((pos && fold(s[pos-1]) != ' ') || strncmp(s+pos,text,a.width) ||
            fold(s[pos+a.width]) != ' ') continue;
        if (r != nt) return;
        r = index8[j].row;
        at = pos;
    }
    if (r == nt) return;

    const Pair *p = train+r;
    size_t left = 0, prior = 0, middle = 0, pos = 0;
    while (middle < p->n) {
        size_t end = after_sentence(p,middle);
        for (size_t j = middle; j < end; j++) pos += exp_lenv[p->tape[j]];
        if (at < pos) {
            if (at+a.width > pos) return;
            break;
        }
        left = prior;
        prior = middle;
        middle = end;
    }
    if (middle == p->n) return;

    /* Two sentences either way can vote. If there is no other opening,
     * the phrase may have come from an ending whose start is still new. */
    size_t right = 0;
    for (size_t i = left; i < p->n && right < 2;) {
        size_t end = after_sentence(p,i);
        if (i > middle) right++;
        if (i != middle && end-i >= ORDER && !spent(p,i,&ear->said))
            region->opening[region->n++] = i;
        i = end;
    }
    if (!region->n && after_sentence(p,middle)-middle >= ORDER && !spent(p,middle,&ear->said))
        region->opening[region->n++] = middle;
    if (!region->n) return;
    if (trace_row && age > 1)
        fprintf(stderr,"return %zu age=%zu\n",trace_row,age);
    region->row = r;
    for (size_t i = 0; i < region->n; i++)
        cast_vote(pool,p,region->opening[i],mass*mass,0);
    if (trace_row)
        fprintf(stderr,"recall %zu row=%zu offset=%zu bytes=%zu openings=%zu\n",
                trace_row,p->source,middle,a.width,region->n);
}

/* One opening per tape, as always. Keep the one carrying the greatest
 * total field on distinct units within reach of a single play. */
static void place_recall(const Recall *region, size_t trace_row) {
    const Pair *p = train+region->row;
    double best = -1;
    for (size_t j = 0; j < region->n; j++) {
        size_t i = region->opening[j], n = 0;
        while (i+n < p->n && n < MAX_STEPS)
            if (ends_sentence(p->tape[i+n++])) break;
        double strength = unit_mass(p->tape+i,n);
        if (strength > best) {
            best = strength;
            start_at[region->row] = i;
        }
    }
    if (trace_row)
        fprintf(stderr,"recall-opening %zu row=%zu offset=%zu\n",
                trace_row,p->source,start_at[region->row]);
}

/* Uses the indexed tapes from check_recall. The first unit of the
 * silver sentence contains a leading space that was never spoken. */
static void check_archive(void) {
    Dialogue *ear = &dialogue[1];
    charge("Silver?",NULL);
    leave_voice(&ear->last,"Silver glass holds light.",train[0].tape+4,4);
    archive(ear);
    Utterance old;
    recover(&old,ear->older);
    if (strcmp(old.text,ear->last.text)) die("restored an unspoken separator");
    if (introduced(&old,0) || !introduced(&old,7) || !introduced(&old,13))
        die("lost the speaker across a byte boundary");

    charge("Dusk?",NULL);
    leave_voice(&ear->last,"Dusk.",train[2].tape,1);
    charge("Silver glass?",NULL);
    listen_back(&ear->last);
    Recall region = {0};
    double votes[14] = {0};
    recall(dialogue,1,votes,&region,0);
    if (region.n) die("spore crossed players");
    no_archive = 1;
    recall(ear,1,votes,&region,0);
    if (region.n) die("archive control");
    no_archive = 0;
    recall(ear,1,votes,&region,0);
    if (region.n != 2 || !votes[0] || !votes[8]) die("lost an interrupted phrase");
    if (strcmp(ear->last.text,"Dusk.")) die("overwrote the live voice");
    region = (Recall){0};
    charge("Silver glass twice?",NULL);
    recall(ear,1,votes,&region,0);
    if (region.n) die("older phrase overrode a new subject");

    charge("",NULL);
    leave_voice(&ear->last,"A bell rings twice.",train[0].tape+8,4);
    archive(ear);
    charge("Silver glass holds light? Rings twice?",NULL);
    Phrase best = {0};
    if (earlier_phrase(ear,&old,&best) != 3 || strcmp(old.text,"Silver glass holds light."))
        die("lost a stronger older turn");
    ear->last.path.n = 0;
    for (size_t i = 2; i < OLDER; i++) archive(ear);
    charge("Silver glass?",NULL);
    best = (Phrase){0};
    if (earlier_phrase(ear,&old,&best) != HISTORY) die("expired one turn early");
    archive(ear);
    best = (Phrase){0};
    if (earlier_phrase(ear,&old,&best)) die("kept an expired spore");
    leave_voice(&ear->last,"Silver glass holds light.",train[0].tape+4,4);
    archive(ear);
    if (earlier_phrase(ear,&old,&best)) die("claimed the caller's phrase after a delay");

    memset(ear,0,sizeof *ear);
    charge("",NULL);
    puts("11 spoken history checks passed");
}

/* Same island as check_recall. The listener can ask about the bell
 * after a detour without using any words from the glass sentence. */
static void check_detour(void) {
    Dialogue *ear = dialogue+1;
    double v[14] = {0};
    start_at[0] = 0;
    const uint32_t *glass = train[0].tape+4;
    leave_voice(&ear->last,"Silver glass holds light.",glass,4);
    archive(ear);
    leave_voice(&ear->last,"Dusk.",train[2].tape,1);
    charge("Twice?",NULL);
    if (detour(dialogue,1,v,0)) die("used the other player's path");
    if (!detour(ear,1,v,0) || start_at[0] != 8 || !v[8] || v[4])
        die("lost an older opening");
    if (strcmp(ear->last.text,"Dusk.")) die("detour displaced the live voice");
    no_prefix = 1;
    if (detour(ear,1,v,0)) die("old prefix control");
    no_prefix = 0;
    remember(&ear->said,(Spoken){1,tape_opening(train,8)});
    if (detour(ear,1,v,0)) die("older path opened a spent beginning");
    ear->said = (Voice){0};
    ear->pickup = 1;
    if (detour(ear,1,v,0)) die("overrode a live pickup");
    ear->pickup = 0;
    leave_voice(&ear->last,"A bell rings twice.",train[0].tape+8,4);
    if (detour(ear,1,v,0)) die("overrode a shared live run");
    memset(ear,0,sizeof *ear);
    uint32_t joined[] = {12,4,5,6,7};
    leave_voice(&ear->last,"Dusk. Silver glass holds light.",joined,5);
    archive(ear);
    leave_voice(&ear->last,"Dusk.",train[2].tape,1);
    start_at[0] = 0;
    memset(v,0,sizeof v);
    if (!detour(ear,1,v,0) || start_at[0] != 8 || !v[8]) die("lost an older ending");
    no_tail = 1;
    if (detour(ear,1,v,0)) die("old ending control");
    no_tail = 0;
    /* Keep the last twelve bytes but break the four-unit suffix. */
    ear->older[0].unit[1] = 5;
    ear->older[0].unit[2] = 4;
    if (detour(ear,1,v,0)) die("edge bytes replaced a played path");
    memset(ear,0,sizeof *ear);
    charge("",NULL);
    leave_voice(&ear->last,"Silver glass holds light.",glass,4);
    archive(ear);
    ear->last.path.n = 0;
    charge("Twice?",NULL);
    for (size_t j = 0; j < nactive; j++) active[touched[j]].strength = ceiling/8;
    if (!detour(ear,1,v,0)) die("lost fresh evidence after a pause");
    for (size_t j = 0; j < OLDER-1; j++) archive(ear);
    if (detour(ear,1,v,0)) die("weak evidence let an old path speak");
    charge("Twice?",NULL);
    if (!detour(ear,1,v,0)) die("muted the old path permanently");
    archive(ear);
    if (detour(ear,1,v,0)) die("detour past expiry");
    memset(ear,0,sizeof *ear);
    charge("",NULL);
    start_at[0] = 0;
    puts("14 interrupted follow-up checks passed");
}

static void check_recall(void) {
    const char *unit[] = {"Calm ","seas ","glow ","blue."," Silver ","glass ","holds ",
                          "light."," A ","bell ","rings ","twice.","Dusk.","Class."};
    uint8_t pool[128];
    size_t offsets[14], pos = 0;
    uint32_t lengths[14];
    for (size_t i = 0; i < 14; i++) {
        offsets[i] = pos;
        lengths[i] = (uint32_t)strlen(unit[i]);
        memcpy(pool+pos,unit[i],lengths[i]);
        pos += lengths[i];
    }
    exp_pool = pool; exp_off = offsets; exp_lenv = lengths;
    train[0] = (Pair){.a="Calm seas glow blue. Silver glass holds light. A bell rings twice.",
                      .tape=(uint32_t[]){0,1,2,3,4,5,6,7,8,9,10,11},.n=12};
    train[1] = (Pair){.a="Class.",.tape=(uint32_t[]){13},.n=1};
    uint32_t dusk[] = {12};
    nt = 16; bytes = 2*sizeof pool;
    for (size_t i = 2; i < nt; i++)
        train[i] = (Pair){.a="Dusk.",.tape=dusk,.n=1};
    map_echoes();
    index_replies();
    memset(dialogue,0,sizeof dialogue);
    check_archive();
    check_detour();
    Dialogue *ear = dialogue;
    charge("Silver?",NULL);
    leave_voice(&ear->last,"Silver glass holds light.",train[0].tape+4,4);
    charge("Glass silver?",NULL);
    if (returned_phrase(&ear->last).width) die("reversed a returned phrase");
    charge("Glass?",NULL);
    if (returned_phrase(&ear->last).width) die("one word became a phrase");
    charge("Class?",NULL);
    listen_back(&ear->last);
    if (competition(0) || !competition(1)) die("a shared ending hid a new word");
    charge("Silver glass twice?",NULL);
    listen_back(&ear->last);
    double votes[14] = {0};
    Recall region = {0};
    recall(ear,1,votes,&region,0);
    if (region.n) die("overrode a new subject");
    charge("SILVER glass?",NULL);
    listen_back(&ear->last);
    recall(ear+1,1,votes,&region,0);
    if (region.n) die("returned another player's phrase");
    recall(ear,1,votes,&region,0);
    if (region.n != 2 || !votes[0] || votes[4] || !votes[8]) die("lost a neighboring opening");
    memset(field,0,sizeof field);
    field[9] = 1;
    place_recall(&region,0);
    if (start_at[0] != 8) die("ignored the stronger opening");
    remember(&ear->said,(Spoken){1,tape_opening(train,0)});
    remember(&ear->said,(Spoken){2,tape_opening(train,8)});
    region = (Recall){0};
    recall(ear,1,votes,&region,0);
    if (region.n != 1 || region.opening[0] != 4) die("lost an unspoken opening");
    remember(&ear->said,(Spoken){3,tape_opening(train,4)});
    region = (Recall){0};
    recall(ear,1,votes,&region,0);
    if (region.n) die("reopened spent context");
    free(index8);
    memset(head,0,sizeof head);
    train[1] = train[0];
    index_replies();
    ear->said = (Voice){0};
    recall(ear,1,votes,&region,0);
    if (region.n) die("chose an ambiguous source");
    leave_voice(&ear->last,"Silver glass holds light.",train[0].tape+4,4);
    if (returned_phrase(&ear->last).width) die("claimed a phrase from the caller");
    charge("",NULL);
    free(index8); index8 = NULL;
    memset(head,0,sizeof head);
    free(background); background = NULL; nbackground = 0;
    exp_pool = NULL; exp_off = NULL; exp_lenv = NULL;
    puts("11 returned phrase checks passed");
}

/* Caller guarantees at least eight bytes from this position. */
static size_t stretch(const char *text, size_t n) {
    size_t best = 0;
    for (uint32_t j = head[fingerprint(text)]; j; j = index8[j].next) {
        const char *p = train[index8[j].row].a + index8[j].pos;
        size_t k = 0;
        while (k < n && p[k] == text[k]) k++;
        if (k > best) best = k;
        if (best == n) break;
    }
    return best;
}

/* Try a new opening after a learned pause on a familiar replay.
 * The capitalized eight-byte start must live in the response corpus.
 * Changing case alone cannot buy a fresh path. Keep the tail in its
 * own units and split only the merge that straddles the new start. */
static int restart(Turn *t) {
    size_t len = strlen(t->text), tail = 0;
    for (size_t j = 2; j < t->n; j++) tail += exp_lenv[t->unit[j]];
    for (size_t i = 2; i+2 < t->n; i++) {
        uint32_t u = t->unit[i];
        tail -= exp_lenv[u];
        if (!pause_after[u] && !split_at[u]) continue;
        size_t cut = split_at[u] ? split_at[u] : exp_lenv[u];
        size_t n = tail + exp_lenv[u] - cut;
        if (n < 8 || n > len) continue;
        char *s = t->text + len-n;
        if (*s < 'a' || *s > 'z') continue;
        char prefix[8];
        memcpy(prefix,s,8);
        prefix[0] -= 'a'-'A';
        if (stretch(prefix,8) < 8 || stretch(s,n) == n) continue;

        Draft d = {.n=1};
        d.unit[0] = (uint8_t)prefix[0];
        if (cut == exp_lenv[u]) {
            u = t->unit[i+1];
            if (!piece(&d,u,1,exp_lenv[u]) ||
                !append_units(&d,t->unit,i+2,t->n)) continue;
        } else if (!piece(&d,u,cut+1,exp_lenv[u]) ||
                   !append_units(&d,t->unit,i+1,t->n)) continue;
        if (d.n < 3) continue;
        memmove(t->text,s,n+1);
        t->text[0] = prefix[0];
        t->dropped = len-n;
        t->n = d.n;
        memcpy(t->unit,d.unit,d.n*sizeof *d.unit);
        t->reward = reward(t->unit,t->n);
        return 1;
    }
    return 0;
}

/* Count changes of source separately from the longest single stretch.
 * Two runs incur no jump debt. */
static int runs(const char *text, int *verbatim) {
    size_t n = strlen(text);
    *verbatim = 0;
    if (!n) return 0;
    if (n < 8) {
        for (size_t i = 0; i < nt; i++) if (strstr(train[i].a, text)) {
            *verbatim = 1;
            break;
        }
        return 1;
    }
    int count = 0;
    for (size_t i = 0; i+8 <= n;) {
        size_t best = stretch(text+i,n-i);
        count++;
        i += best < 8 ? 8 : best;
        if (i == n) {
            *verbatim = best == n;
            return count;
        }
    }
    return count+1;
}

static double run_credit(int spans, int verbatim) {
    if (verbatim) return half_credit ? 0.5 : third_credit ? 1.0/3.0 : quarter_credit ? 0.25 : 0.2;
    return spans <= 2 ? 1.0 : 1.0 / sqrt(spans-1);
}

/* A tiny edit used to buy full credit. Interpolate from the copy price
 * until an eighth of the bytes lie outside the longest single stretch.
 * Any stretch longer than seven eighths must start in the first eighth. */
static double taper(const char *text) {
    size_t n = strlen(text), best = 0;
    for (size_t i = 0; i+8 <= n && 8*i < n && i+best < n; i++) {
        size_t length = stretch(text+i,n-i);
        if (length > best) best = length;
    }
    if (8*(n-best) >= n) return 1;
    double price = run_credit(1,1);
    return price + (1-price)*(8.0*(n-best)/n);
}

static void check_runs(void) {
    static const struct { const char *text; int spans, verbatim; } cases[] = {
        {"",0,0}, {"abc",1,1}, {"xyz",1,0}, {"abcdefgh",1,1},
        {"ijklmnop",1,0}, {"abcdefghijklmno",2,0}, {"abcdefghijklmnop",2,0},
        {"abcdefghijklmnopq",3,0}, {"abcdefghabcdefgh",2,0},
        {"abcdefghijklmnopqrstuvwx",3,0}
    };
    train[0].a = "abcdefgh";
    nt = 1;
    bytes = 8;
    index_replies();
    for (size_t i = 0; i < sizeof cases / sizeof *cases; i++) {
        int exact, spans = runs(cases[i].text, &exact);
        if (spans != cases[i].spans || exact != cases[i].verbatim)
            die("run boundary regression");
        if (!exact && spans <= 2 && run_credit(spans, exact) != 1)
            die("unearned tail charge");
    }
    if (taper("abcdefghi") >= 1 || taper("zabcdefgh") != taper("abcdefghi"))
        die("missed long prefix or suffix");
    if (taper("zabcdefghi") != 1 || taper("zzzzzzzzz") != 1)
        die("unearned copy charge");
    if (taper("abcdefgh") != 0.2 || taper("abc") != 1)
        die("copy floor or short span");
    free(index8);
    memset(head, 0, sizeof head);
    puts("13 run boundary checks passed");
}

/* X A B has one continuation. A B has that one plus Y. Check that
 * the outside relation alone can change the exit decision. */
static void check_exits(void) {
    uint32_t em[] = {1, 2, 3};
    uint64_t quad[] = {0x0001000200030004ULL};
    uint64_t tri[] = {0x000200030004ULL, 0x000200030005ULL, 0x000200030006ULL};
    uint64_t edge[] = {0x00010004};
    tbl_quad = quad; n_quad = 1;
    tbl_tri = tri; n_tri = 2;
    across = edge;
    rng_state = 7;
    unsigned run = 3;
    int wait = 0;
    if (step(em, 3, &run, &wait, 0) != 4 || run != 4) die("unwitnessed exit");
    edge[0] = 0x00010005;
    if (step(em, 3, &run, &wait, 0) != 5 || run != 0) die("lost witnessed exit");
    edge[0] = 0x00010004;
    /* Alternatives 5 and 6 initially diverge, then both say ab. */
    uint8_t pool[] = "abxyz";
    size_t offsets[7] = {0,0,0,0,0,0,2};
    uint32_t lengths[7] = {0,0,0,0,0,2,3};
    exp_pool = pool; exp_off = offsets; exp_lenv = lengths;
    n_tri = 3;
    run = 3;
    uint32_t next = step(em, 3, &run, &wait, 0);
    if ((next != 5 && next != 6) || run) die("lost open fork");
    if (lone_exits != 2 || deferred != 1) die("exit accounting");
    offsets[6] = 0;
    run = 3;
    if (step(em, 3, &run, &wait, 0) != 4 || run != 4) die("unwitnessed common prefix");
    edge[0] = 0x00010006;
    run = 3;
    next = step(em, 3, &run, &wait, 0);
    if ((next != 5 && next != 6) || run) die("lost witnessed prefix");
    if (prefix_exits != 2 || prefix_deferred != 1) die("prefix accounting");
    n_tri = 2;
    wait = 1;
    run = 3;
    edge[0] = 0x00010004;
    if (step(em,3,&run,&wait,0) != 4 || !wait) die("spent replay on unsupported exit");
    edge[0] = 0x00010005;
    if (step(em,3,&run,&wait,0) != 4 || wait) die("lost replay opportunity");
    if (step(em,3,&run,&wait,0) != 5 || run) die("second replay deferral");
    edge[0] = 0x00010004;
    ccbuf[0].tok = 6; ccbuf[1].tok = 5;
    if (!forced_prefix(2,1)) die("prefix depends on order");
    ccbuf[1].tok = EOS;
    if (forced_prefix(2,1)) die("lost stop choice");
    exp_pool = NULL; exp_off = NULL; exp_lenv = NULL;
    across = tbl_quad = tbl_tri = NULL;
    puts("10 exit checks passed");
}

static void check_turn(void) {
    uint8_t pool[] = "A faraway lantern made of" " silver" " and" " blue" " glass."
                     " Daylight returns." "Ultraviolet waves." "The sea shines in";
    uint32_t lengths[] = {25,7,4,5,7,18,18,17};
    size_t offsets[8] = {0};
    for (size_t j = 1; j < 8; j++) offsets[j] = offsets[j-1]+lengths[j-1];
    exp_pool = pool; exp_lenv = lengths; exp_off = offsets;
    uint32_t tape[] = {0,1,2,3,4,5}, said[] = {7,1,2,3,4};
    train[0] = (Pair){.a="A faraway lantern made of silver and blue glass. Daylight returns.",
                      .tape=tape,.n=6};
    train[1] = (Pair){.a="Ultraviolet waves.",.tape=(uint32_t[]){6},.n=1};
    nt = 2;
    bytes = sizeof pool;
    map_echoes();
    double votes[8] = {0};
    Utterance *last = &dialogue[0].last;
    leave_voice(last,"The sea shines in silver and blue glass.",said,5);
    if (played_tail(last,tape,5) != 0.8) die("lost ending after a branch");
    if (played_tail(last,said,5)) die("claimed an unbroken path");
    if (played_tail(last,tape+2,3)) die("short unit match");
    if (played_tail(last,tape,4)) die("internal match became an ending");
    charge("Daylight?",NULL);
    if (!follow(last,0,1,votes,0) || start_at[0] != 5 || !votes[5] || votes[0])
        die("lost the sentence after a branch");
    no_tail = 1;
    if (follow(last,0,1,votes,0)) die("tail control");
    no_tail = 0;
    charge("Daylight ultraviolet?",NULL);
    if (follow(last,0,1,votes,0)) die("weak cue took over a turn");
    charge("Silver?",NULL);
    if (follow(last,0,1,votes,0)) die("tail without a fresh cue");
    lengths[1] = lengths[2] = lengths[3] = lengths[4] = 2;
    if (played_tail(last,tape,5)) die("short byte match");
    charge("",NULL);
    memset(dialogue,0,sizeof dialogue);
    listen_back(last);
    free(background); background = NULL; nbackground = 0;

    uint8_t letters[] = "xzabuvtw";
    for (size_t i = 0; i < 8; i++) { offsets[i] = i; lengths[i] = 1; }
    exp_pool = letters;
    uint32_t x[] = {0,2,3,6}, z[] = {1,2,3,4,1,2,3,5}, w[] = {7,2,3};
    train[0] = (Pair){.tape=x,.n=4};
    train[1] = (Pair){.tape=z,.n=8};
    train[2] = (Pair){.tape=w,.n=3};
    n_tri = 10;
    map_entrances();
    uint64_t edge[] = {6};
    across = edge; n_quad = 1;
    ccbuf[0].tok = 4; ccbuf[1].tok = 5;
    if (!single_entry(x,2)) die("repeated entrance counted twice");
    edge[0] = 5;
    if (single_entry(x,2)) die("lost outside witness");
    edge[0] = 6;
    ccbuf[1].tok = EOS;
    if (single_entry(x,2)) die("lost independent stop");
    ccbuf[1].tok = 5;
    letters[1] = ' ';
    if (single_entry(x,2)) die("crossed an open boundary");
    letters[1] = 'z';
    uint64_t quad[] = {0x000200030006ULL};
    uint64_t tri[] = {0x000200030004ULL,0x000200030005ULL,0x000200030006ULL};
    tbl_quad = quad; tbl_tri = tri; n_tri = 3;
    unsigned run = 3;
    int wait = TAKE_EXIT;
    if (step(x,3,&run,&wait,1) != 6 || run != 4) die("left the thread inside a run");
    run = 3;
    uint32_t next = step(x,3,&run,&wait,0);
    if ((next != 4 && next != 5) || run) die("restricted an independent turn");
    tbl_quad = tbl_tri = NULL;
    free(entrance);
    nt = 3; n_tri = 12;
    map_entrances();
    if (single_entry(x,2)) die("lost independent entrance");
    free(entrance); entrance = NULL; nentrance = 0;
    across = NULL; n_quad = n_tri = 0;
    exp_pool = NULL; exp_lenv = NULL; exp_off = NULL;
    puts("16 tail and entrance checks passed");
}

static void check_openings(void) {
    /* One. [space]Two. Three.  The last separator lives inside a unit. */
    uint8_t pool[] = "One. Two. Three.";
    size_t offsets[] = {0,4,5,9};
    uint32_t lengths[] = {4,1,4,7}, units[] = {0,1,2,3};
    Pair p = {.tape=units, .n=4};
    Voice v = {0};
    exp_pool = pool; exp_off = offsets; exp_lenv = lengths;
    if (next_opening(&p,&v,0)) die("skipped first opening");
    if (next_opening(&p,&v,2) != 2) die("ignored preferred opening");
    remember(&v,(Spoken){2,opening_key(units+2,1)});
    if (next_opening(&p,&v,2)) die("reused spent lead");
    v = (Voice){0};
    remember(&v,(Spoken){1,opening_key(units,1)});
    if (next_opening(&p,&v,0) != 2) die("missed separate separator");
    remember(&v,(Spoken){2,opening_key(units+2,1)});
    if (next_opening(&p,&v,0) != 3) die("missed merged separator");
    Turn t;
    if (!play(&t,&p,3,0,0,0) || strcmp(t.text,"Three.") || t.n != 1 || t.unit[0] != 3)
        die("changed sentence opening");
    remember(&v,(Spoken){3,opening_key(units+3,1)});
    if (next_opening(&p,&v,0)) die("exhausted tape lost its beginning");
    field[0] = 1;
    field[2] = 0.5;
    if (revisit(&p,2) != 2) die("tie displaced the current opening");
    field[2] = 0.25;
    if (revisit(&p,2)) die("strong first sentence stayed closed");
    field[0] = field[2] = 0;
    pool[4] = '5';
    v.used = 1;
    if (next_opening(&p,&v,0) != 3) die("split at internal dot");
    /* Newlines can also be merged into the preceding unit. */
    pool[3] = '\n';
    if (next_opening(&p,&v,0) != 1) die("missed unindented line");
    exp_pool = NULL; exp_off = NULL; exp_lenv = NULL;
    puts("11 opening checks passed");
}

static void check_joins(void) {
    uint32_t a[] = {0,1,2,3,4,5,1,6,3,4,7};
    for (size_t i = 3; i <= 5; i++)
        if (!opposition(a,11,i,i+5)) die("crossed parallel endings");
    if (opposition(a,10,3,8)) die("invented second ending");
    a[6] = 8;
    if (opposition(a,11,3,8)) die("blocked an open pivot");

    uint8_t pool[] = "— Д x ";
    size_t offsets[] = {0,4,7,2};
    uint32_t lengths[] = {4,3,2,2};
    exp_pool = pool; exp_off = offsets; exp_lenv = lengths;
    nt = 1; nunits = 4;
    train[0].a = "— — — — ДД ДД ДД ДД x x x ";
    learn_pauses();
    if (!pause_after[0] || pause_after[1] || pause_after[2] || pause_after[3])
        die("pause frequency or UTF-8 boundary");
    Turn t = {.unit={1,2,0,1,0,3}, .n=6};
    uint64_t tri = 0;
    tbl_tri = &tri; n_tri = 0;
    shortcut(&t);
    if (t.n != 4 || t.unit[3] != 3) die("lost pause join");
    pause_after[0] = 0;
    exp_pool = NULL; exp_off = NULL; exp_lenv = NULL; tbl_tri = NULL;
    puts("7 join checks passed");
}

/* A small merge tree with both ends of a clause hidden in larger units. */
static void check_drafts(void) {
    enum { L = BASE_UNITS, COMMA, FIRST, LAST, INSIDE, N };
    uint32_t left[] = {'L', ',', '1', '2', COMMA};
    uint32_t right[] = {' ', ' ', COMMA, '.', 'z'};
    uint8_t pool[BASE_UNITS+32];
    uint32_t lengths[N];
    size_t offsets[N], pos = 0;
    for (size_t i = 0; i < BASE_UNITS; i++) {
        offsets[i] = pos;
        pool[pos++] = (uint8_t)i;
        lengths[i] = 1;
    }
    for (size_t i = BASE_UNITS; i < N; i++) {
        uint32_t l = left[i-BASE_UNITS], r = right[i-BASE_UNITS];
        offsets[i] = pos;
        memcpy(pool+pos,pool+offsets[l],lengths[l]);
        pos += lengths[l];
        memcpy(pool+pos,pool+offsets[r],lengths[r]);
        pos += lengths[r];
        lengths[i] = pos-offsets[i];
    }
    exp_pool = pool; exp_off = offsets; exp_lenv = lengths;
    merge_left = left; merge_right = right;
    nt = 1; nunits = N;
    train[0].a = "a, b, c, d, e";
    learn_pauses();
    if (stop_at[FIRST] != 1 || stop_at[LAST] != 1 || split_at[INSIDE] != 2)
        die("lost internal pause");
    Turn t = {.unit={'A','B',L,'x','R',FIRST,L,'y','R',LAST}, .n=10};
    if (!exchange(&t,0) || !t.exchanged || t.n != 12 ||
        memcmp(t.unit,(uint32_t[]){'A','B',L,'y','R','2',COMMA,L,'x','R','1','.'},
               12*sizeof *t.unit)) die("crossed arms or moved punctuation");
    t.unit[7] = 'C';
    if (exchange(&t,0)) die("exchanged across different frames");
    t = (Turn){.unit={'A','B',L,'x','R',FIRST,L,'y','R',FIRST,L,'z','R',LAST}, .n=14};
    if (!exchange(&t,1) || t.unit[3] != 'x' || t.unit[7] != 'z')
        die("missed last exchange");
    t = (Turn){.unit={INSIDE,'B','C',INSIDE,L,LAST}, .n=6};
    Draft d = {0};
    if (!unfold(&t,&d) || d.n != 7 || d.unit[0] != INSIDE ||
        d.unit[3] != COMMA || d.unit[4] != 'z' || d.unit[6] != LAST)
        die("changed an opening or split the wrong merge");
    d.n = MAX_STEPS-1;
    if (piece(&d,FIRST,1,3) == 0 || d.unit[MAX_STEPS-1] != COMMA ||
        piece(&d,L,0,1)) die("lost draft bound");
    uint64_t tri = 0;
    n_tri = 0; tbl_tri = &tri;
    shortcut(&t);
    if (t.n != 6 || t.unit[3] != INSIDE || t.unfolded) die("committed unused split");
    t = (Turn){.unit={'A','B','C',INSIDE,'x',COMMA,'y','y','y',COMMA,LAST}, .n=11};
    field['y'] = 1;
    shortcut(&t);
    if (!t.unfolded || t.cut != 4 || t.skipped != 3 || t.n != 9 ||
        t.unit[3] != COMMA || t.unit[4] != 'y') die("cut through stronger support");
    field['y'] = 0;
    train[0].a = "Zebras fly. Zebras can. zebras fly.";
    bytes = strlen(train[0].a)+1;
    index_replies();
    t = (Turn){.unit={'A','B',INSIDE,'e','b','r','a','s',' ','f','l','y','.'},
               .n=13, .text="AB, zebras fly."};
    if (restart(&t)) die("case alone bought a restart");
    t.unit[9] = 'c'; t.unit[10] = 'r';
    t.text[11] = 'c'; t.text[12] = 'r';
    if (!restart(&t) || t.unit[0] != 'Z' || t.dropped != 4 ||
        strcmp(t.text,"Zebras cry.")) die("missed restart inside a merge");
    free(index8);
    memset(head, 0, sizeof head);
    exp_pool = NULL; exp_off = NULL; exp_lenv = NULL; tbl_tri = NULL;
    merge_left = merge_right = NULL;
    puts("10 draft checks passed");
}

static void check_cut_echoes(void) {
    static uint8_t pool[MAX_TURN];
    uint32_t lengths[BASE_UNITS];
    size_t offsets[BASE_UNITS];
    for (size_t i = 0; i < BASE_UNITS; i++) {
        pool[i] = (uint8_t)i;
        lengths[i] = 1;
        offsets[i] = i;
    }
    exp_pool = pool; exp_off = offsets; exp_lenv = lengths;
    nt = 2;
    train[0].a = "blue gold blue.";
    train[1].a = "other.";
    bytes = strlen(train[0].a)+strlen(train[1].a)+2;
    map_echoes();
    charge("BLUE GOLD?",NULL);
    Turn t = {.n=15};
    for (size_t i = 0; i < t.n; i++) t.unit[i] = (uint32_t)train[0].a[i];
    CutEcho c;
    cut_echoes(&c,t.unit,t.n);
    if (c.count != 2) die("missed paired runs");
    if (!drops_echo(&c,5,6)) die("lost first byte of second run");
    if (!drops_echo(&c,8,9)) die("lost last byte of second run");
    if (!drops_echo(&c,4,5)) die("fused two charged runs");
    if (drops_echo(&c,9,14)) die("blocked repeated run");
    if (!drops_echo(&c,3,11)) die("credited a seam");
    cut_echoes(&c,t.unit,9);
    if (!drops_echo(&c,5,8)) die("lost final run at end of draft");
    charge("gold",NULL);
    cut_echoes(&c,t.unit,t.n);
    if (drops_echo(&c,5,8)) die("a single run changed the cut");

    charge("blue gold",NULL);
    offsets['.'] = BASE_UNITS;
    lengths['.'] = MAX_TURN-BASE_UNITS;
    memset(pool+BASE_UNITS,' ',lengths['.']);
    cut_echoes(&c,t.unit,t.n);
    if (!drops_echo(&c,5,9)) die("long draft lost protection");
    offsets['.'] = '.'; lengths['.'] = 1;

    /* The only witnessed splice removes 'g'. Both arms draw once. */
    uint64_t tri[] = {
        ((uint64_t)' ' << 32) | ((uint64_t)'o' << 16) | 'l',
        ((uint64_t)'e' << 32) | ((uint64_t)' ' << 16) | 'o'
    };
    tbl_tri = tri; n_tri = 2;
    t.n = 9;
    rng_state = 7;
    uint64_t expected = rng_next();
    rng_state = 7;
    shortcut(&t);
    if (t.n != 9 || t.skipped || rng_state != expected) die("veto shifted draw");
    cut_echo = 1;
    rng_state = 7;
    shortcut(&t);
    if (t.n != 8 || t.cut != 5 || t.skipped != 1 || rng_state != expected)
        die("lost the old cut");
    cut_echo = 0;
    charge("",NULL);
    free(background); background = NULL; nbackground = 0;
    exp_pool = NULL; exp_off = NULL; exp_lenv = NULL;
    tbl_tri = NULL; n_tri = 0;
    puts("11 cut echo checks passed");
}

static void check_replay(void) {
    uint64_t tri[] = {0x000100020004ULL, 0x000200040005ULL};
    uint32_t lengths[] = {1,1,1,1,1,1};
    size_t offsets[] = {0,1,2,3,4,5};
    uint8_t pool[] = "abcde.";
    exp_pool = pool; exp_off = offsets; exp_lenv = lengths;
    tbl_tri = tri;
    Turn t = {.unit={0,1,2,3,4,5}, .n=6};
    field[4] = field[5] = 1;
    t.reward = reward(t.unit,t.n);
    if (fabs(landing(&t)-3) > 1e-9) die("lost ending credit");
    if (forecast(t.unit,t.n) != 2/sqrt(6.0)) die("forecast lost the ending");
    pool[3] = '.';
    if (forecast(t.unit,t.n)) die("forecast crossed a sentence");
    field[4] = field[5] = 0;
    pool[3] = 'd';
    t.reward = reward(t.unit,t.n);
    if (landing(&t) != 1) die("rewarded empty field");
    field[0] = field[64] = 1;
    t.reward = reward(t.unit,t.n);
    if (landing(&t) != 1) die("rewarded unsupported ending");
    if (reward((uint32_t[]){0,64,0,64},4) != 1) die("lost distinct field votes");
    field[0] = field[64] = 0;

    n_tri = 1;
    shortcut(&t);
    if (t.n != 6) die("accepted only a left witness");
    tbl_tri = tri+1;
    shortcut(&t);
    if (t.n != 6) die("accepted only a right witness");
    tbl_tri = tri; n_tri = 2;
    shortcut(&t);
    if (t.n != 5 || t.cut != 3 || t.skipped != 1 ||
        memcmp(t.unit,(uint32_t[]){0,1,2,4,5},5*sizeof *t.unit)) die("lost joint move");
    t.unit[3] = 3; t.unit[4] = 4;
    shortcut(&t);
    if (t.n != 5) die("invented stop witness");
    tri[1] = 0x000200040000ULL | EOS;
    shortcut(&t);
    if (t.n != 4 || t.unit[3] != 4) die("lost stop witness");

    n_tri = 0;
    t.unit[3] = t.unit[5] = 1; t.unit[4] = 3; t.unit[6] = 5; t.n = 7;
    lengths[1] = 4;
    shortcut(&t);
    if (t.n != 7) die("short pivot");
    t.unit[1] = 0; /* An open pivot, without a parallel left frame. */
    lengths[1] = 5;
    shortcut(&t);
    if (t.n != 5 || t.cut != 3 || t.skipped != 2 || t.unit[4] != 5)
        die("pivot changed opening or ending");
    exp_pool = NULL; exp_off = NULL; exp_lenv = NULL; tbl_tri = NULL;
    puts("13 replay checks passed");
}

typedef struct {
    size_t opening;
    double value;
    uint64_t path;
} Trial;

/* A forecast ends at the next choice, including a choice of EOS. */
static size_t finish_run(uint32_t *a, size_t n) {
    while (!ends_sentence(a[n-1])) {
        if (n == MAX_STEPS || support_collect(a,n,ORDER) != 1 || ccbuf[0].tok == EOS)
            return 0;
        a[n++] = ccbuf[0].tok;
    }
    return n;
}

/* A projected ending needs a full context of new units. */
static size_t closed_run(uint32_t *a, size_t k, uint32_t u) {
    if (k == MAX_STEPS || u == EOS) return 0;
    a[k] = u;
    size_t n = finish_run(a,k+1);
    return n >= k+ORDER-1 ? n : 0;
}

typedef struct {
    size_t row, split, n;
    uint32_t unit[MAX_STEPS];
    double score;
} Closing;

/* A natural fork shares three units. Leaving a forced corridor shares
 * two and still needs the outside witness or independent alternatives.
 * In either case ask for eight five-byte windows before the turn. */
static void project_exit(Closing *best, size_t row_id, uint32_t *a, size_t k,
                         size_t nc, uint32_t next) {
    size_t width = exp_lenv[a[k-1]] + exp_lenv[a[k-2]];
    if (nc == 1) {
        if (width < 12) return;
        int closed;
        nc = support_collect(a,k,3);
        nc = support_close_token(nc,next,&closed);
        if (!closed) die("lost projected corridor");
        if (nc == 1 && !witnessed(a[k-3],ccbuf[0].tok)) return;
        if (nc > 1 && forced_prefix(nc,a[k-3])) return;
    } else if (width + exp_lenv[a[k-3]] < 12) return;

    /* closed_run uses the same support buffer. */
    static uint32_t options[EOS+1];
    for (size_t j = 0; j < nc; j++) options[j] = ccbuf[j].tok;
    for (size_t j = 0; j < nc; j++) {
        size_t len = closed_run(a,k,options[j]);
        if (!len) continue;
        double score = reward(a,len);
        if (score <= best->score) continue;
        best->score = score;
        best->row = row_id;
        best->split = k;
        best->n = len;
        memcpy(best->unit,a,len*sizeof *a);
    }
}

static uint32_t strongest_move(size_t nc) {
    uint32_t next = EOS;
    double high = -1;
    for (size_t j = 0; j < nc; j++) {
        uint32_t v = ccbuf[j].tok;
        double strength = ccbuf[j].cnt * (1 + 16*field[v]);
        if (strength > high) {
            high = strength;
            next = v;
        }
    }
    return next;
}

/* The opening supplies three units. After that the strongest full-order
 * continuation leads the forecast, with the field acting on frequency. */
static void project_opening(Closing *best, size_t row_id, const uint32_t *first) {
    uint32_t a[MAX_STEPS];
    for (size_t k = 0; k < ORDER-1; k++) {
        a[k] = first[k];
        if (ends_sentence(a[k])) return;
    }
    for (size_t k = ORDER-1; k < MAX_STEPS; k++) {
        size_t nc = support_collect(a,k,ORDER);
        uint32_t next = strongest_move(nc);
        if (next == EOS) return;
        if (k >= 2*(ORDER-1) && spacing(last_byte(a[k-1])))
            project_exit(best,row_id,a,k,nc,next);
        a[k] = next;
        if (ends_sentence(next)) return;
    }
}

typedef struct { size_t i; double score; } Opening;

static int highest(const void *x, const void *y) {
    const Opening *a = x, *b = y;
    if (a->score != b->score) return a->score > b->score ? -1 : 1;
    return (a->i > b->i) - (a->i < b->i);
}

/* One replay slot. Bound the opening shortlist by the play budget.
 * Only the strongest projection enters the ordinary competition. */
static int closing_replay(Turn *t, size_t *source, Opening *order, size_t trace_row) {
    Closing best = {0};
    qsort(order,nt,sizeof *order,highest);
    for (size_t j = 0; j < nt && j < (size_t)rounds && order[j].score > 0; j++) {
        size_t i = order[j].i;
        if (train[i].n-start_at[i] >= ORDER-1)
            project_opening(&best,i,train[i].tape+start_at[i]);
    }
    if (!best.n) return 0;
    t->n = best.n;
    t->cut = t->skipped = t->dropped = 0;
    t->exchanged = t->unfolded = 0;
    memcpy(t->unit,best.unit,best.n*sizeof *best.unit);
    if (!render(t,start_at[best.row])) return 0;
    *source = best.row;
    if (trace_row)
        fprintf(stderr,"closing %zu row=%zu split=%zu units=%zu score=%.6f\n",
                trace_row,train[best.row].source,best.split,best.n,best.score);
    return 1;
}

/* A byte overlap can survive two different histories of merging. Work
 * back to the last place where both tapes can turn in whole units.
 * Leave the acquired opening intact. */
static size_t align_turn(const Turn *a, size_t removed, const Pair *b, size_t pos,
                         size_t width, size_t *start) {
    size_t j = 0, off = 0, back = 0;
    while (off + exp_lenv[b->tape[j]] < pos) off += exp_lenv[b->tape[j++]];
    for (size_t i = a->n; i > ORDER-1;) {
        back += exp_lenv[a->unit[--i]];
        if (back < removed) continue;
        size_t shared = back - removed;
        if (shared > width) break;
        while (j && pos-off < shared) off -= exp_lenv[b->tape[--j]];
        if (pos-off == shared) { *start = j; return i; }
    }
    return 0;
}

/* Look for a second contact outside the overlap. The first tape
 * has already put aside every unit in the standing play. */
static int second_contact(const Pair *p, const uint8_t *elsewhere, size_t left, size_t right) {
    size_t offset = 0;
    for (size_t i = 0; i < p->n; i++) {
        uint32_t u = p->tape[i];
        size_t end = offset+exp_lenv[u];
        if (elsewhere[u] && (end <= left || offset >= right)) return 1;
        offset = end;
    }
    return 0;
}

/* Reopen a literal play at a shared run in its closing half. Count
 * the run and at most one independent unit in the new ending against
 * what disappears and what the second tape introduces. An equally
 * supported different ending leaves the ordinary replay in charge. */
static int rejoin(Turn *out, const Turn *a, size_t source, size_t trace_row) {
    size_t len = strlen(a->text);
    const Pair *first = train+source;
    if (len < 17 || !ends_sentence(a->unit[a->n-1]) || !strstr(first->a,a->text)) return 0;
    uint8_t elsewhere[EOS] = {0};
    for (size_t i = 0; i < first->n; i++) {
        uint32_t u = first->tape[i];
        elsewhere[u] = exp_lenv[u] >= 8;
    }
    for (size_t i = 0; i < a->n; i++) elsewhere[a->unit[i]] = 0;

    size_t best = 0, other = 0, split = 0, anchor = 0;
    int tied = 0;
    /* Bound repeated probes on long or highly repetitive tapes. */
    size_t budget = nt + MAX_STEPS;
    for (size_t n = len-1; n >= 16 && n >= len/2; n--) {
        if (n < len-1 && !spacing(a->text[n])) continue;
        const char *end = a->text+n;
        for (uint32_t j = head[fingerprint(end-8)]; j; j = index8[j].next) {
            if (!budget) return 0;
            budget--;
            size_t pos = (size_t)index8[j].pos+8;
            const Pair *b = train+index8[j].row;
            if (b == first || !spacing(b->a[pos]) || memcmp(b->a+pos-8,end-8,8)) continue;
            size_t common = 0, edges = 0;
            for (size_t k = 1; k <= pos && k < n; k++) {
                char c = a->text[n-k];
                if (c != b->a[pos-k] || c == '.' || c == '?' || c == '!' || c == '\n') break;
                if (spacing(c) && !spacing(a->text[n-k+1])) { common = k; edges++; }
            }
            if (edges < 2 || common < 8 || n-common < 8) continue;
            size_t start;
            size_t keep = align_turn(a,len-n,b,pos,common,&start);
            if (!keep || b->n-start < ORDER-1 || keep+ORDER-1 > MAX_STEPS) continue;
            Turn t;
            memcpy(t.unit,a->unit,keep*sizeof *a->unit);
            for (size_t i = 0; i < ORDER-1; i++)
                t.unit[keep+i] = b->tape[start+i];
            if (ends_sentence(t.unit[keep]) || ends_sentence(t.unit[keep+1])) continue;
            t.n = finish_run(t.unit,keep+ORDER-1);
            if (!t.n || !render(&t,start_at[source])) continue;

            size_t size = strlen(t.text), echo = 0;
            if (size < n+8 || !strcmp(end,t.text+n)) continue;
            for (size_t i = t.n, tail = 0; i > keep;) {
                uint32_t u = t.unit[--i];
                tail += exp_lenv[u];
                if (tail > size-n) break;
                if (elsewhere[u] && exp_lenv[u] > echo) echo = exp_lenv[u];
            }
            size_t strength = common + echo;
            if (strength < best || strength < (len-n)+(size-n-echo)) continue;
            if (!echo && !second_contact(b,elsewhere,pos-common,pos)) continue;
            if (linked_cues && !carries(t.text,size,linked_cues)) continue;
            if (strength == best) {
                if (strcmp(out->text,t.text)) tied = 1;
                continue;
            }
            tied = 0;
            best = strength;
            other = b->source;
            split = keep;
            anchor = echo;
            out->n = t.n;
            memcpy(out->unit,t.unit,t.n*sizeof *t.unit);
            strcpy(out->text,t.text);
            out->reward = t.reward;
            out->cut = out->skipped = out->dropped = 0;
            out->exchanged = out->unfolded = 0;
        }
    }
    if (!best || tied) return 0;
    if (trace_row)
        fprintf(stderr,"rejoin %zu row=%zu other=%zu keep=%zu overlap=%zu echo=%zu\n",
                trace_row,first->source,other,split,best-anchor,anchor);
    return 1;
}

static void check_rejoin(void) {
    /* The two tapes learned different boundaries around the same run. */
    const char *unit[] = {"The ","winter ","sky ","is ","dark."," A ","sapphire ","shines.",
                          "Water is ","dark ","at dusk.","at dawn.","Sea is ","red."};
    uint8_t pool[128];
    size_t offsets[14], pos = 0;
    uint32_t lengths[14];
    for (size_t i = 0; i < 14; i++) {
        offsets[i] = pos;
        lengths[i] = (uint32_t)strlen(unit[i]);
        memcpy(pool+pos,unit[i],lengths[i]);
        pos += lengths[i];
    }
    exp_pool = pool; exp_off = offsets; exp_lenv = lengths;
    train[0] = (Pair){.a="The winter sky is dark. A sapphire shines.",
                      .tape=(uint32_t[]){0,1,2,3,4,5,6,7},.n=8};
    train[1] = (Pair){.a="Water is dark sapphire at dusk.",
                      .tape=(uint32_t[]){8,9,6,10},.n=4};
    train[2] = (Pair){.a="Sea is dark sapphire at dawn.",
                      .tape=(uint32_t[]){12,9,6,11},.n=4};
    nt = 2; bytes = sizeof pool;
    start_at[0] = 0;
    index_replies();
    Turn a = {.unit={0,1,2,3,4},.n=5}, out;
    if (!render(&a,0) || !rejoin(&out,&a,0,0) || out.n != 7 || out.unit[4] != 9 ||
        strcmp(out.text,"The winter sky is dark sapphire at dusk.")) die("lost second contact");
    size_t split;
    if (align_turn(&a,1,train+1,13,3,&split)) die("cut outside the shared run");
    a.unit[4] = 13;
    if (!render(&a,0) || rejoin(&out,&a,0,0)) die("reopened an original line");
    a.unit[4] = 4;
    uint8_t here[14] = {0};
    here[6] = 1;
    if (second_contact(train+1,here,14,22)) die("counted the overlap twice");
    if (!second_contact(train+1,here,5,13)) die("lost a contact on the right");
    if (!second_contact(train+1,here,23,30)) die("lost a contact on the left");
    train[0].n = 5;
    if (!render(&a,0) || rejoin(&out,&a,0,0)) die("borrowed an unsupported ending");
    train[0].n = 8;
    free(index8);
    memset(head,0,sizeof head);
    nt = 3;
    index_replies();
    if (rejoin(&out,&a,0,0)) die("broke an ending tie by row order");
    free(index8); index8 = NULL;
    memset(head,0,sizeof head);
    exp_pool = NULL; exp_off = NULL; exp_lenv = NULL;
    puts("8 shared ending checks passed");
}

static void check_closing(void) {
    uint32_t lengths[] = {1,1,1,1,1,1,1};
    size_t offsets[] = {0,1,2,3,4,5,6};
    uint8_t pool[] = "abcde.f";
    uint64_t quads[] = {0x0001000200030004ULL,0x0002000300040005ULL,
                        0x0002000300040006ULL};
    uint32_t a[MAX_STEPS] = {0,1,2};
    exp_pool = pool; exp_off = offsets; exp_lenv = lengths;
    tbl_quad = quads; n_quad = 2;
    if (closed_run(a,3,3) != 6 || a[4] != 4 || a[5] != 5) die("lost closed run");
    if (closed_run(a,3,5)) die("closed without a fresh context");
    if (closed_run(a,3,EOS)) die("closed across the fence");
    n_quad = 3;
    if (closed_run(a,3,3)) die("projected through a second fork");
    exp_pool = NULL; exp_off = NULL; exp_lenv = NULL; tbl_quad = NULL; n_quad = 0;
    puts("4 closing checks passed");
}

/* One shared ending can put very different lives together. Ask for
 * three other distinct starts on the way to the two pauses. A common
 * start needs four bytes and must reach a boundary on at least one
 * side. Count it once even if a tape returns to it several times.
 * Each start including the final one may occur in at most one
 * sixteenth of the acquired replies. A negative answer stops the
 * whole search if we cannot check the remaining alternatives. */
static int approaches(const char *a, size_t m, const char *b, size_t n,
                      uint64_t last, size_t *budget) {
    if (*budget < m) return -1;
    *budget -= m;
    uint64_t seen[ORDER-1];
    size_t count = 0;
    for (size_t i = 0; i+4 <= m; i++) {
        uint64_t w = window(a,i,m);
        if (w == last || !run_start(w)) continue;
        size_t j = 0;
        while (j < count && seen[j] != w) j++;
        if (j < count) continue;
        size_t lo, hi;
        key_range(background,nbackground,w,PACK,&lo,&hi);
        if (hi-lo < 2 || (hi-lo)*16 > nt) continue;
        if (*budget < n) return -1;
        *budget -= n;
        for (j = 0; j+4 <= n; j++) {
            if (window(b,j,n) != w) continue;
            size_t len = 4;
            while (i+len < m && j+len < n && fold(a[i+len]) != ' ' &&
                   fold(a[i+len]) == fold(b[j+len])) len++;
            if (i+len < m && j+len < n && fold(a[i+len]) != ' ' && fold(b[j+len]) != ' ')
                continue;
            seen[count++] = w;
            if (count == ORDER-1) return 1;
            break;
        }
    }
    return 0;
}

/* Keep the played approach to its last pause. Look for another way
 * to arrive at its final sound. The other tape supplies three units
 * after a learned pause. The island must be able to close from there
 * with no further choice, reaching that same sound along the way. */
static int confluence(Turn *out, const Draft *played, size_t source, size_t trace_row) {
    size_t keep = played->n;
    if (!keep || !ends_sentence(played->unit[keep-1])) return 0;
    while (keep && !pause_after[played->unit[keep-1]]) keep--;
    if (keep < ORDER-1 || played->n-keep < ORDER-1) return 0;
    Turn t = {.n = played->n};
    memcpy(t.unit,played->unit,t.n*sizeof *t.unit);
    if (!render(&t,start_at[source])) return 0;
    size_t tail = 0, len = strlen(t.text);
    for (size_t i = keep; i < t.n; i++) tail += exp_lenv[t.unit[i]];
    if (tail >= len) return 0;
    size_t m = len-tail, e = len;
    while (e > m && fold(t.text[e-1]) == ' ') e--;
    size_t s = e;
    while (s > m && fold(t.text[s-1]) != ' ') s--;
    size_t width = e-s;
    if (width < 4 || s == m) return 0;
    uint64_t w = window(t.text,s,e);
    size_t lo, hi;
    key_range(background,nbackground,w,PACK,&lo,&hi);
    if (hi-lo < 2 || (hi-lo)*16 > nt) return 0;
    size_t other = 0, off = 0, budget = MAX_BYTES;
    for (size_t h = lo; h < hi; h++) {
        size_t r = background[h]&PACK_MASK;
        if (r == source) continue;
        const Pair *b = train+r;
        size_t pos = 0, left = 0, j = 0, cut = 0;
        for (size_t i = 0; i < b->n; i++) {
            uint32_t u = b->tape[i];
            size_t end = pos + stop_at[u];
            pos += exp_lenv[u];
            if (end == pos) continue;
            if (j && i+1-j >= ORDER-1 && i+1-j <= MAX_STEPS-keep &&
                end > cut+width && fold(b->a[end-width-1]) == ' ' &&
                !memcmp(b->a+end-width,t.text+s,width)) {
                int agree = approaches(t.text,m,b->a+left,cut-left,w,&budget);
                if (agree < 0) return 0;
                if (agree) {
                    Turn v = {0};
                    memcpy(v.unit,t.unit,keep*sizeof *v.unit);
                    memcpy(v.unit+keep,b->tape+j,(ORDER-1)*sizeof *v.unit);
                    v.n = finish_run(v.unit,keep+ORDER-1);
                    size_t span = i+1-j;
                    if (v.n >= keep+span && !memcmp(v.unit+keep,b->tape+j,span*sizeof *v.unit) &&
                        render(&v,start_at[source]) && strcmp(v.text,t.text) &&
                        !strstr(b->a,v.text) && !strstr(train[source].a,v.text) &&
                        (!linked_cues || carries(v.text,strlen(v.text),linked_cues))) {
                        if (other && strcmp(v.text,out->text)) return 0;
                        other = b->source;
                        off = j;
                        *out = v;
                    }
                }
            }
            j = pause_after[u] ? i+1 : 0;
            if (ends_sentence(u)) left = pos;
            cut = pos;
        }
    }
    if (other && trace_row)
        fprintf(stderr,"confluence %zu row=%zu other=%zu keep=%zu offset=%zu\n",trace_row,
                train[source].source,other,keep,off);
    return other != 0;
}

static void check_confluence(void) {
    const char *unit[] = {"Clouds ","gather ","above, ","catching ","the ","light.",
                          "Above ","clouds ","gather, ","holding ","silver ","light, ",
                          "then ","rain.","snow.","Dusk."};
    uint8_t pool[128];
    uint32_t lengths[16];
    size_t offsets[16], pos = 0;
    for (size_t i = 0; i < 16; i++) {
        offsets[i] = pos;
        lengths[i] = (uint32_t)strlen(unit[i]);
        memcpy(pool+pos,unit[i],lengths[i]);
        pos += lengths[i];
        stop_at[i] = lengths[i]-1;
        pause_after[i] = i == 2 || i == 8 || i == 11;
        if (pause_after[i]) stop_at[i]--;
        else if (unit[i][lengths[i]-1] == ' ') stop_at[i]++;
    }
    exp_pool = pool; exp_off = offsets; exp_lenv = lengths;
    uint32_t a[] = {0,1,2,3,4,5}, b[] = {6,7,8,9,10,11,12,13}, dusk[] = {15};
    train[0] = (Pair){.a="Clouds gather above, catching the light.",.tape=a,.n=6,.source=1};
    train[1] = (Pair){.a="Above clouds gather, holding silver light, then rain.",
                      .tape=b,.n=8,.source=2};
    nt = 48; bytes = 512;
    for (size_t i = 2; i < nt; i++)
        train[i] = (Pair){.a="Dusk.",.tape=dusk,.n=1,.source=i+1};
    uint64_t quads[] = {0x0009000a000b000cULL,0x000a000b000c000dULL,0x000a000b000c000eULL};
    tbl_quad = quads; n_quad = 2;
    start_at[0] = linked_cues = 0;
    map_echoes();
    Draft d = {.unit={0,1,2,3,4,5},.n=6};
    Turn t;
    if (!confluence(&t,&d,0,0) ||
        strcmp(t.text,"Clouds gather above, holding silver light, then rain."))
        die("lost an independent ending");
    if (memcmp(a,d.unit,sizeof a) || d.n != 6) die("changed the intact play");
    if (confluence(&t,&d,1,0)) die("borrowed from the same tape");
    n_quad = 3;
    if (confluence(&t,&d,0,0)) die("crossed another fork");
    n_quad = 2;
    pause_after[2] = 0;
    if (confluence(&t,&d,0,0)) die("left without a pause");
    pause_after[2] = 1;
    pause_after[8] = 0;
    if (confluence(&t,&d,0,0)) die("entered without a pause");
    pause_after[8] = 1;
    d.unit[0] = 1;
    if (confluence(&t,&d,0,0)) die("counted a repeated start");
    d.unit[0] = 0;
    size_t budget = MAX_BYTES;
    const char *x = "Clouds gather above";
    if (approaches(x,strlen(x),"Clouds gather abovx",19,0,&budget))
        die("accepted a partial start");
    if (approaches(x,strlen(x),x,strlen(x),window(x,0,strlen(x)),&budget))
        die("used the ending twice");
    budget = 1;
    if (approaches(x,strlen(x),x,strlen(x),0,&budget) != -1)
        die("ignored the first approach in the pause budget");
    budget = ORDER*strlen(x);
    if (approaches(x,strlen(x),x,strlen(x),0,&budget) != 1 || budget)
        die("lost a match at the pause search limit");
    budget = ORDER*strlen(x)-1;
    if (approaches(x,strlen(x),x,strlen(x),0,&budget) != -1)
        die("exceeded the pause search budget");
    linked_cues = 1;
    if (confluence(&t,&d,0,0)) die("dropped a linked cue");
    linked_cues = 0;
    free(background); background = NULL; nbackground = 0;
    tbl_quad = NULL; n_quad = 0;
    exp_pool = NULL; exp_off = NULL; exp_lenv = NULL;
    puts("13 confluence checks passed");
}

/* One more way to use the last replay. The last utterance remembers
 * units, never a row. Resolve its longest unambiguous beginning again.
 * Require a move beyond the three inherited units and at least twelve
 * bytes. A collision even with a dead end cancels the route. */
typedef struct { size_t row, first, width; } Return;

static int find_return(Return *b, const Spore *s) {
    if (s->n < ORDER) return 0;
    size_t best = 0;
    int tied = 0;
    for (size_t r = 0; r < nt; r++) {
        const Pair *p = train+r;
        for (size_t i = 0; i < p->n; i = after_sentence(p,i)) {
            if (p->tape[i] != s->unit[0]) continue;
            size_t k = common_units(s,p->tape+i,p->n-i);
            if (k < ORDER || k < best) continue;
            size_t width = common_width(s,k);
            if (width < 12) continue;
            if (k == best) { tied = 1; continue; }
            best = k;
            tied = 0;
            *b = (Return){r,i,width};
        }
    }
    return best && !tied;
}

/* Two full-order continuations complete the same word. One ends
 * the sentence there. No punctuation is manufactured. */
static uint32_t heard_stop(size_t count) {
    if (count > MAX_STEPS) return EOS;
    uint32_t stop = EOS;
    for (size_t j = 0; j < count; j++) {
        uint32_t v = ccbuf[j].tok;
        if (v == EOS || !ends_sentence(v) || last_byte(v) == '\n' || exp_lenv[v] < 2) continue;
        size_t n = exp_lenv[v]-1;
        for (size_t h = 0; h < count; h++) {
            uint32_t u = ccbuf[h].tok;
            if (u == EOS || u == v || exp_lenv[u] <= n) continue;
            uint8_t edge = exp_pool[exp_off[u]+n];
            if (edge == '\n' || !spacing(edge)) continue;
            if (memcmp(exp_pool+exp_off[v],exp_pool+exp_off[u],n)) continue;
            if (stop != EOS && stop != v) return EOS;
            stop = v;
        }
    }
    return stop;
}

/* Do not strand a short fragment after a pause. Count whole
 * runs across unit boundaries, including a word split by a merge. */
static size_t runs_after(const Draft *d, size_t first) {
    size_t runs = 0;
    int inside = 0;
    for (size_t i = first; i < d->n; i++) {
        uint32_t u = d->unit[i];
        for (size_t j = 0; j < exp_lenv[u]; j++) {
            int word = fold(exp_pool[exp_off[u]+j]) != ' ';
            runs += word && !inside;
            inside = word;
        }
    }
    return runs;
}

/* The projected opening and the last utterance agree at the end.
 * Open only the merges at the two pauses. Count the cut and the
 * skipped units in this expanded view, as in shortcut(). */
static int reprise(Turn *t, const Spore *s) {
    size_t n = t->n;
    if (n < 3*ORDER || s->n < 2*ORDER ||
        memcmp(t->unit+n-ORDER,s->unit+s->n-ORDER,ORDER*sizeof *t->unit)) return 0;
    size_t a = 0, b = 0;
    for (size_t i = ORDER-1; i+ORDER < n; i++) {
        uint32_t u = t->unit[i];
        if (!pause_after[u] && (no_unfold || !split_at[u])) continue;
        if (!a) a = i;
        else if (i >= a+ORDER) b = i;
    }
    if (!b) return 0;
    uint32_t x = t->unit[a], y = t->unit[b];
    size_t left = !no_unfold && split_at[x] ? split_at[x] : exp_lenv[x];
    size_t right = !no_unfold && split_at[y] ? split_at[y] : exp_lenv[y];
    Draft d = {0};
    if (!append_units(&d,t->unit,0,a) || !piece(&d,x,0,left)) return 0;
    size_t cut = d.n;
    if (!piece(&d,x,left,exp_lenv[x]) || !append_units(&d,t->unit,a+1,b) ||
        !piece(&d,y,0,right)) return 0;
    size_t resume = d.n;
    if (!piece(&d,y,right,exp_lenv[y]) || !append_units(&d,t->unit,b+1,n) ||
        cut+d.n-resume >= n || runs_after(&d,resume) < ORDER ||
        (!allow_cross && opposition(d.unit,d.n,cut,resume))) return 0;
    t->cut = cut;
    t->skipped = resume-cut;
    t->unfolded = d.n > n;
    t->n = d.n-t->skipped;
    memcpy(t->unit,d.unit,cut*sizeof *d.unit);
    memcpy(t->unit+cut,d.unit+resume,(d.n-resume)*sizeof *d.unit);
    return 1;
}


/* A spaced pause can carry an unfinished subject into a fresh clause.
 * Stop at the first such pause. The entire lead must belong to both the
 * spoken path and its unique acquired beginning. Only the pause itself
 * can straddle the point where the two merge histories separated. */
static int spoken_lead(Draft *d, const Spore *s, size_t width) {
    size_t total = 0;
    for (size_t i = 0; i < s->n; i++) total += exp_lenv[s->unit[i]];
    if (total < s->len || width > s->len) return 0;
    size_t limit = total-s->len+width, pos = 0;
    for (size_t i = 0; i < s->n; i++) {
        uint32_t u = s->unit[i];
        size_t mark = stop_at[u];
        if ((pause_after[u] || split_at[u]) && mark < exp_lenv[u] &&
            (mark ? spacing(exp_pool[exp_off[u]+mark-1]) :
                    i && spacing(last_byte(s->unit[i-1])))) {
            if (i < ORDER-1 || pos+mark > limit || (split_at[u] && no_unfold)) return 0;
            size_t end = split_at[u] ? split_at[u] : exp_lenv[u];
            return append_units(d,s->unit,0,i) && piece(d,u,0,end) && runs_after(d,0) >= ORDER;
        }
        pos += exp_lenv[u];
        if (pos > limit || ends_sentence(u)) break;
    }
    return 0;
}

/* Open only the merge carrying the separator. The spoken pause
 * already supplies its own space. Keep the acquired case and stop. */
static int attach_clause(Draft *d, const uint32_t *a, size_t n) {
    size_t cut = d->n;
    for (size_t j = 0; j < n; j++) {
        uint32_t u = a[j];
        size_t pad = 0;
        while (pad < exp_lenv[u] && spacing(exp_pool[exp_off[u]+pad])) pad++;
        if (pad == exp_lenv[u]) continue;
        return (!pad || !no_unfold) && piece(d,u,pad,exp_lenv[u]) &&
               append_units(d,a,j+1,n) && runs_after(d,cut) >= ORDER;
    }
    return 0;
}

/* The new part has to answer the call on its own. Never borrow the
 * leading fragment's echo to qualify an unrelated continuation. */
static int clause_echo(const char *s, size_t n) {
    size_t next = 0;
    double mass = 0;
    for (size_t i = 0; i+3 <= n; i++) {
        const Echo *e = lookup(active,window(s,i,n));
        if (run_start(e->key)) mass = 0;
        mass += e->strength / ceiling;
        if (complete_run(e,&next) && mass >= 0.125) return 1;
    }
    return 0;
}

static int bridge(Turn *t, const Dialogue *ear, const Return *b, double *echo,
                  size_t trace_row) {
    const Pair *p = train+b->row;
    size_t off = after_sentence(p,b->first);
    if (p->n-off < ORDER || spent(p,off,&ear->said)) return 0;
    Draft d = {0};
    if (!spoken_lead(&d,&ear->last.path,b->width)) return 0;
    size_t cut = d.n;
    for (size_t i = 0; i < ORDER-1; i++) {
        t->unit[i] = p->tape[off+i];
        if (ends_sentence(t->unit[i])) return 0;
    }
    t->n = ORDER-1;
    while (t->n < MAX_STEPS) {
        uint32_t u = strongest_move(support_collect(t->unit,t->n,ORDER));
        if (u == EOS) return 0;
        t->unit[t->n++] = u;
        if (ends_sentence(u)) break;
    }
    if (!ends_sentence(t->unit[t->n-1]) || !attach_clause(&d,t->unit,t->n)) return 0;
    t->n = d.n;
    memcpy(t->unit,d.unit,d.n*sizeof *d.unit);
    t->cut = t->skipped = t->dropped = 0;
    t->exchanged = t->unfolded = 0;
    if (!render(t,b->first)) return 0;
    size_t len = strlen(t->text), tail = 0;
    for (size_t i = cut; i < d.n; i++) tail += exp_lenv[d.unit[i]];
    if (len < 24 || tail >= len || len-tail > ear->last.path.len ||
        memcmp(t->text,ear->last.text,len-tail) || !strcmp(t->text,ear->last.text) ||
        !clause_echo(t->text+len-tail,tail) || stretch(t->text,len) == len) return 0;
    *echo = resound(t->text);
    if (*echo < 0.125) return 0;
    if (trace_row)
        fprintf(stderr,"bridge %zu row=%zu offset=%zu next=%zu cut=%zu tail=%zu echo=%.6f\n",
                trace_row,p->source,b->first,off,cut,tail,*echo);
    return 1;
}

/* Project one opening at full order. When a caller returns to a
 * subject, its best echo may be in the shared opening of the last
 * answer. A foreign ending on that answer gets no vote here. */
enum Projection { NO_PROJECTION, REPRISE, CADENCE, BRIDGE };

static enum Projection return_replay(Turn *t, const Dialogue *ear, size_t *source,
                                    double *echo, size_t *location, size_t trace_row,
                                    int restarted) {
    const Spore *s = &ear->last.path;
    Return b = {0};
    if (!nactive || !find_return(&b,s)) return NO_PROJECTION;
    /* A winning restart has already shed its lead. Leave it off. */
    if (!no_bridge && !no_cadence && !no_reprise && !no_pauses && !no_shortcut &&
        !restarted && bridge(t,ear,&b,echo,trace_row)) {
        *source = b.row;
        *location = b.first;
        return BRIDGE;
    }
    const Pair *p = train+b.row;
    int same = start_at[b.row] == b.first;
    size_t off = same ? b.first : after_sentence(p,b.first);
    if (off >= p->n || p->n-off < ORDER ||
        (same ? no_reprise || no_pauses || no_shortcut :
                no_cadence || spent(p,off,&ear->said))) return NO_PROJECTION;
    for (size_t k = 0; k < ORDER-1; k++) {
        t->unit[k] = p->tape[off+k];
        if (ends_sentence(t->unit[k])) return NO_PROJECTION;
    }
    size_t stop = 0;
    uint32_t final = EOS;
    t->n = ORDER-1;
    t->cut = t->skipped = t->dropped = 0;
    t->exchanged = t->unfolded = 0;
    while (t->n < MAX_STEPS) {
        size_t nc = support_collect(t->unit,t->n,ORDER);
        if (!same && nc > 1 && t->n >= 2*(ORDER-1)) {
            uint32_t v = heard_stop(nc);
            if (v != EOS) { stop = t->n; final = v; }
        }
        uint32_t next = strongest_move(nc);
        if (next == EOS) break;
        t->unit[t->n++] = next;
        if (ends_sentence(next)) break;
    }
    if (same) {
        if (!ends_sentence(t->unit[t->n-1]) || !reprise(t,s)) return NO_PROJECTION;
    } else {
        if (!stop) return NO_PROJECTION;
        t->unit[stop] = final;
        t->n = stop+1;
    }
    if (!render(t,off) || !strcmp(t->text,ear->last.text)) return NO_PROJECTION;
    size_t len = strlen(t->text);
    if (len < 12 || stretch(t->text,len) == len) return NO_PROJECTION;
    /* A shared four-byte window can sit inside unrelated words.
     * Require a complete contact with the caller on one side. */
    Contact prior = bounded_contact(ear->last.text,s->len,b.width);
    Contact next = contact(t->text,len);
    if (!prior.peak[BOTH] && !next.peak[BOTH] && !next.peak[CALL]) return NO_PROJECTION;
    double old = 0;
    for (size_t i = 0; i+4 <= b.width; i++) {
        uint64_t key = window(ear->last.text,i,s->len);
        old = fmax(old,active[echo_slot(key)].strength/ceiling);
    }
    double fresh = resound(t->text);
    if (fmax(old,fresh) < 0.125) return NO_PROJECTION;
    *echo = fmax(old,fresh);
    *source = b.row;
    *location = off;
    if (trace_row)
        fprintf(stderr,"projection %zu row=%zu offset=%zu via=%s bytes=%zu echo=%.6f\n",
                trace_row,p->source,off,same ? "reprise" : "stop",b.width,*echo);
    return same ? REPRISE : CADENCE;
}

static void check_return(void) {
    const char *unit[] = {"The ","wind ","returns ","today, ","after ","many ","quiet ",
                          "days, ","bringing ","back ","the ","rain.","wind.","wind!",
                          "windows.","wind\n"};
    uint8_t pool[128];
    uint32_t lengths[BASE_UNITS+1], u[12];
    size_t offsets[BASE_UNITS+1], pos = 0;
    for (size_t i = 0; i < 16; i++) {
        offsets[i] = pos;
        lengths[i] = (uint32_t)strlen(unit[i]);
        memcpy(pool+pos,unit[i],lengths[i]);
        pos += lengths[i];
        if (i < 12) u[i] = (uint32_t)i;
        pause_after[i] = i == 3 || i == 7;
        split_at[i] = 0;
    }
    exp_pool = pool; exp_off = offsets; exp_lenv = lengths;
    Spore s = {.n=12,.len=offsets[12]-1};
    memcpy(s.unit,u,sizeof u);
    if (common_width(&s,4) != offsets[4]-1 || common_width(&s,0))
        die("lost a trimmed opening");
    if (common_units(&s,u,4) != 4) die("read beyond the shorter path");
    train[0] = train[1] = (Pair){.tape=u,.n=12};
    nt = 1;
    Return r = {0};
    if (!find_return(&r,&s) || r.row || r.first || r.width != s.len)
        die("lost the unique beginning");
    nt = 2;
    if (find_return(&r,&s)) die("accepted a tied beginning");
    nt = 1;
    s.unit[3] = 14;
    if (find_return(&r,&s)) die("counted inherited units as a move");
    s.unit[3] = 3;
    ccbuf[0].tok = 1; ccbuf[1].tok = 12;
    if (heard_stop(2) != 12) die("missed a shared ending");
    ccbuf[2].tok = 13;
    if (heard_stop(3) != EOS) die("chose between competing endings");
    ccbuf[1].tok = 14;
    if (heard_stop(2) != EOS) die("changed the last word");
    ccbuf[0].tok = EOS; ccbuf[1].tok = 12;
    if (heard_stop(2) != EOS) die("counted silence as a second path");
    if (heard_stop(MAX_STEPS+1) != EOS) die("exceeded the fork budget");
    ccbuf[0].tok = 15; ccbuf[1].tok = 14;
    if (heard_stop(2) != EOS) die("counted one newline twice");
    ccbuf[1].tok = 12;
    if (heard_stop(2) != EOS) die("treated two stops as an open fork");
    Turn t = {.n=12};
    memcpy(t.unit,u,sizeof u);
    s.unit[11] = 12;
    if (reprise(&t,&s)) die("changed the spoken ending");
    s.unit[11] = 11;
    pause_after[7] = 0;
    if (reprise(&t,&s)) die("returned through a single pause");
    pause_after[7] = 1;
    t.unit[9] = s.unit[9] = 8;
    t.unit[10] = s.unit[10] = 8;
    t.unit[11] = s.unit[11] = 8;
    uint32_t saved = lengths[8];
    lengths[8]--;
    if (reprise(&t,&s)) die("counted four word pieces as four words");
    lengths[8] = saved;
    memcpy(t.unit,u,sizeof u);
    memcpy(s.unit,u,sizeof u);
    if (!reprise(&t,&s) || t.cut != 4 || t.skipped != 4 || t.n != 8 || t.unfolded ||
        memcmp(t.unit,u,4*sizeof *u) || memcmp(t.unit+4,u+8,4*sizeof *u))
        die("lost a complete return");
    t.n = 12;
    memcpy(t.unit,u,sizeof u);
    t.unit[3] = BASE_UNITS;
    uint32_t left[] = {3}, right[] = {4};
    merge_left = left; merge_right = right;
    offsets[BASE_UNITS] = offsets[3];
    lengths[BASE_UNITS] = lengths[3]+lengths[4];
    split_at[BASE_UNITS] = lengths[3];
    pause_after[BASE_UNITS] = 0;
    no_unfold = 1;
    if (reprise(&t,&s) || t.n != 12) die("opened a disabled boundary");
    no_unfold = 0;
    if (!reprise(&t,&s) || !t.unfolded || t.cut != 4 || t.skipped != 5 || t.n != 8)
        die("lost an expanded boundary");
    merge_left = merge_right = NULL;
    exp_pool = NULL; exp_off = NULL; exp_lenv = NULL;
    puts("18 projection checks passed");
}


/* Compare two paths already played from the same opening. A change
 * of ending can keep the strongest echo and discard another. Waive
 * the copy price only for a strict superset of complete echoes. */
static int restores_run(const Turn *incumbent, const Turn *intact) {
    if (!nactive || incumbent->n < 3 || intact->n < 3 ||
        memcmp(incumbent->unit,intact->unit,3*sizeof *incumbent->unit)) return 0;
    unsigned char seen[MAX_TURN] = {0};
    int extra = 0;
    for (unsigned flag = 1; flag <= 2; flag++) {
        const char *s = flag == 1 ? incumbent->text : intact->text;
        size_t next = 0, n = strlen(s);
        for (size_t i = 0; i+3 <= n; i++) {
            size_t id = complete_run(lookup(active,window(s,i,n)),&next);
            if (id) seen[id-1] |= flag;
        }
    }
    for (size_t i = 0; i < nactive; i++) {
        unsigned flags = seen[active[touched[i]].first];
        if (flags == 1) return 0;
        if (flags == 2) extra = 1;
    }
    return extra;
}

static int wins_refund(const Turn *incumbent, const Turn *intact, double refund) {
    return intact->reward*refund > incumbent->reward && restores_run(incumbent,intact);
}

static void check_price(void) {
    nt = 2;
    train[0].a = "blue gold blue stone.";
    train[1].a = "other.";
    bytes = strlen(train[0].a)+strlen(train[1].a)+2;
    map_echoes();
    Turn a = {.n=3, .unit={1,2,3}, .text="Blue."};
    Turn b = {.n=4, .unit={1,2,3,4}, .text="Blue gold."};
    charge("BLUE GOLD STONE?",NULL);
    if (!restores_run(&a,&b)) die("missing final echo");
    a.reward = 5;
    b.reward = 1;
    if (wins_refund(&a,&b,5)) die("refund won on a tie");
    a.reward = 4;
    if (!wins_refund(&a,&b,5)) die("stronger ending lost after refund");
    if (restores_run(&b,&a)) die("waived the price for a lost echo");
    strcpy(a.text,"Blue stone.");
    if (restores_run(&a,&b)) die("exchanged one echo for another");
    strcpy(a.text,"Blue gold blue.");
    if (restores_run(&b,&a)) die("counted a repeated echo");
    strcpy(a.text,"Blue golden.");
    if (!restores_run(&a,&b)) die("credited an unfinished run");
    b.unit[2] = 5;
    if (restores_run(&a,&b)) die("changed the opening");
    b.unit[2] = 3;
    a.n = 2;
    if (restores_run(&a,&b)) die("matched two opening units");
    a.n = 3;
    charge("Blue",NULL);
    if (restores_run(&a,&b)) die("carried a run across questions");
    charge("gold",NULL);
    if (!restores_run(&a,&b)) die("failed to recover a lone run");
    charge("",NULL);
    if (restores_run(&a,&b)) die("waived the price without a call");
    free(background); background = NULL; nbackground = 0;
    puts("12 copy price checks passed");
}

static void check_bridge(void) {
    static const char *part[] = {"Clouds ", "remember ", "rain ", "— ", "before.",
                                 "Water ", "becomes ", "rain ", "again.", " ", "just "};
    uint8_t pool[128];
    uint32_t lengths[BASE_UNITS+2], left[] = {3,9}, right[] = {4,5};
    size_t offsets[BASE_UNITS+2], size = 0;
    for (size_t i = 0; i < sizeof part/sizeof *part; i++) {
        lengths[i] = (uint32_t)strlen(part[i]);
        offsets[i] = size;
        memcpy(pool+size,part[i],lengths[i]);
        size += lengths[i];
        stop_at[i] = lengths[i];
        pause_after[i] = split_at[i] = 0;
    }
    exp_pool = pool;
    exp_off = offsets;
    exp_lenv = lengths;
    merge_left = left;
    merge_right = right;
    pause_after[3] = 1;
    stop_at[3] = 0;
    for (size_t i = 0; i < 2; i++) {
        uint32_t id = BASE_UNITS+i;
        offsets[id] = size;
        lengths[id] = lengths[left[i]]+lengths[right[i]];
        memcpy(pool+size,pool+offsets[left[i]],lengths[left[i]]);
        memcpy(pool+size+lengths[left[i]],pool+offsets[right[i]],lengths[right[i]]);
        size += lengths[id];
    }
    split_at[BASE_UNITS] = lengths[3];
    stop_at[BASE_UNITS] = 0;
    Spore s = {.n=5, .len=strlen("Clouds remember rain — before."), .unit={0,1,2,3,4}};
    size_t width = strlen("Clouds remember rain ");
    Draft d = {0};
    if (!spoken_lead(&d,&s,width) || d.n != 4 || d.unit[3] != 3)
        die("lost a spaced pause");
    if (spoken_lead(&(Draft){0},&s,width-1)) die("borrowed an unshared lead");
    s.n = 4;
    s.unit[3] = BASE_UNITS;
    d.n = 0;
    if (!spoken_lead(&d,&s,width) || d.n != 4 || d.unit[3] != 3)
        die("lost a pause inside the last merge");
    no_unfold = 1;
    if (spoken_lead(&(Draft){0},&s,width)) die("split a disabled lead");
    uint32_t tail[] = {BASE_UNITS+1,6,7,8};
    if (attach_clause(&d,tail,4)) die("split a disabled clause");
    no_unfold = 0;
    if (!attach_clause(&d,tail,4) || d.n != 8 || d.unit[4] != 5 || d.unit[7] != 8)
        die("lost the first letter of a clause");
    uint32_t padded[] = {9,9,5,6,7,8};
    if (!attach_clause(&(Draft){0},padded,6)) die("kept a separator");
    if (attach_clause(&(Draft){0},padded,2)) die("empty clause");
    if (attach_clause(&(Draft){0},tail+1,3)) die("short clause");
    if (attach_clause(&(Draft){.n=MAX_STEPS-3},tail,4)) die("overfilled a bridge");
    exp_pool = NULL; exp_off = NULL; exp_lenv = NULL;
    merge_left = merge_right = NULL;
    nt = 2;
    train[0].a = "Water becomes rain again.";
    train[1].a = "Other.";
    bytes = strlen(train[0].a)+strlen(train[1].a)+2;
    map_echoes();
    charge("Rain?",NULL);
    if (!clause_echo("RAIN",4)) die("lost a complete clause echo");
    if (clause_echo("train raincoat",14)) die("credited a partial clause echo");
    for (size_t i = 0; i < nactive; i++) active[touched[i]].strength = ceiling/64;
    if (clause_echo("Rain rain rain rain rain.",25)) die("added weak runs together");
    charge("",NULL);
    if (clause_echo("Rain.",5)) die("retained a stale clause echo");
    free(background); background = NULL; nbackground = 0;
    puts("14 bridge checks passed");
}


static void keep_play(Turn *dst, const Turn *t) {
    dst->reward = t->reward;
    dst->n = t->n;
    dst->cut = t->cut;
    dst->skipped = t->skipped;
    dst->exchanged = t->exchanged;
    dst->dropped = t->dropped;
    dst->unfolded = t->unfolded;
    strcpy(dst->text,t->text);
    memcpy(dst->unit,t->unit,t->n*sizeof *t->unit);
}

/* A pair of visitors can use the same channel. Keep their metadata
 * outside hearing, including across a replay with one read muted. */
enum { NOTE_BYTES = 2048, LABEL_BYTES = 31, PROBE_PLAYS = 64 };
typedef struct {
    uint32_t unit[MAX_STEPS];
    size_t n, source, offset;
    double reward;
    int attempt;
} Path;

typedef struct {
    Path voice;
    float impression[EOS+1];
    uint64_t id;
    size_t turn;
    char channel[LABEL_BYTES+1], author[LABEL_BYTES+1], visit[LABEL_BYTES+1];
    char text[NOTE_BYTES+1];
} Episode;

typedef struct {
    Episode note[2];
    size_t next, turn;
    uint64_t mute;
    const char *call;
} Probe;

typedef struct { size_t start, end; } Fragment;

static int next_fragment(const char *s, Fragment *f) {
    size_t p = f->end;
    while (s[p] && fold(s[p]) == ' ') p++;
    f->start = p;
    while (s[p] && fold(s[p]) != ' ') p++;
    f->end = p;
    return p > f->start;
}

static int same_fragment(const char *s, Fragment a, const char *t, Fragment b) {
    if (a.end-a.start != b.end-b.start) return 0;
    for (size_t i = 0; i < a.end-a.start; i++)
        if (fold(s[a.start+i]) != fold(t[b.start+i])) return 0;
    return 1;
}

static int contains_fragment(const char *s, const char *note, Fragment f) {
    Fragment w = {0};
    while (next_fragment(s,&w))
        if (same_fragment(s,w,note,f)) return 1;
    return 0;
}

/* The contrast is part of encoding, before either read is muted.
 * Only two aligned short statements qualify. The two changed runs
 * have to occupy the head and the end with one shared run between
 * them. Reject punctuation cuts and questions, including quoted ones. */
typedef struct { int slot; Fragment cue, detail; } Link;

static size_t statement(const char *s, Fragment w[4]) {
    size_t n = 0;
    Fragment f = {0};
    while (next_fragment(s,&f)) {
        if (n == 4 || f.start != (n ? w[n-1].end+1 : 0) ||
            (n && s[f.start-1] != ' ')) return 0;
        w[n++] = f;
    }
    if (n < 3) return 0;
    const char *tail = s+w[n-1].end;
    return *tail && strcmp(tail,".") ? 0 : n;
}

static int ready_pair(const Probe *p) {
    for (int j = 0; j < 2; j++)
        if (!p->note[j].id || p->turn-p->note[j].turn <= HISTORY) return 0;
    return 1;
}

/* Agreement between two visitors alone can discard a modifier they
 * both used. Require the shared words in the same positions at the
 * start of two distinct acquired replies, with room for a detail. */
static int known_frame(const char *s, const Fragment *w, size_t n) {
    const char *first = NULL;
    for (size_t i = 0; i < nt; i++) {
        const char *a = train[i].a;
        Fragment f = {0};
        size_t k = 0;
        while (k < n) {
            size_t start = f.end + (k != 0);
            if (!next_fragment(a,&f) || f.start != start ||
                (k && a[start-1] != ' ')) break;
            if (k != n-3 && k != n-1 && !same_fragment(a,f,s,w[k])) break;
            k++;
        }
        if (k != n) continue;
        if (first && strcmp(first,a)) return 1;
        first = a;
    }
    return 0;
}

static int episode_link(const Probe *p, Link *link) {
    if (!ready_pair(p)) return 0;
    const char *a = p->note[0].text, *b = p->note[1].text;
    Fragment w[2][4];
    size_t n = statement(a,w[0]);
    if (!n || statement(b,w[1]) != n) return 0;
    int found = 0;
    for (size_t k = 0; k < n; k++) {
        int different = k == n-3 || k == n-1;
        if (same_fragment(a,w[0][k],b,w[1][k]) == different) return 0;
    }
    for (int j = 0; j < 2; j++) {
        const char *s = p->note[j].text;
        Fragment cue = w[j][n-3], detail = w[j][n-1];
        if (cue.end-cue.start < ORDER || detail.end-detail.start < ORDER ||
            same_fragment(s,cue,s,detail) || contains_fragment(p->note[1-j].text,s,cue) ||
            contains_fragment(p->note[1-j].text,s,detail) ||
            contains_fragment(p->call,s,detail)) return 0;
        if (!contains_fragment(p->call,s,cue)) continue;
        if (found) return 0;
        *link = (Link){j,cue,detail};
        found = 1;
    }
    return found && p->note[link->slot].id != p->mute && known_frame(a,w[0],n);
}

/* The standing voice must already have spoken its subject at the
 * beginning. Allow one preceding word. Keep the entire lead intact. */
static size_t episode_lead(const char *s, const char *note, Fragment cue) {
    Fragment w = {0};
    for (int j = 0; j < 2; j++) {
        size_t at = w.end + (j != 0);
        if (!next_fragment(s,&w) || w.start != at || s[w.end] != ' ') break;
        if (same_fragment(s,w,note,cue)) return w.end+1;
    }
    return 0;
}

/* Find the most widely witnessed next word after that exact lead.
 * Two different answers must support it. No word list or fallback
 * on a tie. Sorting by the next word also bounds work on common leads. */
typedef struct { size_t row, width; const char *start; size_t other; } NextWord;

static int word_order(const void *a, const void *b) {
    const NextWord *x=a, *y=b;
    if (x->width != y->width) return x->width < y->width ? -1 : 1;
    int order = memcmp(x->start,y->start,x->width);
    return order ? order : strcmp(train[x->row].a,train[y->row].a);
}

static int joint_word(const char *s, size_t lead_len, NextWord *out) {
    NextWord *words = alloc(nt,sizeof *words);
    size_t n = 0, high = 1;
    for (size_t i = 0; i < nt; i++) {
        const char *a = train[i].a;
        if (strncmp(a,s,lead_len)) continue;
        Fragment w = {.end=lead_len};
        if (next_fragment(a,&w) && w.start == lead_len && a[w.end] == ' ')
            words[n++] = (NextWord){i,w.end-lead_len,a+lead_len,0};
    }
    qsort(words,n,sizeof *words,word_order);
    int unique = 0;
    for (size_t i = 0; i < n;) {
        size_t j=i+1;
        while (j<n && words[i].width==words[j].width &&
               !memcmp(words[i].start,words[j].start,words[i].width)) j++;
        size_t support = 1, other = i;
        for (size_t k = i+1; k < j; k++) {
            if (!strcmp(train[words[k-1].row].a,train[words[k].row].a)) continue;
            other = k;
            support++;
        }
        if (support > high) {
            high = support;
            *out = words[i];
            out->other = words[other].row;
            unique = 1;
        } else if (support == high) unique = 0;
        i=j;
    }
    free(words);
    return unique;
}

/* Open a boundary merge only where the observed unit crosses the cut. */
static int unit_fragment(Draft *d, const uint32_t *units, size_t n, size_t begin, size_t end, int *split) {
    size_t pos = 0;
    for (size_t j = 0; j < n; j++) {
        uint32_t u = units[j];
        size_t width = exp_lenv[u];
        if (pos+width > begin) {
            if (pos < begin || pos+width > end) *split = 1;
            if (!piece(d,u,begin>pos ? begin-pos : 0,end-pos < width ? end-pos : width))
                return 0;
        }
        pos += width;
        if (pos >= end) return 1;
    }
    return 0;
}

static int tape_fragment(Draft *d, const Pair *p, size_t begin, size_t end, int *split) {
    return unit_fragment(d,p->tape,p->n,begin,end,split);
}

/* A short beginning of sentence two can stand where a longer
 * beginning of sentence one stood. Learn the most frequent such
 * pair of short words. Its second word must have followed one to
 * three words on the same tape. Each tape votes at most once. */
typedef struct { size_t width, through, second, skip; } Subject;
static Subject subject[MAX_ROWS];

static uint32_t short_word(const char *s, Fragment f) {
    if (f.end-f.start >= ORDER) return 0;
    uint32_t key = 0;
    for (size_t i = f.start; i < f.end; i++) key = (key<<8) | fold(s[i]);
    return key;
}

static Subject before_word(const char *s, uint32_t word) {
    Fragment f = {0};
    int long_word = 0;
    for (int k = 0; k < ORDER; k++) {
        size_t pos = f.end+(k != 0);
        if (!next_fragment(s,&f) || f.start != pos || s[f.end] != ' ') break;
        if (short_word(s,f) == word) {
            if (long_word) return (Subject){.width=f.start-1,.through=f.end+1};
            break;
        }
        long_word |= f.end-f.start >= ORDER;
    }
    return (Subject){0};
}

static uint64_t common_pair(uint64_t *votes, size_t n) {
    qsort(votes,n,sizeof *votes,cmp_u64);
    size_t best = 0, runner = 0;
    uint64_t key = 0;
    for (size_t i = 0; i < n;) {
        size_t j = i+1;
        while (j < n && votes[i] == votes[j]) j++;
        if (j-i > best) {
            runner = best;
            best = j-i;
            key = votes[i];
        } else if (j-i > runner) runner = j-i;
        i = j;
    }
    return best >= MIN_PAIR && best >= 2*runner ? key : 0;
}

static void map_subjects(void) {
    uint64_t *votes = alloc(nt+1,sizeof *votes);
    size_t count = 0;
    for (size_t i = 0; i < nt; i++) {
        const Pair *p = train+i;
        size_t off = after_sentence(p,0), pos = 0;
        if (off == p->n) continue;
        for (size_t j = 0; j < off; j++) pos += exp_lenv[p->tape[j]];
        while (spacing(p->a[pos])) pos++;
        const char *s = p->a+pos;
        Fragment a = {0};
        if (!next_fragment(s,&a) || a.start || s[a.end] != ' ') continue;
        uint32_t left = short_word(s,a);
        if (!left) continue;
        Fragment b = a;
        if (!next_fragment(s,&b) || b.start != a.end+1) continue;
        uint32_t right = short_word(s,b);
        if (right && before_word(p->a,right).width)
            votes[count++] = ((uint64_t)left<<32) | right;
    }
    uint64_t pair = common_pair(votes,count);
    free(votes);
    memset(subject,0,nt*sizeof *subject);
    if (!pair) return;
    /* The first word of the pair can now have another predicate.
     * Both parts of the returned path must be present on one tape. */
    for (size_t i = 0; i < nt; i++) {
        const Pair *p = train+i;
        Subject h = before_word(p->a,(uint32_t)pair);
        if (!h.width) continue;
        h.second = after_sentence(p,0);
        if (h.second == p->n || h.second < ORDER) continue;
        size_t pos = 0;
        for (size_t j = 0; j < h.second; j++) pos += exp_lenv[p->tape[j]];
        while (spacing(p->a[pos])) pos++;
        Fragment a = {.end=pos};
        if (!next_fragment(p->a,&a) || a.start != pos || p->a[a.end] != ' ' ||
            short_word(p->a,a) != pair>>32) continue;
        h.skip = a.end-pos;
        subject[i] = h;
    }
}

/* The ring holds a witness only when the completed reply really
 * said this tape's lead through the shared word. A new occurrence
 * of the same opening postpones its return. */
static uint64_t subject_key(const char *s, size_t n) {
    uint64_t h = 1;
    for (size_t j = 0; j < n; j++) h = (h ^ (unsigned char)s[j]) * 1099511628211ULL;
    return h;
}

static size_t subject_age(const Voice *v, size_t row_id, uint64_t key) {
    uint64_t name = subject_key(train[row_id].a,subject[row_id].through);
    for (size_t back = 1; back <= v->used; back++) {
        size_t j = (v->next+SAID-back)%SAID;
        if (v->recent[j].opening == key)
            return name && v->named[j] == name ? back : 0;
    }
    return 0;
}

typedef struct { size_t row, begin, end; } Piece;

/* A question picked up something Leo introduced. Its standing reply
 * ends in the same words, possibly under a different subject. Require
 * whole words, an intact stop and a charged run in that ending. */
static size_t shared_end(const char *a, const char *b, size_t j) {
    size_t len = strlen(a), i = len;
    if (!i || !j || a[i-1] != b[j-1] || !strchr(".!?\n",a[i-1])) return 0;
    while (i && j && lower_byte(a[i-1]) == lower_byte(b[j-1])) {
        i--;
        j--;
    }
    while (i < len && ((i && fold(a[i-1]) != ' ') || (j && fold(b[j-1]) != ' '))) {
        i++;
        j++;
    }
    Fragment f = {.end=i};
    for (int k = 0; k < ORDER; k++) if (!next_fragment(a,&f)) return 0;
    return clause_echo(a+i,len-i) ? len-i : 0;
}

/* The last voice supplies a unique tape. Take its unspent second
 * opening and advance by full-order support. Keep this parent unscored
 * so only the final composition enters play. */
static int next_voice(Turn *parent, const Dialogue *ear, const Turn *base,
                      size_t *row_id, double *echo, size_t report) {
    const Utterance *u = &ear->last;
    if (!ear->pickup || !u->path.n) return 0;
    size_t repeated = shared_end(u->text,base->text,strlen(base->text));
    if (!repeated) return 0;
    Return b = {0};
    if (!find_return(&b,&u->path) || b.first) return 0;
    Subject h = subject[b.row];
    const Pair *p = train+b.row;
    size_t off = h.second;
    if (!h.width || h.through > b.width || p->n-off < ORDER ||
        subject_age(&ear->said,b.row,tape_opening(p,0)) != 1 || spent(p,off,&ear->said)) return 0;
    /* A generated ending can come from another tape. Require the
     * picked-up words in all three endings, through the same stop. */
    size_t end = 0;
    for (size_t i = 0; i < off; i++) end += exp_lenv[p->tape[i]];
    while (end && spacing(p->a[end-1])) end--;
    size_t original_end = shared_end(u->text,p->a,end);
    if (original_end < repeated) repeated = original_end;
    if (!repeated) return 0;
    double pickup = pickup_from(u,u->path.len-repeated);
    if (!pickup) return 0;
    for (size_t i = 0; i < ORDER-1; i++) {
        parent->unit[i] = p->tape[off+i];
        if (ends_sentence(parent->unit[i])) return 0;
    }
    parent->n = ORDER-1;
    parent->dropped = 0;
    while (parent->n < MAX_STEPS) {
        uint32_t v = strongest_move(support_collect(parent->unit,parent->n,ORDER));
        if (v == EOS) return 0;
        parent->unit[parent->n++] = v;
        if (ends_sentence(v)) break;
    }
    if (!ends_sentence(parent->unit[parent->n-1]) || !surface(parent,off) ||
        shared_end(u->text,parent->text,strlen(parent->text))) return 0;
    *row_id = b.row;
    *echo = pickup;
    if (report)
        fprintf(stderr,"next %zu row=%zu offset=%zu repeated=%zu pickup=%.6f\n",
                report,p->source,off,repeated,pickup);
    return 1;
}

/* Defined with the episode placement rules below. */
static size_t return_slot(const Probe *, const char *, size_t, Piece *, size_t *, Link *);

/* Come back on the same tape. A charged word in the earlier lead
 * licenses the distant return. The immediate one already has contact
 * with a specific ending. Both keep the same three-unit lead check. */
static int name_again(Turn *t, const Voice *v, const Turn *base, size_t row_id,
                      size_t off, int attempt, size_t report, const Probe *probe, int *episode) {
    Subject h = subject[row_id];
    const Pair *p = train+row_id;
    if (!h.width || off != h.second || base->dropped || base->n < ORDER ||
        !ends_sentence(base->unit[base->n-1]) ||
        opening_key(base->unit,base->n) != tape_opening(p,off)) return 0;
    size_t back = subject_age(v,row_id,tape_opening(p,0));
    if (attempt) {
        if (back <= HISTORY || !clause_echo(p->a,h.width)) return 0;
    } else if (back != 1) return 0;
    size_t total = 0, n = strlen(base->text);
    for (size_t i = 0; i < base->n; i++) total += exp_lenv[base->unit[i]];
    if (total < n || n <= h.skip || base->text[h.skip] != ' ') return 0;
    Draft d = {0};
    int split = 0;
    if (!tape_fragment(&d,p,0,h.width,&split) || d.n < ORDER-1 ||
        opening_key(d.unit,d.n) != tape_opening(p,0)) return 0;
    Piece value = {0};
    Link link = {0};
    size_t other = 0, at = 0;
    if (probe && h.width+n-h.skip <= MAX_TURN) {
        memcpy(t->text,p->a,h.width);
        memcpy(t->text+h.width,base->text+h.skip,n-h.skip+1);
        size_t bytes = h.width+n-h.skip;
        if (stretch(t->text,bytes) != bytes)
            at = return_slot(probe,t->text,row_id,&value,&other,&link);
    }
    if (at) {
        Draft moved = {0};
        if (tape_fragment(&moved,p,0,at,&split) &&
            tape_fragment(&moved,train+value.row,value.begin,value.end,&split) &&
            tape_fragment(&moved,p,at,h.width,&split)) d = moved;
        else at = 0;
    }
    size_t cut = d.n;
    if (!unit_fragment(&d,base->unit,base->n,total-n+h.skip,total,&split) ||
        runs_after(&d,cut) < ORDER) return 0;
    t->n = d.n;
    memcpy(t->unit,d.unit,d.n*sizeof *d.unit);
    t->cut = t->skipped = t->dropped = 0;
    t->exchanged = 0;
    t->unfolded = split;
    size_t add = at ? value.end-value.begin : 0;
    if (!render(t,0) || strlen(t->text) != h.width+add+n-h.skip ||
        memcmp(t->text,p->a,at) || memcmp(t->text+at+add,p->a+at,h.width-at) ||
        strcmp(t->text+h.width+add,base->text+h.skip)) return 0;
    if ((at || !attempt) && stretch(t->text,strlen(t->text)) == strlen(t->text)) return 0;
    if (at) {
        if (memcmp(t->text+at,train[value.row].a+value.begin,add)) return 0;
        *episode = 1;
        if (report)
            fprintf(stderr,"episode return turn=%zu event=%llu at=%zu value=%zu:%zu..%zu support=%zu\n",
                    report,(unsigned long long)probe->note[link.slot].id,at,train[value.row].source,
                    value.begin,value.end,train[other].source);
    }
    if (report && attempt)
        fprintf(stderr,"return %zu row=%zu gap=%zu play=%d offset=%zu lead=%zu skip=%zu\n",
                report,p->source,back-1,attempt,off,h.width,h.skip);
    return 1;
}

/* A rare new run in the question can take the subject elsewhere.
 * Use the same square-root scale as the earlier bench, here over
 * complete runs in acquired questions. */
static int sole_subject(const char *q, const Episode *e, Fragment cue) {
    Fragment w = {0};
    while (next_fragment(q,&w)) {
        if (w.end-w.start < ORDER || same_fragment(q,w,e->text,cue)) continue;
        size_t count = 0;
        for (size_t i = 0; i < nt && count*count <= nt; i++)
            count += contains_fragment(train[i].q,q,w);
        if (count*count <= nt) return 0;
    }
    return 1;
}

/* Find a path through the next word and a witnessed stop. If the
 * two contacts come from separate tapes they must overlap on the
 * entire detail, including case. Prefer one intact ending. */

static int joint_tail(const Episode *e, Fragment detail, NextWord joint,
                      Piece *middle, Piece *end) {
    int intact = 0;
    for (size_t i = 0; i < nt; i++) {
        const char *a = train[i].a;
        Fragment prev = {0}, f = {0};
        while (next_fragment(a,&f)) {
            Fragment before = prev;
            prev = f;
            if (!same_fragment(a,f,e->text,detail)) continue;
            size_t k = 0;
            while (k < f.end-f.start &&
                   (unsigned char)a[f.start+k] == lower_byte(e->text[detail.start+k])) k++;
            if (k != f.end-f.start) continue;
            int stop = a[f.end] == '.' && (!a[f.end+1] || spacing(a[f.end+1]));
            int shared = before.end-before.start == joint.width &&
                before.end+1 == f.start && a[before.end] == ' ' &&
                !memcmp(a+before.start,joint.start,joint.width);
            if (shared && stop) {
                if (!intact || strcmp(a,train[end->row].a) < 0) {
                    *middle = (Piece){i,before.start,f.start};
                    *end = (Piece){i,f.start,f.end+1};
                }
                intact = 1;
            } else if (!intact) {
                if (shared && (!middle->end || strcmp(a,train[middle->row].a) < 0))
                    *middle = (Piece){i,before.start,f.start};
                if (stop && (!end->end || strcmp(a,train[end->row].a) < 0))
                    *end = (Piece){i,f.start,f.end+1};
            }
        }
    }
    return middle->end && end->end;
}

/* One final replay. The standing play fixes the lead. Netta supplies
 * the joint and an independently lived stop. The heard detail tests
 * the path, never contributes bytes or units. */
static int episode_replay(Turn *t, const Turn *base, const Probe *p,
                          size_t *source, size_t report) {
    Link link = {0};
    if (!episode_link(p,&link)) return 0;
    const Episode *e = p->note+link.slot;
    size_t len = episode_lead(base->text,e->text,link.cue);
    NextWord joint = {0};
    if (!len || !joint_word(base->text,len,&joint) ||
        !sole_subject(p->call,e,link.cue)) return 0;
    Piece mid = {0}, end = {0};
    if (!joint_tail(e,link.detail,joint,&mid,&end)) return 0;
    if (!strcmp(train[joint.row].a,train[mid.row].a)) joint.row = joint.other;
    Draft d = {0};
    int split = 0;
    if (!tape_fragment(&d,train+joint.row,0,len,&split) ||
        !tape_fragment(&d,train+mid.row,mid.begin,mid.end,&split) ||
        !tape_fragment(&d,train+end.row,end.begin,end.end,&split)) return 0;
    t->n = d.n;
    t->cut = t->skipped = t->dropped = 0;
    t->exchanged = 0;
    t->unfolded = split;
    memcpy(t->unit,d.unit,d.n*sizeof *d.unit);
    int exact;
    if (!render(t,0) || strncmp(t->text,base->text,len)) return 0;
    runs(t->text,&exact);
    if (exact) return 0;
    *source = joint.row;
    if (report)
        fprintf(stderr,"episode replay turn=%zu event=%llu gap=%zu cue=%zu..%zu "
                "detail=%zu..%zu lead=%zu:0..%zu joint=%zu:%zu..%zu tail=%zu:%zu..%zu\n",
                report,(unsigned long long)e->id,p->turn-e->turn-1,
                link.cue.start,link.cue.end,link.detail.start,link.detail.end,
                train[joint.row].source,len,train[mid.row].source,mid.begin,mid.end,
                train[end.row].source,end.begin,end.end);
    return 1;
}

/* Look for the same interruption in two different answers:
 * X [link relation value] Y alongside an acquired start X Y.
 * Both X and value must vary. No connector or relation is supplied
 * by the caller. The two notes can only select a learned relation. */
typedef struct {
    size_t row;
    Fragment head, link, relation, value, exit;
} Infix;

static int adjacent(const char *s, Fragment prev, Fragment *next) {
    *next = prev;
    return s[prev.end] == ' ' && next_fragment(s,next) && next->start == prev.end+1;
}

/* A second uncommon word normally vetoes the read. It may name
 * a property of the cue. Require an independent question ending
 * on that word and two distinct replies connecting it to EACH
 * side of the contrast. Repeated replies count once.
 * A connection must exceed background on both sides. */
typedef struct {
    Fragment word;
    size_t question, answer[2], witness[2][2];
} Axis;

static int by_reply(const void *l, const void *r) {
    size_t i = *(const size_t *)l, j = *(const size_t *)r;
    int cmp = strcmp(train[i].a,train[j].a);
    return cmp ? cmp : (i > j) - (i < j);
}

/* A short word can be a second subject too. The requested subject
 * must close the question. Require two distinct acquired replies
 * with the entire intervening run, including all the short words. */
static int approach(const char *call, Fragment axis, Fragment cue) {
    if (cue.start < axis.end) return 0;
    Fragment w = axis;
    if (!adjacent(call,w,&w)) return 0;
    if (w.start == cue.start) return 1;
    Fragment gap = w;
    while (adjacent(call,w,&w) && w.start < cue.start) gap.end = w.end;
    if (w.start != cue.start) return 0;
    const char *first = NULL;
    for (size_t i = 0; i < nt; i++) {
        const char *a = train[i].a;
        Fragment start = {0};
        while (next_fragment(a,&start)) {
            Fragment span = start;
            while (span.end-span.start < gap.end-gap.start) {
                Fragment next = {.end=span.end};
                if (!next_fragment(a,&next) || next.start != span.end+1 || a[span.end]!=' ') break;
                span.end = next.end;
            }
            if (!same_fragment(a,span,call,gap)) continue;
            if (first && strcmp(first,a)) return 1;
            first = a;
            break;
        }
    }
    return 0;
}

static int property_axis(const Probe *p, Link link, Axis *out) {
    const char *call = p->call, *s = p->note[link.slot].text;
    Fragment w = {0}, axis = {0}, detail[2], opening = {0};
    if (!next_fragment(call,&opening)) return 0;
    Fragment cue = {0};
    while (next_fragment(call,&w)) {
        if (cue.end) return 0;
        if (same_fragment(call,w,s,link.cue)) { cue = w; continue; }
        size_t n = 0;
        for (size_t i = 0; i < nt && n*n <= nt; i++)
            n += contains_fragment(train[i].q,call,w) ||
                 (w.end-w.start < ORDER && contains_fragment(train[i].a,call,w));
        if (n*n > nt) continue;
        if (w.end-w.start < ORDER) return 0;
        if (axis.end || !n) return 0;
        axis = w;
    }
    if (!axis.end || !cue.end || !approach(call,axis,cue)) return 0;
    for (int j = 0; j < 2; j++) {
        Fragment words[4];
        size_t n = statement(p->note[j].text,words);
        if (!n) return 0;
        detail[j] = words[n-1];
    }
    /* Check the direction too. The term must occur in a question
     * whose reply supplies the value independently, on both sides.
     * A single reply qualifies only if the three-word question
     * itself elicited both values. */
    size_t first[2] = {nt,nt};
    int named = 0, joint = 0;
    for (size_t i = 0; i < nt; i++) {
        const char *a = train[i].q;
        if (!contains_fragment(a,call,axis) ||
            contains_fragment(a,p->note[0].text,detail[0]) ||
            contains_fragment(a,p->note[1].text,detail[1])) continue;
        Fragment x = {0}, y;
        int head = next_fragment(a,&x) && same_fragment(a,x,call,opening) &&
                   adjacent(a,x,&y) && adjacent(a,y,&x) &&
                   same_fragment(a,x,call,axis) && !next_fragment(a,&x);
        if (head && !named) { named = 1; out->question = train[i].source; }
        int both = 1;
        for (int j = 0; j < 2; j++) {
            if (!contains_fragment(train[i].a,p->note[j].text,detail[j])) {
                both = 0;
                continue;
            }
            if (first[j] == nt || (first[1-j] != nt &&
                !strcmp(train[first[j]].a,train[first[1-j]].a))) first[j] = i;
        }
        if (head && both) {
            joint = 1;
            out->question = train[i].source;
            first[0] = first[1] = i;
            break;
        }
    }
    if (!named || first[0] == nt || first[1] == nt ||
        (!joint && !strcmp(train[first[0]].a,train[first[1]].a))) return 0;
    for (int j = 0; j < 2; j++) out->answer[j] = train[first[j]].source;

    size_t *order = alloc(nt,sizeof *order);
    for (size_t i = 0; i < nt; i++) order[i] = i;
    qsort(order,nt,sizeof *order,by_reply);
    size_t total = 0, count = 0, freq[2] = {0}, both[2] = {0};
    for (size_t k = 0; k < nt; k++) {
        size_t i = order[k];
        const char *a = train[i].a;
        if (k && !strcmp(a,train[order[k-1]].a)) continue;
        total++;
        int hit = contains_fragment(a,call,axis);
        count += hit;
        for (int j = 0; j < 2; j++) {
            if (!contains_fragment(a,p->note[j].text,detail[j])) continue;
            freq[j]++;
            if (hit) {
                if (both[j] < 2) out->witness[j][both[j]] = train[i].source;
                both[j]++;
            }
        }
    }
    free(order);
    for (int j = 0; j < 2; j++)
        if (both[j] < 2 || both[j]*total <= count*freq[j]) return 0;
    out->word = axis;
    return 1;
}

/* Only acquired sentence starts may vouch for an interruption.
 * Group by complete folded head, so repeated rows never add support. */
typedef struct {
    const char *s;
    Fragment head, next;
} StartPair;

static int by_head(const void *left, const void *right) {
    const StartPair *a = left, *b = right;
    size_t na = a->head.end-a->head.start, nb = b->head.end-b->head.start;
    if (na != nb) return na < nb ? -1 : 1;
    for (size_t i = 0; i < na; i++) {
        int d = (int)fold(a->s[a->head.start+i]) - (int)fold(b->s[b->head.start+i]);
        if (d) return d;
    }
    return 0;
}

static size_t gather_starts(StartPair **result) {
    size_t cap = 0, n = 0;
    for (size_t i = 0; i < nt; i++)
        for (size_t j = 0; j < train[i].n; j = after_sentence(train+i,j)) cap++;
    StartPair *v = alloc(cap,sizeof *v);
    for (size_t i = 0; i < nt; i++) {
        const Pair *p = train+i;
        size_t pos = 0;
        for (size_t j = 0; j < p->n;) {
            const char *a = p->a+pos;
            while (spacing(*a)) a++;
            Fragment x = {0}, y;
            if (next_fragment(a,&x) && !x.start && adjacent(a,x,&y)) {
                if (x.end < ORDER) {
                    x = y;
                    if (!adjacent(a,x,&y)) y.end = 0;
                }
                if (x.end-x.start >= ORDER && y.end) v[n++] = (StartPair){a,x,y};
            }
            size_t k = after_sentence(p,j);
            while (j < k) pos += exp_lenv[p->tape[j++]];
        }
    }
    qsort(v,n,sizeof *v,by_head);
    *result = v;
    return n;
}

static int has_start(const StartPair *v, size_t n, const char *s, Fragment head_word,
                     const char *a, Fragment y, int bare) {
    StartPair key = {.s=s,.head=head_word};
    const StartPair *p = bsearch(&key,v,n,sizeof *v,by_head);
    if (!p) return 0;
    while (p > v && !by_head(p-1,&key)) p--;
    for (; p < v+n && !by_head(p,&key); p++)
        if ((!bare || !p->head.start) && same_fragment(p->s,p->next,a,y)) return 1;
    return 0;
}

static int same_infix(const Infix *a, const Infix *b) {
    const char *s = train[a->row].a, *r = train[b->row].a;
    return same_fragment(s,a->link,r,b->link) && same_fragment(s,a->exit,r,b->exit);
}

/* A second way to say the same interruption. In addition to
 * X [L R V] Y and X Y, require X L Y in a separate acquired answer
 * for EACH of the two different X. The exit Y can then occupy the
 * relation slot. Keep a whole tape interval for the new L Y join. */
typedef struct { Piece item[3]; } Joins;

static void alternate_joins(const Infix *seen, size_t n, Joins *joins,
                            const char *note, Fragment relation) {
    for (size_t i = 0; i < nt; i++) {
        const char *a = train[i].a;
        Fragment x = {0}, l, y, z;
        while (next_fragment(a,&x)) {
            if (x.end-x.start < ORDER || !adjacent(a,x,&l) || l.end-l.start < ORDER ||
                !adjacent(a,l,&y) || !same_fragment(a,y,note,relation) ||
                !adjacent(a,y,&z)) continue;
            for (size_t j = 0; j < n; j++) {
                const Infix *f = seen+j;
                const char *b = train[f->row].a;
                if (!same_fragment(a,x,b,f->head) || !same_fragment(a,l,b,f->link) ||
                    !strcmp(a,b) || memcmp(a+l.start,b+f->link.start,l.end-l.start) ||
                    memcmp(a+y.start,b+f->exit.start,y.end-y.start)) continue;
                /* Two other texts may be unavailable (the opposite
                 * frame and its join). Keep three distinct choices. */
                Piece cand = {i,l.start,z.start};
                for (size_t k = 0; k < 3; k++) {
                    Piece *p = &joins[j].item[k];
                    if (!p->end) { *p = cand; break; }
                    int cmp = strcmp(train[cand.row].a,train[p->row].a);
                    if (!cmp) break;
                    if (cmp < 0) { Piece tmp = *p; *p = cand; cand = tmp; }
                }
            }
        }
    }
}

static int independent_joins(const Joins *a, const Joins *b, const char *s,
                             const char *r, Piece pick[2]) {
    for (size_t i = 0; i < 3 && a->item[i].end; i++) {
        const char *u = train[a->item[i].row].a;
        if (!strcmp(u,r)) continue;
        for (size_t j = 0; j < 3 && b->item[j].end; j++) {
            const char *w = train[b->item[j].row].a;
            if (strcmp(w,s) && strcmp(w,u)) {
                pick[0] = a->item[i];
                pick[1] = b->item[j];
                return 1;
            }
        }
    }
    return 0;
}

/* An ambiguous or overfull search must stop both readings. Only an
 * absent direct pair can ask the island for the alternate join. */
static int match_infix(const StartPair *v, size_t nv_start, const char *note,
                       Fragment relation, Infix out[2], Piece alt[2], int via_exit) {
    Infix seen[MAX_STEPS];
    /* Stop on very common relations. Bound both search and memory. */
    size_t n = 0;
    int found = 0;
    for (size_t i = 0; i < nt; i++) {
        const char *a = train[i].a;
        Infix w = {.row=i};
        while (next_fragment(a,&w.head)) {
            if (w.head.end-w.head.start < ORDER || !adjacent(a,w.head,&w.link) ||
                !adjacent(a,w.link,&w.relation) ||
                (!via_exit && !same_fragment(a,w.relation,note,relation)) ||
                (via_exit && w.link.end-w.link.start < ORDER) ||
                !adjacent(a,w.relation,&w.value) || !adjacent(a,w.value,&w.exit) ||
                (via_exit && (!same_fragment(a,w.exit,note,relation) ||
                              same_fragment(a,w.exit,a,w.relation))) ||
                a[w.exit.end] != ' ' || lower_byte(a[w.link.start]) != (unsigned char)a[w.link.start] ||
                lower_byte(a[w.exit.start]) != (unsigned char)a[w.exit.start] ||
                !has_start(v,nv_start,a,w.head,a,w.exit,1)) continue;
            size_t k = 0;
            while (k < n && (seen[k].head.start != w.head.start ||
                            strcmp(a,train[seen[k].row].a))) k++;
            if (k < n) continue;
            if (n == MAX_STEPS) return -1;
            seen[n++] = w;
        }
    }
    Joins joins[MAX_STEPS] = {0};
    if (via_exit && n > 1) alternate_joins(seen,n,joins,note,relation);
    for (size_t i = 0; i < n; i++) {
        const Infix *a = seen+i;
        if (via_exit && !joins[i].item[0].end) continue;
        const char *s = train[a->row].a;
        for (size_t j = 0; j < i; j++) {
            const Infix *b = seen+j;
            const char *r = train[b->row].a;
            if (a->row == b->row || !same_infix(a,b) || same_fragment(s,a->head,r,b->head) ||
                same_fragment(s,a->value,r,b->value) || !strcmp(s,r)) continue;
            int order = strcmp(s,r);
            const Infix *one = order < 0 ? a : b, *two = order < 0 ? b : a;
            Piece pick[2] = {0};
            if (via_exit) {
                if (!same_fragment(s,a->relation,r,b->relation) ||
                    !independent_joins(&joins[one-seen],&joins[two-seen],
                                       train[one->row].a,train[two->row].a,pick)) continue;
                if (found && !same_fragment(train[out->row].a,out->relation,s,a->relation))
                    return -1;
            }
            if (found && !same_infix(out,a)) return -1;
            int cmp = found ? strcmp(train[one->row].a,train[out->row].a) : -1;
            if (cmp < 0 || (!cmp && strcmp(train[two->row].a,train[out[1].row].a) < 0)) {
                out[0] = *one;
                out[1] = *two;
                alt[0] = pick[0];
                alt[1] = pick[1];
            }
            found = 1;
        }
    }
    return found;
}

static int learn_infix(const StartPair *v, size_t n, const char *note,
                       Fragment relation, Infix out[2], Piece alt[2]) {
    int direct = match_infix(v,n,note,relation,out,alt,0);
    if (direct || read_028) return direct > 0;
    return match_infix(v,n,note,relation,out,alt,1) > 0;
}

/* Keep two distinct long words of Leo's own, beyond either note
 * and the question. Neither detail may already occupy the path. */
static int episode_room(const char *s, const Probe *p, Link link) {
    Fragment first = {0}, w = {0}, other[4];
    const char *note = p->note[1-link.slot].text;
    size_t n = statement(note,other);
    if (!n || contains_fragment(s,note,other[n-1]) ||
        contains_fragment(s,p->note[link.slot].text,link.detail)) return 0;
    while (next_fragment(s,&w)) {
        if (w.end-w.start < ORDER || contains_fragment(p->call,s,w) ||
            contains_fragment(p->note[0].text,s,w) || contains_fragment(p->note[1].text,s,w)) continue;
        if (!first.end) first = w;
        else if (!same_fragment(s,w,s,first)) return 1;
    }
    return 0;
}

/* The same substitutions must also have independent evidence on
 * the right. Reuse the head comparison on the following words.
 * Only words directly following one of these three runs enter. */
static size_t followers(StartPair **result, const Infix *w, const char *s, Fragment after) {
    const char *r = train[w->row].a;
    size_t n = 0;
    StartPair *v = NULL;
    for (int pass = 0; pass < 2; pass++) {
        if (pass) v = alloc(n,sizeof *v);
        n = 0;
        for (size_t i = 0; i < nt; i++) {
            const char *a = train[i].a;
            Fragment x = {0}, y;
            while (next_fragment(a,&x)) {
                if ((same_fragment(a,x,r,w->exit) || same_fragment(a,x,r,w->relation) ||
                     same_fragment(a,x,s,after)) && adjacent(a,x,&y) && y.end-y.start >= ORDER) {
                    if (pass) v[n] = (StartPair){a,y,x};
                    n++;
                }
            }
        }
    }
    qsort(v,n,sizeof *v,by_head);
    *result = v;
    return n;
}

/* Test the two substitutions independently. The shared relation and
 * the actual continuation must each alternate with the learned exit
 * after two different heads. Otherwise inserting a property can turn
 * the object of an action into a modifier, or split a compound. */
static int parallel_heads(const StartPair *v, size_t n, const Infix *w,
                          const char *s, Fragment after) {
    const char *a = train[w->row].a;
    int relations = 0, returns = 0;
    for (size_t i = 0; i < n;) {
        int exit_seen = 0, rel = 0, resume = 0;
        size_t j = i;
        do {
            const StartPair *p = v+j;
            exit_seen |= same_fragment(p->s,p->next,a,w->exit);
            rel |= same_fragment(p->s,p->next,a,w->relation);
            resume |= same_fragment(p->s,p->next,s,after);
        } while (++j < n && !by_head(v+i,v+j));
        if (exit_seen) {
            relations += rel;
            returns += resume;
            if (relations >= 2 && returns >= 2) return 1;
        }
        i = j;
    }
    return 0;
}

/* Find the heard detail on a tape, complete with its trailing space.
 * Both placements require contact with the learned exit. For a
 * direct placement also require first-word + detail + head, with
 * that head independently able to take the same exit. */
static int placement(const char *s, size_t at, const char *note, Fragment detail,
                     const Infix *pair, Piece *part, const StartPair *v, size_t n) {
    int direct = 0, contact = 0;
    const char *r = train[pair->row].a;
    Fragment first = {0};
    next_fragment(s,&first);
    for (size_t i = 0; i < nt; i++) {
        const char *a = train[i].a;
        Fragment prev = {0}, w = {0};
        while (next_fragment(a,&w)) {
            Fragment left = prev;
            prev = w;
            if (!same_fragment(a,w,note,detail)) continue;
            size_t k = 0;
            while (k < w.end-w.start &&
                   (unsigned char)a[w.start+k] == lower_byte(note[detail.start+k])) k++;
            if (k != w.end-w.start) continue;
            int linked = left.end+1 == w.start && a[left.end] == ' ';
            if (linked && same_fragment(a,left,r,pair->exit)) contact = 1;
            Fragment right;
            if (!adjacent(a,w,&right)) continue;
            int fits = at && linked && same_fragment(a,left,s,first) &&
                       has_start(v,n,a,right,r,pair->exit,0);
            if (fits > direct || (fits == direct && (!part->end ||
                strcmp(a,train[part->row].a) < 0))) {
                *part = (Piece){i,w.start,w.end+1};
                direct = fits;
            }
        }
    }
    if (!contact || !part->end) return 0;
    return direct ? 1 : 2;
}

/* Transfer contact only for a licensed property. Require the
 * other value at the learned exit and the two values in the same
 * interior slot on different tapes. The visitor provides no bytes. */
static int shared_slot(const Probe *p, Link link, const Infix *pair,
                       const StartPair *v, size_t n, size_t rows[2]) {
    const char *note = p->note[link.slot].text, *other = p->note[1-link.slot].text;
    Fragment words[4];
    size_t m = statement(other,words);
    Piece match = {0};
    if (!m || !placement(note,0,other,words[m-1],pair,&match,v,n)) return 0;
    /* Bound the search, including on repetitive tapes. */
    struct { size_t row; Fragment left, right; } contexts[MAX_STEPS];
    size_t count = 0;
    for (int side = 0; side < 2; side++) {
        for (size_t i = 0; i < nt; i++) {
            const char *a = train[i].a;
            Fragment left = {0}, value, right;
            while (next_fragment(a,&left)) {
                if (!adjacent(a,left,&value) ||
                    !same_fragment(a,value,side ? other : note,side ? words[m-1] : link.detail) ||
                    !adjacent(a,value,&right)) continue;
                if (!side) {
                    if (count == MAX_STEPS) return 0;
                    contexts[count].row = i;
                    contexts[count].left = left;
                    contexts[count++].right = right;
                } else {
                    for (size_t k = 0; k < count; k++) {
                        size_t j = contexts[k].row;
                        const char *b = train[j].a;
                        if (same_fragment(a,left,b,contexts[k].left) &&
                            same_fragment(a,right,b,contexts[k].right) && strcmp(a,b)) {
                            rows[0] = train[j].source;
                            rows[1] = train[i].source;
                            return 1;
                        }
                    }
                }
            }
        }
        if (!count) break;
    }
    return 0;
}

static int insert_detail(Turn *t, const Turn *base, const Probe *p, int attempt,
                         size_t report, int *built, int extended) {
    Link link = {0};
    if (!episode_link(p,&link)) return 0;
    const Episode *e = p->note+link.slot;
    const char *s = base->text;
    size_t len = episode_lead(s,e->text,link.cue);
    if (!len || (!built && !sole_subject(p->call,e,link.cue)) || !episode_room(s,p,link)) return 0;
    size_t at = len-1-(link.cue.end-link.cue.start);
    Fragment relation, after = {.end=len};
    if (at > ORDER+(size_t)extended || !next_fragment(s,&after) || after.start != len ||
        !adjacent(e->text,link.cue,&relation)) return 0;
    Infix pair[2] = {0};
    StartPair *v;
    size_t n = gather_starts(&v);
    /* If the next two words can open on their own, the cue may be
     * modifying a second head. Keep that whole opening together. */
    Fragment next;
    int compound = !read_028 && adjacent(s,after,&next) && has_start(v,n,s,after,s,next,1);
    Piece alt[2] = {0};
    int eligible = !compound && learn_infix(v,n,e->text,relation,pair,alt) &&
                   parallel_heads(v,n,pair,s,after);
    Piece part = {0};
    /* The learned exit one word later can close a longer subject
     * even when the intervening word never opens an answer. */
    if (!read_028 && eligible && adjacent(s,after,&next) &&
        same_fragment(s,next,train[pair->row].a,pair->exit)) eligible = 0;
    int mode = eligible ? placement(s,at,e->text,link.detail,pair,&part,v,n) : 0;
    size_t shared[2] = {0};
    if (!mode && built && eligible && part.end && shared_slot(p,link,pair,v,n,shared))
        mode = 2;
    free(v);
    if (!mode) return 0;
    n = followers(&v,pair,s,after);
    eligible = parallel_heads(v,n,pair,s,after);
    free(v);
    if (!eligible) return 0;
    if (built) *built = 1;
    /* A leader may begin in a unit that contains the previous space. */
    size_t total = 0, size = strlen(s);
    for (size_t i = 0; i < base->n; i++) total += exp_lenv[base->unit[i]];
    if (total < size) return 0;
    size_t pad = total-size, cut = mode == 1 ? at : len;
    Draft d = {0};
    int split = 0;
    Piece join = alt[0].end ? alt[0] : (Piece){pair->row,pair->link.start,pair->value.start};
    size_t begin = join.begin, end = join.end;
    if (!unit_fragment(&d,base->unit,base->n,pad,pad+cut,&split) ||
        (mode == 2 && !tape_fragment(&d,train+join.row,begin,end,&split)) ||
        !tape_fragment(&d,train+part.row,part.begin,part.end,&split) ||
        !unit_fragment(&d,base->unit,base->n,pad+cut,total,&split)) return 0;
    t->n = d.n;
    t->cut = t->skipped = t->dropped = 0;
    t->exchanged = 0;
    t->unfolded = split;
    memcpy(t->unit,d.unit,d.n*sizeof *d.unit);
    size_t width = (mode == 2 ? end-begin : 0) + part.end-part.begin;
    if (!render(t,0) || strlen(t->text) != size+width ||
        memcmp(t->text,s,cut) || strcmp(t->text+cut+width,s+cut)) return 0;
    int exact;
    runs(t->text,&exact);
    if (exact) return 0;
    if (report && shared[0])
        fprintf(stderr,"episode slot turn=%zu support=%zu,%zu\n",report,shared[0],shared[1]);
    if (report && alt[0].end)
        fprintf(stderr,"episode alternate turn=%zu joins=%zu:%zu..%zu,%zu:%zu..%zu\n",
                report,train[alt[0].row].source,alt[0].begin,alt[0].end,
                train[alt[1].row].source,alt[1].begin,alt[1].end);
    if (report)
        fprintf(stderr,"episode infix turn=%zu event=%llu gap=%zu base=%d cut=%zu "
                "cue=%zu..%zu detail=%zu..%zu support=%zu,%zu link=%zu:%zu..%zu value=%zu:%zu..%zu\n",
                report,(unsigned long long)e->id,p->turn-e->turn-1,attempt,cut,
                link.cue.start,link.cue.end,link.detail.start,link.detail.end,
                train[pair[0].row].source,train[pair[1].row].source,
                train[join.row].source,begin,mode == 2 ? end : begin,
                train[part.row].source,part.begin,part.end);
    return 1;
}

static int episode_infix(Turn *t, const Turn *base, const Probe *p, int attempt, size_t report) {
    return insert_detail(t,base,p,attempt,report,NULL,0);
}

/* A returned lead has its own attested boundary. Keep the lead
 * together. A detail before the head needs both contact with the
 * learned exit and two different right neighbours after the same
 * opening word, on distinct tapes. */
static size_t return_slot(const Probe *p, const char *tail, size_t row_id,
                          Piece *pick, size_t *other, Link *link) {
    if (!p || !episode_link(p,link)) return 0;
    const Episode *e = p->note+link->slot;
    const char *s = train[row_id].a;
    Subject h = subject[row_id];
    Fragment first = {0}, head, relation, exit = {.end=h.width};
    if (!next_fragment(s,&first) || first.start || first.end >= ORDER ||
        !adjacent(s,first,&head) || head.end > h.width ||
        !same_fragment(s,head,e->text,link->cue) || !sole_subject(p->call,e,link->cue) ||
        !episode_room(tail,p,*link) || !adjacent(e->text,link->cue,&relation) ||
        !next_fragment(s,&exit) || exit.end+1 != h.through) return 0;
    Infix pair[2] = {0};
    Piece alt[2] = {0}, word = {0};
    StartPair *v;
    size_t n = gather_starts(&v);
    Fragment after, next;
    int compound = adjacent(s,head,&after) && after.start < h.width &&
                   adjacent(s,after,&next) && has_start(v,n,s,after,s,next,1);
    int ok = !compound && learn_infix(v,n,e->text,relation,pair,alt) &&
             same_fragment(s,exit,train[pair->row].a,pair->exit) &&
             placement(s,first.end+1,e->text,link->detail,pair,&word,v,n);
    free(v);
    if (!ok) return 0;
    const char *value = train[word.row].a+word.begin;
    size_t width = word.end-word.begin;
    if (width != link->detail.end-link->detail.start+1) return 0;
    Fragment seen = {0};
    for (size_t i = 0; i < nt; i++) {
        const char *a = train[i].a;
        Fragment w = {0}, d, r;
        while (next_fragment(a,&w)) {
            if (!same_fragment(a,w,s,first) || !adjacent(a,w,&d) ||
                d.end+1-d.start != width || memcmp(a+d.start,value,width) ||
                !adjacent(a,d,&r) || r.end-r.start < ORDER) continue;
            if (!seen.end) {
                *pick = (Piece){i,d.start,d.end+1};
                seen = r;
                break;
            }
            const char *prev = train[pick->row].a;
            if (strcmp(a,prev) && !same_fragment(a,r,prev,seen)) {
                *other = i;
                return first.end+1;
            }
        }
    }
    return 0;
}

/* At a marked event keep one played path with the same subject and
 * relation. Today's paths have their own opportunity on the same cue.
 * Store only emitted units and provenance, never tokens from a note. */
static void retain(Path *path, const Turn *t, size_t origin, size_t offset, int attempt,
                   const char *note, Fragment cue, int at_event) {
    if (path->n && t->reward <= path->reward) return;
    size_t len = episode_lead(t->text,note,cue);
    if (!len || len-1-(cue.end-cue.start) > ORDER) return;
    if (at_event) {
        Fragment relation, after = {.end=len};
        if (!adjacent(note,cue,&relation) || !next_fragment(t->text,&after) ||
            after.start != len || !same_fragment(t->text,after,note,relation)) return;
    }
    path->n = t->n;
    memcpy(path->unit,t->unit,t->n*sizeof *t->unit);
    path->source = origin;
    path->offset = offset;
    path->attempt = attempt;
    path->reward = t->reward;
}

/* Preserve the subject and two distinct long words of the predicate.
 * Compare the actual last four words, including their stop, with
 * continuations of that same beginning in acquired replies. */
typedef struct {
    Path play;
    size_t row, start, width, tail;
} Course;

static size_t predicate(const char *s, size_t len) {
    Fragment first = {0}, w = {.end=len};
    while (next_fragment(s,&w)) {
        if (w.end-w.start < ORDER) continue;
        if (!first.end) first = w;
        else if (!same_fragment(s,w,s,first)) return w.end;
    }
    return 0;
}

/* Protect a shortened path if its last word still arrives at the
 * same stop. To displace one, require ORDER whole closing words. */
static size_t course_end(const char *s, size_t width, size_t *tail) {
    Fragment f = {0};
    size_t ring[ORDER] = {0}, count = 0;
    while (next_fragment(s,&f)) ring[count++%ORDER] = f.start;
    size_t n = strlen(s);
    if (width < 8 || width >= n || !count) return 0;
    for (size_t i=0; i<width; i++)
        if (boundary((unsigned char)s[i])) return 0;
    size_t at = ring[(count-1)%ORDER];
    if (tail) {
        if (count < ORDER) return 0;
        at = ring[count%ORDER];
        if (at < width || n-at < 8) return 0;
    }
    for (uint32_t j = head[fingerprint(s)]; j; j = index8[j].next) {
        Occurrence o = index8[j];
        const char *p = train[o.row].a + o.pos;
        if (o.pos && !spacing(p[-1])) continue;
        if (strncmp(p,s,width) || p[width] != s[width]) continue;
        const char *q = p+width;
        while (*q && !boundary((unsigned char)*q)) q++;
        if (*q) q++;
        size_t size = (size_t)(q-p);
        if (size < n-at || (tail && size < n)) continue;
        const char *end = q-(n-at);
        if (end == p || !spacing(end[-1]) || memcmp(end,s+at,n-at)) continue;
        if (tail) *tail = at;
        return o.row+1;
    }
    return 0;
}

/* An alternative has to be a paid play of this turn. Remember the
 * best one with a witnessed ending. Its lead can include one word
 * of ORDER letters if the shorter opening also played the predicate. The
 * ending must supply independent words beyond the shared predicate. */
static void course_play(Course *c, const Turn *t, size_t origin, size_t offset,
                        int attempt, const Episode *e, Fragment cue) {
    if (c->play.n && t->reward <= c->play.reward) return;
    size_t len = episode_lead(t->text,e->text,cue);
    if (!len) return;
    size_t at = len-1-(cue.end-cue.start);
    if (at > ORDER+1) return;
    size_t end = predicate(t->text,len), tail = 0;
    if (!end) return;
    size_t row = course_end(t->text+at,end-at,&tail);
    if (!row) return;
    c->row = row;
    c->start = at;
    c->width = end-at;
    c->tail = tail;
    c->play = (Path){.source=origin,.offset=offset,.attempt=attempt,.n=t->n,.reward=t->reward};
    memcpy(c->play.unit,t->unit,t->n*sizeof *t->unit);
}

static int same_course(const Course *c, const Path *leader, const Episode *e, Fragment cue) {
    if (!c->play.n || !leader->n || leader->attempt == c->play.attempt) return 0;
    Turn a, b;
    a.n = leader->n;
    b.n = c->play.n;
    memcpy(a.unit,leader->unit,a.n*sizeof *a.unit);
    memcpy(b.unit,c->play.unit,b.n*sizeof *b.unit);
    if (!render(&a,leader->offset) || !render(&b,c->play.offset)) return 0;
    size_t len = episode_lead(a.text,e->text,cue);
    if (!len) return 0;
    size_t start = len-1-(cue.end-cue.start);
    if (strncmp(a.text+start,b.text+c->start,c->width+1)) return 0;
    return !course_end(a.text+start,c->width,NULL);
}

/* Compare the same path in both fields. Replace current mass by its
 * harmonic mean with event mass, leaving all other factors in place. */
static double shared_reward(const Turn *t, const Episode *event) {
    double now = unit_mass(t->unit,t->n);
    double then = measure(t->unit,t->n,event->impression);
    return now && then ? t->reward * (2*then/(now+then)) : 0;
}

/* Replay a successful opening, then let the mouth roll again. Duplicate
 * outcomes have one vote, however often chance brings them back. The tape
 * receives no generated text. A marked event can retain one play. */
static int speak(Turn *winner, uint64_t seed, size_t trace_row, int control, Probe *probe, Episode *keep) {
    /* Confluence keeps its own earlier intact path for the penultimate replay.
     * This draft belongs to one turn and never enters the learned tapes. */
    Draft intact = {0};
    size_t origin = 0;
    double best_intact = -1;
    Voice *voice = &dialogue[control].said;
    /* Aggregate identical openings implicitly by sampling occurrences.
     * The field can change their mass, never supply their bytes. */
    static Opening order[MAX_ROWS];
    static double cdf[MAX_ROWS];
    double sum = 0;
    for (size_t i = 0; i < nt; i++) {
        size_t n = train[i].n - start_at[i];
        double r = forecast(train[i].tape+start_at[i], n);
        order[i] = (Opening){i,r};
        sum += 0.001 + r*r;
        cdf[i] = sum;
    }
    rng_state = seed ^ 0x9e3779b97f4a7c15ULL;
    winner->reward = -1;
    winner->text[0] = 0;
    size_t source = 0, winner_offset = 0;
    int attempt = 0, replayed = 0;
    /* Optional final comparison. Its intact path can arrive on any play. */
    Turn challenger;
    int rival_attempt = 0, rival_replay = 0;
    size_t rival_source = 0, rival_offset = 0;
    if (trace_row && dialogue[control].pickup)
        fprintf(stderr,"pickup %zu strength=%.6f\n",trace_row,dialogue[control].pickup);
    Axis axis = {0};
    Link link = {0};
    Path reserve = {0};
    Course course = {0};
    Fragment words[4];
    int active = !read_029 && !read_028 && !short_read;
    size_t width = active && keep ? statement(keep->text,words) : 0;
    int directed = active && probe && episode_link(probe,&link) &&
                   property_axis(probe,link,&axis);
    if (width)
        for (size_t u = 0; u <= EOS; u++) keep->impression[u] = (float)field[u];
    double bar = -1, tail_bar = -1;
    size_t consumed = 0;
    static Trial trial[4096];
    size_t count = 0;
    for (int k = 0; k < rounds; k++) {
        double r = rng_double()*sum;
        size_t lo = 0, hi = nt-1;
        while (lo < hi) {
            size_t m = (lo+hi)/2;
            if (cdf[m] <= r) lo = m+1;
            else hi = m;
        }
        int replay = !original && !hearing_only && !no_replay && k%2 && count >= 2;
        if (replay) {
            size_t pick = rng_below(count);
            for (int j = 0; j < 3; j++) {
                size_t alt = rng_below(count);
                if (trial[alt].value > trial[pick].value) pick = alt;
            }
            lo = trial[pick].opening;
        }
        int mode = TAKE_EXIT;
        if (replay && !same_exit)
            mode = v007 ? PASS_ONCE : (k%4 == 1 ? KEEP_END : PASS_MORE);
        Turn t;
        int familiar = mode == KEEP_END && !no_shortcut && !no_pauses &&
                       spent(train+lo, start_at[lo], voice);
        int reverse = familiar && !no_reverse &&
            voice->recent[(voice->next+SAID-1)%SAID].opening == tape_opening(train+lo,start_at[lo]);
        /* Use the penultimate replay. Keep the final forecast and
         * fall back to the original draw when the overlap fails. */
        int joined = replay && k+3 == rounds && !no_rejoin && attempt &&
                     (linked_cues || dialogue[control].followed) && rejoin(&t,winner,source,trace_row);
        if (joined) lo = source;
        /* The earlier overlap keeps first refusal on this replay. */
        int met = replay && k+3 == rounds && !joined && !no_rejoin && !no_confluence &&
                  confluence(&t,&intact,origin,trace_row);
        if (met) lo = origin;
        double echo = 0;
        size_t returning = lo, location = 0;
        enum Projection carried = NO_PROJECTION;
        int episode = 0;
        size_t read_offset = winner_offset;
        const Turn *parent = winner;
        Turn saved;
        if (probe && replay && k+1 == rounds && attempt) {
            if (directed) {
                const Episode *e = &probe->note[link.slot];
                int select = same_course(&course,&reserve,e,link.cue);
                const Path *paths[] = {&course.play,&reserve,&e->voice};
                /* One construction. An inadmissible prefix may yield to the
                 * earlier one only before any units are assembled. */
                int built = 0;
                for (int j = select ? 0 : 1; j < 3 && !built; j++) {
                    const Path *path = paths[j];
                    if (!path->n) continue;
                    saved.n = path->n;
                    memcpy(saved.unit,path->unit,path->n*sizeof *saved.unit);
                    if (render(&saved,path->offset) &&
                        insert_detail(&t,&saved,probe,path->attempt,trace_row,&built,j==0)) {
                        if (!j && trace_row)
                            fprintf(stderr,"episode course turn=%zu prior=%d play=%d row=%zu "
                                    "stem=%zu..%zu tail=%zu\n",trace_row,reserve.attempt,
                                    path->attempt,train[course.row-1].source,course.start,
                                    course.start+course.width,course.start+course.tail);
                        episode = 1;
                        parent = &saved;
                        lo = path->source;
                        read_offset = path->offset;
                        if (trace_row)
                            fprintf(stderr,"episode axis turn=%zu word=%zu..%zu question=%zu "
                                    "replies=%zu,%zu support=%zu,%zu/%zu,%zu from=%zu play=%d\n",
                                    trace_row,axis.word.start,axis.word.end,axis.question,
                                    axis.answer[0],axis.answer[1],
                                    axis.witness[0][0],axis.witness[0][1],
                                    axis.witness[1][0],axis.witness[1][1],
                                    j==2 ? e->turn : probe->turn,path->attempt);
                    }
                }
            } else if (short_read) episode = episode_replay(&t,winner,probe,&lo,trace_row);
            else if (episode_infix(&t,winner,probe,attempt,trace_row)) {
                episode = 1;
                lo = source;
            }
        }
        if (!episode && replay && k+1 == rounds && !(no_reprise && no_cadence) &&
            !linked_cues && !dialogue[control].recalled)
            carried = return_replay(&t,&dialogue[control],&returning,&echo,&location,
                                    trace_row,attempt && winner->dropped);
        /* A directed property keeps its replay even if placement fails. */
        int available = !no_subject_return && replay && k+1 == rounds && attempt &&
                        !episode && !directed && !carried && !linked_cues &&
                        !dialogue[control].followed && !dialogue[control].recalled;
        int named = available && name_again(&t,voice,winner,source,winner_offset,
                                            attempt,trace_row,probe,&episode);
        int next = 0;
        if (named) lo = source;
        else if (available && next_voice(&saved,&dialogue[control],winner,&returning,&echo,trace_row) &&
                 name_again(&t,voice,&saved,returning,subject[returning].second,0,
                            trace_row,NULL,NULL)) {
            parent = &saved;
            echo = fmax(echo,resound(t.text));
            next = 1;
            carried = CADENCE;
        }
        /* A cut earns ordinary shortcut credit. A second exit or
         * a new clause that answers the call can earn joint credit. */
        int cadence = (carried == CADENCE || carried == BRIDGE) && !no_return_credit;
        if (carried) lo = returning;
        int closing = !named && !episode && !carried && replay && k+1 == rounds && !no_closing &&
                      !dialogue[control].followed && closing_replay(&t,&lo,order,trace_row);
        if (!named && !episode && !carried && !closing && !joined && !met) {
            if (!play(&t,train+lo,start_at[lo],mode,reverse,dialogue[control].followed)) continue;
            if (familiar && !no_restart) restart(&t);
        }
        if (trace_row)
            fprintf(stderr, "play %zu %d %zu %s\n", trace_row, k+1, train[lo].source, t.text);
        if (!original && !hearing_only) {
            uint64_t path = identity(t.text);
            size_t j = 0;
            while (j < count && trial[j].path != path) j++;
            /* A replay may establish a landing for an earlier path.
             * Compare the two scores once, without adding a second vote. */
            if (j < count && !closing && !met && !carried && !episode) continue;
            int exact, spans = runs(t.text, &exact);
            /* Both an exchange and an independent way to the same end
             * get full landing credit. Every move pays the copy price. */
            double end = 1;
            if (!exact && !no_landing) {
                if (t.exchanged || met || cadence) end = 3;
                else if (t.skipped || closing || dialogue[control].recalled) end = landing(&t);
            }
            t.reward *= run_credit(spans, exact);
            /* Do not turn a copied leader into a full-price path by insertion. */
            int inherit = named || next ? !exact : episode && !short_read;
            if (inherit) {
                int old_exact;
                runs(parent->text,&old_exact);
                if (old_exact) t.reward *= run_credit(1,1);
            }
            double prior = t.reward;
            /* A completed path can earn up to tenfold credit. In the
             * final-only control, replay sees exactly the 003 scores.
             * A returned phrase has already opened a context. Reward
             * the landing instead of paying again for its wording. */
            if (!no_echo && !dialogue[control].recalled)
                t.reward *= 1 + 9*(cadence ? echo : resound(t.text));
            if (!no_said) {
                uint64_t key = named ? tape_opening(train+lo,0) : opening_key(t.unit,t.n);
                t.reward *= return_credit(voice,(Spoken){path,key});
            }
            if (!exact && !no_taper) t.reward *= taper(t.text);
            t.reward *= end;
            /* A second exit uses the ordinary joint-credit ceiling
             * once. A fresh-voice window and a returned one never stack. */
            if (episode) {
                if (!no_episode_credit) t.reward *= 10;
            } else if (cadence && !no_follow_credit) t.reward *= 10;
            else if (dialogue[control].followed && !no_follow_credit)
                t.reward *= follow_credit(t.text);
            /* The same ceiling as follow_credit, once per complete play. */
            if (!episode && linked_cues && !no_pair_credit && carries(t.text,strlen(t.text),linked_cues))
                t.reward *= 10;
            if (exact && t.reward > best_intact && k+3 < rounds && !no_confluence &&
                !no_rejoin && strstr(train[lo].a,t.text)) {
                best_intact = t.reward;
                origin = lo;
                intact.n = t.n;
                memcpy(intact.unit,t.unit,t.n*sizeof *t.unit);
            }
            if (exact && restore_price && (!rival_attempt || t.reward > challenger.reward)) {
                keep_play(&challenger,&t);
                rival_attempt = k+1;
                rival_replay = replay;
                rival_source = lo;
                rival_offset = carried ? location : start_at[lo];
            }
            if (j == count) trial[count++] = (Trial){lo, final_only ? prior : t.reward, path};
        }
        if (width) retain(&keep->voice,&t,lo,named ? 0 : carried ? location : start_at[lo],
                          k+1,keep->text,words[width-3],1);
        if (directed && !read_030 && k+1 < rounds)
            course_play(&course,&t,lo,carried ? location : start_at[lo],k+1,
                        &probe->note[link.slot],link.cue);
        if (directed && k+1 < rounds)
            retain(&reserve,&t,lo,carried ? location : start_at[lo],
                   k+1,probe->note[link.slot].text,link.cue,0);
        /* Keep the first 63 draws and their ordinary leader. A fresh
         * continuation must beat every earlier score with a familiar
         * ending charged like a familiar opening, at most once. */
        const Dialogue *ear = dialogue+control;
        if (!no_subject_return && k+1 < rounds && ear->pickup && t.reward > tail_bar) {
            double value = t.reward;
            size_t tail = shared_end(ear->last.text,t.text,strlen(t.text));
            if (tail && pickup_from(&ear->last,ear->last.path.len-tail) &&
                return_credit(voice,(Spoken){identity(t.text),opening_key(t.unit,t.n)}) == 1)
                value *= familiar_price;
            tail_bar = fmax(tail_bar,value);
        }
        int wins = t.reward > (next ? tail_bar : winner->reward);
        if (next && trace_row)
            fprintf(stderr,"tail %zu prior=%d score=%.10g leader=%.10g bar=%.10g\n",
                    trace_row,attempt,t.reward,winner->reward,tail_bar);
        if (directed && (k+1 < rounds || episode)) {
            double score = shared_reward(&t,&probe->note[link.slot]);
            if (episode) {
                if (trace_row)
                    fprintf(stderr,"episode balance turn=%zu current=%.10g leader=%.10g "
                            "shared=%.10g bar=%.10g\n",trace_row,t.reward,winner->reward,score,bar);
                wins = score > bar;
            } else if (score > bar) bar = score;
        }
        if (wins) {
            if (named && episode) consumed = subject_age(voice,lo,tape_opening(train+lo,0));
            source = lo;
            winner_offset = named ? 0 : episode ? (short_read ? 0 : read_offset) : (carried ? location : start_at[lo]);
            attempt = k+1;
            replayed = replay;
            keep_play(winner,&t);
        }
    }
    /* Wait until all draws, trials and rejoins are over. Only the best
     * intact play can challenge, and the usual winner keeps ties. */
    double refund = 1.0 / run_credit(1,1);
    if (rival_attempt && rival_attempt != attempt && wins_refund(winner,&challenger,refund)) {
        if (trace_row)
            fprintf(stderr,"restore %zu from=%d to=%d\n",trace_row,attempt,rival_attempt);
        keep_play(winner,&challenger);
        winner->reward *= refund;
        source = rival_source;
        winner_offset = rival_offset;
        replayed = rival_replay;
        attempt = rival_attempt;
    }
    if (trace_row && follow_limit != SIZE_MAX)
        fprintf(stderr,"context %zu prefix=%zu\n",trace_row,follow_limit);
    if (trace_row && attempt && !v006 && !v005 && !previous && !no_echo && !final_only)
        fprintf(stderr,"winner %zu attempt=%d row=%zu offset=%zu replay=%d\n",
                trace_row,attempt,train[source].source,winner_offset,replayed);
    if (trace_row && attempt && winner->exchanged)
        fprintf(stderr,"exchange %zu\n",trace_row);
    if (trace_row && attempt && winner->unfolded)
        fprintf(stderr,"unfold %zu\n",trace_row);
    if (trace_row && attempt && winner->skipped)
        fprintf(stderr,"shortcut %zu cut=%zu skipped=%zu\n",trace_row,winner->cut,winner->skipped);
    if (trace_row && attempt && winner->dropped)
        fprintf(stderr,"restart %zu bytes=%zu\n",trace_row,winner->dropped);
    if (!no_pickup) {
        if (!no_archive) archive(&dialogue[control]);
        dialogue[control].last.path.n = 0;
        if (attempt) leave_voice(&dialogue[control].last, winner->text, winner->unit, winner->n);
    }
    if (!no_said && winner->reward >= 0) {
        size_t slot = voice->next;
        /* A modifier can change the actual opening. Retire the witness
         * only after that insertion wins. Keep the spoken key literal. */
        if (consumed) voice->named[(slot+SAID-consumed)%SAID] = 0;
        remember(voice, (Spoken){identity(winner->text), opening_key(winner->unit,winner->n)});
        if (!no_subject_return && !winner_offset && subject[source].width &&
            !strncmp(winner->text,train[source].a,subject[source].through))
            voice->named[slot] = subject_key(winner->text,subject[source].through);
    }
    return winner->reward >= 0;
}

/* Court only. Distinct case-sensitive four-byte shingles. Remove the
 * prompt's own shingles on both sides, then compare Dice overlap with the
 * hidden answer and with the next held-out answer. No training weights. */
static int cmp32(const void *a, const void *b) {
    uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b;
    return (x > y) - (x < y);
}
static size_t shingles(const char *s, uint32_t *set) {
    size_t len = strlen(s), n = 0;
    for (size_t i = 3; i < len; i++) memcpy(&set[n++], s+i-3, 4);
    qsort(set, n, sizeof *set, cmp32);
    size_t w = 0;
    for (size_t i = 0; i < n; i++)
        if (!w || set[i] != set[w-1]) set[w++] = set[i];
    return w;
}

static size_t subtract(uint32_t *a, size_t n, const uint32_t *q, size_t m) {
    size_t w = 0, j = 0;
    for (size_t i = 0; i < n; i++) {
        while (j < m && q[j] < a[i]) j++;
        if (j == m || q[j] != a[i]) a[w++] = a[i];
    }
    return w;
}

static double similarity(const char *q, const char *a, const char *b) {
    static uint32_t x[MAX_TURN], y[MAX_TURN], z[MAX_TURN];
    size_t nz = shingles(q, z);
    size_t nx = subtract(x, shingles(a, x), z, nz);
    size_t ny = subtract(y, shingles(b, y), z, nz);
    size_t both = nx - subtract(x, nx, y, ny);
    return nx + ny ? 2.0 * both / (nx + ny) : 0;
}

static int copied(const char *text) {
    for (size_t j = 0; j < nt; j++)
        if (strstr(train[j].a, text)) return 1;
    return 0;
}

static void evaluate(void) {
    int wins[2] = {0}, ties[2] = {0}, copies[2] = {0}, empty[2] = {0};
    int endings[2] = {0};
    int better = 0, equal = 0, novel = 0, novel_better = 0, novel_equal = 0;
    double total[2] = {0};
    static uint64_t replies[2][MAX_ROWS];
    size_t repeated[2] = {0}, first = 0;
    for (size_t i = 0; i < nv; i++) {
        if (families && (!i || rival[i-1] != i)) {
            first = i;
            memset(dialogue, 0, sizeof dialogue);
        }
        double gap[2];
        int both_new = 1;
        printf("\n%zu Q %s\n", test[i].source, test[i].q);
        for (int j = 0; j < 2; j++) {
            size_t report = trace && !j ? test[i].source : 0;
            hear(test[i].q, j, sequence, report);
            Turn t;
            int ok = speak(&t, first_seed+i, report, j, NULL,NULL);
            empty[j] += !ok;
            uint64_t id = identity(t.text);
            replies[j][i] = id;
            for (size_t k = first; k < i; k++) if (replies[j][k] == id) {
                repeated[j]++;
                break;
            }
            int verbatim = ok && copied(t.text);
            copies[j] += verbatim;
            if (!ok || verbatim) both_new = 0;
            gap[j] = similarity(test[i].q, t.text, test[i].a)
                   - similarity(test[i].q, t.text, test[rival[i]].a);
            if (last_half) {
                const char *tail = t.text + strlen(t.text)/2;
                endings[j] += similarity(test[i].q, tail, test[i].a)
                            > similarity(test[i].q, tail, test[rival[i]].a);
            }
            wins[j] += gap[j] > 0;
            ties[j] += gap[j] == 0;
            total[j] += gap[j];
            printf("%c %+.6f %s %s\n", j ? 'S' : 'P', gap[j],
                   !ok ? "empty" : verbatim ? "copy" : "new", t.text);
        }
        better += gap[0] > gap[1];
        equal += gap[0] == gap[1];
        if (both_new) {
            novel++;
            novel_better += gap[0] > gap[1];
            novel_equal += gap[0] == gap[1];
        }
    }
    fprintf(stderr, "repeats after first (paired/shuffled): %zu/%zu\n", repeated[0], repeated[1]);
    if (last_half) fprintf(stderr, "last half (paired/shuffled): %d/%d\n", endings[0], endings[1]);
    for (int j = 0; j < 2; j++)
        printf("%s n=%zu wins=%d ties=%d mean_gap=%+.7f verbatim=%d empty=%d\n",
               j ? "shuffled" : "paired", nv, wins[j], ties[j], total[j]/nv, copies[j], empty[j]);
    printf("paired vs shuffled: %d better, %d equal, %zu worse\n", better, equal, nv-better-equal);
    printf("both nonverbatim: n=%d, %d better, %d equal, %d worse\n",
           novel, novel_better, novel_equal, novel-novel_better-novel_equal);
}

static uint64_t event_id(const char *s) {
    char *end;
    if (!*s || strspn(s,"0123456789") != strlen(s)) die("invalid event ID");
    errno = 0;
    unsigned long long id = strtoull(s,&end,10);
    if (errno || *end || !id || id > UINT64_MAX) die("invalid event ID");
    return (uint64_t)id;
}

static void label(char *dst, const char *s) {
    size_t n = strlen(s);
    if (!n || n > LABEL_BYTES ||
        strspn(s,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.-") != n)
        die("invalid episode label");
    strcpy(dst,s);
}

/* Each complete line is one event. Require a final newline so a torn
 * replay cannot contribute a silently shortened detail. */
static void read_episodes(uint64_t mute) {
    Probe p = {.mute=mute};
    uint64_t last = 0;
    int applied = 0;
    char line[NOTE_BYTES+160];
    for (;;) {
        size_t n = 0;
        int c;
        while ((c = fgetc(stdin)) != EOF && c != '\n') {
            if (c == 0 || n == sizeof line-1) die("invalid event line");
            line[n++] = (char)c;
        }
        if (c == EOF) {
            if (ferror(stdin) || n) die("incomplete event line");
            break;
        }
        if (n && line[n-1] == '\r') n--;
        line[n] = 0;
        char *column[6] = {line};
        for (size_t j = 1; j < 6; j++) {
            char *tab = strchr(column[j-1],'\t');
            if (!tab) die("expected ID, channel, author, visit, action, text");
            *tab = 0;
            column[j] = tab+1;
        }
        Episode e = {.id=event_id(column[0]),.turn=++p.turn};
        if (e.id <= last) die("event ID must increase");
        last = e.id;
        label(e.channel,column[1]);
        label(e.author,column[2]);
        label(e.visit,column[3]);
        int keep = !strcmp(column[4],"keep"), ask = !strcmp(column[4],"ask");
        if (!keep && !ask && strcmp(column[4],"pass")) die("unknown event action");
        if (!*column[5] || strlen(column[5]) > NOTE_BYTES || strpbrk(column[5],"\t\r") ||
            !utf8((unsigned char *)column[5])) die("invalid event text");
        strcpy(e.text,column[5]);
        if (ask) {
            if (mute && ready_pair(&p) && (p.note[0].id == mute || p.note[1].id == mute))
                applied = 1;
            p.call = e.text;
        }
        Turn t;
        size_t report = trace ? p.turn : 0;
        if (report)
            fprintf(stderr,"episode input turn=%zu event=%llu channel=%s author=%s "
                    "visit=%s direction=in action=%s bytes=0..%zu\n",p.turn,
                    (unsigned long long)e.id,e.channel,e.author,e.visit,column[4],strlen(e.text));
        hear(e.text,0,1,report);
        speak(&t,first_seed+p.turn-1,report,0,ask ? &p : NULL,keep ? &e : NULL);
        p.call = NULL;
        if (keep) {
            p.note[p.next] = e;
            p.next ^= 1;
        }
        puts(t.text);
        fflush(stdout);
    }
    if (mute && !applied) die("muted event never eligible on an ask");
}

/* Change both the borrowed construction and the vocabulary. Every
 * unit here is one byte. The real replay also crosses merge cuts. */
static void test_path(Turn *t, const char *text) {
    t->n = strlen(text);
    if (t->n > MAX_STEPS) die("bad test path");
    for (size_t i = 0; i < t->n; i++) t->unit[i] = (unsigned char)text[i];
    if (!render(t,1)) die("bad test rendering");
}

/* The synthetic tapes change places. Rebuild their byte offsets
 * before checking a successful insertion against the copy index. */
static void infix_test_index(void) {
    free(index8);
    memset(head,0,sizeof head);
    bytes = 0;
    for (size_t i = 0; i < nt; i++) bytes += strlen(train[i].a);
    index_replies();
}

static void check_infix(void) {
    char *answers[] = {
        "Grass which seemed bright looks golden.", "Stone which seemed heavy looks dark.",
        "Grass looks bright today.", "Stone looks heavy today.",
        "The grass seemed bright.", "The stone seemed heavy.",
        "Water looks blue here.", "The blue stone shines.", "Snow looks gray today.",
        "Sheep manure feeds grass.", "Horse manure feeds plants.",
        "The wolves howl loudly.", "The stone avoids rain.", "The grass avoids snow.",
        "Grass which looks green now.", "Stone which looks dark now.",
        "And grass which looks green meets stone which looks dark.",
        "Grass feels bright today.", "Stone feels heavy today.",
        "Looks very peaceful."
    };
    enum { count = sizeof answers/sizeof *answers };
    uint8_t pool[BASE_UNITS];
    uint32_t widths[BASE_UNITS], tape[count][MAX_STEPS];
    size_t offsets[BASE_UNITS];
    for (uint32_t i = 0; i < BASE_UNITS; i++) {
        widths[i] = 1;
        offsets[i] = pool[i] = (uint8_t)i;
    }
    exp_lenv = widths; exp_pool = pool; exp_off = offsets;
    nt = count;
    bytes = 0;
    for (size_t i = 0; i < nt; i++) {
        size_t n = strlen(answers[i]);
        if (n > MAX_STEPS) die("bad infix test tape");
        for (size_t j = 0; j < n; j++) tape[i][j] = (unsigned char)answers[i][j];
        train[i] = (Pair){.q="Color?",.a=answers[i],.tape=tape[i],.n=n};
        bytes += n;
    }
    Turn base, t;
    Pair opening = train[count-1];
    train[count-1] = train[3];
    infix_test_index();
    Probe p = {.turn=11,.call="Water?"};
    p.note[0] = (Episode){.id=1,.turn=1,.text="The water seemed blue."};
    p.note[1] = (Episode){.id=3,.turn=2,.text="The cloud seemed gray."};
    uint64_t before = rng_state;
    test_path(&base," Water looks very calm today.");
    if (!episode_infix(&t,&base,&p,8,0) ||
        strcmp(t.text,"Water which seemed blue looks very calm today.")) die("lost inserted span");
    if (strcmp(base.text,"Water looks very calm today.") || rng_state != before)
        die("insertion changed the standing voice or draw");
    p.mute = 1;
    if (episode_infix(&t,&base,&p,8,0)) die("insertion read muted event");
    p.mute = 3;
    if (!episode_infix(&t,&base,&p,8,0)) die("lost insertion on unrelated mute");
    p.mute = 0;
    p.call = "Is water gray?";
    if (episode_infix(&t,&base,&p,8,0)) die("accepted supplied rival detail");
    p.call = "Water?";
    test_path(&base,"The water looks very calm today.");
    if (!episode_infix(&t,&base,&p,8,0) ||
        strcmp(t.text,"The blue water looks very calm today.")) die("lost direct insertion");
    /* Exercise the return placement with a different learned relation. */
    {
        Pair a = train[10], b = train[11];
        train[10].a = "The water looks very calm today.";
        subject[10] = (Subject){.width=9,.through=16};
        Piece pick = {0};
        Link link = {0};
        size_t other = 0;
        if (return_slot(&p,base.text,10,&pick,&other,&link)) die("single return witness");
        train[11].a = "The blue stone glows.";
        if (return_slot(&p,base.text,10,&pick,&other,&link)) die("repeated neighbour");
        train[11].a = "The blue river glows.";
        if (return_slot(&p,base.text,10,&pick,&other,&link) != 4 || pick.row != 7 ||
            other != 11 || pick.begin != 4 || pick.end != 9) die("lost return modifier");
        p.mute = 1;
        if (return_slot(&p,base.text,10,&pick,&other,&link)) die("read muted return");
        p.mute = 0;
        if (return_slot(&p,"The water looks gray today.",10,&pick,&other,&link))
            die("ignored competing value");
        train[10] = a;
        train[11] = b;
        subject[10] = (Subject){0};
    }
    test_path(&base,"Water looks gray today.");
    if (episode_infix(&t,&base,&p,8,0)) die("contradictory insertion");
    test_path(&base,"Water looks.");
    if (episode_infix(&t,&base,&p,8,0)) die("discarded continuation");
    test_path(&base,"Water looks very calm today.");
    Pair saved = train[1];
    train[1] = train[0];
    if (episode_infix(&t,&base,&p,8,0)) die("accepted duplicate infix");
    train[1] = saved;
    saved = train[8];
    train[8] = train[0];
    train[0] = saved;
    infix_test_index();
    if (!episode_infix(&t,&base,&p,8,0) ||
        strcmp(t.text,"Water which seemed blue looks very calm today.")) die("infix order");
    test_path(&base,"Water manure feeds healthy plants.");
    if (episode_infix(&t,&base,&p,8,0)) die("split compound without support");
    test_path(&base,"The water looks very calm today.");
    strcpy(p.note[0].text,"The water avoids wolves.");
    strcpy(p.note[1].text,"The cloud avoids rain.");
    if (episode_infix(&t,&base,&p,8,0)) die("promoted an object to a modifier");
    train[0] = train[8];
    train[8] = saved;
    test_path(&base,"Water looks very calm today.");
    strcpy(p.note[0].text,"The water seemed blue.");
    strcpy(p.note[1].text,"The cloud seemed gray.");
    train[count-1] = opening;
    infix_test_index();
    if (episode_infix(&t,&base,&p,8,0)) die("split an independent opening");
    read_028 = 1;
    if (!episode_infix(&t,&base,&p,8,0)) die("lost earlier compound control");
    test_path(&base," Water feels very calm today.");
    strcpy(p.note[0].text,"Water looks blue.");
    strcpy(p.note[1].text,"Cloud looks gray.");
    if (episode_infix(&t,&base,&p,8,0)) die("alternate join leaked into 028");
    read_028 = 0;
    if (!episode_infix(&t,&base,&p,8,0) ||
        strcmp(t.text,"Water which looks blue feels very calm today."))
        die("lost independent alternate joins");
    if (rng_state != before || strcmp(base.text,"Water feels very calm today."))
        die("alternate insertion changed leader or draw");
    p.mute = 1;
    if (episode_infix(&t,&base,&p,8,0)) die("alternate read muted event");
    p.mute = 0;
    saved = train[14];
    train[14] = train[15];
    train[15] = saved;
    infix_test_index();
    if (!episode_infix(&t,&base,&p,8,0) ||
        strcmp(t.text,"Water which looks blue feels very calm today.")) die("alternate order");
    train[14] = train[15] = train[16];
    if (episode_infix(&t,&base,&p,8,0)) die("shared answer counted twice");
    train[16] = saved;
    infix_test_index();
    if (!episode_infix(&t,&base,&p,8,0)) die("lost second independent join");
    train[14] = train[15] = saved;
    if (episode_infix(&t,&base,&p,8,0)) die("missing second head");
    strcpy(p.note[0].text,"Water feels blue.");
    strcpy(p.note[1].text,"Cloud feels gray.");
    if (episode_infix(&t,&base,&p,8,0)) die("invented a relation");
    free(index8);
    index8 = NULL;
    memset(head,0,sizeof head);
    exp_lenv = NULL; exp_pool = NULL; exp_off = NULL;
    puts("12 infix checks passed");
    puts("11 alternate and boundary checks passed");
}

static void check_episodes(void) {
    /* A tiny island with a different joint. No whole proposed turn
     * exists anywhere. Each byte here is its own acquired unit. */
    char *answers[] = {"Water turns clear.", "Water turns dark.", "Sky turns blue.",
                       "Sky grows dark.", "The sun was gold.", "The moon was red.",
                       "Water grows cold.", "Water grows warm."};
    uint8_t pool[BASE_UNITS];
    uint32_t widths[BASE_UNITS], tape[8][32];
    size_t offsets[BASE_UNITS];
    for (uint32_t i = 0; i < BASE_UNITS; i++) {
        widths[i] = 1;
        offsets[i] = pool[i] = (uint8_t)i;
    }
    exp_lenv = widths;
    exp_pool = pool;
    exp_off = offsets;
    bytes = 0;
    for (size_t i = 0; i < 8; i++) {
        size_t n = strlen(answers[i]);
        for (size_t j = 0; j < n; j++) tape[i][j] = (unsigned char)answers[i][j];
        train[i] = (Pair){.q="What color?",.a=answers[i],.tape=tape[i],.n=n};
        bytes += n;
    }
    nt = 6;
    memset(head,0,sizeof head);
    index_replies();
    Probe p = {.turn=11,.call="What color, WATER?"};
    p.note[0] = (Episode){.id=7,.turn=1,.text="The water was blue."};
    p.note[1] = (Episode){.id=20,.turn=2,.text="The cloud was gray."};
    Turn base = {.text="Water turns clear."}, t;
    size_t source = 0;
    if (!episode_replay(&t,&base,&p,&source,0) || strcmp(t.text,"Water turns blue."))
        die("lost the learned joint");
    p.mute = 7;
    if (episode_replay(&t,&base,&p,&source,0)) die("read a muted note");
    p.mute = 20;
    if (!episode_replay(&t,&base,&p,&source,0)) die("muted the other note");
    p.mute = 0;
    p.turn--;
    if (episode_replay(&t,&base,&p,&source,0)) die("read a recent note");
    p.turn++;
    p.call = "Water and cloud?";
    if (episode_replay(&t,&base,&p,&source,0)) die("chose between two subjects");
    p.call = "Water blue?";
    if (episode_replay(&t,&base,&p,&source,0)) die("read a detail from the call");
    p.call = "Waterfall?";
    if (episode_replay(&t,&base,&p,&source,0)) die("accepted a partial cue");
    p.call = "Water pressure?";
    if (episode_replay(&t,&base,&p,&source,0)) die("ignored a competing subject");
    p.call = "Water?";
    strcpy(base.text,"Rain falls.");
    if (episode_replay(&t,&base,&p,&source,0)) die("replaced the standing voice");
    strcpy(base.text,"Water turns clear.");
    const char *bad[] = {"The water was blue?", "The water. Was blue.",
                         "The water was not blue.", "No water was blue.",
                         "The water, not blue.", "The water was blue and gray.",
                         "The water was clear.", "The water was bluer."};
    for (size_t i = 0; i < sizeof bad/sizeof *bad; i++) {
        strcpy(p.note[0].text,bad[i]);
        if (episode_replay(&t,&base,&p,&source,0)) die("accepted a broken contrast or copy");
    }
    strcpy(p.note[0].text,"No water was blue.");
    strcpy(p.note[1].text,"No cloud was gray.");
    if (episode_replay(&t,&base,&p,&source,0)) die("lost a shared modifier");
    strcpy(p.note[0].text,"Water not blue.");
    strcpy(p.note[1].text,"Cloud not gray.");
    if (episode_replay(&t,&base,&p,&source,0)) die("lost a shared middle");
    strcpy(p.note[0].text,"Water turns blue.");
    strcpy(p.note[1].text,"Cloud turns gray.");
    if (!episode_replay(&t,&base,&p,&source,0) || strcmp(t.text,"Water turns blue."))
        die("lost the short frame");
    NextWord joint;
    nt = 8;
    if (joint_word("Water ",6,&joint)) die("broke a joint tie by row order");
    nt = 6;
    train[1] = train[0];
    if (joint_word("Water ",6,&joint)) die("counted duplicate evidence");
    Fragment f = {0};
    if (!next_fragment("Élan edge",&f) || f.end != 5 ||
        !next_fragment("Élan edge",&f) || f.start != 6 || f.end != 10)
        die("lost UTF-8 byte provenance");
    free(index8);
    index8 = NULL;
    memset(head,0,sizeof head);
    exp_lenv = NULL; exp_pool = NULL; exp_off = NULL;
    puts("23 episode checks passed");
}

static void check_property(void) {
    nt = 16;
    for (size_t i = 0; i < nt; i++)
        train[i] = (Pair){.q="What is the next?", .a="A pause.", .source=i+1};
    train[0].q = "What is tone?";
    train[0].a = "One tone is gray here.";
    train[1].q = "Which tone fits it?";
    train[1].a = "Another tone looks blue there.";
    train[2].a = "The tone of blue skies.";
    train[3].a = "The tone of gray skies.";
    train[4].a = "The air is still.";
    train[5].a = "The sea is calm.";
    train[6].a = "One is the second pause.";
    train[7].a = "Two is the third pause.";
    Probe p = {.turn=11, .call="What tone is the lake?"};
    p.note[0] = (Episode){.id=1,.turn=1,.text="The lake is blue."};
    p.note[1] = (Episode){.id=3,.turn=2,.text="The tree is gray."};
    Link link = {0};
    Axis axis = {0};
    if (!episode_link(&p,&link) || !property_axis(&p,link,&axis) || axis.question != 1 ||
        axis.answer[0] != 2 || axis.answer[1] != 1) die("lost a named property");
    if (sole_subject(p.call,&p.note[0],link.cue)) die("attributed old read to new route");
    p.call = "What tone in that lake in winter?";
    if (property_axis(&p,link,&axis)) die("ignored competing property");
    p.call = "See the tone of the lake.";
    if (property_axis(&p,link,&axis)) die("lost question opening");
    p.call = "What tone is the lake?";
    p.call = "What tone is the cap in the lake?";
    if (property_axis(&p,link,&axis)) die("missed short competing subject");
    p.call = "What tone is the lake or the cap?";
    if (property_axis(&p,link,&axis)) die("read beyond the subject");
    p.call = "What tone the the lake?";
    if (property_axis(&p,link,&axis)) die("credited unsupported approach");
    p.call = "What tone is the lake?";
    train[7].a = train[6].a;
    if (property_axis(&p,link,&axis)) die("counted a duplicate approach");
    train[7].a = "Two is the third pause.";
    train[1].q = "Which blue tone?";
    if (property_axis(&p,link,&axis)) die("credited a supplied value");
    train[1].q = "What else?";
    if (property_axis(&p,link,&axis)) die("credited answer overlap alone");
    train[0].a = "One tone is gray here and blue there.";
    if (!property_axis(&p,link,&axis)) die("lost contrast in a definition");
    train[3].a = train[0].a;
    if (property_axis(&p,link,&axis)) die("duplicated a property witness");
    train[3].a = "The tone of gray skies.";
    Infix pair = {.row=0,.exit={9,11}};
    size_t support[2];
    if (!shared_slot(&p,link,&pair,NULL,0,support) || support[0]!=3 || support[1]!=4)
        die("lost a shared position");
    train[3].a = "The tone of gray seas.";
    if (shared_slot(&p,link,&pair,NULL,0,support)) die("ignored right context");
    train[3].a = "The tone from gray skies.";
    if (shared_slot(&p,link,&pair,NULL,0,support)) die("ignored left context");
    train[3].a = "The tone of gray skies.";
    train[0].a = "One tone of gray here."; pair.exit = (Fragment){12,16};
    if (shared_slot(&p,link,&pair,NULL,0,support)) die("transferred an absent contact");
    Path path = {0};
    Turn t = {.text="A lake with a shore.",.n=3,.unit={3,4,3},.reward=8};
    retain(&path,&t,0,0,1,p.note[0].text,link.cue,1);
    if (path.n) die("stored a different relation");
    strcpy(t.text,"A lake is still.");
    retain(&path,&t,6,2,5,p.note[0].text,link.cue,1);
    if (path.n!=3 || path.attempt!=5 || path.source!=6 || path.offset!=2 ||
        memcmp(path.unit,t.unit,3*sizeof *t.unit)) die("lost event play");
    field[3] = field[4] = 1;
    if (shared_reward(&t,&p.note[0]) != 0) die("rewarded an absent field");
    p.note[0].impression[3] = 6;
    if (shared_reward(&t,&p.note[0]) != 12) die("lost shared mass or counted twice");
    field[3] = field[4] = 0;
    puts("20 property checks passed");
}

static void check_course(void) {
    const char *s = "lake holds light across a broad and quiet shore.";
    size_t cut = predicate(s,5), tail = 0;
    if (cut != strlen("lake holds light")) die("lost predicate");
    if (predicate("lake holds a HOLDS.",5)) die("repeated predicate");
    nt = 5;
    train[0].a = "A lake holds light across a broad and quiet shore.";
    train[1].a = "A pond holds light near water. The broad and quiet shore.";
    train[2].a = "An awakefield holds light across a broad and quiet shore.";
    train[3].a = "A moon holds light across a seabroad and quiet shore.";
    train[4].a = "A rain holds light near water\nThe broad and quiet shore.";
    infix_test_index();
    if (course_end(s,cut,&tail)!=1 || strcmp(s+tail,"broad and quiet shore."))
        die("lost same-sentence ending");
    if (course_end("pond holds light and broad and quiet shore.",cut,&tail))
        die("crossed a stop");
    if (course_end("rain holds light and broad and quiet shore.",cut,&tail))
        die("crossed a newline");
    if (course_end("lake holds light across a broad and quiet shore!",cut,&tail))
        die("ignored stop");
    if (course_end("lake holds light across a broad and quiet roof.",cut,&tail))
        die("credited a foreign ending");
    if (course_end("field holds light across a broad and quiet shore.",cut+1,&tail))
        die("started inside a word");
    if (course_end("moon holds light across a broad and quiet shore.",cut,&tail))
        die("ended inside a word");
    if (course_end("lake.",cut,&tail)) die("short course");
    Episode e = {.text="The lake is blue."};
    Fragment cue = {4,8};
    Course c = {0};
    Turn t = {.n=2,.unit={3,4},.reward=1};
    snprintf(t.text,sizeof t.text,"Every %s",s);
    course_play(&c,&t,1,2,3,&e,cue);
    if (c.play.n) die("long lead");
    snprintf(t.text,sizeof t.text,"Each %s",s);
    course_play(&c,&t,3,4,5,&e,cue);
    if (c.play.n!=2 || c.play.source!=3 || c.play.offset!=4 ||
        c.play.attempt!=5 || c.start!=5 || c.width!=cut || c.row!=1)
        die("lost paid play");
    course_play(&c,&t,4,5,6,&e,cue);
    if (c.play.attempt!=5) die("changed tie");
    uint8_t pool[BASE_UNITS];
    uint32_t widths[BASE_UNITS];
    size_t offsets[BASE_UNITS];
    for (uint32_t i=0; i<BASE_UNITS; i++) {
        widths[i] = 1;
        offsets[i] = pool[i] = (uint8_t)i;
    }
    exp_lenv = widths; exp_pool = pool; exp_off = offsets;
    test_path(&t,"Each lake holds light across a broad and quiet shore.");
    t.reward = 3;
    course_play(&c,&t,0,1,8,&e,cue);
    Path lead = {0};
    test_path(&t,"A lake holds light at the end of a road.");
    retain(&lead,&t,0,1,9,e.text,cue,0);
    if (!same_course(&c,&lead,&e,cue)) die("lost shared course");
    lead.attempt = c.play.attempt;
    if (same_course(&c,&lead,&e,cue)) die("same play twice");
    test_path(&t,"A lake holds light along the shore.");
    lead.n = 0;
    retain(&lead,&t,0,1,9,e.text,cue,0);
    if (same_course(&c,&lead,&e,cue)) die("lost shorter ending");
    test_path(&t,"A lake holds still at the end of a road.");
    lead.n = 0;
    retain(&lead,&t,0,1,9,e.text,cue,0);
    if (same_course(&c,&lead,&e,cue)) die("mixed predicates");
    exp_lenv = NULL; exp_pool = NULL; exp_off = NULL;
    train[0].a = "A lake holds light and still water.";
    strcpy(t.text,train[0].a);
    t.reward = 4;
    /* Rebuild after replacing the reply. Here the final four words
     * include the end of the predicate, which must not vote twice. */
    infix_test_index();
    course_play(&c,&t,5,6,7,&e,cue);
    if (c.play.attempt!=8) die("counted an overlapping ending");
    free(index8);
    index8 = NULL;
    memset(head,0,sizeof head);
    puts("18 course checks passed");
}

/* --refer hears the previous call only for a one-clause call that points back. */
static void check_refer(void) {
    const char *yes[] = {"Why does it whistle?","Do they purr when they are sad?",
                         "How long can it be?","Can the trees survive it?","Why do I love THEM"};
    const char *no[]  = {"Back to the clock. Does it still tick?","And the rain, why does it fall?",
                         "Remember my tree? What will it need?","And the candle again: what happens when it burns down?",
                         "What is a kettle for?","Is Italy far?","Kites fly.",
                         "How do birds find their way?","Its shell is hard."};
    for (size_t i = 0; i < 5; i++)
        if (!refers(yes[i]) || !one_clause(yes[i])) die("missed a pointing call");
    for (size_t i = 0; i < 4; i++)
        if (!refers(no[i]) || one_clause(no[i])) die("carried across a named subject");
    for (size_t i = 4; i < 9; i++)
        if (refers(no[i])) die("heard a pronoun that points nowhere back");
    puts("23 refer checks passed");
}

static void check_subjects(void) {
    uint64_t votes[] = {2,1,2,1,2,2};
    if (common_pair(votes,4) || common_pair(votes,5)) die("unsettled return frame");
    if (common_pair(votes,6) != 2) die("lost repeated return frame");
    char *answers[] = {"A bell is bright. It is quite small today.",
                       "The road is open. It is near the lake.",
                       "A wave is water. It reaches the quiet shore.",
                       "A jar is full. It is cold.",
                       "A branch is high. Its color changes every day.",
                       "A valley is wide. It is cool today.",
                       "A field is green. It is in the sun."};
    uint8_t pool[256];
    size_t offsets[256];
    uint32_t lengths[256], units[7][MAX_STEPS];
    for (size_t i = 0; i < 256; i++) {
        offsets[i] = pool[i] = (uint8_t)i;
        lengths[i] = 1;
    }
    exp_pool = pool; exp_off = offsets; exp_lenv = lengths;
    nt = 7;
    for (size_t i = 0; i < nt; i++) {
        size_t n = strlen(answers[i]);
        for (size_t j = 0; j < n; j++) units[i][j] = (uint8_t)answers[i][j];
        train[i] = (Pair){.a=answers[i],.tape=units[i],.n=n};
    }
    map_subjects();
    if (subject[2].width != 6 || subject[2].through != 10 || subject[2].skip != 2)
        die("lost a different predicate");
    if (subject[3].width || subject[4].width) die("invented a return frame");
    Voice v = {0};
    uint64_t key = tape_opening(train+2,0);
    Spoken prior = {1,key}, other = {2,1};
    for (size_t i = 0; i < SAID-3; i++) remember(&v,other);
    v.named[v.next] = 42;
    remember(&v,prior);
    if (v.named[SAID-3]) die("kept an overwritten witness");
    v.named[SAID-3] = subject_key(answers[2],subject[2].through);
    for (size_t i = 1; i < HISTORY; i++) remember(&v,other);
    if (subject_age(&v,2,key) != HISTORY) die("lost recent witness");
    remember(&v,other);
    if (subject_age(&v,2,key) != HISTORY+1 || subject_age(&v,0,key)) die("wrong distant opening");
    Turn base = {0}, t;
    test_path(&base,"It reaches the quiet shore.");
    size_t off = subject[2].second;
    memset(active,0,sizeof active);
    ceiling = 1;
    for (size_t n = 3; n <= 4; n++) {
        const char *s = "wave";
        for (size_t i = 0; i+3 <= n; i++) {
            uint64_t k = window(s,i,n);
            active[echo_slot(k)] = (Echo){k,1,i};
        }
        int hit = name_again(&t,&v,&base,2,off,1,0,NULL,NULL);
        if (n == 3 && hit) die("prefix became a subject");
        if (n == 4 && (!hit || strcmp(t.text,"A wave reaches the quiet shore.")))
            die("lost the spoken subject");
    }
    if (name_again(&t,&v,&base,2,0,1,0,NULL,NULL)) die("changed first sentence");
    if (name_again(&t,&v,&base,2,off,0,0,NULL,NULL)) die("distant immediate return");
    const char *ending = "The wave turns and falls.";
    const char *prior_end = "Watch the wave turns and falls.";
    if (shared_end(prior_end,ending,strlen(ending)) != strlen(ending)) die("lost full ending");
    if (shared_end(prior_end,"The wave turns and falls!",strlen(ending))) die("changed stop");
    if (shared_end("The wave turns and falls",ending,strlen(ending)-1)) die("missing stop");
    if (shared_end(prior_end,"A new wave turns and falls.",strlen("A new wave turns and falls.")) == 0)
        die("lost four-word ending");
    if (shared_end(prior_end,"A new microwave turns and falls.",strlen("A new microwave turns and falls.")))
        die("split a tail word");
    if (shared_end(prior_end,"",0)) die("empty ending");
    base.dropped = 1;
    if (name_again(&t,&v,&base,2,off,1,0,NULL,NULL)) die("named a restart");
    remember(&v,prior);
    if (subject_age(&v,2,key)) die("returned through a newer opening");
    memset(active,0,sizeof active);
    exp_pool = NULL; exp_off = NULL; exp_lenv = NULL;
    puts("12 subject checks passed");
    puts("12 continuation and modifier checks passed");
}

int main(int argc, char **argv) {
    if (argc == 4 && !strcmp(argv[2], "--quotes")) {
        read_pairs(argv[1], 0, 1);
        int result = audit_quotes(argv[3]);
        for (size_t i = 0; i < nt; i++) { free(train[i].q); free(train[i].a); }
        return result;
    }
    if (argc == 2 && !strcmp(argv[1], "--check")) {
        check_runs();
        check_exits();
        check_echoes();
        check_follow();
        check_ending();
        check_turn();
        check_links();
        check_contrast();
        check_memory();
        check_openings();
        check_replay();
        check_cut_echoes();
        check_price();
        check_joins();
        check_drafts();
        check_closing();
        check_together();
        check_rejoin();
        check_recall();
        check_confluence();
        check_return();
        check_bridge();
        check_episodes();
        check_infix();
        check_property();
        check_course();
        check_subjects();
        check_refer();
        return 0;
    }
    int court = 0, control = 0, fixed_price = 0, episodes = 0, returns = 0, other = 0;
    uint64_t mute = 0;
    const char *usage = "usage: leo --check | leo file.jsonl --quotes README.md | "
                        "leo file.jsonl --episodes [--027|--028|--029|--030|--returns] [--refer] [--no-episode-credit] [--mute-event ID] [--seed N] [--trace] | "
                        "leo file.jsonl [--court|--families|--fresh|--raw|--fences|--shuffled] "
                        "[--original|--hearing-only|--no-replay] [--rounds 1..4096] "
                        "[--seed 0..4294967295] [--sequence] [--no-heard] "
                        "[--local-only|--defer-all] [--half-credit] [--no-echo|--final-only] [--trace] "
                        "[--004] [--whole-tape] [--no-link] [--unit-forks] [--third-credit] "
                        "[--005] [--flat-heard] [--fixed-carry|--no-carry] [--no-said|--exact-only] "
                        "[--006] [--first-only] [--same-exit] [--no-taper] [--quarter-credit] "
                        "[--007] [--short-view] [--no-steer] [--no-shortcut] [--last-half] "
                        "[--008] [--no-lead] [--no-pauses] [--allow-cross] [--no-landing] "
                        "[--009] [--no-exchange] [--no-unfold] [--uniform-cut] "
                        "[--010] [--hard-contrast] [--no-span-pairs] [--no-revisit] "
                        "[--011] [--no-pickup] [--no-restart] [--no-reverse] [--quarter-return] "
                        "[--012] [--no-joint] [--no-neighbor] [--no-follow-credit] "
                        "[--013] [--no-endings] [--no-prefix] [--no-contrast] "
                        "[--014] [--no-tail] [--no-entrance] [--015] [--016] [--no-pair-credit] [--017] [--018] [--019] [--020] [--021] [--022] [--023] [--024] [--025] [--returns] [--refer] [--no-bridge] [--restore-run] "
                        "[--whole-credit] [--no-return-credit] [--no-reprise] [--no-cadence] [--cut-echo]";
    if (argc < 2) die(usage);
    for (int i = 2; i < argc; i++) {
        if (!strcmp(argv[i],"--returns") && !returns) { returns = 1; continue; }
        if (!strcmp(argv[i],"--refer") && !refer) { refer = 1; continue; }
        if (!strcmp(argv[i],"--027") && !short_read) { short_read = 1; continue; }
        if (!strcmp(argv[i],"--030") && !read_030) { read_030 = 1; continue; }
        if (!strcmp(argv[i],"--029") && !read_029) { read_029 = 1; continue; }
        if (!strcmp(argv[i],"--028") && !read_028) { read_028 = 1; continue; }
        if (!strcmp(argv[i],"--no-episode-credit") && !no_episode_credit) {
            no_episode_credit = 1;
            continue;
        }
        if (!strcmp(argv[i],"--episodes") && !episodes) { episodes = 1; continue; }
        if (!strcmp(argv[i],"--mute-event") && !mute && i+1 < argc) {
            mute = event_id(argv[++i]);
            continue;
        }
        if (strcmp(argv[i],"--seed") && strcmp(argv[i],"--trace") &&
            strcmp(argv[i],"--rounds")) other = 1;
        /* The old numbered controls predate the echo guard. */
        if (!strncmp(argv[i],"--0",3) && strlen(argv[i]) == 5 &&
            strcmp(argv[i],"--022") <= 0) cut_echo = 1;
        if (!strcmp(argv[i], "--original")) original = 1;
        else if (!strcmp(argv[i], "--hearing-only")) hearing_only = 1;
        else if (!strcmp(argv[i], "--no-replay")) no_replay = 1;
        else if (!strcmp(argv[i], "--no-heard")) no_history = 1;
        else if (!strcmp(argv[i], "--flat-heard")) flat_heard = 1;
        else if (!strcmp(argv[i], "--fixed-carry")) fixed_carry = 1;
        else if (!strcmp(argv[i], "--no-carry")) no_carry = 1;
        else if (!strcmp(argv[i], "--no-said")) no_said = 1;
        else if (!strcmp(argv[i], "--exact-only")) exact_only = 1;
        else if (!strcmp(argv[i], "--005")) v005 = 1;
        else if (!strcmp(argv[i], "--006")) v006 = 1;
        else if (!strcmp(argv[i], "--007")) v007 = 1;
        else if (!strcmp(argv[i], "--008")) v008 = 1;
        else if (!strcmp(argv[i], "--009")) v009 = 1;
        else if (!strcmp(argv[i], "--010")) v010 = 1;
        else if (!strcmp(argv[i], "--011")) v011 = 1;
        else if (!strcmp(argv[i], "--012")) no_joint = no_neighbor = no_follow_credit = 1;
        else if (!strcmp(argv[i], "--013")) v013 = 1;
        else if (!strcmp(argv[i], "--014")) no_tail = no_entrance = no_closing = 1;
        else if (!strcmp(argv[i], "--015")) no_closing = 1;
        else if (!strcmp(argv[i], "--restore-run")) restore_price = 1;
        else if (!strcmp(argv[i], "--025") || !strcmp(argv[i], "--no-bridge")) no_bridge = 1;
        else if (!strcmp(argv[i], "--024")) fixed_price = 1;
        else if (!strcmp(argv[i], "--022")) no_reprise = no_cadence = whole_credit = 1;
        else if (!strcmp(argv[i], "--whole-credit")) whole_credit = 1;
        else if (!strcmp(argv[i], "--no-return-credit")) no_return_credit = 1;
        else if (!strcmp(argv[i], "--no-reprise")) no_reprise = 1;
        else if (!strcmp(argv[i], "--no-cadence")) no_cadence = 1;
        else if (!strcmp(argv[i], "--cut-echo") || !strcmp(argv[i], "--023")) cut_echo = 1;
        else if (!strcmp(argv[i], "--021")) no_confluence = 1;
        else if (!strcmp(argv[i], "--020")) no_detour = 1;
        else if (!strcmp(argv[i], "--019")) no_archive = 1;
        else if (!strcmp(argv[i], "--018")) no_recall = 1;
        else if (!strcmp(argv[i], "--017")) no_rejoin = 1;
        else if (!strcmp(argv[i], "--016")) no_gather = 1;
        else if (!strcmp(argv[i], "--no-pair-credit")) no_pair_credit = 1;
        else if (!strcmp(argv[i], "--no-tail")) no_tail = 1;
        else if (!strcmp(argv[i], "--no-entrance")) no_entrance = 1;
        else if (!strcmp(argv[i], "--no-endings")) no_endings = 1;
        else if (!strcmp(argv[i], "--no-prefix")) no_prefix = 1;
        else if (!strcmp(argv[i], "--no-contrast")) no_contrast = 1;
        else if (!strcmp(argv[i], "--no-joint")) no_joint = 1;
        else if (!strcmp(argv[i], "--no-neighbor")) no_neighbor = 1;
        else if (!strcmp(argv[i], "--no-follow-credit")) no_follow_credit = 1;
        else if (!strcmp(argv[i], "--no-pickup")) no_pickup = 1;
        else if (!strcmp(argv[i], "--no-restart")) no_restart = 1;
        else if (!strcmp(argv[i], "--no-reverse")) no_reverse = 1;
        else if (!strcmp(argv[i], "--quarter-return")) quarter_return = 1;
        else if (!strcmp(argv[i], "--hard-contrast")) hard_contrast = 1;
        else if (!strcmp(argv[i], "--no-span-pairs")) no_span_pairs = 1;
        else if (!strcmp(argv[i], "--no-revisit")) no_revisit = 1;
        else if (!strcmp(argv[i], "--no-exchange")) no_exchange = 1;
        else if (!strcmp(argv[i], "--no-unfold")) no_unfold = 1;
        else if (!strcmp(argv[i], "--uniform-cut")) uniform_cut = 1;
        else if (!strcmp(argv[i], "--no-lead")) no_lead = 1;
        else if (!strcmp(argv[i], "--no-pauses")) no_pauses = 1;
        else if (!strcmp(argv[i], "--allow-cross")) allow_cross = 1;
        else if (!strcmp(argv[i], "--no-landing")) no_landing = 1;
        else if (!strcmp(argv[i], "--short-view")) short_view = 1;
        else if (!strcmp(argv[i], "--no-steer")) no_steer = 1;
        else if (!strcmp(argv[i], "--no-shortcut")) no_shortcut = 1;
        else if (!strcmp(argv[i], "--last-half")) last_half = 1;
        else if (!strcmp(argv[i], "--first-only")) first_only = 1;
        else if (!strcmp(argv[i], "--same-exit")) same_exit = 1;
        else if (!strcmp(argv[i], "--no-taper")) no_taper = 1;
        else if (!strcmp(argv[i], "--quarter-credit")) quarter_credit = 1;
        else if (!strcmp(argv[i], "--local-only")) local_only = 1;
        else if (!strcmp(argv[i], "--defer-all")) defer_all = 1;
        else if (!strcmp(argv[i], "--half-credit")) half_credit = 1;
        else if (!strcmp(argv[i], "--no-echo")) no_echo = 1;
        else if (!strcmp(argv[i], "--final-only")) final_only = 1;
        else if (!strcmp(argv[i], "--004")) previous = 1;
        else if (!strcmp(argv[i], "--whole-tape")) whole_tape = 1;
        else if (!strcmp(argv[i], "--no-link")) no_link = 1;
        else if (!strcmp(argv[i], "--unit-forks")) unit_forks = 1;
        else if (!strcmp(argv[i], "--third-credit")) third_credit = 1;
        else if (!strcmp(argv[i], "--trace")) trace = 1;
        else if (!strcmp(argv[i], "--sequence")) sequence = 1;
        else if (!strcmp(argv[i], "--seed") && i+1 < argc) {
            char *end;
            errno = 0;
            first_seed = strtoull(argv[++i], &end, 10);
            if (errno || end == argv[i] || *end || first_seed > UINT32_MAX) die(usage);
        }
        else if (!strcmp(argv[i], "--rounds") && i+1 < argc) {
            char *end;
            long r = strtol(argv[++i], &end, 10);
            if (*end || r < 1 || r > 4096) die(usage);
            rounds = (int)r;
        } else if (court || control) die(usage);
        else if (!strcmp(argv[i], "--court")) court = 1;
        else if (!strcmp(argv[i], "--families")) court = families = 1;
        else if (!strcmp(argv[i], "--fresh")) court = fresh_panel = 1;
        else if (!strcmp(argv[i], "--shuffled")) control = 1;
        else if (!strcmp(argv[i], "--raw") || !strcmp(argv[i], "--fences")) {
            court = original = 1;
            split_sentences = !strcmp(argv[i], "--fences");
            exit_order = 1;
        } else die(usage);
    }
    if (original + hearing_only + no_replay > 1 || ((sequence || last_half) && !court) ||
        original + local_only + defer_all > 1) die(usage);
    if (((episodes || returns) && (other || rounds != PROBE_PLAYS)) ||
        (short_read + read_028 + read_029 + read_030 + returns > 1) ||
        ((mute || short_read || read_028 || read_029 || read_030 || no_episode_credit) && !episodes)) die(usage);
    if ((fixed_carry && no_carry) || (no_said && exact_only)) die(usage);
    if (original || hearing_only) no_echo = 1;
    if (final_only && (no_echo || no_replay)) die(usage);
    if (previous || no_echo || final_only)
        whole_tape = no_link = unit_forks = third_credit = 1;
    if (v005 || previous || no_echo || final_only)
        flat_heard = fixed_carry = no_said = 1;
    if (v006 || v005 || previous || no_echo || final_only) {
        first_only = same_exit = no_taper = quarter_credit = 1;
        v007 = 1;
    }
    if (v007) short_view = no_steer = 1;
    if (v007 || v008) no_lead = no_pauses = allow_cross = no_landing = 1;
    if (v007 || v008 || v009) no_exchange = no_unfold = uniform_cut = 1;
    if (v007 || v008 || v009 || v010) hard_contrast = no_span_pairs = 1;
    if (v007 || v008 || v009 || v010 || v011)
        no_pickup = no_restart = no_reverse = quarter_return = 1;
    if (no_said || no_carry) no_pickup = 1;
    if (no_pickup) no_joint = no_neighbor = 1;
    if (no_revisit || (no_joint && no_neighbor)) v013 = 1;
    if (v013) no_endings = no_prefix = no_contrast = no_tail = no_entrance = 1;
    if (local_only || defer_all) unit_forks = 1;
    if (v013 || unit_forks || no_steer || same_exit) no_closing = 1;
    if (no_closing || no_span_pairs || no_revisit || first_only || no_link) no_gather = 1;
    if (no_gather) no_rejoin = 1;
    if (no_rejoin) no_recall = 1;
    if (no_recall || no_history) no_archive = 1;
    if (no_archive || no_detour) no_confluence = 1;
    if (no_confluence) no_reprise = no_cadence = whole_credit = 1;
    /* Keep the old numbered controls and fixed price experiments. */
    if (fixed_price || cut_echo || no_echo || half_credit || third_credit || quarter_credit)
        restore_price = 0;
    /* Keep the older numbered modes and the independent price trial. */
    if (fixed_price || cut_echo || restore_price) no_bridge = 1;
    no_subject_return = !returns;
    read_pairs(argv[1], court, 0);
    grow();
    prepare();
    if (!no_echo) map_echoes();
    if (!no_endings) learn_endings();
    if (!no_entrance && !unit_forks && !local_only && !defer_all) map_entrances();
    if (!no_link) map_sides();
    if (!no_lead && !first_only) map_leads();
    if (!no_pauses && !no_shortcut) learn_pauses();
    if (!original && !hearing_only) index_replies();
    if (!no_subject_return) map_subjects();
    fprintf(stderr, "families=%zu paths=%d\n", groups, rounds);
    fprintf(stderr, "rows=%zu training=%zu held=%zu excluded=%zu merges=%u units=%u\n",
            row, nt, nv, excluded, nmerges, nunits);
    if (court) evaluate();
    else if (episodes) read_episodes(mute);
    else {
        char line[MAX_TURN+2];
        uint64_t seed = first_seed;
        size_t turn = 0;
        while (fgets(line, sizeof line, stdin)) {
            line[strcspn(line, "\r\n")] = 0;
            if (strlen(line) > MAX_TURN || !utf8((unsigned char *)line)) die("invalid input");
            if (!*line) continue;
            turn++;
            hear(line, control, 1, trace ? turn : 0);
            Turn t;
            speak(&t, seed++, trace ? turn : 0, control, NULL,NULL);
            puts(t.text);
            fflush(stdout);
        }
        if (ferror(stdin)) die("input error");
    }
    if (court && !original) fprintf(stderr, "lone exits=%zu deferred=%zu\n", lone_exits, deferred);
    for (size_t i = 0; i < nt; i++) { free(train[i].q); free(train[i].a); }
    for (size_t i = 0; i < nv; i++) { free(test[i].q); free(test[i].a); }
    if (court && !unit_forks)
        fprintf(stderr, "prefix exits=%zu deferred=%zu\n", prefix_exits, prefix_deferred);
    free(entrance); free(endings); free(side); free(background); free(index8); free(stream);
    free(exp_pool); free(exp_off); free(exp_lenv);
    free(merge_left); free(merge_right);
    free(across); free(tbl_bi); free(tbl_tri); free(tbl_quad); free(n1); free(alive);
    return 0;
}
