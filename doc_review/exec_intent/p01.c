#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <time.h>

unsigned int hash31_seed(const char* s, unsigned int init) {
    unsigned int h = init;
    while (*s) {
        h = h * 31 + (unsigned char)*s++;
    }
    return h;
}

unsigned int hash31(const char* s) {
    return hash31_seed(s, 0);
}

unsigned int fnv1a_seed(const char* s, unsigned int init) {
    unsigned int h = init;
    while (*s) {
        h ^= (unsigned char)*s++;
        h *= 16777619u;
    }
    return h;
}

unsigned int fnv1a(const char* s) {
    return fnv1a_seed(s, 2166136261u);
}

// Fast open-addressing table for 6-char block collision search
#define HT_SIZE (1 << 19)
#define HT_MASK (HT_SIZE - 1)
static uint32_t ht_key[HT_SIZE];
static uint32_t ht_val[HT_SIZE];
static int ht_gen[HT_SIZE];

static uint32_t xorshift32(uint32_t *state) {
    uint32_t x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

static void idx_to_block6(uint32_t idx, char out[7]) {
    for (int i = 5; i >= 0; i--) {
        out[i] = (char)('a' + (idx % 26));
        idx /= 26;
    }
    out[6] = '\0';
}

static int cmp_str_ptr(const void *a, const void *b) {
    const char *sa = *(const char * const *)a;
    const char *sb = *(const char * const *)b;
    return strcmp(sa, sb);
}

static int cmp_u32(const void *a, const void *b) {
    uint32_t x = *(const uint32_t *)a;
    uint32_t y = *(const uint32_t *)b;
    return (x > y) - (x < y);
}

int main(void) {
    struct timespec t0, t1;

    // 1. hash31 list generation (32,768 strings of length 30 using "Aa" and "BB")
    clock_gettime(CLOCK_MONOTONIC, &t0);
    int N31 = 32768;
    char **list31 = malloc(N31 * sizeof(char *));
    for (int mask = 0; mask < N31; mask++) {
        list31[mask] = malloc(31);
        for (int b = 0; b < 15; b++) {
            if ((mask >> b) & 1) {
                list31[mask][2*b] = 'A';
                list31[mask][2*b+1] = 'a';
            } else {
                list31[mask][2*b] = 'B';
                list31[mask][2*b+1] = 'B';
            }
        }
        list31[mask][30] = '\0';
    }
    clock_gettime(CLOCK_MONOTONIC, &t1);
    double dt31 = (t1.tv_sec - t0.tv_sec) + (t1.tv_nsec - t0.tv_nsec) * 1e-9;

    // 2. fnv1a list generation (15 stages of 6-char blocks -> 32,768 strings of length 90)
    clock_gettime(CLOCK_MONOTONIC, &t0);
    char blocks[15][2][7];
    uint32_t cur_h = 2166136261u;
    uint32_t rng = 123456789u;
    for (int stage = 0; stage < 15; stage++) {
        int gen = stage + 1;
        while (1) {
            uint32_t idx = xorshift32(&rng) % 308915776u; // 26^6
            char buf[7];
            idx_to_block6(idx, buf);
            uint32_t h = fnv1a_seed(buf, cur_h);
            uint32_t pos = (h * 2654435761u) & HT_MASK;
            int found = 0;
            while (ht_gen[pos] == gen) {
                if (ht_key[pos] == h) {
                    if (ht_val[pos] != idx) {
                        idx_to_block6(ht_val[pos], blocks[stage][0]);
                        memcpy(blocks[stage][1], buf, 7);
                        cur_h = h;
                        found = 1;
                    }
                    break;
                }
                pos = (pos + 1) & HT_MASK;
            }
            if (found) break;
            if (ht_gen[pos] != gen) {
                ht_gen[pos] = gen;
                ht_key[pos] = h;
                ht_val[pos] = idx;
            }
        }
    }
    int Nfnv = 32768;
    char **list_fnv = malloc(Nfnv * sizeof(char *));
    for (int mask = 0; mask < Nfnv; mask++) {
        list_fnv[mask] = malloc(91);
        for (int b = 0; b < 15; b++) {
            int pick = (mask >> b) & 1;
            memcpy(list_fnv[mask] + 6 * b, blocks[b][pick], 6);
        }
        list_fnv[mask][90] = '\0';
    }
    clock_gettime(CLOCK_MONOTONIC, &t1);
    double dtfnv = (t1.tv_sec - t0.tv_sec) + (t1.tv_nsec - t0.tv_nsec) * 1e-9;

    printf("hash31 gen time: %.6f s, fnv1a gen time: %.6f s (total %.6f s)\n", dt31, dtfnv, dt31 + dtfnv);

    // Verify list31
    qsort(list31, N31, sizeof(char *), cmp_str_ptr);
    int uniq31 = 1;
    for (int i = 1; i < N31; i++) if (strcmp(list31[i], list31[i-1]) != 0) uniq31++;
    uint32_t h31_0 = hash31(list31[0]);
    int same31 = 1;
    for (int i = 1; i < N31; i++) if (hash31(list31[i]) != h31_0) same31 = 0;
    printf("hash31: total=%d, uniq=%d, all_same_hash=%d (hash=%u)\n", N31, uniq31, same31, h31_0);

    // Verify list_fnv
    qsort(list_fnv, Nfnv, sizeof(char *), cmp_str_ptr);
    int uniq_fnv = 1;
    for (int i = 1; i < Nfnv; i++) if (strcmp(list_fnv[i], list_fnv[i-1]) != 0) uniq_fnv++;
    uint32_t hfnv_0 = fnv1a(list_fnv[0]);
    int same_fnv = 1;
    for (int i = 1; i < Nfnv; i++) if (fnv1a(list_fnv[i]) != hfnv_0) same_fnv = 0;
    printf("fnv1a: total=%d, uniq=%d, all_same_hash=%d (hash=%u, expected=%u)\n", Nfnv, uniq_fnv, same_fnv, hfnv_0, cur_h);

    // Seed + 1 experiment (line 87)
    uint32_t *hashes_s1 = malloc(Nfnv * sizeof(uint32_t));
    for (int i = 0; i < Nfnv; i++) hashes_s1[i] = hash31_seed(list31[i], 1u);
    qsort(hashes_s1, N31, sizeof(uint32_t), cmp_u32);
    int u_h31_s1 = 1;
    for (int i = 1; i < N31; i++) if (hashes_s1[i] != hashes_s1[i-1]) u_h31_s1++;

    for (int i = 0; i < Nfnv; i++) hashes_s1[i] = fnv1a_seed(list_fnv[i], 2166136262u);
    qsort(hashes_s1, Nfnv, sizeof(uint32_t), cmp_u32);
    int u_fnv_s1 = 1;
    for (int i = 1; i < Nfnv; i++) if (hashes_s1[i] != hashes_s1[i-1]) u_fnv_s1++;
    printf("init+1 distinct hashes: hash31=%d, fnv1a=%d\n", u_h31_s1, u_fnv_s1);

    // 4-letter and 5-letter lowercase exhaustive check for fnv1a (line 86)
    clock_gettime(CLOCK_MONOTONIC, &t0);
    int n4 = 26 * 26 * 26 * 26;
    uint32_t *h4 = malloc(n4 * sizeof(uint32_t));
    int idx = 0;
    for (int a = 0; a < 26; a++) {
        uint32_t ha = (2166136261u ^ ('a' + a)) * 16777619u;
        for (int b = 0; b < 26; b++) {
            uint32_t hb = (ha ^ ('a' + b)) * 16777619u;
            for (int c = 0; c < 26; c++) {
                uint32_t hc = (hb ^ ('a' + c)) * 16777619u;
                for (int d = 0; d < 26; d++) {
                    h4[idx++] = (hc ^ ('a' + d)) * 16777619u;
                }
            }
        }
    }
    qsort(h4, n4, sizeof(uint32_t), cmp_u32);
    int u4 = 1;
    for (int i = 1; i < n4; i++) if (h4[i] != h4[i-1]) u4++;

    int n5 = n4 * 26;
    uint32_t *h5 = malloc(n5 * sizeof(uint32_t));
    idx = 0;
    for (int a = 0; a < 26; a++) {
        uint32_t ha = (2166136261u ^ ('a' + a)) * 16777619u;
        for (int b = 0; b < 26; b++) {
            uint32_t hb = (ha ^ ('a' + b)) * 16777619u;
            for (int c = 0; c < 26; c++) {
                uint32_t hc = (hb ^ ('a' + c)) * 16777619u;
                for (int d = 0; d < 26; d++) {
                    uint32_t hd = (hc ^ ('a' + d)) * 16777619u;
                    for (int e = 0; e < 26; e++) {
                        h5[idx++] = (hd ^ ('a' + e)) * 16777619u;
                    }
                }
            }
        }
    }
    qsort(h5, n5, sizeof(uint32_t), cmp_u32);
    int u5 = 1;
    for (int i = 1; i < n5; i++) if (h5[i] != h5[i-1]) u5++;
    clock_gettime(CLOCK_MONOTONIC, &t1);
    double dt45 = (t1.tv_sec - t0.tv_sec) + (t1.tv_nsec - t0.tv_nsec) * 1e-9;
    printf("4-letter: total=%d, distinct_hashes=%d\n", n4, u4);
    printf("5-letter: total=%d, distinct_hashes=%d (4+5 check time: %.3f s)\n", n5, u5, dt45);

    return 0;
}
