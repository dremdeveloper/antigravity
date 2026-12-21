#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <time.h>
#include <sys/resource.h>

// Exact hash31 from Problem 01 (clean_document.md lines 45-51)
unsigned int hash31(const char *s) {
    unsigned int h = 0;
    while (*s) {
        h = h * 31u + (unsigned char)*s++;
    }
    return h;
}

// String-to-ID hash table with exact strcmp collision resolution
typedef struct {
    const char **keys;
    uint32_t *hashes;
    int *ids;
    uint32_t cap; // power of 2
    int next_id;
} StrIntern;

static void intern_init(StrIntern *tab, int max_strings) {
    uint32_t cap = 16;
    while (cap < (uint32_t)max_strings * 2u) cap <<= 1;
    tab->keys = (const char **)calloc(cap, sizeof(const char *));
    tab->hashes = (uint32_t *)malloc(cap * sizeof(uint32_t));
    tab->ids = (int *)malloc(cap * sizeof(int));
    tab->cap = cap;
    tab->next_id = 1;
}

static void intern_free(StrIntern *tab) {
    free(tab->keys);
    free(tab->hashes);
    free(tab->ids);
}

static int intern_get(StrIntern *tab, const char *s) {
    uint32_t h = hash31(s);
    // Mix hash bits slightly for open addressing slot distribution while keeping h for check,
    // OR even use raw h & mask so hash31 collisions land in the EXACT SAME bucket to test collision handling!
    uint32_t mask = tab->cap - 1u;
    uint32_t idx = h & mask;
    while (tab->keys[idx] != NULL) {
        if (tab->hashes[idx] == h && strcmp(tab->keys[idx], s) == 0) {
            return tab->ids[idx];
        }
        idx = (idx + 1u) & mask;
    }
    int id = tab->next_id++;
    tab->keys[idx] = s;
    tab->hashes[idx] = h;
    tab->ids[idx] = id;
    return id;
}

// Myers Linear-Space Divide-and-Conquer Diff (Myers 1986 Section 4b)
// Memory: O(na + nb), Time: O((na + nb) * D)
typedef struct {
    const char **a;
    const char **b;
    int *ida;
    int *idb;
    int *vf; // size 2 * max_tot + 3
    int *vb; // size 2 * max_tot + 3
    int v_offset;
    FILE *out;
} DiffCtx;

static void emit_keep(FILE *out, const char *s) {
    fputc(' ', out);
    fputs(s, out);
    fputc('\n', out);
}
static void emit_del(FILE *out, const char *s) {
    fputc('-', out);
    fputs(s, out);
    fputc('\n', out);
}
static void emit_ins(FILE *out, const char *s) {
    fputc('+', out);
    fputs(s, out);
    fputc('\n', out);
}

