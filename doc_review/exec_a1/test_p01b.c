#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <time.h>

unsigned int fnv1a(const char* s) {
    unsigned int h = 2166136261u;
    while (*s) {
        h ^= (unsigned char)*s++;
        h *= 16777619u;
    }
    return h;
}

unsigned int fnv1a_seed(const char* s, unsigned int h) {
    while (*s) {
        h ^= (unsigned char)*s++;
        h *= 16777619u;
    }
    return h;
}

unsigned int fnv1a_block6(const char b[6], unsigned int h) {
    for (int i = 0; i < 6; i++) {
        h ^= (unsigned char)b[i];
        h *= 16777619u;
    }
    return h;
}

int cmp_str(const void* a, const void* b) {
    return strcmp(*(const char**)a, *(const char**)b);
}

int cmp_u32(const void* a, const void* b) {
    unsigned int x = *(const unsigned int*)a;
    unsigned int y = *(const unsigned int*)b;
    return (x > y) - (x < y);
}

size_t count_distinct_u32(unsigned int* arr, size_t n) {
    if (n == 0) return 0;
    qsort(arr, n, sizeof(unsigned int), cmp_u32);
    size_t cnt = 1;
    for (size_t i = 1; i < n; i++) {
        if (arr[i] != arr[i - 1]) cnt++;
    }
    return cnt;
}

size_t count_distinct_str(char** arr, size_t n) {
    if (n == 0) return 0;
    qsort(arr, n, sizeof(char*), cmp_str);
    size_t cnt = 1;
    for (size_t i = 1; i < n; i++) {
        if (strcmp(arr[i], arr[i - 1]) != 0) cnt++;
    }
    return cnt;
}

// 세대 번호(gen) 기법으로 memset 없이 초고속 해시 테이블 초기화
#define HT_BITS 19
#define HT_SIZE (1u << HT_BITS) // 524,288 slots
typedef struct {
    unsigned int hash;
    uint32_t code;
    uint32_t gen;
} Entry;

static Entry ht[HT_SIZE];
static uint32_t cur_gen = 0;

void decode_block6(uint32_t idx, char out[7]) {
    for (int i = 5; i >= 0; i--) {
        out[i] = 'a' + (idx % 26);
        idx /= 26;
    }
    out[6] = '\0';
}

uint64_t rng_state = 88172645463325252ull;
static inline uint64_t xorshift64(void) {
    uint64_t x = rng_state;
    x ^= x << 13;
    x ^= x >> 7;
    x ^= x << 17;
    return rng_state = x;
}

int find_block6_pair_rand(unsigned int init_h, char b0[7], char b1[7], unsigned int* next_h, uint32_t* tries_out) {
    cur_gen++;
    for (uint32_t step = 0; step < 350000u; step++) {
        uint32_t idx = (uint32_t)(xorshift64() % 308915776ull);
        char tmp[6];
        uint32_t x = idx;
        unsigned int h = init_h;
        // decode forward or backward consistently: let's use decode_block6
        for (int i = 5; i >= 0; i--) {
            tmp[i] = 'a' + (x % 26);
            x /= 26;
        }
        for (int i = 0; i < 6; i++) {
            h ^= (unsigned char)tmp[i];
            h *= 16777619u;
        }
        uint32_t pos = (h ^ (h >> 15)) & (HT_SIZE - 1);
        int dup = 0;
        while (ht[pos].gen == cur_gen) {
            if (ht[pos].code == idx) {
                dup = 1;
                break;
            }
            if (ht[pos].hash == h) {
                decode_block6(ht[pos].code, b0);
                memcpy(b1, tmp, 6);
                b1[6] = '\0';
                *next_h = h;
                *tries_out = step + 1;
                return 1;
            }
            pos = (pos + 1) & (HT_SIZE - 1);
        }
        if (!dup) {
            ht[pos].gen = cur_gen;
            ht[pos].hash = h;
            ht[pos].code = idx;
        }
    }
    return 0;
}

// 사전순 탐색에서 첫 충돌이 몇 번째에 나오는지 확인
void check_first_lex_collision6(unsigned int init_h) {
    // 큰 해시 테이블 (2^22 = 4,194,304)
    size_t big_sz = 1u << 22;
    uint32_t* big_h = malloc(big_sz * sizeof(uint32_t));
    uint32_t* big_c = malloc(big_sz * sizeof(uint32_t));
    memset(big_c, 0, big_sz * sizeof(uint32_t));
    for (uint32_t idx = 0; idx < 3000000u; idx++) {
        char tmp[7];
        decode_block6(idx, tmp);
        unsigned int h = fnv1a_block6(tmp, init_h);
        size_t pos = (h ^ (h >> 15)) & (big_sz - 1);
        while (big_c[pos] != 0) {
            if (big_h[pos] == h) {
                char prev[7];
                decode_block6(big_c[pos] - 1, prev);
                printf("사전순 6글자 첫 충돌: idx=%u (\"%s\" vs \"%s\", h=%u)\n",
                       idx + 1, prev, tmp, h);
                free(big_h);
                free(big_c);
                return;
            }
            pos = (pos + 1) & (big_sz - 1);
        }
        big_h[pos] = h;
        big_c[pos] = idx + 1;
    }
    printf("사전순 3,000,000개 내 충돌 없음\n");
    free(big_h);
    free(big_c);
}

