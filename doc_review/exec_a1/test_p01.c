#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <time.h>
#include <math.h>

// 본문 A_1_1 다항식 문자열 해시 함수 (45~51행)
unsigned int hash31(const char* s) {
    unsigned int h = 0;
    while (*s) {
        h = h * 31 + (unsigned char)*s++;
    }
    return h;
}

unsigned int hash31_seed(const char* s, unsigned int h) {
    while (*s) {
        h = h * 31 + (unsigned char)*s++;
    }
    return h;
}

// 본문 A_1_2 FNV-1a 해시 함수 (55~62행)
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

// 해시 테이블(오픈 어드레싱)로 6글자 블록 충돌 쌍 탐색
#define HT_SIZE (1 << 20) // 1,048,576 slots
typedef struct {
    unsigned int hash;
    uint32_t code; // index + 1 (0 means empty)
} Entry;

static Entry ht[HT_SIZE];

void decode_block6(uint32_t idx, char out[7]) {
    for (int i = 5; i >= 0; i--) {
        out[i] = 'a' + (idx % 26);
        idx /= 26;
    }
    out[6] = '\0';
}

// 순차 탐색(사전순)으로 6글자 충돌 쌍 찾기
int find_block6_pair_seq(unsigned int init_h, char b0[7], char b1[7], unsigned int* next_h, uint32_t* tries_out) {
    memset(ht, 0, sizeof(ht));
    // 26^6 = 308,915,776; 생일 문제 평균 ~82,133개이므로 수십만 개 내에 반드시 충돌 발견 가능
    for (uint32_t idx = 0; idx < 308915776u; idx++) {
        char tmp[7];
        uint32_t x = idx;
        for (int i = 5; i >= 0; i--) {
            tmp[i] = 'a' + (x % 26);
            x /= 26;
        }
        tmp[6] = '\0';
        unsigned int h = fnv1a_block6(tmp, init_h);
        uint32_t pos = h & (HT_SIZE - 1);
        while (ht[pos].code != 0) {
            if (ht[pos].hash == h) {
                decode_block6(ht[pos].code - 1, b0);
                strcpy(b1, tmp);
                *next_h = h;
                *tries_out = idx + 1;
                return 1;
            }
            pos = (pos + 1) & (HT_SIZE - 1);
        }
        ht[pos].hash = h;
        ht[pos].code = idx + 1;
        if (idx > 600000) {
            // 테이블 적재율 관리용 안전장치
            break;
        }
    }
    return 0;
}

// 난수(xorshift32) 탐색으로 6글자 충돌 쌍 찾기 (다양한 블록 선택 시 초깃값+1 결과 확인용)
uint32_t rng_state = 123456789u;
uint32_t xorshift32(void) {
    uint32_t x = rng_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return rng_state = x;
}

int find_block6_pair_rand(unsigned int init_h, char b0[7], char b1[7], unsigned int* next_h, uint32_t* tries_out) {
    memset(ht, 0, sizeof(ht));
    for (uint32_t step = 0; step < 600000u; step++) {
        uint32_t idx = xorshift32() % 308915776u;
        char tmp[7];
        decode_block6(idx, tmp);
        unsigned int h = fnv1a_block6(tmp, init_h);
        uint32_t pos = h & (HT_SIZE - 1);
        int dup = 0;
        while (ht[pos].code != 0) {
            if (ht[pos].code == idx + 1) {
                dup = 1;
                break;
            }
            if (ht[pos].hash == h) {
                decode_block6(ht[pos].code - 1, b0);
                strcpy(b1, tmp);
                *next_h = h;
                *tries_out = step + 1;
                return 1;
            }
            pos = (pos + 1) & (HT_SIZE - 1);
        }
        if (!dup) {
            ht[pos].hash = h;
            ht[pos].code = idx + 1;
        }
    }
    return 0;
}

