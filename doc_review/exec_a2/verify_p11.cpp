#include <iostream>
#include <vector>
#include <numeric>
#include <algorithm>
#include <random>
#include <cstdint>
#include <cassert>
#include <chrono>
#include <iomanip>
#include <omp.h>

// Exact recursive backtrack from lines 567-579
struct BacktrackSolver {
    int N;
    int target;
    int64_t calls = 0;
    int64_t solutions = 0;

    void backtrack(int start, int sum) {
        calls++;
        if (sum == target) {
            solutions++;
            return;
        }
        if (sum > target || start > N) {
            return;
        }
        if (sum + (start + N) * (N - start + 1) / 2 < target) {
            return;
        }
        for (int num = start; num <= N; ++num) {
            if (sum + num > target) {
                break;
            }
            backtrack(num + 1, sum + num);
        }
    }
};

// Modified backtrack where remaining-sum check is moved right before child call (line 595 & 738)
struct BacktrackChildPrune {
    int N;
    int target;
    int64_t calls = 0;
    int64_t solutions = 0;

    void backtrack(int start, int sum) {
        calls++;
        if (sum == target) {
            solutions++;
            return;
        }
        if (sum > target || start > N) {
            return;
        }
        for (int num = start; num <= N; ++num) {
            if (sum + num > target) {
                break;
            }
            int nstart = num + 1;
            int nsum = sum + num;
            int rem = (nstart <= N) ? (nstart + N) * (N - nstart + 1) / 2 : 0;
            if (nsum + rem < target) {
                continue; // or break, since nsum + rem decreases as num increases!
            }
            backtrack(nstart, nsum);
        }
    }
};

// Forward DP from lines 700-701
std::pair<int64_t, int64_t> solve_dp(int N, int target, std::vector<std::vector<int64_t>>* sub_out = nullptr) {
    // dp[start][sum] for start = 1..N+1, sum = 0..target
    std::vector<std::vector<__int128>> dp(N + 2, std::vector<__int128>(target + 1, 0));
    dp[1][0] = 1;

    for (int sum = 0; sum < target; ++sum) {
        for (int start = 1; start <= N; ++start) {
            __int128 ways = dp[start][sum];
            if (ways == 0) continue;
            if (sum + (start + N) * (N - start + 1) / 2 < target) continue;
            for (int num = start; num <= N; ++num) {
                if (sum + num > target) break;
                dp[num + 1][sum + num] += ways;
            }
        }
    }

    __int128 total_calls = 0, total_sols = 0;
    for (int start = 1; start <= N + 1; ++start) {
        for (int sum = 0; sum <= target; ++sum) {
            total_calls += dp[start][sum];
        }
        total_sols += dp[start][target];
    }
    // Verify fits in signed 64-bit integer
    assert(total_calls <= INT64_MAX && total_sols <= INT64_MAX);

    // Optional backward DP to get subtree call size from every (start, sum)
    if (sub_out) {
        sub_out->assign(N + 2, std::vector<int64_t>(target + 1, 0));
        for (int sum = target; sum >= 0; --sum) {
            for (int start = N + 1; start >= 1; --start) {
                int64_t sc = 1;
                if (sum < target && start <= N && sum + (start + N) * (N - start + 1) / 2 >= target) {
                    for (int num = start; num <= N; ++num) {
                        if (sum + num > target) break;
                        sc += (*sub_out)[num + 1][sum + num];
                    }
                }
                (*sub_out)[start][sum] = sc;
            }
        }
    }

    return {(int64_t)total_calls, (int64_t)total_sols};
}

// Knuth random path estimator for subset-sum backtrack
template <bool USE_MOD>
long double knuth_path_subset_sum(int N, int target, std::mt19937& rng) {
    int start = 1, sum = 0;
    long double est = 1.0L;
    long double prod = 1.0L;
    while (true) {
        if (sum == target || sum > target || start > N) break;
        if (sum + (start + N) * (N - start + 1) / 2 < target) break;
        // Candidates are num = start .. max_num where sum + num <= target and num <= N
        int max_num = std::min(N, target - sum);
        if (max_num < start) break;
        int c = max_num - start + 1;
        prod *= (long double)c;
        est += prod;
        int pick_offset;
        if constexpr (USE_MOD) {
            pick_offset = (int)(rng() % (uint32_t)c);
        } else {
            std::uniform_int_distribution<int> dist(0, c - 1);
            pick_offset = dist(rng);
        }
        int num = start + pick_offset;
        start = num + 1;
        sum = sum + num;
    }
    return est;
}

// N-Queen exact visited states (without symmetry breaking, empty board = root)
int64_t nqueen_dfs(int row, int N, uint32_t cols, uint32_t d1, uint32_t d2) {
    int64_t visited = 1;
    if (row == N) return visited;
    uint32_t avail = ((1U << N) - 1U) & ~(cols | d1 | d2);
    while (avail) {
        uint32_t bit = avail & -avail;
        avail -= bit;
        visited += nqueen_dfs(row + 1, N, cols | bit, (d1 | bit) << 1, (d2 | bit) >> 1);
    }
    return visited;
}