int main(void) {
    check_first_lex_collision6(2166136261u);

    const size_t N = 1u << 15; // 32,768
    char** list_fnv = malloc(N * sizeof(char*));
    for (size_t i = 0; i < N; i++) list_fnv[i] = malloc(91);
    unsigned int* hashes_fnv = malloc(N * sizeof(unsigned int));

    for (int trial = 1; trial <= 10; trial++) {
        rng_state = 1000003ull * trial + 12345ull;
        struct timespec t0, t1;
        clock_gettime(CLOCK_MONOTONIC, &t0);

        char blocks[15][2][7];
        unsigned int ch = 2166136261u;
        uint64_t tot_tries = 0;
        for (int stage = 0; stage < 15; stage++) {
            uint32_t tries = 0;
            unsigned int nh = 0;
            if (!find_block6_pair_rand(ch, blocks[stage][0], blocks[stage][1], &nh, &tries)) {
                printf("Trial %d stage %d failed!\n", trial, stage);
                return 1;
            }
            ch = nh;
            tot_tries += tries;
        }
        for (size_t mask = 0; mask < N; mask++) {
            for (int b = 0; b < 15; b++) {
                int bit = (mask >> b) & 1;
                memcpy(list_fnv[mask] + 6 * b, blocks[b][bit], 6);
            }
            list_fnv[mask][90] = '\0';
        }
        clock_gettime(CLOCK_MONOTONIC, &t1);
        double ms_gen = (t1.tv_sec - t0.tv_sec) * 1000.0 + (t1.tv_nsec - t0.tv_nsec) / 1e6;

        for (size_t i = 0; i < N; i++) hashes_fnv[i] = fnv1a(list_fnv[i]);
        size_t dh0 = count_distinct_u32(hashes_fnv, N);
        size_t ds0 = count_distinct_str(list_fnv, N);
        for (size_t i = 0; i < N; i++) hashes_fnv[i] = fnv1a_seed(list_fnv[i], 2166136262u);
        size_t dh_plus1 = count_distinct_u32(hashes_fnv, N);

        printf("Trial %2d | 생성시간=%6.2f ms | 단계평균시도=%7.1f | 고유문자열=%zu | 기본고유해시=%zu | 초깃값+1 고유해시=%zu\n",
               trial, ms_gen, tot_tries / 15.0, ds0, dh0, dh_plus1);
        if (trial == 1) {
            printf("   [Trial 1 단계별 블록 쌍 예시] 0단계:(%s, %s), 1단계:(%s, %s), ..., 14단계:(%s, %s)\n",
                   blocks[0][0], blocks[0][1], blocks[1][0], blocks[1][1], blocks[14][0], blocks[14][1]);
        }
    }

    // 추가 실험: hash31에서 길이가 다른 두 충돌 문자열을 찾은 뒤 초깃값 0 -> 1 변경 시 충돌이 깨지는지 실증 (87행, 278행)
    // 예: 길이 7인 문자열과 길이 8인 문자열의 hash31 충돌 탐색
    cur_gen++;
    char s_len7[8] = "aaaaaaa";
    for (uint32_t i = 0; i < 400000; i++) {
        uint32_t x = i;
        unsigned int h = 0;
        for (int k = 6; k >= 0; k--) {
            s_len7[k] = 'a' + (x % 26);
            x /= 26;
        }
        for (int k = 0; k < 7; k++) h = h * 31 + (unsigned char)s_len7[k];
        uint32_t pos = (h ^ (h >> 15)) & (HT_SIZE - 1);
        while (ht[pos].gen == cur_gen) pos = (pos + 1) & (HT_SIZE - 1);
        ht[pos].gen = cur_gen;
        ht[pos].hash = h;
        ht[pos].code = i;
    }
    char s_len8[9] = "aaaaaaaa";
    for (uint32_t j = 0; j < 2000000; j++) {
        uint32_t x = j;
        unsigned int h = 0;
        for (int k = 7; k >= 0; k--) {
            s_len8[k] = 'a' + (x % 26);
            x /= 26;
        }
        for (int k = 0; k < 8; k++) h = h * 31 + (unsigned char)s_len8[k];
        uint32_t pos = (h ^ (h >> 15)) & (HT_SIZE - 1);
        int found = 0;
        while (ht[pos].gen == cur_gen) {
            if (ht[pos].hash == h) {
                uint32_t y = ht[pos].code;
                for (int k = 6; k >= 0; k--) {
                    s_len7[k] = 'a' + (y % 26);
                    y /= 26;
                }
                unsigned int h0_7 = 0, h0_8 = 0, h1_7 = 1, h1_8 = 1;
                for (int k = 0; k < 7; k++) { h0_7 = h0_7 * 31 + s_len7[k]; h1_7 = h1_7 * 31 + s_len7[k]; }
                for (int k = 0; k < 8; k++) { h0_8 = h0_8 * 31 + s_len8[k]; h1_8 = h1_8 * 31 + s_len8[k]; }
                printf("\nhash31 서로 다른 길이 충돌 실험: \"%s\"(길이7) vs \"%s\"(길이8)\n", s_len7, s_len8);
                printf("   초깃값=0: h(\"%s\")=%u, h(\"%s\")=%u (충돌!)\n", s_len7, h0_7, s_len8, h0_8);
                printf("   초깃값=1: h(\"%s\")=%u, h(\"%s\")=%u (충돌 풀림!)\n", s_len7, h1_7, s_len8, h1_8);
                found = 1;
                break;
            }
            pos = (pos + 1) & (HT_SIZE - 1);
        }
        if (found) break;
    }

    for (size_t i = 0; i < N; i++) free(list_fnv[i]);
    free(list_fnv);
    free(hashes_fnv);
    return 0;
}
