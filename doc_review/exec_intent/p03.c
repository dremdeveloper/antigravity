#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <limits.h>
#include <time.h>

// Greedy coin count using only 32-bit int!
int greedy_count_i32(const int c[], int n, int amount) {
    int cnt = 0;
    for (int i = 0; i < n && amount > 0; i++) {
        int q = amount / c[i];
        cnt += q;
        amount -= q * c[i];
    }
    return cnt;
}

// Pearson's O(n^3) algorithm using strictly signed 32-bit int!
int pearson_first_counterexample_i32(const int c[], int n) {
    if (n <= 1) return 0;
    int best = 0; // 0 means none found yet
    int g[50];
    for (int i = 1; i < n; i++) {
        int target = c[i - 1] - 1;
        int rem = target;
        for (int k = 0; k < n; k++) {
            g[k] = rem / c[k];
            rem -= g[k] * c[k];
        }
        int prefix_sum = 0;
        int prefix_cnt = 0;
        for (int k = 0; k < i; k++) {
            prefix_sum += g[k] * c[k];
            prefix_cnt += g[k];
        }
        for (int j = i; j < n; j++) {
            if (j > i) {
                prefix_sum += g[j - 1] * c[j - 1];
                prefix_cnt += g[j - 1];
            }
            // Candidate uses g[0..j-1], plus (g[j] + 1) of c[j], and 0 of c[j+1..n-1]
            int w = prefix_sum + (g[j] + 1) * c[j];
            int cand_cnt = prefix_cnt + g[j] + 1;
            int gr_cnt = greedy_count_i32(c, n, w);
            if (cand_cnt < gr_cnt) {
                if (best == 0 || w < best) best = w;
            }
        }
    }
    return best;
}

// Buggy early-return Pearson (line 193)
int pearson_early_return(const int c[], int n, int reverse_order) {
    if (n <= 1) return 0;
    int g[50];
    int i_start = reverse_order ? n - 1 : 1;
    int i_end   = reverse_order ? 0 : n;
    int i_step  = reverse_order ? -1 : 1;
    for (int i = i_start; i != i_end; i += i_step) {
        int rem = c[i - 1] - 1;
        for (int k = 0; k < n; k++) { g[k] = rem / c[k]; rem -= g[k] * c[k]; }
        int j_start = reverse_order ? n - 1 : i;
        int j_end   = reverse_order ? i - 1 : n;
        int j_step  = reverse_order ? -1 : 1;
        for (int j = j_start; j != j_end; j += j_step) {
            int w = 0, cnt = 0;
            for (int k = 0; k < j; k++) { w += g[k] * c[k]; cnt += g[k]; }
            w += (g[j] + 1) * c[j];
            cnt += g[j] + 1;
            if (cnt < greedy_count_i32(c, n, w)) return w;
        }
    }
    return 0;
}

// Exact DP solver for small systems up to c[0] + c[1] - 1
int dp_first_counterexample(const int c[], int n) {
    if (n <= 1) return 0;
    int limit = c[0] + c[1] - 1;
    int *dp = malloc((limit + 1) * sizeof(int));
    dp[0] = 0;
    int ans = 0;
    for (int x = 1; x <= limit; x++) {
        int best = INT_MAX;
        for (int i = 0; i < n; i++) {
            if (c[i] <= x && dp[x - c[i]] + 1 < best) best = dp[x - c[i]] + 1;
        }
        dp[x] = best;
        if (greedy_count_i32(c, n, x) > best) {
            ans = x;
            break;
        }
    }
    free(dp);
    return ans;
}

int main(void) {
    // 1. Table inputs (lines 170-172)
    int t1[] = {1};
    int t2[] = {7, 5, 1};
    int t3[] = {999999997, 999999937, 500000003, 7, 1};
    printf("Table 1 (1): pearson=%d, dp=%d\n", pearson_first_counterexample_i32(t1, 1), dp_first_counterexample(t1, 1));
    printf("Table 2 (7,5,1): pearson=%d, dp=%d\n", pearson_first_counterexample_i32(t2, 3), dp_first_counterexample(t2, 3));
    printf("Table 3 (test system): pearson=%d\n", pearson_first_counterexample_i32(t3, 5));

    // Max possible 32-bit boundary test: 10^9, 10^9 - 1, 500000001, 1
    int tmax[] = {1000000000, 999999999, 500000001, 1};
    printf("Max 10^9 boundary test: pearson=%d\n", pearson_first_counterexample_i32(tmax, 4));

    // 2. 1,012 small systems (lines 189-190)
    int sys[1012][3];
    int len[1012];
    int idx = 0;
    for (int a = 46; a >= 3; a--) {
        for (int b = a - 1; b >= 2; b--) {
            sys[idx][0] = a; sys[idx][1] = b; sys[idx][2] = 1;
            len[idx] = 3;
            idx++;
        }
    }
    for (int a = 23; a >= 2; a--) {
        sys[idx][0] = a; sys[idx][1] = 1;
        len[idx] = 2;
        idx++;
    }
    printf("Total constructed small systems: %d\n", idx);

    clock_t c0 = clock();
    int p_out[1012];
    for (int i = 0; i < idx; i++) {
        p_out[i] = pearson_first_counterexample_i32(sys[i], len[i]);
    }
    clock_t c1 = clock();
    double dt = (double)(c1 - c0) / CLOCKS_PER_SEC;

    int mismatch = 0, zero_cnt = 0, nonzero_cnt = 0;
    for (int i = 0; i < idx; i++) {
        int d = dp_first_counterexample(sys[i], len[i]);
        if (d != p_out[i]) mismatch++;
        if (p_out[i] == 0) zero_cnt++;
        else nonzero_cnt++;
    }
    printf("1,012 systems time: %.6f s, mismatch=%d, canonical(0)=%d, non-canonical=%d\n",
           dt, mismatch, zero_cnt, nonzero_cnt);

    // 3. {6, 5, 1} and {6, 5, 3, 1} early-return test (lines 192-193)
    int t651[] = {6, 5, 1};
    int t6531[] = {6, 5, 3, 1};
    printf("{6,5,1} first counterexample = %d\n", pearson_first_counterexample_i32(t651, 3));
    printf("{6,5,3,1} exact=%d, early_fwd=%d, early_rev=%d\n",
           pearson_first_counterexample_i32(t6531, 4),
           pearson_early_return(t6531, 4, 0),
           pearson_early_return(t6531, 4, 1));

    // 4. 20,000 random coin systems (line 195)
    uint32_t rng = 2026;
    int rand_mismatch = 0;
    for (int t = 0; t < 20000; t++) {
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        int k = 2 + (rng % 7); // 2..8 coins from 2..39
        int pool[38];
        for (int i = 0; i < 38; i++) pool[i] = i + 2;
        for (int i = 0; i < k; i++) {
            rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
            int j = i + (rng % (38 - i));
            int tmp = pool[i]; pool[i] = pool[j]; pool[j] = tmp;
        }
        // sort decreasing
        for (int i = 0; i < k; i++)
            for (int j = i + 1; j < k; j++)
                if (pool[i] < pool[j]) { int tmp = pool[i]; pool[i] = pool[j]; pool[j] = tmp; }
        int coins[10];
        for (int i = 0; i < k; i++) coins[i] = pool[i];
        coins[k] = 1;
        if (pearson_first_counterexample_i32(coins, k + 1) != dp_first_counterexample(coins, k + 1))
            rand_mismatch++;
    }
    printf("20,000 random systems mismatch vs DP: %d\n", rand_mismatch);
    return 0;
}