int main(void) {
    printf("=== [문제 01] hash31 & fnv1a 검증 ===\n\n");

    // 1. hash31('Aa') vs hash31('BB')
    unsigned int h_Aa = hash31("Aa");
    unsigned int h_BB = hash31("BB");
    printf("1. hash31(\"Aa\") = %u, hash31(\"BB\") = %u (65*31+97=%d, 66*31+66=%d)\n",
           h_Aa, h_BB, 65 * 31 + 97, 66 * 31 + 66);

    // 15개 블록 조합 32,768개 생성 및 시간 측정
    struct timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    const size_t N = 1u << 15; // 32,768
    char** list31 = malloc(N * sizeof(char*));
    for (size_t mask = 0; mask < N; mask++) {
        list31[mask] = malloc(31);
        for (int b = 0; b < 15; b++) {
            if ((mask >> b) & 1) {
                list31[mask][2 * b] = 'B';
                list31[mask][2 * b + 1] = 'B';
            } else {
                list31[mask][2 * b] = 'A';
                list31[mask][2 * b + 1] = 'a';
            }
        }
        list31[mask][30] = '\0';
    }
    clock_gettime(CLOCK_MONOTONIC, &t1);
    double ms31 = (t1.tv_sec - t0.tv_sec) * 1000.0 + (t1.tv_nsec - t0.tv_nsec) / 1e6;

    unsigned int* hashes31 = malloc(N * sizeof(unsigned int));
    int bad_rule31 = 0;
    for (size_t i = 0; i < N; i++) {
        size_t len = strlen(list31[i]);
        if (len < 1 || len > 1000) bad_rule31++;
        for (size_t j = 0; j < len; j++) {
            char c = list31[i][j];
            if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'))) bad_rule31++;
        }
        hashes31[i] = hash31(list31[i]);
    }
    unsigned int common_h31 = hashes31[0];
    size_t dist_h31 = count_distinct_u32(hashes31, N);
    size_t dist_s31 = count_distinct_str(list31, N);
    printf("   hash31 15블록 목록: 생성 시간=%.3f ms, 총 개수=%zu, 고유 문자열=%zu, 규칙 위반=%d, 고유 해시=%zu (공통 해시값=%u)\n",
           ms31, N, dist_s31, bad_rule31, dist_h31, common_h31);

    // hash31 초깃값 0 -> 1 실험 및 31^30 mod 2^32 확인
    unsigned int pow31_30 = 1u;
    for (int i = 0; i < 30; i++) pow31_30 *= 31u;
    int all_match_shift = 1;
    for (size_t i = 0; i < N; i++) {
        hashes31[i] = hash31_seed(list31[i], 1u);
        if (hashes31[i] != common_h31 + pow31_30) all_match_shift = 0;
    }
    size_t dist_h31_seed1 = count_distinct_u32(hashes31, N);
    printf("   hash31 초깃값=1: 31^30 mod 2^32 = %u, h_seed1 == h_seed0 + 31^30 전부 성립=%d, 고유 해시=%zu (값=%u)\n",
           pow31_30, all_match_shift, dist_h31_seed1, hashes31[0]);

    // 변형 검사(79행, 282~283행): (a) 한 글자 변경, (b) 다른 문자열 복사 덮어쓰기
    char saved_ch = list31[100][5];
    list31[100][5] = (saved_ch == 'a') ? 'z' : 'a';
    for (size_t i = 0; i < N; i++) hashes31[i] = hash31(list31[i]);
    size_t mut1_dist_h = count_distinct_u32(hashes31, N);
    size_t mut1_dist_s = count_distinct_str(list31, N);
    printf("   [오류 주입 1: 한 글자 변경] 고유 문자열=%zu, 고유 해시=%zu\n", mut1_dist_s, mut1_dist_h);
    // 복원하려면 정렬됐으므로 재생성 없이 찾아서 복원하거나 덮어쓰기 실험 수행
    for (size_t i = 0; i < N; i++) {
        for (int j = 0; j < 30; j++) {
            if (list31[i][j] == 'z') list31[i][j] = 'a';
        }
    }
    // 덮어쓰기 실험
    char backup_str[31];
    strcpy(backup_str, list31[200]);
    strcpy(list31[200], list31[0]);
    for (size_t i = 0; i < N; i++) hashes31[i] = hash31(list31[i]);
    size_t mut2_dist_h = count_distinct_u32(hashes31, N);
    size_t mut2_dist_s = count_distinct_str(list31, N);
    printf("   [오류 주입 2: 다른 줄 복사 덮어쓰기] 고유 문자열=%zu, 고유 해시=%zu\n\n", mut2_dist_s, mut2_dist_h);

    // 2. 생일 문제 및 사전 정한 해시 기대치 수식 검증 (81행, 84행)
    double target_32768 = 32768.0 * 4294967296.0;
    double bday_approx = sqrt(M_PI * 4294967296.0 / 2.0);
    printf("2. 수식 확인: 32,768 * 2^32 = %.0f (약 %.2f조), sqrt(pi * 2^32 / 2) = %.2f\n\n",
           target_32768, target_32768 / 1e12, bday_approx);

    // 3. fnv1a 기본 초깃값에서 소문자 4글자(26^4) 및 5글자(26^5) 전수 검사 (86행, 280행)
    const size_t N4 = 26u * 26u * 26u * 26u; // 456,976
    unsigned int* h4 = malloc(N4 * sizeof(unsigned int));
    size_t idx4 = 0;
    unsigned int h_base = 2166136261u;
    for (int a = 'a'; a <= 'z'; a++) {
        unsigned int ha = (h_base ^ (unsigned int)a) * 16777619u;
        for (int b = 'a'; b <= 'z'; b++) {
            unsigned int hb = (ha ^ (unsigned int)b) * 16777619u;
            for (int c = 'a'; c <= 'z'; c++) {
                unsigned int hc = (hb ^ (unsigned int)c) * 16777619u;
                for (int d = 'a'; d <= 'z'; d++) {
                    h4[idx4++] = (hc ^ (unsigned int)d) * 16777619u;
                }
            }
        }
    }
    size_t dist4 = count_distinct_u32(h4, N4);
    printf("3. fnv1a 4글자 전수 검사: 전체 문자열=%zu, 고유 해시값=%zu (충돌=%zu)\n", N4, dist4, N4 - dist4);
    free(h4);

    const size_t N5 = 26u * 26u * 26u * 26u * 26u; // 11,881,376
    clock_gettime(CLOCK_MONOTONIC, &t0);
    unsigned int* h5 = malloc(N5 * sizeof(unsigned int));
    size_t idx5 = 0;
    for (int a = 'a'; a <= 'z'; a++) {
        unsigned int ha = (h_base ^ (unsigned int)a) * 16777619u;
        for (int b = 'a'; b <= 'z'; b++) {
            unsigned int hb = (ha ^ (unsigned int)b) * 16777619u;
            for (int c = 'a'; c <= 'z'; c++) {
                unsigned int hc = (hb ^ (unsigned int)c) * 16777619u;
                for (int d = 'a'; d <= 'z'; d++) {
                    unsigned int hd = (hc ^ (unsigned int)d) * 16777619u;
                    for (int e = 'a'; e <= 'z'; e++) {
                        h5[idx5++] = (hd ^ (unsigned int)e) * 16777619u;
                    }
                }
            }
        }
    }
    size_t dist5 = count_distinct_u32(h5, N5);
    clock_gettime(CLOCK_MONOTONIC, &t1);
    double ms5 = (t1.tv_sec - t0.tv_sec) * 1000.0 + (t1.tv_nsec - t0.tv_nsec) / 1e6;
    printf("   fnv1a 5글자 전수 검사: 전체 문자열=%zu, 고유 해시값=%zu (감소분=%zu, 소요 시간=%.1f ms)\n\n",
           N5, dist5, N5 - dist5, ms5);
    free(h5);

    // 4. fnv1a 6글자 블록 15단계 생성 및 1초 제한 확인 + 초깃값 +1 실험 (82행, 87행, 281행)
    // (A) 순차(사전순) 탐색 기반 15단계
    clock_gettime(CLOCK_MONOTONIC, &t0);
    char blocks_seq[15][2][7];
    unsigned int cur_h = 2166136261u;
    uint64_t total_tries_seq = 0;
    for (int stage = 0; stage < 15; stage++) {
        uint32_t tries = 0;
        unsigned int next_h = 0;
        if (!find_block6_pair_seq(cur_h, blocks_seq[stage][0], blocks_seq[stage][1], &next_h, &tries)) {
            printf("Stage %d failed!\n", stage);
            return 1;
        }
        cur_h = next_h;
        total_tries_seq += tries;
    }
    char** list_fnv = malloc(N * sizeof(char*));
    for (size_t mask = 0; mask < N; mask++) {
        list_fnv[mask] = malloc(91);
        for (int b = 0; b < 15; b++) {
            int bit = (mask >> b) & 1;
            memcpy(list_fnv[mask] + 6 * b, blocks_seq[b][bit], 6);
        }
        list_fnv[mask][90] = '\0';
    }
    clock_gettime(CLOCK_MONOTONIC, &t1);
    double ms_fnv_seq = (t1.tv_sec - t0.tv_sec) * 1000.0 + (t1.tv_nsec - t0.tv_nsec) / 1e6;

    unsigned int* hashes_fnv = malloc(N * sizeof(unsigned int));
    int bad_rule_fnv = 0;
    for (size_t i = 0; i < N; i++) {
        size_t len = strlen(list_fnv[i]);
        if (len < 1 || len > 100) bad_rule_fnv++;
        for (size_t j = 0; j < len; j++) {
            char c = list_fnv[i][j];
            if (!(c >= 'a' && c <= 'z')) bad_rule_fnv++;
        }
        hashes_fnv[i] = fnv1a(list_fnv[i]);
    }
    size_t dist_h_fnv = count_distinct_u32(hashes_fnv, N);
    size_t dist_s_fnv = count_distinct_str(list_fnv, N);
    for (size_t i = 0; i < N; i++) {
        hashes_fnv[i] = fnv1a_seed(list_fnv[i], 2166136261u + 1u);
    }
    size_t dist_h_fnv_plus1 = count_distinct_u32(hashes_fnv, N);
    printf("4A. fnv1a 6글자x15단계 (사전순 탐색): 생성 시간=%.2f ms (평균 단계당 시도=%.1f회)\n",
           ms_fnv_seq, total_tries_seq / 15.0);
    printf("    총 개수=%zu, 고유 문자열=%zu, 규칙 위반=%d, 기본 초깃값 고유 해시=%zu (해시값=%u)\n",
           N, dist_s_fnv, bad_rule_fnv, dist_h_fnv, cur_h);
    printf("    초깃값+1(2166136262) 적용 시 고유 해시=%zu / 32768\n", dist_h_fnv_plus1);
    printf("    예시 0단계 블록 쌍: \"%s\" vs \"%s\"\n\n", blocks_seq[0][0], blocks_seq[0][1]);

    // (B) 난수 탐색 기반 15단계 5회 반복 실험 (생일 문제 평균 ~82,133회 및 초깃값+1 분포 확인)
    for (int trial = 1; trial <= 5; trial++) {
        rng_state = 10007u * trial + 42u;
        clock_gettime(CLOCK_MONOTONIC, &t0);
        char blocks_rnd[15][2][7];
        unsigned int ch = 2166136261u;
        uint64_t tot_tries = 0;
        for (int stage = 0; stage < 15; stage++) {
            uint32_t tries = 0;
            unsigned int nh = 0;
            if (!find_block6_pair_rand(ch, blocks_rnd[stage][0], blocks_rnd[stage][1], &nh, &tries)) {
                printf("Rand Stage %d failed!\n", stage);
                return 1;
            }
            ch = nh;
            tot_tries += tries;
        }
        for (size_t mask = 0; mask < N; mask++) {
            for (int b = 0; b < 15; b++) {
                int bit = (mask >> b) & 1;
                memcpy(list_fnv[mask] + 6 * b, blocks_rnd[b][bit], 6);
            }
            list_fnv[mask][90] = '\0';
        }
        clock_gettime(CLOCK_MONOTONIC, &t1);
        double ms_rnd = (t1.tv_sec - t0.tv_sec) * 1000.0 + (t1.tv_nsec - t0.tv_nsec) / 1e6;
        for (size_t i = 0; i < N; i++) hashes_fnv[i] = fnv1a(list_fnv[i]);
        size_t dh0 = count_distinct_u32(hashes_fnv, N);
        for (size_t i = 0; i < N; i++) hashes_fnv[i] = fnv1a_seed(list_fnv[i], 2166136262u);
        size_t dh1 = count_distinct_u32(hashes_fnv, N);
        printf("4B. 난수 시드 trial %d: 생성 시간=%.2f ms, 단계당 평균 시도=%.1f회, 기본 고유 해시=%zu, 초깃값+1 고유 해시=%zu\n",
               trial, ms_rnd, tot_tries / 15.0, dh0, dh1);
    }

    for (size_t i = 0; i < N; i++) {
        free(list31[i]);
        free(list_fnv[i]);
    }
    free(list31);
    free(list_fnv);
    free(hashes31);
    free(hashes_fnv);
    return 0;
}