static void myers_rec(DiffCtx *ctx, int a0, int a1, int b0, int b1) {
    // Strip common prefix
    while (a0 < a1 && b0 < b1 && ctx->ida[a0] == ctx->idb[b0]) {
        emit_keep(ctx->out, ctx->a[a0]);
        a0++;
        b0++;
    }
    // Save common suffix to emit after middle diff
    int suf_len = 0;
    while (a0 < a1 && b0 < b1 && ctx->ida[a1 - 1] == ctx->idb[b1 - 1]) {
        a1--;
        b1--;
        suf_len++;
    }

    int N = a1 - a0;
    int M = b1 - b0;

    if (N == 0 && M > 0) {
        for (int j = b0; j < b1; j++) emit_ins(ctx->out, ctx->b[j]);
    } else if (M == 0 && N > 0) {
        for (int i = a0; i < a1; i++) emit_del(ctx->out, ctx->a[i]);
    } else if (N > 0 && M > 0) {
        // Find middle snake in [a0..a1) vs [b0..b1)
        int max_d = (N + M + 1) / 2;
        int delta = N - M;
        bool odd = (delta & 1) != 0;
        int off = ctx->v_offset;
        int *vf = ctx->vf;
        int *vb = ctx->vb;

        // Clear only needed range [-max_d - 2 .. max_d + 2] around off and off + delta
        for (int k = -max_d - 2; k <= max_d + 2; k++) {
            vf[off + k] = 0;
            vb[off + k] = 0;
        }
        vf[off + 1] = 0;
        vb[off + 1] = 0;

        int mid_x = -1, mid_y = -1, mid_u = -1, mid_v = -1;
        bool found = false;

        for (int d = 0; d <= max_d && !found; d++) {
            // Forward search
            for (int k = -d; k <= d; k += 2) {
                int x;
                if (k == -d || (k != d && vf[off + k - 1] < vf[off + k + 1])) {
                    x = vf[off + k + 1];
                } else {
                    x = vf[off + k - 1] + 1;
                }
                int y = x - k;
                int x_start = x, y_start = y;
                while (x < N && y < M && ctx->ida[a0 + x] == ctx->idb[b0 + y]) {
                    x++;
                    y++;
                }
                vf[off + k] = x;
                if (odd) {
                    int kb = k - delta; // backward diagonal index: kb = (N - x) - (M - y) = -k + delta => wait: let's be exact!
                    // Let's use explicit backward coordinates:
                    // In backward search, kb = u_rev - v_rev where u_rev = N - x, v_rev = M - y.
                    // So kb = (N - x) - (M - y) = (N - M) - (x - y) = delta - k!
                    kb = delta - k;
                    if (kb >= -(d - 1) && kb <= (d - 1)) {
                        int u_rev = vb[off + kb];
                        if (x + u_rev >= N) {
                            mid_x = a0 + x_start;
                            mid_y = b0 + y_start;
                            mid_u = a0 + x;
                            mid_v = b0 + y;
                            found = true;
                            break;
                        }
                    }
                }
            }
            if (found) break;

            // Backward search (from (N, M) backwards; u_rev = steps left in A, v_rev = steps up in B)
            for (int kb = -d; kb <= d; kb += 2) {
                int u_rev;
                if (kb == -d || (kb != d && vb[off + kb - 1] < vb[off + kb + 1])) {
                    u_rev = vb[off + kb + 1];
                } else {
                    u_rev = vb[off + kb - 1] + 1;
                }
                int v_rev = u_rev - kb;
                int u_start = u_rev, v_start = v_rev;
                while (u_rev < N && v_rev < M &&
                       ctx->ida[a1 - 1 - u_rev] == ctx->idb[b1 - 1 - v_rev]) {
                    u_rev++;
                    v_rev++;
                }
                vb[off + kb] = u_rev;
                if (!odd) {
                    int k = delta - kb;
                    if (k >= -d && k <= d) {
                        int x = vf[off + k];
                        if (x + u_rev >= N) {
                            mid_x = a1 - u_rev;
                            mid_y = b1 - v_rev;
                            mid_u = a1 - u_start;
                            mid_v = b1 - v_start;
                            found = true;
                            break;
                        }
                    }
                }
            }
        }

        myers_rec(ctx, a0, mid_x, b0, mid_y);
        for (int i = 0; i < mid_u - mid_x; i++) {
            emit_keep(ctx->out, ctx->a[mid_x + i]);
        }
        myers_rec(ctx, mid_u, a1, mid_v, b1);
    }

    for (int i = 0; i < suf_len; i++) {
        emit_keep(ctx->out, ctx->a[a1 + i]);
    }
}

static FILE *g_diff_out = NULL;

