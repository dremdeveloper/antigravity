#include <stdio.h>
#include <stdlib.h>

typedef struct { int s, e; } Interval;

int overlaps(Interval a, Interval b, int closed_touch) {
    if (closed_touch) return !(a.e < b.s || b.e < a.s); // [s, e]
    return (a.s < b.e && b.s < a.e); // [s, e)
}

int brute_opt(const Interval iv[], int n, int closed_touch) {
    int best = 0;
    int total = 1 << n;
    for (int mask = 0; mask < total; mask++) {
        int cnt = 0, ok = 1;
        for (int i = 0; i < n && ok; i++) {
            if (!((mask >> i) & 1)) continue;
            cnt++;
            for (int j = i + 1; j < n; j++) {
                if (((mask >> j) & 1) && overlaps(iv[i], iv[j], closed_touch)) {
                    ok = 0; break;
                }
            }
        }
        if (ok && cnt > best) best = cnt;
    }
    return best;
}

void dynamic_greedy_dfs(const Interval iv[], int n, int alive_mask, int picked,
                        int closed_touch, int *min_p, int *max_p) {
    if (alive_mask == 0) {
        if (picked < *min_p) *min_p = picked;
        if (picked > *max_p) *max_p = picked;
        return;
    }
    int deg[16];
    int min_deg = 100;
    for (int i = 0; i < n; i++) {
        if (!((alive_mask >> i) & 1)) continue;
        int d = 0;
        for (int j = 0; j < n; j++) {
            if (j == i || !((alive_mask >> j) & 1)) continue;
            if (overlaps(iv[i], iv[j], closed_touch)) d++;
        }
        deg[i] = d;
        if (d < min_deg) min_deg = d;
    }
    for (int i = 0; i < n; i++) {
        if (!((alive_mask >> i) & 1) || deg[i] != min_deg) continue;
        int next_mask = alive_mask & ~(1 << i);
        for (int j = 0; j < n; j++) {
            if (((next_mask >> j) & 1) && overlaps(iv[i], iv[j], closed_touch))
                next_mask &= ~(1 << j);
        }
        dynamic_greedy_dfs(iv, n, next_mask, picked + 1, closed_touch, min_p, max_p);
    }
}

void static_greedy_dfs(const Interval iv[], int n, const int deg0[], int alive_mask,
                       int picked, int closed_touch, int *min_p, int *max_p) {
    if (alive_mask == 0) {
        if (picked < *min_p) *min_p = picked;
        if (picked > *max_p) *max_p = picked;
        return;
    }
    int min_deg = 100;
    for (int i = 0; i < n; i++) {
        if (((alive_mask >> i) & 1) && deg0[i] < min_deg) min_deg = deg0[i];
    }
    for (int i = 0; i < n; i++) {
        if (!((alive_mask >> i) & 1) || deg0[i] != min_deg) continue;
        int next_mask = alive_mask & ~(1 << i);
        for (int j = 0; j < n; j++) {
            if (((next_mask >> j) & 1) && overlaps(iv[i], iv[j], closed_touch))
                next_mask &= ~(1 << j);
        }
        static_greedy_dfs(iv, n, deg0, next_mask, picked + 1, closed_touch, min_p, max_p);
    }
}

void test_case(const char *label, const Interval iv[], int n, int closed_touch, int use_static) {
    int opt = brute_opt(iv, n, closed_touch);
    int min_p = 100, max_p = -1;
    int deg0[16] = {0};
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++)
            if (i != j && overlaps(iv[i], iv[j], closed_touch)) deg0[i]++;

    if (use_static)
        static_greedy_dfs(iv, n, deg0, (1 << n) - 1, 0, closed_touch, &min_p, &max_p);
    else
        dynamic_greedy_dfs(iv, n, (1 << n) - 1, 0, closed_touch, &min_p, &max_p);

    printf("%-38s: n=%2d, opt=%d, greedy=[%d..%d], counterexample=%s\n",
           label, n, opt, min_p, max_p, (max_p < opt ? "YES" : "NO"));
}

int main(void) {
    // 5-interval check (line 228)
    Interval iv5[] = {{0,2},{1,3},{2,4},{3,5},{4,6}};
    test_case("5-interval chain [s,e)", iv5, 5, 0, 0);

    // 11-interval counterexample with duplicate intervals (line 313)
    Interval iv11_dup[] = {
        {0,2},{3,5},{6,8},{9,11},
        {1,4},{1,4},{1,4},
        {4,7},
        {7,10},{7,10},{7,10}
    };
    test_case("11-interval dup [s,e) dynamic", iv11_dup, 11, 0, 0);
    test_case("11-interval dup [s,e] touch=overlap", iv11_dup, 11, 1, 0);

    // Print initial degrees of middle [4,7) under both rules
    int d_open = 0, d_closed = 0;
    for (int j = 0; j < 11; j++) {
        if (j == 7) continue;
        if (overlaps(iv11_dup[7], iv11_dup[j], 0)) d_open++;
        if (overlaps(iv11_dup[7], iv11_dup[j], 1)) d_closed++;
    }
    printf("  middle [4,7) conflicts: open=%d, closed(touch)=%d\n", d_open, d_closed);

    // 11-interval distinct endpoints (line 318)
    Interval iv11_dist[] = {
        {0,20},{30,50},{60,80},{90,110},
        {10,40},{11,39},{12,38},
        {40,70},
        {70,100},{71,101},{72,102}
    };
    test_case("11-interval distinct [s,e) dynamic", iv11_dist, 11, 0, 0);

    // 9-interval counterexample for static vs dynamic (line 321-322)
    Interval iv9[] = {
        {0,3},{1,5},{2,6},{4,8},{7,10},{9,13},{11,15},{12,16},{14,17}
    };
    test_case("9-interval [s,e) STATIC initial deg", iv9, 9, 0, 1);
    test_case("9-interval [s,e] STATIC touch=overlap", iv9, 9, 1, 1);
    test_case("9-interval [s,e) DYNAMIC recount", iv9, 9, 0, 0);

    // Exhaustive check: can <= 8 intervals be a counterexample for STATIC initial deg?
    // Using canonical interval representation [i, r_i + 1) from line 316-317!
    int found8 = 0;
    for (int n = 1; n <= 8; n++) {
        // recursive check of all n! canonical interval graphs
        int r[8];
        // iterative mixed-radix enumeration over n! choices: r[i] in [i, n-1]
        int total_cases = 1;
        for (int i = 1; i <= n; i++) total_cases *= i;
        for (int code = 0; code < total_cases; code++) {
            int tmp = code;
            Interval cur[8];
            for (int i = 0; i < n; i++) {
                int choices = n - i;
                r[i] = i + (tmp % choices);
                tmp /= choices;
                cur[i].s = i;
                cur[i].e = r[i] + 1;
            }
            int opt = brute_opt(cur, n, 0);
            int deg0[16] = {0};
            for (int i = 0; i < n; i++)
                for (int j = 0; j < n; j++)
                    if (i != j && overlaps(cur[i], cur[j], 0)) deg0[i]++;
            int min_p = 100, max_p = -1;
            static_greedy_dfs(cur, n, deg0, (1 << n) - 1, 0, 0, &min_p, &max_p);
            if (max_p < opt) { found8 = 1; break; }
        }
    }
    printf("Any counterexample for STATIC initial deg with n <= 8? %s\n", found8 ? "YES" : "NO");

    return 0;
}
