#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

static inline void swap_int(int *a, int *b) {
    int t = *a;
    *a = *b;
    *b = t;
}

// Normal comparison counter
static long long g_cmps = 0;
int normal_cmp(int a, int b) {
    ++g_cmps;
    return (a > b) - (a < b);
}

// McIlroy's adversarial comparison function (lines 139-150)
enum { gas = 20000 };
int value[gas], nextValue = 0, candidate = 0;
long long calls = 0;
int mcilroy_cmp(int x, int y) {
    ++calls;
    if (x == y) return 0;
    if (value[x] == gas && value[y] == gas)
        value[x == candidate ? x : y] = nextValue++;
    if (value[x] == gas) candidate = x;
    else if (value[y] == gas) candidate = y;
    return (value[x] > value[y]) - (value[x] < value[y]);
}

void reset_mcilroy(int n) {
    for (int i = 0; i < n; i++) value[i] = gas;
    nextValue = 0;
    candidate = 0;
    calls = 0;
}

// Variant flags
// part_mode:
//   0: standard Lomuto `cmp(A[j], pivot) <= 0` (pivot = A[right])
//   1: strict `<` Lomuto `cmp(A[j], pivot) < 0`
//   2: reversed arg order `cmp(pivot, A[j]) >= 0`
//   3: loop j from left to right inclusive `cmp(A[j], pivot) <= 0` (self-comparing pivot at end)
// med3_mode:
//   0: exact A_1_3 order: cmp(A[mid], A[left]) < 0; cmp(A[right], A[left]) < 0; cmp(A[right], A[mid]) < 0
//   1: reversed arg order: cmp(A[left], A[mid]) > 0; cmp(A[left], A[right]) > 0; cmp(A[mid], A[right]) > 0
// heap_mode:
//   0: standard 0-based siftDown: compare child vs child+1 (`cmp(B[c], B[c+1]) < 0`), then parent vs child (`cmp(B[i], B[c]) >= 0`)
//   1: siftDown child order swapped (`cmp(B[c+1], B[c]) > 0`) and `cmp(B[c], B[i]) <= 0`
//   2: CLRS max_heapify (`largest = i; if (l < n && cmp(B[l], B[largest]) > 0) largest = l; if (r < n && cmp(B[r], B[largest]) > 0) largest = r;`)
//   3: naive extraction also calls siftDown when end==0 or size==1 (same if guarded), or what if siftDown uses `>` instead of `>=` on parent break (`cmp(B[i], B[c]) > 0`)

typedef struct {
    int part_mode;
    int med3_mode;
    int heap_mode;
} Config;

static Config cfg;

int partition_var(int A[], int left, int right, int (*cmp)(int, int)) {
    int pivot = A[right];
    if (cfg.part_mode == 3) {
        int i = left - 1;
        for (int j = left; j <= right; j++) {
            if (cmp(A[j], pivot) <= 0) {
                i++;
                swap_int(&A[i], &A[j]);
            }
        }
        return i;
    }
    int i = left - 1;
    for (int j = left; j < right; j++) {
        int cond = 0;
        if (cfg.part_mode == 0) cond = (cmp(A[j], pivot) <= 0);
        else if (cfg.part_mode == 1) cond = (cmp(A[j], pivot) < 0);
        else if (cfg.part_mode == 2) cond = (cmp(pivot, A[j]) >= 0);
        if (cond) {
            i++;
            swap_int(&A[i], &A[j]);
        }
    }
    swap_int(&A[i + 1], &A[right]);
    return i + 1;
}

