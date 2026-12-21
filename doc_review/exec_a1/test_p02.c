#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>

static inline void swap_int(int* a, int* b) {
    int t = *a;
    *a = *b;
    *b = t;
}

// 일반 비교 함수 (1~6번 입력용)
static long long normal_calls = 0;
int normal_cmp(int a, int b) {
    ++normal_calls;
    return (a > b) - (a < b);
}

// 맥길로이의 적대적 비교 함수 (139~150행 그대로)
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

// 로무토 partition 버전 1: cmp(A[j], pivot) <= 0 (본문 기본)
int partition_le(int A[], int left, int right, int (*cmp)(int, int)) {
    int pivot = A[right];
    int i = left - 1;
    for (int j = left; j < right; j++) {
        if (cmp(A[j], pivot) <= 0) {
            i++;
            swap_int(&A[i], &A[j]);
        }
    }
    swap_int(&A[i + 1], &A[right]);
    return i + 1;
}

// 로무토 partition 버전 2: cmp(A[j], pivot) < 0 (299행 비교용)
int partition_lt(int A[], int left, int right, int (*cmp)(int, int)) {
    int pivot = A[right];
    int i = left - 1;
    for (int j = left; j < right; j++) {
        if (cmp(A[j], pivot) < 0) {
            i++;
            swap_int(&A[i], &A[j]);
        }
    }
    swap_int(&A[i + 1], &A[right]);
    return i + 1;
}

// A_1_3 quickSortMed3
void quickSortMed3_gen(int A[], int left, int right, int (*cmp)(int, int), int use_lt) {
    if (left >= right) return;
    int mid = left + (right - left) / 2;
    if (cmp(A[mid], A[left]) < 0) swap_int(&A[mid], &A[left]);
    if (cmp(A[right], A[left]) < 0) swap_int(&A[right], &A[left]);
    if (cmp(A[right], A[mid]) < 0) swap_int(&A[right], &A[mid]);
    swap_int(&A[mid], &A[right]);
    int p = use_lt ? partition_lt(A, left, right, cmp) : partition_le(A, left, right, cmp);
    quickSortMed3_gen(A, left, p - 1, cmp, use_lt);
    quickSortMed3_gen(A, p + 1, right, cmp, use_lt);
}

// HeapSort 변형들 (구간 B[0..m-1])
// H1: 표준 자식끼리 먼저 비교 후 부모와 비교 (cmp(B[child], B[child+1]) < 0, cmp(B[root], B[child]) < 0)
void siftDown_H1(int B[], int root, int m, int (*cmp)(int, int)) {
    while (2 * root + 1 < m) {
        int child = 2 * root + 1;
        if (child + 1 < m && cmp(B[child], B[child + 1]) < 0) {
            child++;
        }
        if (cmp(B[root], B[child]) < 0) {
            swap_int(&B[root], &B[child]);
            root = child;
        } else {
            break;
        }
    }
}

// H2: 인자 순서 반대 (cmp(B[child+1], B[child]) > 0, cmp(B[child], B[root]) > 0)
void siftDown_H2(int B[], int root, int m, int (*cmp)(int, int)) {
    while (2 * root + 1 < m) {
        int child = 2 * root + 1;
        if (child + 1 < m && cmp(B[child + 1], B[child]) > 0) {
            child++;
        }
        if (cmp(B[child], B[root]) > 0) {
            swap_int(&B[root], &B[child]);
            root = child;
        } else {
            break;
        }
    }
}

// H3: CLRS 스타일 (largest와 왼쪽, 오른쪽 각각 비교)
void siftDown_H3(int B[], int root, int m, int (*cmp)(int, int)) {
    while (1) {
        int largest = root;
        int l = 2 * root + 1;
        int r = 2 * root + 2;
        if (l < m && cmp(B[l], B[largest]) > 0) largest = l;
        if (r < m && cmp(B[r], B[largest]) > 0) largest = r;
        if (largest != root) {
            swap_int(&B[root], &B[largest]);
            root = largest;
        } else {
            break;
        }
    }
}

