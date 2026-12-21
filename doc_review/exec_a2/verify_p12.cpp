#include <iostream>
#include <vector>
#include <numeric>
#include <algorithm>
#include <random>
#include <cmath>
#include <cstdint>
#include <cassert>
#include <iomanip>

struct LinearHashTable {
    int m;
    std::vector<uint32_t> keys;
    std::vector<uint8_t> used;

    LinearHashTable(int m_) : m(m_), keys(m_, 0), used(m_, 0) {}

    void clear() {
        std::fill(used.begin(), used.end(), 0);
    }

    // Returns 0 if duplicate (not inserted), otherwise number of probes to insert (= successful search probes!)
    int insert_unique(uint32_t k) {
        int idx = (int)(k % (uint32_t)m);
        int probes = 1;
        while (used[idx]) {
            if (keys[idx] == k) return 0; // already exists
            idx++;
            if (idx == m) idx = 0;
            probes++;
        }
        used[idx] = 1;
        keys[idx] = k;
        return probes;
    }

    bool contains(uint32_t k) const {
        int idx = (int)(k % (uint32_t)m);
        while (used[idx]) {
            if (keys[idx] == k) return true;
            idx++;
            if (idx == m) idx = 0;
        }
        return false;
    }

    // Returns number of slots examined (including final matching slot or empty slot)
    int search_probes(uint32_t k) const {
        int idx = (int)(k % (uint32_t)m);
        int probes = 1;
        while (used[idx]) {
            if (keys[idx] == k) return probes;
            idx++;
            if (idx == m) idx = 0;
            probes++;
        }
        return probes; // includes the stopping empty slot!
    }

    // Reverse O(m) DP for slot-by-slot unsuccessful search cost (lines 626 & 765)
    double slot_average_unsuccessful(bool verify_direct = false) const {
        int empty_idx = -1;
        for (int i = 0; i < m; ++i) {
            if (!used[i]) { empty_idx = i; break; }
        }
        assert(empty_idx != -1);
        std::vector<int> cost(m, 0);
        cost[empty_idx] = 1;
        int cur = (empty_idx - 1 + m) % m;
        while (cur != empty_idx) {
            if (!used[cur]) {
                cost[cur] = 1;
            } else {
                int nxt = cur + 1;
                if (nxt == m) nxt = 0;
                cost[cur] = cost[nxt] + 1;
            }
            cur = (cur - 1 + m) % m;
        }
        if (verify_direct && m <= 100005) {
            // Verify at 1000 sampled slots (or all slots if fast)
            for (int i = 0; i < m; i += 97) {
                int c = 1, p = i;
                while (used[p]) {
                    p = (p + 1 == m) ? 0 : p + 1;
                    c++;
                }
                assert(c == cost[i]);
            }
        }
        int64_t sum = 0;
        for (int c : cost) sum += c;
        return (double)sum / (double)m;
    }
};

struct ChainingHashTable {
    int m;
    std::vector<std::vector<uint32_t>> buckets;
    ChainingHashTable(int m_) : m(m_), buckets(m_) {}

    void insert(uint32_t k) {
        buckets[k % (uint32_t)m].push_back(k);
    }

    int search_nodes(uint32_t k) const {
        const auto& b = buckets[k % (uint32_t)m];
        int comps = 0;
        for (uint32_t x : b) {
            comps++;
            if (x == k) return comps;
        }
        return comps;
    }
};

int gcd_int(int a, int b) {
    while (b) { a %= b; std::swap(a, b); }
    return a;
}

