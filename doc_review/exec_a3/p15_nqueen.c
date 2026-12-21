#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <pthread.h>
#include <time.h>

static double now_sec(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec * 1e-9;
}

// 1. Array-based solver for small N validation
static uint64_t arr_sol, arr_vis;
static int arr_col[32], arr_d1[64], arr_d2[64];

static void dfs_array(int row, int n) {
    arr_vis++;
    if (row == n) {
        arr_sol++;
        return;
    }
    for (int c = 0; c < n; c++) {
        if (!arr_col[c] && !arr_d1[row + c] && !arr_d2[row - c + n]) {
            arr_col[c] = arr_d1[row + c] = arr_d2[row - c + n] = 1;
            dfs_array(row + 1, n);
            arr_col[c] = arr_d1[row + c] = arr_d2[row - c + n] = 0;
        }
    }
}

// 2. Baseline bitmask solver
typedef struct {
    uint64_t sol;
    uint64_t vis;
} CountPair;

static void dfs_bitmask(uint32_t mask, uint32_t cols, uint32_t ld, uint32_t rd,
                        uint64_t *sol, uint64_t *vis) {
    (*vis)++;
    if (cols == mask) {
        (*sol)++;
        return;
    }
    uint32_t avail = mask & ~(cols | ld | rd);
    while (avail) {
        uint32_t bit = avail & -avail;
        avail -= bit;
        dfs_bitmask(mask, cols | bit, (ld | bit) << 1, (rd | bit) >> 1, sol, vis);
    }
}

static CountPair solve_baseline(int n) {
    CountPair res = {0, 0};
    uint32_t mask = (n == 32) ? 0xFFFFFFFFu : ((1u << n) - 1u);
    dfs_bitmask(mask, 0, 0, 0, &res.sol, &res.vis);
    return res;
}

// 3. First-row symmetry solver (single-threaded)
typedef struct {
    uint64_t sol;
    uint64_t vis;
    uint64_t mid_sol;
    uint64_t mid_vis;
} SymResult;

static SymResult solve_symmetry(int n, bool bug_double_mid) {
    SymResult res = {0, 0, 0, 0};
    uint32_t mask = (1u << n) - 1u;
    res.vis = 1; // empty board counted once!
    if (n == 0) {
        res.sol = 1;
        return res;
    }
    int half = n / 2;
    for (int c = 0; c < half; c++) {
        uint32_t bit = 1u << c;
        uint64_t s = 0, v = 0;
        dfs_bitmask(mask, bit, bit << 1, bit >> 1, &s, &v);
        res.sol += 2 * s;
        res.vis += v;
    }
    if (n % 2 == 1) {
        uint32_t bit = 1u << half;
        uint64_t s = 0, v = 0;
        dfs_bitmask(mask, bit, bit << 1, bit >> 1, &s, &v);
        res.mid_sol = s;
        res.mid_vis = v;
        res.sol += bug_double_mid ? (2 * s) : s;
        res.vis += v;
    }
    return res;
}

// 4. Parallel pthread solver splitting at first two rows (c0, c1)
typedef struct {
    uint32_t cols;
    uint32_t ld;
    uint32_t rd;
    uint64_t mult; // 2 for left-half c0, 1 for middle c0
    uint64_t sol;
    uint64_t vis;
} SubTask;

typedef struct {
    int n;
    uint32_t mask;
    SubTask *tasks;
    int num_tasks;
    int *next_idx;
    pthread_mutex_t *mtx;
    uint64_t thread_vis;
    int tasks_done;
} WorkerArg;

static void *worker_fn(void *arg_ptr) {
    WorkerArg *w = (WorkerArg *)arg_ptr;
    while (1) {
        int idx;
        pthread_mutex_lock(w->mtx);
        idx = (*w->next_idx)++;
        pthread_mutex_unlock(w->mtx);
        if (idx >= w->num_tasks) break;

        uint64_t s = 0, v = 0;
        SubTask *t = &w->tasks[idx];
        dfs_bitmask(w->mask, t->cols, t->ld, t->rd, &s, &v);
        t->sol = s;
        t->vis = v;
        w->thread_vis += v;
        w->tasks_done++;
    }
    return NULL;
}