// H4: CLRS 스타일 인자 반대 (cmp(B[largest], B[l]) < 0)
void siftDown_H4(int B[], int root, int m, int (*cmp)(int, int)) {
    while (1) {
        int largest = root;
        int l = 2 * root + 1;
        int r = 2 * root + 2;
        if (l < m && cmp(B[largest], B[l]) < 0) largest = l;
        if (r < m && cmp(B[largest], B[r]) < 0) largest = r;
        if (largest != root) {
            swap_int(&B[root], &B[largest]);
            root = largest;
        } else {
            break;
        }
    }
}

void heapSort_range(int A[], int left, int right, int (*cmp)(int, int), int h_mode) {
    int m = right - left + 1;
    int* B = A + left;
    for (int i = m / 2 - 1; i >= 0; i--) {
        if (h_mode == 1) siftDown_H1(B, i, m, cmp);
        else if (h_mode == 2) siftDown_H2(B, i, m, cmp);
        else if (h_mode == 3) siftDown_H3(B, i, m, cmp);
        else siftDown_H4(B, i, m, cmp);
    }
    for (int end = m - 1; end > 0; end--) {
        swap_int(&B[0], &B[end]);
        if (h_mode == 1) siftDown_H1(B, 0, end, cmp);
        else if (h_mode == 2) siftDown_H2(B, 0, end, cmp);
        else if (h_mode == 3) siftDown_H3(B, 0, end, cmp);
        else siftDown_H4(B, 0, end, cmp);
    }
}

void introSort_rec(int A[], int left, int right, int depth, int maxDepth,
                   int (*cmp)(int, int), int use_lt, int h_mode) {
    if (left >= right) return;
    if (depth >= maxDepth) {
        heapSort_range(A, left, right, cmp, h_mode);
        return;
    }
    int mid = left + (right - left) / 2;
    if (cmp(A[mid], A[left]) < 0) swap_int(&A[mid], &A[left]);
    if (cmp(A[right], A[left]) < 0) swap_int(&A[right], &A[left]);
    if (cmp(A[right], A[mid]) < 0) swap_int(&A[right], &A[mid]);
    swap_int(&A[mid], &A[right]);
    int p = use_lt ? partition_lt(A, left, right, cmp) : partition_le(A, left, right, cmp);
    introSort_rec(A, left, p - 1, depth + 1, maxDepth, cmp, use_lt, h_mode);
    introSort_rec(A, p + 1, right, depth + 1, maxDepth, cmp, use_lt, h_mode);
}

int floor_log2(int n) {
    int r = 0;
    while ((1 << (r + 1)) <= n) r++;
    return r;
}

void introSort_custom(int A[], int n, int (*cmp)(int, int), int maxDepth, int use_lt, int h_mode) {
    if (n <= 1) return;
    introSort_rec(A, 0, n - 1, 0, maxDepth, cmp, use_lt, h_mode);
}

void introSort(int A[], int n, int (*cmp)(int, int)) {
    if (n <= 1) return;
    int maxDepth = 2 * floor_log2(n);
    introSort_rec(A, 0, n - 1, 0, maxDepth, cmp, 0, 1);
}

// 정렬 검증 (151~153행): 오름차순 + 멀티셋 보존 확인
int cmp_qsort_int(const void* a, const void* b) {
    int x = *(const int*)a, y = *(const int*)b;
    return (x > y) - (x < y);
}

int verify_sorted_multiset(const int orig[], const int sorted[], int n) {
    for (int i = 0; i + 1 < n; i++) {
        if (sorted[i] > sorted[i + 1]) return 0;
    }
    if (n == 0) return 1;
    int* tmp = malloc(n * sizeof(int));
    memcpy(tmp, orig, n * sizeof(int));
    qsort(tmp, n, sizeof(int), cmp_qsort_int);
    int ok = (memcmp(tmp, sorted, n * sizeof(int)) == 0);
    free(tmp);
    return ok;
}

