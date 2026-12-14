/* Leo, first island. GPL-3.0. Adapted 2026-12-14 from Arianna Method
 * Netta's netta_mouth.c (896a7686dbe9027c26e975a446398e854dda6a72).
 * The merge frontier, packed support and corridor exit come from Netta.
 * Changes: fenced tapes, a dialogue field, whole-turn play and a blind court.
 * Build and run in leolog.md.
 */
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
#define ROUNDS 64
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

static void read_pairs(const char *file, int court) {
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
        if (!strncmp(p.q, "Tell me: ", 9) && !strncmp(p.a, p.q + 9, strlen(p.q + 9))) {
            free(p.q); free(p.a); excluded++;
        } else if (court && ++eligible % COURT == 0) test[nv++] = p;
        else {
            bytes += strlen(p.q) + strlen(p.a) + 2;
            train[nt++] = p;
        }
    }
    if (ferror(f)) die("read error");
    fclose(f);
    if (nt < 2 || (court && nv < 2)) die("too few dialogues");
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

/* ── units: Body 0's pinned BPE rule, budget is a dial ── */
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
static int ends_sentence(uint32_t id) {
    uint8_t c = exp_pool[exp_off[id] + exp_lenv[id] - 1];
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
static size_t shuffled[MAX_ROWS];

static unsigned gram(const char *s) {
    uint32_t h = 0;
    for (int i = 0; i < 3 && s[i]; i++) {
        unsigned c = (unsigned char)s[i];
        h = (h << 8) | (c >= 'A' && c <= 'Z' ? c + 32 : c);
    }
    return pair_hash(h) % BINS;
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
}

/* Weighted containment of input features, followed by a projection onto
 * acquired units. Common units are discounted on both sides of the turn. */
static void hear(const char *q, int control, double carry) {
    static double fresh[EOS];
    memset(marks, 0, sizeof marks);
    memset(fresh, 0, sizeof fresh);
    for (const char *s = q; *s; s++) marks[gram(s)] = 1;
    for (size_t i = 0; i < nt; i++) {
        double hit = 0;
        for (char *s = train[i].q; *s; s++) {
            unsigned h = gram(s);
            if (marks[h]) hit += rarity[h];
        }
        if (!hit) continue;
        double w = hit * hit / train[i].norm;
        const Pair *a = train + (control ? shuffled[i] : i);
        w = w*w / sqrt((double)a->n);
        for (size_t j = 0; j < a->n; j++) fresh[a->tape[j]] += w;
    }
    double peak = 0;
    for (size_t u = 0; u < nunits; u++) {
        fresh[u] *= idf[u] * idf[u];
        if (fresh[u] > peak) peak = fresh[u];
    }
    for (size_t u = 0; u < nunits; u++)
        field[u] = carry * field[u] + (peak ? fresh[u] / peak : 0);
}

static uint32_t step(const uint32_t *em, size_t n, unsigned *run) {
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
        sum += mass[i] = pow(w, 1.25);
    }
    double r = rng_double() * sum;
    for (size_t i = 0; i < nc; i++) if ((r -= mass[i]) <= 0) return ccbuf[i].tok;
    return ccbuf[nc-1].tok;
}

typedef struct {
    uint32_t unit[MAX_STEPS];
    size_t n;
    double reward;
    char text[MAX_TURN+1];
} Turn;

static double reward(const uint32_t *em, size_t n) {
    double credit = 0;
    for (size_t i = 0; i < n; i++) {
        size_t j = 0;
        while (j < i && em[j] != em[i]) j++;
        if (j == i) credit += field[em[i]];
    }
    return credit / sqrt((double)n);
}

/* Start a fresh Netta trajectory. An opening is the first (up to) three
 * acquired units of a lived response. Never continue into the next tape. */
static int play(Turn *t, const Pair *opening) {
    unsigned run = 0;
    size_t len = 0;
    t->n = 0;
    while (t->n < MAX_STEPS) {
        if (t->n < 3 && t->n == opening->n) break;
        uint32_t u = t->n < 3 ? opening->tape[t->n] : step(t->unit, t->n, &run);
        if (u == EOS) break;
        if (len + exp_lenv[u] > MAX_TURN) return 0;
        memcpy(t->text+len, exp_pool + exp_off[u], exp_lenv[u]);
        len += exp_lenv[u];
        t->unit[t->n++] = u;
        if (ends_sentence(u)) break;
    }
    t->text[len] = 0;
    if (!utf8((unsigned char *)t->text)) return 0;
    if (t->n == MAX_STEPS && !ends_sentence(t->unit[t->n-1])) return 0;
    t->reward = reward(t->unit, t->n);
    return 1;
}