long double knuth_path_nqueen(int N, std::mt19937& rng) {
    uint32_t cols = 0, d1 = 0, d2 = 0;
    long double est = 1.0L;
    long double prod = 1.0L;
    int cands[20];
    for (int row = 0; row < N; ++row) {
        uint32_t avail = ((1U << N) - 1U) & ~(cols | d1 | d2);
        if (!avail) break;
        int c = 0;
        while (avail) {
            uint32_t bit = avail & -avail;
            avail -= bit;
            cands[c++] = (int)bit;
        }
        prod *= (long double)c;
        est += prod;
        std::uniform_int_distribution<int> dist(0, c - 1);
        uint32_t pick = (uint32_t)cands[dist(rng)];
        cols |= pick;
        d1 = (d1 | pick) << 1;
        d2 = (d2 | pick) >> 1;
    }
    return est;
}

int main() {
    // 1. All 10 rows of table lines 706-718
    struct Row { int N, target; int64_t doc_calls, doc_sols; };
    std::vector<Row> table = {
        {4, 5, 9, 2},
        {10, 20, 251, 31},
        {20, 60, 50643, 3991},
        {25, 100, 1578322, 90888},
        {30, 150, 47957871, 2153421},
        {30, 200, 244740290, 7026242},
        {36, 250, 6291760698LL, 187385984LL},
        {40, 300, 72738198430LL, 2016576382LL},
        {50, 500, 93425834483684LL, 1821100819805LL},
        {60, 800, 182108577393260065LL, 2370644906490213LL}
    };

    std::cout << "=== Problem 11: 10 DP Rows Verification ===\n";
    for (const auto& r : table) {
        auto t0 = std::chrono::high_resolution_clock::now();
        auto [calls, sols] = solve_dp(r.N, r.target);
        auto t1 = std::chrono::high_resolution_clock::now();
        double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
        bool ok = (calls == r.doc_calls && sols == r.doc_sols);
        std::cout << "(" << r.N << ", " << r.target << "): calls=" << calls
                  << ", sols=" << sols << " | match=" << (ok ? "YES" : "NO")
                  << " (" << ms << " ms)\n";
        assert(ok);
        if (r.N <= 30) {
            BacktrackSolver bs{r.N, r.target, 0, 0};
            bs.backtrack(1, 0);
            assert(bs.calls == calls && bs.solutions == sols);
        }
    }

    // 2. Actual full recursive backtracking on (36, 250) in parallel across 36 root children!
    {
        int N = 36, target = 250;
        std::vector<std::vector<int64_t>> sub;
        solve_dp(N, target, &sub);

        std::vector<int64_t> branch_calls(N + 1, 0);
        std::vector<int64_t> branch_sols(N + 1, 0);
        auto t0 = std::chrono::high_resolution_clock::now();
        #pragma omp parallel for schedule(dynamic)
        for (int num = 1; num <= N; ++num) {
            BacktrackSolver bs{N, target, 0, 0};
            bs.backtrack(num + 1, num);
            branch_calls[num] = bs.calls;
            branch_sols[num] = bs.solutions;
        }
        auto t1 = std::chrono::high_resolution_clock::now();
        double sec = std::chrono::duration<double>(t1 - t0).count();

        int64_t actual_total_calls = 1; // root (1, 0)
        int64_t actual_total_sols = 0;
        for (int num = 1; num <= N; ++num) {
            assert(branch_calls[num] == sub[num + 1][num]);
            actual_total_calls += branch_calls[num];
            actual_total_sols += branch_sols[num];
        }
        std::cout << "\n=== Actual Full Backtracking of (36, 250) ===\n";
        std::cout << "Actual calls=" << actual_total_calls << ", actual sols=" << actual_total_sols
                  << " (4-core wall time=" << sec << " s)\n";
        assert(actual_total_calls == 6291760698LL && actual_total_sols == 187385984LL);

        std::cout << std::fixed << std::setprecision(3);
        for (int num = 1; num <= 5; ++num) {
            double pct = 100.0 * (double)branch_calls[num] / (double)actual_total_calls;
            std::cout << "  First choice " << num << ": calls=" << branch_calls[num]
                      << " (" << pct << "%)\n";
        }
    }

    // 3. Check 36 * 35 * ... * 23 overflow of 2^64 - 1 (line 721)
    {
        __int128 prod = 1;
        for (int x = 36; x >= 23; --x) prod *= x;
        __int128 u64max = (__int128)UINT64_MAX;
        std::cout << "\n36*35*...*23 > 2^64-1? " << (prod > u64max ? "YES" : "NO")
                  << " (ratio to 2^64-1 = " << (double)((long double)prod / (long double)u64max) << ")\n";
        assert(prod > u64max);
    }

    // 4. (4, 5) pruning before child call check & exact Knuth expectation check
    {
        BacktrackChildPrune bcp{4, 5, 0, 0};
        bcp.backtrack(1, 0);
        std::cout << "\n(4, 5) child-before-call pruning: calls=" << bcp.calls
                  << ", sols=" << bcp.solutions << " (doc: 9 -> 8, sols 2)\n";
        assert(bcp.calls == 8 && bcp.solutions == 2);
    }

    // 5. Knuth estimation on (36, 250) with seeds 1..10 (100k and 1M paths)
    std::cout << "\n=== Knuth Estimation on (36, 250), Seeds 1..10 ===\n";
    long double true_calls = 6291760698.0L;
    for (int mode = 0; mode < 2; ++mode) {
        std::cout << "--- RNG Mode: " << (mode == 0 ? "uniform_int_distribution" : "rng() % c") << " ---\n";
        for (int paths : {100000, 1000000}) {
            std::vector<double> seed_pcts;
            for (int s = 1; s <= 10; ++s) {
                std::mt19937 rng(s);
                long double sum_est = 0.0L;
                std::vector<long double> all_ests;
                if (paths == 1000000 && s == 1) all_ests.reserve(paths);
                for (int i = 0; i < paths; ++i) {
                    long double e = (mode == 0)
                        ? knuth_path_subset_sum<false>(36, 250, rng)
                        : knuth_path_subset_sum<true>(36, 250, rng);
                    sum_est += e;
                    if (paths == 1000000 && s == 1) all_ests.push_back(e);
                }
                long double mean_est = sum_est / paths;
                double pct = (double)(100.0L * mean_est / true_calls);
                seed_pcts.push_back(pct);

                if (paths == 1000000 && s == 1 && mode == 0) {
                    std::sort(all_ests.begin(), all_ests.end());
                    long double med = 0.5L * (all_ests[paths / 2 - 1] + all_ests[paths / 2]);
                    int64_t cnt_gt = 0;
                    long double sum_gt = 0.0L;
                    for (long double v : all_ests) {
                        if (v > true_calls) { cnt_gt++; sum_gt += v; }
                    }
                    std::cout << std::scientific << std::setprecision(3);
                    std::cout << "  [1M seed 1 dist] median/true = " << (double)(med / true_calls)
                              << std::fixed << std::setprecision(3)
                              << ", paths > true = " << (100.0 * cnt_gt / paths) << "%"
                              << ", share of sum = " << (double)(100.0L * sum_gt / sum_est) << "%\n";
                }
            }
            std::vector<double> sorted_pcts = seed_pcts;
            std::sort(sorted_pcts.begin(), sorted_pcts.end());
            double avg = std::accumulate(sorted_pcts.begin(), sorted_pcts.end(), 0.0) / 10.0;
            double med = 0.5 * (sorted_pcts[4] + sorted_pcts[5]);
            std::cout << std::fixed << std::setprecision(3);
            std::cout << "  paths=" << paths
                      << " | avg=" << avg << "%"
                      << " | median=" << med << "%"
                      << " | min=" << sorted_pcts.front() << "%"
                      << " | max=" << sorted_pcts.back() << "%\n";
        }
    }

    // 6. N-Queen N = 14 exact visited states & Knuth estimation (100k paths x 5 runs)
    std::cout << "\n=== N-Queen N = 14 Exact Visited States & Knuth Estimation ===\n";
    int NQ = 14;
    std::vector<int64_t> col_vis(NQ, 0);
    #pragma omp parallel for schedule(dynamic)
    for (int col = 0; col < NQ; ++col) {
        uint32_t bit = 1U << col;
        col_vis[col] = nqueen_dfs(1, NQ, bit, bit << 1, bit >> 1);
    }
    int64_t total_nq_vis = 1; // empty board root
    for (int col = 0; col < NQ; ++col) total_nq_vis += col_vis[col];
    std::cout << "Total N=14 visited states (incl. empty root): " << total_nq_vis << "\n";
    std::cout << "Col 0 (leftmost) branch: " << col_vis[0]
              << ", Col 6 & 7 (middle two): " << col_vis[6] << ", " << col_vis[7] << "\n";
    assert(total_nq_vis == 27358553LL);
    assert(col_vis[0] == 1603895LL && col_vis[13] == 1603895LL);
    assert(col_vis[6] == 2136838LL && col_vis[7] == 2136838LL);

    for (int s = 1; s <= 5; ++s) {
        std::mt19937 rng(s);
        long double sum_e = 0.0L;
        int P = 100000;
        for (int i = 0; i < P; ++i) sum_e += knuth_path_nqueen(NQ, rng);
        long double mean_e = sum_e / P;
        double diff_pct = (double)(100.0L * (mean_e - total_nq_vis) / total_nq_vis);
        std::cout << std::fixed << std::setprecision(3);
        std::cout << "  N-Queen N=14 seed " << s << " (100k paths): est=" << (double)mean_e
                  << " (error=" << (diff_pct >= 0 ? "+" : "") << diff_pct << "%)\n";
    }
    std::cout << "ALL ASSERTIONS PASSED FOR PROBLEM 11!\n";
    return 0;
}