int verify_mcilroy(const int A[], int n) {
    int* seen = calloc(n, sizeof(int));
    for (int i = 0; i < n; i++) {
        if (A[i] < 0 || A[i] >= n || seen[A[i]]) {
            free(seen);
            return 0;
        }
        seen[A[i]] = 1;
    }
    free(seen);
    for (int i = 0; i + 1 < n; i++) {
        if (value[A[i]] > value[A[i + 1]]) return 0;
    }
    return 1;
}

// 입력 생성기들
void make_input(int type, int A[], int n) {
    if (type == 1) {
        // 무작위 순열 (고정 시드 Fisher-Yates)
        uint32_t s = 42u;
        for (int i = 0; i < n; i++) A[i] = i + 1;
        for (int i = n - 1; i > 0; i--) {
            s ^= s << 13; s ^= s >> 17; s ^= s << 5;
            int j = s % (i + 1);
            swap_int(&A[i], &A[j]);
        }
    } else if (type == 2) {
        for (int i = 0; i < n; i++) A[i] = i + 1;
    } else if (type == 3) {
        for (int i = 0; i < n; i++) A[i] = n - i;
    } else if (type == 4) {
        for (int i = 0; i < n; i++) A[i] = 7;
    } else if (type == 5) {
        int k = n / 2;
        for (int i = 0; i < k; i++) A[i] = i + 1;
        for (int i = 0; i < n - k; i++) A[k + i] = k - i;
    } else if (type == 6) {
        // 머서의 수열 (136행): 위치를 1부터 셀 때 앞 절반 i번째 값은 홀수면 i, 짝수면 k + i - 1; 뒤 절반은 2, 4, ..., N
        int k = n / 2;
        for (int i = 1; i <= k; i++) {
            if (i % 2 == 1) A[i - 1] = i;
            else A[i - 1] = k + i - 1;
        }
        for (int j = 1; j <= n - k; j++) {
            A[k + j - 1] = 2 * j;
        }
    } else if (type == 7) {
        for (int i = 0; i < n; i++) A[i] = i;
    }
}