// Exact C99 signature required by line 985!
void diffLines(const char *a[], int na, const char *b[], int nb) {
    FILE *out = g_diff_out ? g_diff_out : stdout;
    if (na == 0 && nb == 0) {
        return; // Do not touch a or b, output nothing!
    }
    if (na == 0) {
        for (int j = 0; j < nb; j++) emit_ins(out, b[j]);
        return;
    }
    if (nb == 0) {
        for (int i = 0; i < na; i++) emit_del(out, a[i]);
        return;
    }

    // Fast common prefix / suffix before allocating hash table
    int p = 0;
    while (p < na && p < nb && strcmp(a[p], b[p]) == 0) {
        emit_keep(out, a[p]);
        p++;
    }
    if (p == na && p == nb) return;

    int sa = na, sb = nb;
    while (sa > p && sb > p && strcmp(a[sa - 1], b[sb - 1]) == 0) {
        sa--;
        sb--;
    }

    int rem_a = sa - p;
    int rem_b = sb - p;
    if (rem_a == 0) {
        for (int j = p; j < sb; j++) emit_ins(out, b[j]);
    } else if (rem_b == 0) {
        for (int i = p; i < sa; i++) emit_del(out, a[i]);
    } else {
        StrIntern tab;
        intern_init(&tab, rem_a + rem_b);
        int *ida = (int *)malloc((size_t)rem_a * sizeof(int));
        int *idb = (int *)malloc((size_t)rem_b * sizeof(int));
        for (int i = 0; i < rem_a; i++) ida[i] = intern_get(&tab, a[p + i]);
        for (int j = 0; j < rem_b; j++) idb[j] = intern_get(&tab, b[p + j]);
        intern_free(&tab);

        int max_tot = rem_a + rem_b + 5;
        DiffCtx ctx;
        ctx.a = a + p;
        ctx.b = b + p;
        ctx.ida = ida;
        ctx.idb = idb;
        ctx.vf = (int *)calloc((size_t)(2 * max_tot + 1), sizeof(int));
        ctx.vb = (int *)calloc((size_t)(2 * max_tot + 1), sizeof(int));
        ctx.v_offset = max_tot;
        ctx.out = out;

        myers_rec(&ctx, 0, rem_a, 0, rem_b);

        free(ctx.vf);
        free(ctx.vb);
        free(ida);
        free(idb);
    }

    for (int i = sa; i < na; i++) {
        emit_keep(out, a[i]);
    }
}

// Exact 2D DP LCS for small verification
static int exact_lcs_2d(const char *a[], int na, const char *b[], int nb) {
    int cols = nb + 1;
    int *dp = (int *)calloc((size_t)(na + 1) * (size_t)cols, sizeof(int));
    for (int i = 1; i <= na; i++) {
        for (int j = 1; j <= nb; j++) {
            if (strcmp(a[i - 1], b[j - 1]) == 0) {
                dp[i * cols + j] = dp[(i - 1) * cols + (j - 1)] + 1;
            } else {
                int u = dp[(i - 1) * cols + j];
                int l = dp[i * cols + (j - 1)];
                dp[i * cols + j] = (u > l) ? u : l;
            }
        }
    }
    int ans = dp[na * cols + nb];
    free(dp);
    return ans;
}

typedef struct {
    int kept;
    int deleted;
    int inserted;
    bool orig_match;
    bool mod_match;
} DiffVerify;

static DiffVerify verify_diff_file(const char *path, const char *a[], int na, const char *b[], int nb) {
    DiffVerify v = {0, 0, 0, true, true};
    FILE *fp = fopen(path, "rb");
    if (!fp) {
        v.orig_match = v.mod_match = false;
        return v;
    }
    char buf[512];
    int ia = 0, ib = 0;
    while (fgets(buf, sizeof(buf), fp)) {
        size_t len = strlen(buf);
        if (len == 0 || buf[len - 1] != '\n') {
            v.orig_match = v.mod_match = false;
            break;
        }
        buf[len - 1] = '\0';
        char tag = buf[0];
        const char *content = buf + 1;
        if (tag == ' ') {
            v.kept++;
            if (ia >= na || strcmp(a[ia], content) != 0) v.orig_match = false;
            if (ib >= nb || strcmp(b[ib], content) != 0) v.mod_match = false;
            ia++;
            ib++;
        } else if (tag == '-') {
            v.deleted++;
            if (ia >= na || strcmp(a[ia], content) != 0) v.orig_match = false;
            ia++;
        } else if (tag == '+') {
            v.inserted++;
            if (ib >= nb || strcmp(b[ib], content) != 0) v.mod_match = false;
            ib++;
        } else {
            v.orig_match = v.mod_match = false;
        }
    }
    fclose(fp);
    if (ia != na) v.orig_match = false;
    if (ib != nb) v.mod_match = false;
    return v;
}