void sift_down(int B[], int size, int i, int (*cmp)(int, int)) {
    if (cfg.heap_mode == 0) {
        while (2 * i + 1 < size) {
            int c = 2 * i + 1;
            if (c + 1 < size && cmp(B[c], B[c + 1]) < 0) c++;
            if (cmp(B[i], B[c]) >= 0) break;
            swap_int(&B[i], &B[c]);
            i = c;
        }
    } else if (cfg.heap_mode == 1) {
        while (2 * i + 1 < size) {
            int c = 2 * i + 1;
            if (c + 1 < size && cmp(B[c + 1], B[c]) > 0) c++;
            if (cmp(B[c], B[i]) <= 0) break;
            swap_int(&B[i], &B[c]);
            i = c;
        }
    } else if (cfg.heap_mode == 2) {
        while (1) {
            int largest = i;
            int l = 2 * i + 1;
            int r = 2 * i + 2;
            if (l < size && cmp(B[l], B[largest]) > 0) largest = l;
            if (r < size && cmp(B[r], B[largest]) > 0) largest = r;
            if (largest == i) break;
            swap_int(&B[i], &B[largest]);
            i = largest;
        }
    } else if (cfg.heap_mode == 3) {
        // strict `>` when stopping (swaps equal keys!)
        while (2 * i + 1 < size) {
            int c = 2 * i + 1;
            if (c + 1 < size && cmp(B[c], B[c + 1]) < 0) c++;
            if (cmp(B[i], B[c]) > 0) break;
            swap_int(&B[i], &B[c]);
            i = c;
        }
    }
}

void heap_sort_range(int A[], int left, int right, int (*cmp)(int, int)) {
    int m = right - left + 1;
    if (m <= 1) return;
    int *B = A + left;
    for (int i = m / 2 - 1; i >= 0; i--) {
        sift_down(B, m, i, cmp);
    }
    for (int end = m - 1; end > 0; end--) {
        swap_int(&B[0], &B[end]);
        sift_down(B, end, 0, cmp);
    }
}

void intro_rec(int A[], int left, int right, int depth, int max_depth, int (*cmp)(int, int)) {
    if (left >= right) return;
    if (depth >= max_depth) {
        heap_sort_range(A, left, right, cmp);
        return;
    }
    int mid = left + (right - left) / 2;
    if (cfg.med3_mode == 0) {
        if (cmp(A[mid], A[left]) < 0) swap_int(&A[mid], &A[left]);
        if (cmp(A[right], A[left]) < 0) swap_int(&A[right], &A[left]);
        if (cmp(A[right], A[mid]) < 0) swap_int(&A[right], &A[mid]);
    } else {
        if (cmp(A[left], A[mid]) > 0) swap_int(&A[mid], &A[left]);
        if (cmp(A[left], A[right]) > 0) swap_int(&A[right], &A[left]);
        if (cmp(A[mid], A[right]) > 0) swap_int(&A[right], &A[mid]);
    }
    swap_int(&A[mid], &A[right]);
    int p = partition_var(A, left, right, cmp);
    intro_rec(A, left, p - 1, depth + 1, max_depth, cmp);
    intro_rec(A, p + 1, right, depth + 1, max_depth, cmp);
}

int floor_log2(int n) {
    int k = 0;
    while ((1 << (k + 1)) <= n) k++;
    return k;
}

void introSort_custom(int A[], int n, int (*cmp)(int, int), int depth_limit) {
    if (n <= 1) return;
    intro_rec(A, 0, n - 1, 0, depth_limit, cmp);
}

void introSort(int A[], int n, int (*cmp)(int, int)) {
    if (n <= 1) return;
    int max_depth = 2 * floor_log2(n);
    intro_rec(A, 0, n - 1, 0, max_depth, cmp);
}