static CountPair solve_parallel(int n, int num_threads, uint64_t *per_thread_vis_out) {
    if (n == 1) {
        if (per_thread_vis_out) per_thread_vis_out[0] = 2;
        return (CountPair){1, 2};
    }
    uint32_t mask = (1u << n) - 1u;
    uint64_t common_vis = 1; // empty board (row 0)

    SubTask tasks[1024];
    int ntasks = 0;
    int half = n / 2;
    int limit = (n % 2 == 1) ? (half + 1) : half;

    for (int c0 = 0; c0 < limit; c0++) {
        uint64_t mult = (c0 < half) ? 2 : 1;
        uint32_t bit0 = 1u << c0;
        uint32_t cols1 = bit0;
        uint32_t ld1 = (bit0 << 1) & mask;
        uint32_t rd1 = (bit0 >> 1) & mask;
        common_vis++; // row 1 state (c0 placed) counted exactly once!

        uint32_t avail1 = mask & ~(cols1 | ld1 | rd1);
        while (avail1) {
            uint32_t bit1 = avail1 & -avail1;
            avail1 -= bit1;
            tasks[ntasks].cols = cols1 | bit1;
            tasks[ntasks].ld = (ld1 | bit1) << 1;
            tasks[ntasks].rd = (rd1 | bit1) >> 1;
            tasks[ntasks].mult = mult;
            tasks[ntasks].sol = 0;
            tasks[ntasks].vis = 0;
            ntasks++;
        }
    }

    int next_idx = 0;
    pthread_mutex_t mtx = PTHREAD_MUTEX_INITIALIZER;
    pthread_t tids[16];
    WorkerArg args[16];
    for (int t = 0; t < num_threads; t++) {
        args[t].n = n;
        args[t].mask = mask;
        args[t].tasks = tasks;
        args[t].num_tasks = ntasks;
        args[t].next_idx = &next_idx;
        args[t].mtx = &mtx;
        args[t].thread_vis = 0;
        args[t].tasks_done = 0;
        pthread_create(&tids[t], NULL, worker_fn, &args[t]);
    }
    for (int t = 0; t < num_threads; t++) {
        pthread_join(tids[t], NULL);
        if (per_thread_vis_out) per_thread_vis_out[t] = args[t].thread_vis;
    }
    pthread_mutex_destroy(&mtx);

    CountPair total = {0, common_vis};
    for (int i = 0; i < ntasks; i++) {
        total.sol += tasks[i].sol * tasks[i].mult;
        total.vis += tasks[i].vis;
    }
    return total;
}

static int cmp_double(const void *a, const void *b) {
    double da = *(const double *)a, db = *(const double *)b;
    return (da > db) - (da < db);
}

static const uint64_t EXPECTED_SOL[19] = {
    1,
    1, 0, 0, 2, 10, 4, 40, 92, 352,
    724, 2680, 14200, 73712, 365596, 2279184, 14772512, 95815104, 666090624ULL
};