static DiffVerify run_and_verify_case(const char *tmp_path, const char *a[], int na, const char *b[], int nb) {
    g_diff_out = fopen(tmp_path, "wb");
    diffLines(a, na, b, nb);
    fclose(g_diff_out);
    g_diff_out = NULL;
    return verify_diff_file(tmp_path, a, na, b, nb);
}

static double now_sec(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec * 1e-9;
}

static long get_max_rss_bytes(void) {
    struct rusage ru;
    getrusage(RUSAGE_SELF, &ru);
    return ru.ru_maxrss * 1024L; // On Linux, ru_maxrss is in KiB
}

int main(void) {
    printf("=== Project 17: Text Comparator (diffLines) Verification ===\n");
    const char *tmp_out = "/home/antigravity/doc_review/exec_a3/diff_tmp.txt";

    // 1. Memory arithmetic checks from line 1119
    uint64_t dp_4byte = 100001ULL * 100001ULL * 4ULL;
    uint64_t bitmask_bytes = 100000ULL * 1563ULL * 8ULL;
    printf("1. Memory arithmetic checks: 100,001^2 * 4 = %llu bytes; 100,000 * 1,563 * 8 = %llu bytes\n",
           (unsigned long long)dp_4byte, (unsigned long long)bitmask_bytes);

    // 2. 6-line Hirschberg split sums (lines 1003-1004, 1115)
    const char *a6[6] = {"a", "b", "c", "d", "e", "f"};
    const char *b6[6] = {"a", "c", "d", "x", "f", "g"};
    printf("2. 6-line Hirschberg split sums (j = 0..6): ");
    const int exp_splits[7] = {2, 3, 4, 3, 3, 2, 2};
    bool splits_ok = true;
    for (int j = 0; j <= 6; j++) {
        int s1 = exact_lcs_2d(a6, 3, b6, j);
        int s2 = exact_lcs_2d(a6 + 3, 3, b6 + j, 6 - j);
        int tot = s1 + s2;
        printf("%d%s", tot, (j < 6) ? ", " : "");
        if (tot != exp_splits[j]) splits_ok = false;
    }
    DiffVerify v6 = run_and_verify_case(tmp_out, a6, 6, b6, 6);
    printf(" -> %s (diffLines kept=%d, del=%d, ins=%d, restore=%s)\n",
           splits_ok ? "100% MATCH" : "FAIL",
           v6.kept, v6.deleted, v6.inserted,
           (v6.orig_match && v6.mod_match && v6.kept == 4 && v6.deleted == 2 && v6.inserted == 2) ? "PASS" : "FAIL");

    // 3. Hash collision test ("Aa" vs "BB") and 255-byte hash collision test
    printf("3. Hash31 collision tests:\n");
    printf("   hash31(\"Aa\") = %u, hash31(\"BB\") = %u\n", hash31("Aa"), hash31("BB"));
    const char *hc_a[1] = {"Aa"};
    const char *hc_b[1] = {"BB"};
    DiffVerify v_hc = run_and_verify_case(tmp_out, hc_a, 1, hc_b, 1);
    printf("   diffLines({\"Aa\"}, {\"BB\"}): kept=%d, del=%d, ins=%d, restore=%s -> %s\n",
           v_hc.kept, v_hc.deleted, v_hc.inserted,
           (v_hc.orig_match && v_hc.mod_match) ? "OK" : "FAIL",
           (v_hc.kept == 0 && v_hc.deleted == 1 && v_hc.inserted == 1 && v_hc.orig_match && v_hc.mod_match) ? "PASS" : "FAIL");

    char long1[256], long2[256];
    memset(long1, 'x', 255); long1[255] = '\0';
    memset(long2, 'x', 255); long2[255] = '\0';
    long1[120] = 'A'; long1[121] = 'a';
    long2[120] = 'B'; long2[121] = 'B';
    const char *l_a[2] = {long1, long2};
    const char *l_b[2] = {long2, long1};
    DiffVerify v_long = run_and_verify_case(tmp_out, l_a, 2, l_b, 2);
    printf("   255-byte colliding lines (hash=%u vs %u): kept=%d (LCS=1), del=%d, ins=%d, restore=%s -> %s\n",
           hash31(long1), hash31(long2), v_long.kept, v_long.deleted, v_long.inserted,
           (v_long.orig_match && v_long.mod_match) ? "OK" : "FAIL",
           (v_long.kept == 1 && v_long.deleted == 1 && v_long.inserted == 1 && v_long.orig_match && v_long.mod_match) ? "PASS" : "FAIL");

    // 4. Edge cases & 500 random small pairs vs exact 2D DP LCS
    bool edge_ok = true;
    // (0, 0) with NULL pointers!
    DiffVerify v_empty = run_and_verify_case(tmp_out, NULL, 0, NULL, 0);
    if (!v_empty.orig_match || !v_empty.mod_match || v_empty.kept != 0 || v_empty.deleted != 0 || v_empty.inserted != 0) edge_ok = false;

    // 1-line identical {"A"} vs {"A"}
    const char *one_a[1] = {"A"};
    DiffVerify v_one = run_and_verify_case(tmp_out, one_a, 1, one_a, 1);
    if (v_one.kept != 1 || v_one.deleted != 0 || v_one.inserted != 0 || !v_one.orig_match || !v_one.mod_match) edge_ok = false;

    // Empty strings & marker-prefixed strings
    const char *sp_a[5] = {"", "-line", "+line", " space", ""};
    const char *sp_b[4] = {"-line", "", " space", "+line"};
    DiffVerify v_sp = run_and_verify_case(tmp_out, sp_a, 5, sp_b, 4);
    int sp_lcs = exact_lcs_2d(sp_a, 5, sp_b, 4);
    if (v_sp.kept != sp_lcs || !v_sp.orig_match || !v_sp.mod_match) edge_ok = false;

    // 500 random small cases with duplicates and colliding tokens
    const char *vocab[8] = {"", "Aa", "BB", "-x", "+y", " z", "dup", "end"};
    uint32_t rng = 123456789u;
    bool rand_ok = true;
    for (int t = 0; t < 500; t++) {
        rng = rng * 1664525u + 1013904223u;
        int na = (int)(rng % 26u);
        rng = rng * 1664525u + 1013904223u;
        int nb = (int)(rng % 26u);
        const char *ra[30], *rb[30];
        for (int i = 0; i < na; i++) { rng = rng * 1664525u + 1013904223u; ra[i] = vocab[rng & 7u]; }
        for (int j = 0; j < nb; j++) { rng = rng * 1664525u + 1013904223u; rb[j] = vocab[rng & 7u]; }
        DiffVerify vr = run_and_verify_case(tmp_out, (na ? ra : NULL), na, (nb ? rb : NULL), nb);
        int lcs = exact_lcs_2d(ra, na, rb, nb);
        if (!vr.orig_match || !vr.mod_match || vr.kept != lcs ||
            (vr.deleted + vr.inserted) != (na + nb - 2 * lcs)) {
            rand_ok = false;
            printf("   Random test %d FAILED: na=%d, nb=%d, lcs=%d, kept=%d, del=%d, ins=%d\n",
                   t, na, nb, lcs, vr.kept, vr.deleted, vr.inserted);
            break;
        }
    }
    printf("4. Edge cases (NULL/0-line, empty strings, marker prefixes): %s; 500 random vs 2D-DP LCS: %s\n",
           edge_ok ? "PASS" : "FAIL", rand_ok ? "PASS" : "FAIL");

    // 5. 100,000 repeated identical lines test (line 1120 pathological pair explosion guard)
    {
        const char **rep_a = (const char **)malloc(100000 * sizeof(const char *));
        const char **rep_b = (const char **)malloc(100000 * sizeof(const char *));
        for (int i = 0; i < 100000; i++) { rep_a[i] = "same_line"; rep_b[i] = "same_line"; }
        double t0 = now_sec();
        DiffVerify v_rep = run_and_verify_case(tmp_out, rep_a, 100000, rep_b, 100000);
        double dt = now_sec() - t0;
        printf("5. 100,000 identical repeated lines test: kept=%d, edits=%d, restore=%s, time=%.4fs -> %s\n",
               v_rep.kept, v_rep.deleted + v_rep.inserted,
               (v_rep.orig_match && v_rep.mod_match) ? "OK" : "FAIL", dt,
               (v_rep.kept == 100000 && v_rep.deleted == 0 && v_rep.inserted == 0 && v_rep.orig_match && v_rep.mod_match) ? "PASS" : "FAIL");
        free(rep_a);
        free(rep_b);
    }

    // 6. Main Benchmark: 100,000 lines vs 99,985 lines (clean_document.md line 1010, 1117)
    const int NA = 100000;
    const int NB_EXPECTED = 99985;
    char *pool_a = (char *)malloc((size_t)NA * 12);
    char *pool_x = (char *)malloc(662 * 12);
    const char **big_a = (const char **)malloc((size_t)NA * sizeof(const char *));
    const char **big_b = (const char **)malloc((size_t)NA * sizeof(const char *));

    for (int i = 1; i <= NA; i++) {
        char *p = pool_a + (size_t)(i - 1) * 12;
        snprintf(p, 12, "%d", i);
        big_a[i - 1] = p;
    }
    int nb = 0;
    for (int line_no = 1; line_no <= NA; line_no++) {
        if (line_no % 147 == 0) {
            int k = line_no / 147;
            if (k >= 1 && k <= 676) {
                if (k <= 661) {
                    char *px = pool_x + (size_t)k * 12;
                    snprintf(px, 12, "X%d", k);
                    big_b[nb++] = px;
                }
                continue; // deleted!
            }
        }
        big_b[nb++] = big_a[line_no - 1];
    }

    const char *bench_out = "/home/antigravity/doc_review/exec_a3/diff_bench_out.txt";
    g_diff_out = fopen(bench_out, "wb");
    double t_start = now_sec();
    diffLines(big_a, NA, big_b, nb);
    fflush(g_diff_out);
    double t_elapsed = now_sec() - t_start;
    fclose(g_diff_out);
    g_diff_out = NULL;

    long max_rss = get_max_rss_bytes();
    DiffVerify vb = verify_diff_file(bench_out, big_a, NA, big_b, nb);

    printf("6. 100,000 vs %d Benchmark (expected nb=%d):\n", nb, NB_EXPECTED);
    printf("   LCS (kept lines)     = %d (expected 99,324 -> %s)\n",
           vb.kept, (vb.kept == 99324) ? "EXACT MATCH" : "MISMATCH");
    printf("   Deletions / Inserts  = %d / %d, Total changes = %d (expected 1,337 -> %s)\n",
           vb.deleted, vb.inserted, vb.deleted + vb.inserted,
           (vb.deleted == 676 && vb.inserted == 661 && vb.deleted + vb.inserted == 1337) ? "EXACT MATCH" : "MISMATCH");
    printf("   Exact reconstruction = orig:%s, mod:%s\n",
           vb.orig_match ? "100% MATCH" : "FAIL", vb.mod_match ? "100% MATCH" : "FAIL");
    printf("   Execution time       = %.4f sec (limit: <= 10.0 sec -> %s)\n",
           t_elapsed, (t_elapsed <= 10.0) ? "PASS" : "FAIL");
    printf("   Peak RSS memory      = %ld bytes (%.2f MB) (limit: <= 100,000,000 bytes -> %s)\n",
           max_rss, max_rss / 1e6, (max_rss <= 100000000L) ? "PASS" : "FAIL");

    remove(tmp_out);
    remove(bench_out);
    free(big_a);
    free(big_b);
    free(pool_a);
    free(pool_x);
    return 0;
}