int main(void) {
    printf("=== [문제 02] quickSortMed3 & introSort 검증 ===\n\n");

    // 0. 머서의 수열 N=8 공식 확인 (136행: 1, 5, 3, 7, 2, 4, 6, 8)
    int m8[8];
    make_input(6, m8, 8);
    printf("0. 머서의 수열 N=8: ");
    for (int i = 0; i < 8; i++) printf("%d%s", m8[i], i == 7 ? "\n" : ", ");

    // 0b. 작은 배열 2,000개 (길이 0~39 x m=1~50) 정확성 검증 (127행)
    uint32_t rng = 20261221u;
    int small_ok = 0;
    for (int len = 0; len <= 39; len++) {
        for (int m = 1; m <= 50; m++) {
            int orig[40], arr[40];
            for (int i = 0; i < len; i++) {
                rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
                orig[i] = arr[i] = (int)(rng % (uint32_t)m);
            }
            normal_calls = 0;
            introSort(arr, len, normal_cmp);
            if (!verify_sorted_multiset(orig, arr, len)) {
                printf("Small test failed at len=%d, m=%d!\n", len, m);
                return 1;
            }
            small_ok++;
        }
    }
    printf("0b. 작은 배열 시험(길이 0~39 x m 1~50): %d / 2000 전부 통과!\n\n", small_ok);

    // 1. N = 20,000 7종 입력에 대한 quickSortMed3 및 introSort (HeapSort 변형 H1~H4 모두 대조)
    const int N = 20000;
    const double nlogn = N * (log((double)N) / log(2.0));
    const int maxD = 2 * floor_log2(N);
    printf("1. N = %d, N*log2(N) = %.2f, 4*N*log2(N) = %.2f, 2*floor(log2(N)) = %d\n\n",
           N, nlogn, 4.0 * nlogn, maxD);

    const char* names[8] = {
        "", "1. 무작위 순열", "2. 정렬됨", "3. 역순", "4. 모두 같은 값",
        "5. 올라갔다 내려감", "6. 머서의 킬러 수열", "7. 적대적 비교 함수"
    };

    int* orig = malloc(N * sizeof(int));
    int* arr = malloc(N * sizeof(int));

    printf("%-22s | %14s | %12s | %12s | %12s | %12s\n",
           "입력", "quickSortMed3", "intro(H1)", "intro(H2)", "intro(H3)", "intro(H4)");
    printf("-----------------------------------------------------------------------------------------------------\n");

    for (int t = 1; t <= 7; t++) {
        make_input(t, orig, N);

        // quickSortMed3
        memcpy(arr, orig, N * sizeof(int));
        long long qs_cnt = 0;
        int ok_qs = 0;
        if (t < 7) {
            normal_calls = 0;
            quickSortMed3_gen(arr, 0, N - 1, normal_cmp, 0);
            qs_cnt = normal_calls;
            ok_qs = verify_sorted_multiset(orig, arr, N);
        } else {
            reset_mcilroy(N);
            quickSortMed3_gen(arr, 0, N - 1, mcilroy_cmp, 0);
            qs_cnt = calls;
            ok_qs = verify_mcilroy(arr, N);
        }
        if (!ok_qs) printf("ERROR: quickSortMed3 failed verification on input %d!\n", t);

        long long is_cnt[5] = {0};
        for (int hm = 1; hm <= 4; hm++) {
            memcpy(arr, orig, N * sizeof(int));
            int ok_is = 0;
            if (t < 7) {
                normal_calls = 0;
                introSort_custom(arr, N, normal_cmp, maxD, 0, hm);
                is_cnt[hm] = normal_calls;
                ok_is = verify_sorted_multiset(orig, arr, N);
            } else {
                reset_mcilroy(N);
                introSort_custom(arr, N, mcilroy_cmp, maxD, 0, hm);
                is_cnt[hm] = calls;
                ok_is = verify_mcilroy(arr, N);
            }
            if (!ok_is) printf("ERROR: introSort(H%d) failed verification on input %d!\n", hm, t);
        }

        printf("%-22s | %14lld | %12lld | %12lld | %12lld | %12lld\n",
               names[t], qs_cnt, is_cnt[1], is_cnt[2], is_cnt[3], is_cnt[4]);
    }

    // 2. '올라갔다 내려감'에서 피벗보다 작은 값만 왼쪽으로 보낼 때 (< 버전, 299행)
    printf("\n2. '올라갔다 내려감' partition '<' 버전 (299행 대조: 기대 7,783,277 / 880,397):\n");
    make_input(5, orig, N);
    memcpy(arr, orig, N * sizeof(int));
    normal_calls = 0;
    quickSortMed3_gen(arr, 0, N - 1, normal_cmp, 1);
    long long qs_lt = normal_calls;
    printf("   quickSortMed3 (<): %lld (정렬검증=%d)\n", qs_lt, verify_sorted_multiset(orig, arr, N));
    for (int hm = 1; hm <= 4; hm++) {
        memcpy(arr, orig, N * sizeof(int));
        normal_calls = 0;
        introSort_custom(arr, N, normal_cmp, maxD, 1, hm);
        printf("   introSort (<, H%d): %lld (정렬검증=%d)\n", hm, normal_calls, verify_sorted_multiset(orig, arr, N));
    }

    // 3. 적대적 비교 함수(7번) 깊이 한도 14, 28, 56 실험 (156행, 300행: 기대 771,883 / 1,051,832 / 1,607,377)
    printf("\n3. 맥길로이 적대적 비교 함수 깊이 한도 14, 28, 56 실험 (300행 대조):\n");
    int depths[3] = {14, 28, 56};
    for (int di = 0; di < 3; di++) {
        int d = depths[di];
        printf("   깊이 한도 = %2d:", d);
        for (int hm = 1; hm <= 4; hm++) {
            make_input(7, arr, N);
            reset_mcilroy(N);
            introSort_custom(arr, N, mcilroy_cmp, d, 0, hm);
            long long c = calls;
            int ok = verify_mcilroy(arr, N);
            printf("  H%d=%lld(ok=%d)", hm, c, ok);
        }
        printf("\n");
    }

    free(orig);
    free(arr);
    return 0;
}