int main() {
    // 0. Warmup m = 10, insert 1..9, search 11 and 10 (line 601 & 739)
    {
        LinearHashTable ht(10);
        for (uint32_t k = 1; k <= 9; ++k) ht.insert_unique(k);
        int p11 = ht.search_probes(11);
        int p10 = ht.search_probes(10);
        std::cout << "m=10 (keys 1..9): search(11)=" << p11 << ", search(10)=" << p10 << "\n";
        assert(p11 == 10 && p10 == 1);
    }

    // 1. Table 1 (lines 746-749): m = 100,000, alpha = 0.50, 0.70, 0.90, 0.95, seeds 1..10
    std::cout << "\n=== Table 1: Linear Probing vs Chaining Successful Search (m=100,000, seeds 1..10) ===\n";
    int M1 = 100000;
    for (int n : {50000, 70000, 90000, 95000}) {
        int64_t total_lp = 0;
        int64_t total_ch = 0;
        int64_t total_searches = 10LL * n;
        for (int s = 1; s <= 10; ++s) {
            std::mt19937 rng(s);
            LinearHashTable lp(M1);
            ChainingHashTable ch(M1);
            std::vector<uint32_t> inserted;
            inserted.reserve(n);
            while ((int)inserted.size() < n) {
                uint32_t k = rng();
                if (lp.insert_unique(k) > 0) {
                    ch.insert(k);
                    inserted.push_back(k);
                }
            }
            for (uint32_t k : inserted) {
                total_lp += lp.search_probes(k);
                total_ch += ch.search_nodes(k);
            }
        }
        double avg_lp = (double)total_lp / (double)total_searches;
        double avg_ch = (double)total_ch / (double)total_searches;
        std::cout << std::fixed << std::setprecision(2)
                  << "alpha=" << ((double)n / M1)
                  << " | LP total=" << total_lp << "/" << total_searches
                  << std::setprecision(5) << " (" << avg_lp << " -> "
                  << std::setprecision(3) << avg_lp << ")"
                  << " | Chaining total=" << total_ch << "/" << total_searches
                  << std::setprecision(5) << " (" << avg_ch << " -> "
                  << std::setprecision(3) << avg_ch << ")\n";
        if (n == 70000) assert(total_lp == 1513715LL);
    }

    // 2. Table 2 (lines 755-763) & Standard Deviations (line 767)
    std::cout << "\n=== Table 2: alpha = 0.9 across m = 100,000 and m = 100,003 ===\n";
    for (int m : {100000, 100003}) {
        int n = (int)((9LL * m) / 10); // floor(0.9 * m)
        std::cout << "--- m = " << m << " (n = " << n << ") ---\n";

        // (가) Random keys, seeds 1..10
        {
            std::vector<double> succ_means(10), fail_means(10), slot_means(10);
            int64_t grand_succ = 0, grand_fail = 0;
            double grand_slot_sum = 0.0;
            const int FAIL_TRIALS = 1000000;

            for (int s = 1; s <= 10; ++s) {
                std::mt19937 rng(s);
                LinearHashTable lp(m);
                std::vector<uint32_t> inserted;
                inserted.reserve(n);
                while ((int)inserted.size() < n) {
                    uint32_t k = rng();
                    if (lp.insert_unique(k) > 0) {
                        inserted.push_back(k);
                    }
                }
                int64_t s_probes = 0;
                for (uint32_t k : inserted) s_probes += lp.search_probes(k);
                succ_means[s - 1] = (double)s_probes / n;
                grand_succ += s_probes;

                int64_t f_probes = 0;
                int cnt_f = 0;
                while (cnt_f < FAIL_TRIALS) {
                    uint32_t k = rng();
                    if (lp.contains(k)) continue;
                    f_probes += lp.search_probes(k);
                    cnt_f++;
                }
                fail_means[s - 1] = (double)f_probes / FAIL_TRIALS;
                grand_fail += f_probes;

                slot_means[s - 1] = lp.slot_average_unsuccessful(s == 1);
                grand_slot_sum += slot_means[s - 1];
            }

            auto calc_sd = [](const std::vector<double>& v) {
                double mean = std::accumulate(v.begin(), v.end(), 0.0) / v.size();
                double sq = 0.0;
                for (double x : v) sq += (x - mean) * (x - mean);
                return std::sqrt(sq / 10.0); // divide by 10 per line 627
            };

            std::cout << std::fixed << std::setprecision(3);
            std::cout << "  (가) 무작위: 성공=" << ((double)grand_succ / (10LL * n))
                      << ", 실패=" << ((double)grand_fail / (10LL * FAIL_TRIALS))
                      << ", 자리평균=" << (grand_slot_sum / 10.0)
                      << " | SD(성공,실패,자리)=(" << calc_sd(succ_means) << ", "
                      << calc_sd(fail_means) << ", " << calc_sd(slot_means) << ")\n";
        }

        // (나) Consecutive 1..n
        {
            LinearHashTable lp(m);
            for (int i = 1; i <= n; ++i) {
                int p = lp.insert_unique((uint32_t)i);
                assert(p > 0);
            }
            int64_t s_probes = 0;
            for (int i = 1; i <= n; ++i) s_probes += lp.search_probes((uint32_t)i);

            std::mt19937 rng(1); // test seed 1 for random fail
            int64_t f_probes_s1 = 0;
            int cnt_f = 0;
            while (cnt_f < 1000000) {
                uint32_t k = rng();
                if (lp.contains(k)) continue;
                f_probes_s1 += lp.search_probes(k);
                cnt_f++;
            }

            double slot_avg = lp.slot_average_unsuccessful(true);

            int64_t next_probes = 0;
            for (int i = n + 1; i <= m; ++i) {
                next_probes += lp.search_probes((uint32_t)i);
            }

            std::cout << std::fixed << std::setprecision(3);
            std::cout << "  (나) 연속: 성공=" << ((double)s_probes / n)
                      << ", 실패(seed1)=" << ((double)f_probes_s1 / 1000000.0)
                      << ", 자리평균=" << slot_avg
                      << ", 다음키=" << ((double)next_probes / (m - n)) << "\n";
        }

        // (다) Multiples of 100: 100, 200, ..., 100n
        {
            LinearHashTable lp(m);
            for (int i = 1; i <= n; ++i) {
                int p = lp.insert_unique((uint32_t)(100U * (uint32_t)i));
                assert(p > 0);
            }
            int64_t s_probes = 0;
            for (int i = 1; i <= n; ++i) s_probes += lp.search_probes((uint32_t)(100U * (uint32_t)i));

            std::mt19937 rng(1);
            int64_t f_probes_s1 = 0;
            int cnt_f = 0;
            while (cnt_f < 1000000) {
                uint32_t k = rng();
                if (lp.contains(k)) continue;
                f_probes_s1 += lp.search_probes(k);
                cnt_f++;
            }

            double slot_avg = lp.slot_average_unsuccessful(true);

            int64_t next_probes = 0;
            for (int i = n + 1; i <= m; ++i) {
                next_probes += lp.search_probes((uint32_t)(100U * (uint32_t)i));
            }

            std::cout << std::fixed << std::setprecision(3);
            std::cout << "  (다) 100의배수: 성공=" << ((double)s_probes / n)
                      << ", 실패(seed1)=" << ((double)f_probes_s1 / 1000000.0)
                      << ", 자리평균=" << slot_avg
                      << ", 다음키=" << ((double)next_probes / (m - n)) << "\n";
        }
    }

    // 3. GCD g = gcd(100, m) formula & simulation for g = 1, 2, 4, 5, 10, 20, 25, 50, 100 near m = 100,000
    std::cout << "\n=== GCD(100, m) Successful Search Averages near m = 100,000 ===\n";
    std::vector<int> target_gs = {1, 2, 4, 5, 10, 20, 25, 50, 100};
    for (int g_want : target_gs) {
        // Find smallest m >= 100000 with gcd(100, m) == g_want
        int m = 100000;
        while (gcd_int(100, m) != g_want) m++;
        int n = (int)((9LL * m) / 10);
        LinearHashTable lp(m);
        int64_t s_probes = 0;
        for (int i = 1; i <= n; ++i) {
            int p = lp.insert_unique((uint32_t)(100U * (uint32_t)i));
            s_probes += p;
        }
        int B = m / g_want;
        int q = n / B;
        int r = n % B;
        int64_t formula_sum = (int64_t)(B - r) * q * (q + 1) / 2 + (int64_t)r * (q + 1) * (q + 2) / 2;
        assert(s_probes == formula_sum);
        std::cout << std::fixed << std::setprecision(2);
        std::cout << "g=" << g_want << " (m=" << m << ", n=" << n << "): avg="
                  << ((double)s_probes / n) << " (exact=" << s_probes << "/" << n << ")\n";
    }

    std::cout << "ALL ASSERTIONS PASSED FOR PROBLEM 12!\n";
    return 0;
}
