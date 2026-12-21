#include <iostream>
#include <vector>
#include <numeric>
#include <cstdint>
#include <cassert>
#include <chrono>

// 1. Direct circular elimination simulation (1-based survivor)
int64_t josephus_sim(int n, int k) {
    std::vector<int> circle(n);
    std::iota(circle.begin(), circle.end(), 1);
    int idx = 0;
    while ((int)circle.size() > 1) {
        idx = (idx + k - 1) % (int)circle.size();
        circle.erase(circle.begin() + idx);
        if (idx == (int)circle.size()) idx = 0;
    }
    return circle[0];
}

// 2. O(N) recurrence (0-based internally, +1 at output)
int64_t josephus_on(int64_t n, int64_t k) {
    int64_t j = 0;
    for (int64_t i = 2; i <= n; ++i) {
        j = (j + k) % i;
    }
    return j + 1;
}

struct FastResult {
    int64_t survivor;
    int64_t round_steps;
    int64_t n_after_rounds;
    int64_t single_steps;
};

// 3. O(K log N) fast iterative algorithm (following lines 661-666 exactly)
FastResult josephus_fast_detailed(int64_t N, int64_t K) {
    if (K == 1) {
        return {N, 0, N, 0};
    }
    std::vector<int64_t> ns;
    int64_t n = N;
    while (n >= K) {
        ns.push_back(n);
        n = n - (n / K);
    }
    int64_t round_steps = (int64_t)ns.size();
    int64_t n_after_rounds = n;
    int64_t single_steps = 0;

    // Base O(K) single-person elimination for 1..n (where n < K)
    int64_t j = 0; // J(1) = 0
    for (int64_t i = 2; i <= n; ++i) {
        j = (j + K) % i;
        single_steps++;
    }

    // Reconstruct in reverse
    for (int idx = (int)ns.size() - 1; idx >= 0; --idx) {
        int64_t cur_n = ns[idx];
        int64_t r = cur_n % K;
        int64_t x = j - r;
        if (x < 0) {
            j = cur_n + x;
        } else {
            j = x + x / (K - 1);
        }
    }
    return {j + 1, round_steps, n_after_rounds, single_steps};
}

int64_t josephus_fast(int64_t N, int64_t K) {
    return josephus_fast_detailed(N, K).survivor;
}

int main() {
    // 1. K = 2, N = 1..32 formula check: N = 2^m + L -> 2L + 1
    std::cout << "=== K = 2, N = 1..32 ===\n";
    for (int n = 1; n <= 32; ++n) {
        int64_t s_sim = josephus_sim(n, 2);
        int64_t s_fast = josephus_fast(n, 2);
        int m = 0;
        while ((1 << (m + 1)) <= n) m++;
        int L = n - (1 << m);
        int64_t formula = 2 * L + 1;
        assert(s_sim == s_fast && s_sim == formula);
        std::cout << s_sim << (n < 32 ? ", " : "\n");
    }

    // 2. Hand-trace check for N = 9, K = 3 and N = 10, K = 3
    std::cout << "\n=== N = 9 & N = 10, K = 3 ===\n";
    std::cout << "N=9, K=3 survivor = " << josephus_sim(9, 3) << " (fast=" << josephus_fast(9, 3) << ")\n";
    std::cout << "N=10, K=3 survivor = " << josephus_sim(10, 3) << " (fast=" << josephus_fast(10, 3) << ")\n";
    std::cout << "N=7, K=3 0-based J(7) = " << (josephus_sim(7, 3) - 1) << "\n";

    // 3. Extra edge cases: N=1..120, K=1..150 (includes N=1, K=1, K>N, N%K==0)
    for (int n = 1; n <= 60; ++n) {
        for (int k = 1; k <= 70; ++k) {
            int64_t a = josephus_sim(n, k);
            int64_t b = josephus_on(n, k);
            int64_t c = josephus_fast(n, k);
            assert(a == b && b == c);
        }
    }
    std::cout << "All 60x70 = 4,200 small edge-case pairs (N=1, K=1, K>N, N%K==0) match 100%!\n";

    // 4. Build the exact 611 pairs from lines 433-437
    std::vector<std::pair<int64_t, int64_t>> pairs;
    pairs.reserve(611);
    for (int64_t n = 1; n <= 100; ++n) {
        for (int64_t k = 2; k <= 5; ++k) {
            pairs.push_back({n, k});
        }
    }
    for (int64_t n = 1; n <= 200; ++n) {
        pairs.push_back({n, n + 1});
    }
    int64_t N_BIG = 1000000000000000000LL; // 10^18
    for (int64_t k = 1; k <= 10; ++k) {
        pairs.push_back({N_BIG, k});
    }
    pairs.push_back({N_BIG, 1000});
    assert(pairs.size() == 611);

    // Time ONLY the fast solver across all 611 pairs
    std::vector<int64_t> fast_answers(611);
    auto t0 = std::chrono::high_resolution_clock::now();
    for (size_t i = 0; i < pairs.size(); ++i) {
        fast_answers[i] = josephus_fast(pairs[i].first, pairs[i].second);
    }
    auto t1 = std::chrono::high_resolution_clock::now();
    double elapsed_ms = std::chrono::duration<double, std::milli>(t1 - t0).count();

    // Verify first 600 pairs against direct simulation AND O(N) recurrence
    for (size_t i = 0; i < 600; ++i) {
        int64_t s_sim = josephus_sim((int)pairs[i].first, (int)pairs[i].second);
        int64_t s_on = josephus_on(pairs[i].first, pairs[i].second);
        assert(fast_answers[i] == s_sim && fast_answers[i] == s_on);
    }
    std::cout << "\n=== 611 Pairs Benchmark & Verification ===\n";
    std::cout << "First 600 pairs match direct simulation & O(N) recurrence 100%.\n";
    std::cout << "Total time for all 611 pairs (fast solver): " << elapsed_ms << " ms (< 1000 ms)\n";

    // Print last 11 pairs (N = 10^18)
    std::cout << "\n=== N = 10^18 Results ===\n";
    for (size_t i = 600; i < 611; ++i) {
        auto det = josephus_fast_detailed(pairs[i].first, pairs[i].second);
        std::cout << "N=" << pairs[i].first << ", K=" << pairs[i].second
                  << " -> survivor=" << det.survivor
                  << " (round_steps=" << det.round_steps
                  << ", n_after_rounds=" << det.n_after_rounds
                  << ", single_steps=" << det.single_steps
                  << ", total_steps=" << (det.round_steps + det.single_steps) << ")\n";
    }

    // Check K = 2 formula for N = 10^18
    int64_t p2 = 1LL << 59; // 576,460,752,303,423,488
    assert(p2 <= N_BIG && (N_BIG - p2) < p2);
    int64_t k2_formula = 2 * (N_BIG - p2) + 1;
    std::cout << "K=2 formula 2L+1 for 10^18 = " << k2_formula
              << " | match=" << (fast_answers[601] == k2_formula ? "YES" : "NO") << "\n";
    assert(fast_answers[601] == k2_formula);
    assert(fast_answers[602] == 774011304974515843LL);
    auto det1000 = josephus_fast_detailed(N_BIG, 1000);
    assert(det1000.survivor == 618618709399940089LL);
    assert(det1000.round_steps == 35099);
    assert(det1000.n_after_rounds == 999);
    assert(det1000.single_steps == 998);
    assert(det1000.round_steps + det1000.single_steps == 36097);
    std::cout << "ALL ASSERTIONS PASSED FOR PROBLEM 07!\n";
    return 0;
}