static int speak(Turn *winner, uint64_t seed) {
    /* Aggregate identical openings implicitly by sampling occurrences.
     * The field can change their mass, never supply their bytes. */
    static double cdf[MAX_ROWS];
    double sum = 0;
    for (size_t i = 0; i < nt; i++) {
        size_t n = train[i].n < 3 ? train[i].n : 3;
        double r = reward(train[i].tape, n);
        sum += 0.001 + r*r;
        cdf[i] = sum;
    }
    rng_state = seed ^ 0x9e3779b97f4a7c15ULL;
    winner->reward = -1;
    winner->text[0] = 0;
    for (int k = 0; k < ROUNDS; k++) {
        double r = rng_double()*sum;
        size_t lo = 0, hi = nt-1;
        while (lo < hi) {
            size_t m = (lo+hi)/2;
            if (cdf[m] <= r) lo = m+1;
            else hi = m;
        }
        Turn t;
        if (play(&t, train+lo) && t.reward > winner->reward) {
            winner->reward = t.reward;
            winner->n = t.n;
            strcpy(winner->text, t.text);
            memcpy(winner->unit, t.unit, t.n*sizeof *t.unit);
        }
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
    int better = 0, equal = 0, novel = 0, novel_better = 0, novel_equal = 0;
    double total[2] = {0};
    for (size_t i = 0; i < nv; i++) {
        double gap[2];
        int both_new = 1;
        printf("\n%zu Q %s\n", test[i].source, test[i].q);
        for (int j = 0; j < 2; j++) {
            hear(test[i].q, j, 0);
            Turn t;
            int ok = speak(&t, 7+i);
            empty[j] += !ok;
            int verbatim = ok && copied(t.text);
            copies[j] += verbatim;
            if (!ok || verbatim) both_new = 0;
            gap[j] = similarity(test[i].q, t.text, test[i].a)
                   - similarity(test[i].q, t.text, test[(i+1)%nv].a);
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
    for (int j = 0; j < 2; j++)
        printf("%s n=%zu wins=%d ties=%d mean_gap=%+.7f verbatim=%d empty=%d\n",
               j ? "shuffled" : "paired", nv, wins[j], ties[j], total[j]/nv, copies[j], empty[j]);
    printf("paired vs shuffled: %d better, %d equal, %zu worse\n", better, equal, nv-better-equal);
    printf("both nonverbatim: n=%d, %d better, %d equal, %d worse\n",
           novel, novel_better, novel_equal, novel-novel_better-novel_equal);
}

int main(int argc, char **argv) {
    int court = argc == 3 && !strcmp(argv[2], "--court");
    int control = argc == 3 && !strcmp(argv[2], "--shuffled");
    if (argc == 3 && (!strcmp(argv[2], "--raw") || !strcmp(argv[2], "--fences"))) {
        court = 1;
        split_sentences = !strcmp(argv[2], "--fences");
        exit_order = 1;
    }
    if (argc != 2 && !court && !control)
        die("usage: leo file.jsonl [--court|--raw|--fences|--shuffled]");
    read_pairs(argv[1], court);
    grow();
    prepare();
    fprintf(stderr, "rows=%zu training=%zu held=%zu excluded=%zu merges=%u units=%u\n",
            row, nt, nv, excluded, nmerges, nunits);
    if (court) evaluate();
    else {
        char line[MAX_TURN+2];
        uint64_t seed = 7;
        while (fgets(line, sizeof line, stdin)) {
            line[strcspn(line, "\r\n")] = 0;
            if (strlen(line) > MAX_TURN || !utf8((unsigned char *)line)) die("invalid input");
            if (!*line) continue;
            hear(line, control, 0.25);
            Turn t;
            speak(&t, seed++);
            puts(t.text);
            fflush(stdout);
        }
        if (ferror(stdin)) die("input error");
    }
    for (size_t i = 0; i < nt; i++) { free(train[i].q); free(train[i].a); }
    for (size_t i = 0; i < nv; i++) { free(test[i].q); free(test[i].a); }
    free(stream); free(exp_pool); free(exp_off); free(exp_lenv);
    free(merge_left); free(merge_right);
    free(tbl_bi); free(tbl_tri); free(tbl_quad); free(n1); free(alive);
    return 0;
}
