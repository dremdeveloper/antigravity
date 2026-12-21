#include <iostream>
#include <vector>
#include <numeric>
#include <algorithm>
#include <random>
#include <cstdint>
#include <cassert>
#include <iomanip>

struct InsertStats {
    int64_t comps = 0;
    int64_t total_steps = 0;
    int64_t step_ge[6] = {0, 0, 0, 0, 0, 0}; // steps >= 1..5
};

// 1-indexed max-heap sequential insertion following lines 503-509
InsertStats heap_sequential_insert(const std::vector<int>& input, std::vector<int>& h_out) {
    int N = (int)input.size();
    h_out.assign(N + 1, 0);
    InsertStats st;
    for (int i = 1; i <= N; ++i) {
        h_out[i] = input[i - 1];
        int cur = i;
        int steps = 0;
        while (cur > 1) {
            int p = cur / 2;
            st.comps++; // parent-child comparison (includes stopping comparison)
            if (h_out[p] < h_out[cur]) {
                std::swap(h_out[p], h_out[cur]);
                cur = p;
                steps++;
            } else {
                break;
            }
            // Note: if cur reaches 1 (root), while loop terminates with NO extra comparison!
        }
        if (i > 1) { // excluding the first element placed at root (line 520)
            st.total_steps += steps;
            for (int k = 1; k <= 5; ++k) {
                if (steps >= k) st.step_ge[k]++;
            }
        }
    }
    return st;
}

// 1-indexed max-heap bottom-up construction following lines 490 & 503-509
int64_t heap_bottom_up(const std::vector<int>& input, std::vector<int>& h_out) {
    int N = (int)input.size();
    h_out.assign(N + 1, 0);
    for (int i = 1; i <= N; ++i) h_out[i] = input[i - 1];
    int64_t comps = 0;
    for (int start = N / 2; start >= 1; --start) {
        int cur = start;
        while (2 * cur <= N) {
            int left = 2 * cur;
            int right = left + 1;
            int larger = left;
            if (right <= N) {
                comps++; // two children -> 1 comparison to choose larger child
                if (h_out[right] > h_out[left]) {
                    larger = right;
                }
            }
            // one child -> 0 comparisons to choose larger child
            comps++; // parent-child comparison (includes stopping comparison)
            if (h_out[cur] < h_out[larger]) {
                std::swap(h_out[cur], h_out[larger]);
                cur = larger;
            } else {
                break;
            }
        }
    }
    return comps;
}

void verify_max_heap(const std::vector<int>& h, int N) {
    for (int i = 2; i <= N; ++i) {
        assert(h[i / 2] >= h[i]);
    }
    std::vector<int> seen(N + 1, 0);
    for (int i = 1; i <= N; ++i) {
        assert(h[i] >= 1 && h[i] <= N);
        seen[h[i]]++;
    }
    for (int i = 1; i <= N; ++i) assert(seen[i] == 1);
}

