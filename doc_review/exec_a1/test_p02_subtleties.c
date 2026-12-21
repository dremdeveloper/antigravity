#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static inline void swap_int(int* a, int* b) { int t = *a; *a = *b; *b = t; }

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

// 만약 if (x == y) return 0; 가 없었다면?
int mcilroy_cmp_no_eq_guard(int x, int y) {
    ++calls;
    if (value[x] == gas && value[y] == gas)
        value[x == candidate ? x : y] = nextValue++;
    if (value[x] == gas) candidate = x;
    else if (value[y] == gas) candidate = y;
    return (value[x] > value[y]) - (value[x] < value[y]);
}

void reset_mcilroy(int n) {
    for (int i = 0; i < n; i++) value[i] = gas;
    nextValue = 0; candidate = 0; calls = 0;
}

// partition에서 cmp(pivot, A[j]) >= 0 처럼 인자 순서를 뒤집었을 때
int partition_rev_arg(int A[], int left, int right, int (*cmp)(int, int)) {
    int pivot = A[right];
    int i = left - 1;
    for (int j = left; j < right; j++) {
        if (cmp(pivot, A[j]) >= 0) {
            i++;
            swap_int(&A[i], &A[j]);
        }
    }
    swap_int(&A[i + 1], &A[right]);
    return i + 1;
}

int partition_std(int A[], int left, int right, int (*cmp)(int, int)) {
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

void qs_std(int A[], int left, int right, int (*cmp)(int, int), int rev_part, int opt_two) {
    if (left >= right) return;
    if (opt_two && right - left == 1) {
        if (cmp(A[right], A[left]) < 0) swap_int(&A[right], &A[left]);
        return;
    }
    int mid = left + (right - left) / 2;
    if (cmp(A[mid], A[left]) < 0) swap_int(&A[mid], &A[left]);
    if (cmp(A[right], A[left]) < 0) swap_int(&A[right], &A[left]);
    if (cmp(A[right], A[mid]) < 0) swap_int(&A[right], &A[mid]);
    swap_int(&A[mid], &A[right]);
    int p = rev_part ? partition_rev_arg(A, left, right, cmp) : partition_std(A, left, right, cmp);
    qs_std(A, left, p - 1, cmp, rev_part, opt_two);
    qs_std(A, p + 1, right, cmp, rev_part, opt_two);
}

int main(void) {
    const int N = 20000;
    int* A = malloc(N * sizeof(int));

    // 1. 표준 실행 후 gas 상태 남은 원소 개수 확인
    for (int i = 0; i < N; i++) A[i] = i;
    reset_mcilroy(N);
    qs_std(A, 0, N - 1, mcilroy_cmp, 0, 0);
    int gas_cnt = 0;
    for (int i = 0; i < N; i++) if (value[i] == gas) gas_cnt++;
    printf("1. 표준 quickSortMed3 + mcilroy_cmp: calls=%lld, nextValue=%d, 남은 gas 개수=%d, 마지막 원소 value=%d\n",
           calls, nextValue, gas_cnt, value[A[N - 1]]);

    // 2. 원소 2개일 때 특수 분기(1회 비교) 처리 시 비교 횟수 변화
    for (int i = 0; i < N; i++) A[i] = i;
    reset_mcilroy(N);
    qs_std(A, 0, N - 1, mcilroy_cmp, 0, 1);
    printf("2. 원소 2개 구간 1회 비교 최적화 시: calls=%lld (차이=%lld)\n", calls, 100030000LL - calls);

    // 3. partition에서 cmp(pivot, A[j]) >= 0 (인자 순서 반대) 사용 시
    for (int i = 0; i < N; i++) A[i] = i;
    reset_mcilroy(N);
    qs_std(A, 0, N - 1, mcilroy_cmp, 1, 0);
    printf("3. partition에서 cmp(pivot, A[j]) >= 0 사용 시: calls=%lld\n", calls);

    // 4. mcilroy_cmp에서 if (x == y) return 0; 가 없을 때
    for (int i = 0; i < N; i++) A[i] = i;
    reset_mcilroy(N);
    qs_std(A, 0, N - 1, mcilroy_cmp_no_eq_guard, 0, 0);
    gas_cnt = 0;
    int max_val = -1;
    for (int i = 0; i < N; i++) {
        if (value[i] == gas) gas_cnt++;
        if (value[i] > max_val) max_val = value[i];
    }
    int order_ok = 1;
    for (int i = 0; i + 1 < N; i++) if (value[A[i]] > value[A[i + 1]]) order_ok = 0;
    printf("4. if (x == y) return 0; 제거 시: calls=%lld, nextValue=%d, gas_cnt=%d, order_ok=%d\n",
           calls, nextValue, gas_cnt, order_ok);

    free(A);
    return 0;
}