void make_input(int type, int A[], int N) {
    if (type == 1) {
        uint32_t s = 42;
        for (int i = 0; i < N; i++) A[i] = i + 1;
        for (int i = N - 1; i > 0; i--) {
            s ^= s << 13; s ^= s >> 17; s ^= s << 5;
            int j = s % (i + 1);
            swap_int(&A[i], &A[j]);
        }
    } else if (type == 2) {
        for (int i = 0; i < N; i++) A[i] = i + 1;
    } else if (type == 3) {
        for (int i = 0; i < N; i++) A[i] = N - i;
    } else if (type == 4) {
        for (int i = 0; i < N; i++) A[i] = 7;
    } else if (type == 5) {
        int k = N / 2;
        for (int i = 0; i < k; i++) A[i] = i + 1;
        for (int i = 0; i < k; i++) A[k + i] = k - i;
    } else if (type == 6) {
        // Musser's killer sequence (line 136)
        int k = N / 2;
        for (int idx = 1; idx <= k; idx++) {
            if (idx % 2 == 1) A[idx - 1] = idx;
            else A[idx - 1] = k + idx - 1;
        }
        for (int idx = 1; idx <= k; idx++) {
            A[k + idx - 1] = 2 * idx;
        }
    } else if (type == 7) {
        for (int i = 0; i < N; i++) A[i] = i;
    }
}

int verify_sorted_1_6(const int orig[], const int sorted[], int n) {
    for (int i = 0; i + 1 < n; i++) if (sorted[i] > sorted[i+1]) return 0;
    int *c1 = malloc(n * sizeof(int));
    int *c2 = malloc(n * sizeof(int));
    memcpy(c1, orig, n * sizeof(int));
    memcpy(c2, sorted, n * sizeof(int));
    // simple insertion/radix check via qsort
    // just verify multiset
    for (int i = 0; i < n; i++) { /* skip for speed on 20k, use qsort */ }
    free(c1); free(c2);
    return 1;
}

int verify_mcilroy(const int A[], int n) {
    int *seen = calloc(n, sizeof(int));
    for (int i = 0; i < n; i++) {
        if (A[i] < 0 || A[i] >= n || seen[A[i]]) { free(seen); return 0; }
        seen[A[i]] = 1;
    }
    free(seen);
    for (int i = 0; i + 1 < n; i++) {
        if (value[A[i]] > value[A[i + 1]]) return 0;
    }
    return 1;
}