int main() {
    // 1. Check 1..32 ascending: steps of last element 32
    {
        std::vector<int> asc32(32), h;
        std::iota(asc32.begin(), asc32.end(), 1);
        int cur = 32, steps = 0;
        std::cout << "Ascending 1..32 path of 32: 32";
        while (cur > 1) { cur /= 2; steps++; std::cout << " -> " << cur; }
        std::cout << " (steps=" << steps << ")\n";
        assert(steps == 5);
    }

    // 2. N = 10,000, 100,000, 1,000,000 table (Random 5 seeds, Ascending, Descending)
    std::cout << "\n=== Heap Construction Comparisons per Element ===\n";
    for (int N : {10000, 100000, 1000000}) {
        std::vector<int> asc(N), desc(N);
        std::iota(asc.begin(), asc.end(), 1);
        for (int i = 0; i < N; ++i) desc[i] = N - i;

        std::vector<int> h1, h2;
        auto st_asc = heap_sequential_insert(asc, h1);
        verify_max_heap(h1, N);
        int64_t bu_asc = heap_bottom_up(asc, h2);
        verify_max_heap(h2, N);

        auto st_desc = heap_sequential_insert(desc, h1);
        verify_max_heap(h1, N);
        int64_t bu_desc = heap_bottom_up(desc, h2);
        verify_max_heap(h2, N);
        assert(st_desc.comps == N - 1);
        assert(bu_desc == N - 1);

        // Random 5 seeds (seeds 1..5)
        double sum_rand_ins = 0.0, sum_rand_bu = 0.0;
        double sum_steps_avg = 0.0;
        double sum_ge[6] = {0};
        for (int s = 1; s <= 5; ++s) {
            std::mt19937 rng(s);
            std::vector<int> rnd = asc;
            std::shuffle(rnd.begin(), rnd.end(), rng);

            auto st_r = heap_sequential_insert(rnd, h1);
            verify_max_heap(h1, N);
            int64_t bu_r = heap_bottom_up(rnd, h2);
            verify_max_heap(h2, N);

            sum_rand_ins += (double)st_r.comps / N;
            sum_rand_bu += (double)bu_r / N;
            sum_steps_avg += (double)st_r.total_steps / (N - 1);
            for (int k = 1; k <= 4; ++k) {
                sum_ge[k] += 100.0 * (double)st_r.step_ge[k] / (N - 1);
            }
        }

        std::cout << std::fixed << std::setprecision(6);
        std::cout << "N=" << N
                  << " | rand_ins=" << (sum_rand_ins / 5.0)
                  << " | rand_bu=" << (sum_rand_bu / 5.0)
                  << " | asc_ins=" << ((double)st_asc.comps / N) << " (total=" << st_asc.comps << ")"
                  << " | asc_bu=" << ((double)bu_asc / N) << " (total=" << bu_asc << ")"
                  << " | desc_ins=" << st_desc.comps << " (N-1=" << (N - 1) << ")"
                  << " | desc_bu=" << bu_desc << " (N-1=" << (N - 1) << ")\n";
        if (N == 1000000) {
            std::cout << std::setprecision(4);
            std::cout << "  N=1,000,000 (seeds 1..5) sift-up avg steps (excl. root) = "
                      << (sum_steps_avg / 5.0) << "\n";
            std::cout << "  Sift-up step >= k (% of N-1): "
                      << ">=1: " << (sum_ge[1] / 5.0) << "%, "
                      << ">=2: " << (sum_ge[2] / 5.0) << "%, "
                      << ">=3: " << (sum_ge[3] / 5.0) << "%, "
                      << ">=4: " << (sum_ge[4] / 5.0) << "%\n";
        }
    }

    // 3. Check N = 1..5000 ascending bottom-up <= 2(N - 1) and height-sum bound
    int64_t violations_bu = 0, violations_hsum = 0;
    int64_t max_diff_from_bound = 1e9;
    int arg_closest = -1;
    for (int n = 1; n <= 5000; ++n) {
        std::vector<int> asc(n), h;
        std::iota(asc.begin(), asc.end(), 1);
        int64_t comps = heap_bottom_up(asc, h);
        if (comps > 2LL * (n - 1)) violations_bu++;
        int64_t diff = 2LL * (n - 1) - comps;
        if (n >= 2 && diff < max_diff_from_bound) {
            max_diff_from_bound = diff;
            arg_closest = n;
        }
        int64_t hsum = 0;
        for (int k = 1; (1 << k) <= n; ++k) hsum += n / (1 << k);
        // note: hsum == n - __builtin_popcount(n) <= n - 1
        if (hsum > n - 1) violations_hsum++;
        assert(comps <= 2 * hsum);
    }
    std::cout << "\n=== N = 1..5000 Ascending Bottom-up Bound Check ===\n";
    std::cout << "Violations of comps <= 2(N-1): " << violations_bu
              << " | Violations of sum floor(N/2^k) <= N-1: " << violations_hsum
              << " | Tightest gap 2(N-1) - comps for N>=2: " << max_diff_from_bound
              << " (at N=" << arg_closest << ")\n";
    assert(violations_bu == 0 && violations_hsum == 0);
    std::cout << "ALL ASSERTIONS PASSED FOR PROBLEM 09!\n";
    return 0;
}
