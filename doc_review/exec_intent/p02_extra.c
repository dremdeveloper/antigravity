#include <stdio.h>
#include <stdlib.h>

static inline void swap_int(int *a, int *b) { int t = *a; *a = *b; *b = t; }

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

int partition_std(int A[], int left, int right, int (*cmp)(int, int)) {
    int pivot = A[right], i = left - 1;
    for (int j = left; j < right; j++) {
        if (cmp(A[j], pivot) <= 0) { i++; swap_int(&A[i], &A[j]); }
    }
    swap_int(&A[i + 1], &A[right]);
    return i + 1;
}

void sift_down_std(int B[], int size, int i, int (*cmp)(int, int)) {
    while (2 * i + 1 < size) {
        int c = 2 * i + 1;
        if (c + 1 < size && cmp(B[c], B[c + 1]) < 0) c++;
        if (cmp(B[i], B[c]) >= 0) break;
        swap_int(&B[i], &B[c]);
        i = c;
    }
}

void heap_sort_siftup_build(int A[], int left, int right, int (*cmp)(int, int)) {
    int m = right - left + 1;
    int *B = A + left;
    // build heap by siftUp
    for (int i = 1; i < m; i++) {
        int cur = i;
        while (cur > 0) {
            int p = (cur - 1) / 2;
            if (cmp(B[p], B[cur]) >= 0) break;
            swap_int(&B[p], &B[cur]);
            cur = p;
        }
    }
    for (int end = m - 1; end > 0; end--) {
        swap_int(&B[0], &B[end]);
        sift_down_std(B, end, 0, cmp);
    }
}

void heap_sort_3cmp(int A[], int left, int right, int (*cmp)(int, int)) {
    int m = right - left + 1;
    int *B = A + left;
    for (int idx = m / 2 - 1; idx >= 0; idx--) {
        int i = idx;
        while (2 * i + 1 < m) {
            int l = 2 * i + 1, r = 2 * i + 2;
            if (r < m) {
                if (cmp(B[i], B[l]) >= 0 && cmp(B[i], B[r]) >= 0) break;
                int c = cmp(B[l], B[r]) >= 0 ? l : r;
                swap_int(&B[i], &B[c]); i = c;
            } else {
                if (cmp(B[i], B[l]) >= 0) break;
                swap_int(&B[i], &B[l]); i = l;
            }
        }
    }
    for (int end = m - 1; end > 0; end--) {
        swap_int(&B[0], &B[end]);
        int i = 0;
        while (2 * i + 1 < end) {
            int l = 2 * i + 1, r = 2 * i + 2;
            if (r < end) {
                if (cmp(B[i], B[l]) >= 0 && cmp(B[i], B[r]) >= 0) break;
                int c = cmp(B[l], B[r]) >= 0 ? l : r;
                swap_int(&B[i], &B[c]); i = c;
            } else {
                if (cmp(B[i], B[l]) >= 0) break;
                swap_int(&B[i], &B[l]); i = l;
            }
        }
    }
}

void intro_test(int A[], int left, int right, int depth, int max_depth, int (*cmp)(int, int), int mode) {
    if (left >= right) return;
    if (depth >= max_depth) {
        if (mode == 0) heap_sort_siftup_build(A, left, right, cmp);
        else heap_sort_3cmp(A, left, right, cmp);
        return;
    }
    int mid = left + (right - left) / 2;
    if (cmp(A[mid], A[left]) < 0) swap_int(&A[mid], &A[left]);
    if (cmp(A[right], A[left]) < 0) swap_int(&A[right], &A[left]);
    if (cmp(A[right], A[mid]) < 0) swap_int(&A[right], &A[mid]);
    swap_int(&A[mid], &A[right]);
    int p = partition_std(A, left, right, cmp);
    intro_test(A, left, p - 1, depth + 1, max_depth, cmp, mode);
    intro_test(A, p + 1, right, depth + 1, max_depth, cmp, mode);
}

int main(void) {
    int N = 20000;
    int *A = malloc(N * sizeof(int));
    for (int mode = 0; mode < 2; mode++) {
        for (int i = 0; i < N; i++) { A[i] = i; value[i] = gas; }
        nextValue = 0; candidate = 0; calls = 0;
        intro_test(A, 0, N - 1, 0, 28, mcilroy_cmp, mode);
        printf("mode %d (%s) McIlroy calls = %lld (bound = 1143017)\n",
               mode, mode == 0 ? "siftUp build" : "3-cmp siftDown", calls);
    }
    free(A);
    return 0;
}