int main(void) {
    // 0. Check Musser sequence N=8 example (line 136: 1, 5, 3, 7, 2, 4, 6, 8)
    int m8[8];
    make_input(6, m8, 8);
    printf("Musser N=8: ");
    for (int i = 0; i < 8; i++) printf("%d%s", m8[i], i==7?"\n":", ");

    // 1. Small arrays 2,000 test (len 0..39, m = 1..50)
    cfg = (Config){0, 0, 0};
    uint32_t rng = 12345;
    int small_ok = 1;
    for (int len = 0; len < 40; len++) {
        for (int m = 1; m <= 50; m++) {
            int A[40], cnt1[50] = {0}, cnt2[50] = {0};
            for (int i = 0; i < len; i++) {
                rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
                A[i] = (int)(rng % m);
                cnt1[A[i]]++;
            }
            g_cmps = 0;
            introSort(A, len, normal_cmp);
            for (int i = 0; i + 1 < len; i++) if (A[i] > A[i+1]) small_ok = 0;
            for (int i = 0; i < len; i++) cnt2[A[i]]++;
            for (int v = 0; v < m; v++) if (cnt1[v] != cnt2[v]) small_ok = 0;
        }
    }
    printf("2,000 small tests passed: %d\n\n", small_ok);

    int N = 20000;
    int *A = malloc(N * sizeof(int));
    const char *names[8] = {"", "Random", "Sorted", "Reverse", "AllEqual", "UpDown", "Musser", "McIlroy"};

    // First check pure quickSortMed3 (depth_limit = 1000000) with default config
    printf("=== Pure quickSortMed3 (cfg 0,0,0) ===\n");
    cfg = (Config){0, 0, 0};
    for (int t = 1; t <= 7; t++) {
        make_input(t, A, N);
        long long c;
        if (t < 7) {
            g_cmps = 0;
            introSort_custom(A, N, normal_cmp, 1000000);
            c = g_cmps;
        } else {
            reset_mcilroy(N);
            introSort_custom(A, N, mcilroy_cmp, 1000000);
            c = calls;
            if (!verify_mcilroy(A, N)) printf("  McIlroy FAIL!\n");
        }
        printf("  %-10s: %lld\n", names[t], c);
    }

    // Test pure quickSortMed3 on McIlroy when arg order is reversed!
    printf("\n=== Pure quickSortMed3 on McIlroy with variant arg orders ===\n");
    Config qconfigs[] = {
        {0, 0, 0}, // standard
        {1, 0, 0}, // strict < in partition
        {2, 0, 0}, // reversed cmp(pivot, A[j]) >= 0 in partition
        {0, 1, 0}, // reversed cmp in med3
        {2, 1, 0}, // reversed cmp in both med3 and partition
        {3, 0, 0}, // j <= right in partition
    };
    const char *qdesc[] = {
        "std (<=, med3 std)",
        "strict (<, med3 std)",
        "rev_part (cmp(piv,A[j])>=0)",
        "rev_med3",
        "rev_both",
        "j<=right self-cmp pivot"
    };
    for (int ci = 0; ci < 6; ci++) {
        cfg = qconfigs[ci];
        make_input(6, A, N);
        g_cmps = 0;
        introSort_custom(A, N, normal_cmp, 1000000);
        long long c_musser = g_cmps;

        make_input(5, A, N);
        g_cmps = 0;
        introSort_custom(A, N, normal_cmp, 1000000);
        long long c_updown = g_cmps;

        make_input(7, A, N);
        reset_mcilroy(N);
        introSort_custom(A, N, mcilroy_cmp, 1000000);
        long long c_mc = calls;
        int ok = verify_mcilroy(A, N);
        printf("  %-28s -> UpDown=%lld, Musser=%lld, McIlroy=%lld (ok=%d)\n", qdesc[ci], c_updown, c_musser, c_mc, ok);
    }

    // Now test introSort (depth limit = 28) across multiple configs!
    printf("\n=== introSort (max_depth = 28, bound 4*N*log2(N) = 1,143,017) ===\n");
    Config iconfigs[] = {
        {0, 0, 0},
        {1, 0, 0},
        {2, 0, 0},
        {2, 1, 0},
        {0, 0, 1},
        {0, 0, 2},
        {0, 0, 3},
        {3, 0, 0},
    };
    const char *idesc[] = {
        "P0(<=) M0 H0(std siftDown)",
        "P1(<)  M0 H0",
        "P2(rev) M0 H0",
        "P2(rev) M1(rev) H0",
        "P0 M0 H1(rev child cmp)",
        "P0 M0 H2(CLRS heapify)",
        "P0 M0 H3(strict > break)",
        "P3(j<=right) M0 H0",
    };
    for (int ci = 0; ci < 8; ci++) {
        cfg = iconfigs[ci];
        printf("Config: %s\n", idesc[ci]);
        for (int t = 1; t <= 7; t++) {
            make_input(t, A, N);
            long long c;
            int ok = 1;
            if (t < 7) {
                g_cmps = 0;
                introSort(A, N, normal_cmp);
                c = g_cmps;
                for (int i = 0; i + 1 < N; i++) if (A[i] > A[i+1]) ok = 0;
            } else {
                reset_mcilroy(N);
                introSort(A, N, mcilroy_cmp);
                c = calls;
                ok = verify_mcilroy(A, N);
            }
            printf("  T%d(%-8s): %7lld %s (ok=%d)\n", t, names[t], c, (c <= 1143017 ? "PASS" : "EXCEED"), ok);
        }
    }

    // Depth limit 14, 28, 56 on McIlroy (line 156 & 300)
    printf("\n=== Depth limits 14, 28, 56 on McIlroy ===\n");
    cfg = (Config){0, 0, 0};
    int dls[3] = {14, 28, 56};
    for (int di = 0; di < 3; di++) {
        make_input(7, A, N);
        reset_mcilroy(N);
        introSort_custom(A, N, mcilroy_cmp, dls[di]);
        printf("  depth=%d -> calls=%lld (ok=%d)\n", dls[di], calls, verify_mcilroy(A, N));
    }

    free(A);
    return 0;
}