int main(void) {
    printf("=== Project 15: N-Queen Speed Competition Verification ===\n");

    // 1. Validate N = 1..14: Array (1..12), Baseline, Symmetry, Parallel(4), and Symmetry Visited Ratio
    printf("\n1. N = 1..14 Solutions, Visited States, Symmetry Ratio, and Bug Test:\n");
    printf("   N | Solutions | Base Visited | Sym Visited | Ratio(%%) | Mid(sol/vis) | Bug2xMid\n");
    bool all_1_14_ok = true;
    bool ratio_8_14_ok = true;
    for (int n = 1; n <= 14; n++) {
        CountPair base = solve_baseline(n);
        SymResult sym = solve_symmetry(n, false);
        SymResult bug = solve_symmetry(n, true);
        CountPair par4 = solve_parallel(n, 4, NULL);

        bool arr_ok = true;
        if (n <= 12) {
            arr_sol = arr_vis = 0;
            memset(arr_col, 0, sizeof(arr_col));
            memset(arr_d1, 0, sizeof(arr_d1));
            memset(arr_d2, 0, sizeof(arr_d2));
            dfs_array(0, n);
            if (arr_sol != base.sol || arr_vis != base.vis) arr_ok = false;
        }

        double ratio = 100.0 * (double)sym.vis / (double)base.vis;
        if (base.sol != EXPECTED_SOL[n] || sym.sol != EXPECTED_SOL[n] ||
            par4.sol != EXPECTED_SOL[n] || par4.vis != sym.vis || !arr_ok) {
            all_1_14_ok = false;
        }
        if (n >= 8 && n <= 14 && ratio > 65.0) ratio_8_14_ok = false;

        printf("  %2d | %9llu | %12llu | %11llu | %7.2f%% | %5llu/%-6llu | %8llu%s\n",
               n,
               (unsigned long long)sym.sol,
               (unsigned long long)base.vis,
               (unsigned long long)sym.vis,
               ratio,
               (unsigned long long)sym.mid_sol,
               (unsigned long long)sym.mid_vis,
               (unsigned long long)bug.sol,
               (bug.sol != sym.sol) ? " (WRONG)" : "");
    }
    printf("   -> N=1..14 exact match (array/base/sym/par4): %s\n", all_1_14_ok ? "PASS" : "FAIL");
    printf("   -> N=8..14 symmetry visited <= 65%%: %s\n", ratio_8_14_ok ? "PASS" : "FAIL");

    // 2. N = 14 repeated 10 times benchmark
    printf("\n2. N = 14 Timing Benchmark (10 runs each: median [min ~ max]):\n");
    double t_base[10], t_sym[10], t_p1[10], t_p2[10], t_p4[10];
    for (int r = 0; r < 10; r++) {
        double s = now_sec(); solve_baseline(14); t_base[r] = now_sec() - s;
        s = now_sec(); solve_symmetry(14, false); t_sym[r] = now_sec() - s;
        s = now_sec(); solve_parallel(14, 1, NULL); t_p1[r] = now_sec() - s;
        s = now_sec(); solve_parallel(14, 2, NULL); t_p2[r] = now_sec() - s;
        s = now_sec(); solve_parallel(14, 4, NULL); t_p4[r] = now_sec() - s;
    }
    qsort(t_base, 10, sizeof(double), cmp_double);
    qsort(t_sym, 10, sizeof(double), cmp_double);
    qsort(t_p1, 10, sizeof(double), cmp_double);
    qsort(t_p2, 10, sizeof(double), cmp_double);
    qsort(t_p4, 10, sizeof(double), cmp_double);
    printf("   Baseline (1T) : median %.4fs [%.4fs ~ %.4fs]\n", 0.5*(t_base[4]+t_base[5]), t_base[0], t_base[9]);
    printf("   Symmetry (1T) : median %.4fs [%.4fs ~ %.4fs]\n", 0.5*(t_sym[4]+t_sym[5]), t_sym[0], t_sym[9]);
    printf("   Parallel (1T) : median %.4fs [%.4fs ~ %.4fs]\n", 0.5*(t_p1[4]+t_p1[5]), t_p1[0], t_p1[9]);
    printf("   Parallel (2T) : median %.4fs [%.4fs ~ %.4fs]\n", 0.5*(t_p2[4]+t_p2[5]), t_p2[0], t_p2[9]);
    printf("   Parallel (4T) : median %.4fs [%.4fs ~ %.4fs]\n", 0.5*(t_p4[4]+t_p4[5]), t_p4[0], t_p4[9]);

    // 3. N = 15, 16, 17 verification (with 1, 2, 4 threads for N=17!)
    printf("\n3. N = 15, 16, 17 Verification:\n");
    for (int n = 15; n <= 16; n++) {
        double s = now_sec();
        CountPair p4 = solve_parallel(n, 4, NULL);
        double dt = now_sec() - s;
        printf("   N = %d (4T): sol = %llu (expected %llu, %s), sym_vis = %llu, time = %.3fs\n",
               n, (unsigned long long)p4.sol, (unsigned long long)EXPECTED_SOL[n],
               (p4.sol == EXPECTED_SOL[n]) ? "MATCH" : "FAIL",
               (unsigned long long)p4.vis, dt);
    }

    int thread_counts[3] = {4, 2, 1};
    for (int k = 0; k < 3; k++) {
        int nt = thread_counts[k];
        uint64_t tvis[16] = {0};
        double s = now_sec();
        CountPair p = solve_parallel(17, nt, tvis);
        double dt = now_sec() - s;
        printf("   N = 17 (%dT): sol = %llu (%s), vis = %llu (doc: 4276033037 -> %s), time = %.3fs\n",
               nt,
               (unsigned long long)p.sol,
               (p.sol == 95815104ULL) ? "MATCH" : "FAIL",
               (unsigned long long)p.vis,
               (p.vis == 4276033037ULL) ? "EXACT MATCH" : "DIFF",
               dt);
        printf("     Per-thread visited:");
        for (int t = 0; t < nt; t++) printf(" T%d=%llu", t, (unsigned long long)tvis[t]);
        printf("\n");
    }
    // Also verify single-threaded direct solve_symmetry(17) matches parallel(17)!
    {
        double s = now_sec();
        SymResult sym17 = solve_symmetry(17, false);
        double dt = now_sec() - s;
        printf("   N = 17 (direct Sym 1T): sol = %llu, vis = %llu (mid_sol=%llu, mid_vis=%llu), time = %.3fs\n",
               (unsigned long long)sym17.sol, (unsigned long long)sym17.vis,
               (unsigned long long)sym17.mid_sol, (unsigned long long)sym17.mid_vis, dt);
    }

    return 0;
}
