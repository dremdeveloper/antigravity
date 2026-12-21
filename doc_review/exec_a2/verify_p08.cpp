#include <iostream>
#include <vector>
#include <numeric>
#include <algorithm>
#include <random>
#include <cmath>
#include <cstdint>
#include <cassert>
#include <iomanip>

int64_t gcd64(int64_t a, int64_t b) {
    while (b) { a %= b; std::swap(a, b); }
    return a;
}

// Lomuto partition with <= pivot (book specification: line 448)
template <bool INCLUDE_EQUAL>
int partition_lomuto(std::vector<int>& a, int low, int high, int64_t& comps) {
    int pivot = a[high];
    int i = low - 1;
    for (int j = low; j < high; ++j) {
        comps++;
        bool go_left = INCLUDE_EQUAL ? (a[j] <= pivot) : (a[j] < pivot);
        if (go_left) {
            ++i;
            std::swap(a[i], a[j]);
        }
    }
    std::swap(a[i + 1], a[high]);
    return i + 1;
}

// Iterative/tail-recursive quicksort so exact same Lomuto splits happen without stack overflow
template <bool INCLUDE_EQUAL>
void quicksort_lomuto(std::vector<int>& a, int low, int high, int64_t& comps) {
    while (low < high) {
        int p = partition_lomuto<INCLUDE_EQUAL>(a, low, high, comps);
        // Recurse on smaller side, loop on larger side (comparison count is invariant to order of subcalls!)
        if (p - low < high - p) {
            quicksort_lomuto<INCLUDE_EQUAL>(a, low, p - 1, comps);
            low = p + 1;
        } else {
            quicksort_lomuto<INCLUDE_EQUAL>(a, p + 1, high, comps);
            high = p - 1;
        }
    }
}

// Simple BST insertion returning sum of depths of all nodes
struct BSTNode {
    int key;
    int left = -1, right = -1;
};

int64_t bst_depth_sum(const std::vector<int>& perm) {
    if (perm.empty()) return 0;
    std::vector<BSTNode> nodes;
    nodes.reserve(perm.size());
    nodes.push_back({perm[0], -1, -1});
    int64_t total_depth = 0;
    for (size_t i = 1; i < perm.size(); ++i) {
        int cur = 0;
        int d = 0;
        while (true) {
            d++;
            if (perm[i] < nodes[cur].key) {
                if (nodes[cur].left == -1) {
                    nodes[cur].left = (int)nodes.size();
                    nodes.push_back({perm[i], -1, -1});
                    break;
                }
                cur = nodes[cur].left;
            } else {
                if (nodes[cur].right == -1) {
                    nodes[cur].right = (int)nodes.size();
                    nodes.push_back({perm[i], -1, -1});
                    break;
                }
                cur = nodes[cur].right;
            }
        }
        total_depth += d;
    }
    return total_depth;
}

int main() {
    // 0. N = 3 example (last key smallest vs median)
    {
        std::vector<int> a1 = {2, 3, 1}, a2 = {1, 3, 2};
        int64_t c1 = 0, c2 = 0;
        quicksort_lomuto<true>(a1, 0, 2, c1);
        quicksort_lomuto<true>(a2, 0, 2, c2);
        std::cout << "N=3 [2,3,1] (last smallest) comps=" << c1
                  << ", [1,3,2] (last median) comps=" << c2 << "\n";
    }

    // 1. N = 1..8 all permutations: Quicksort exact fraction, closed-form formula, and BST depth sum
    std::cout << "\n=== N = 1..8 Exact Fractions & Closed Form 2(N+1)H(N) - 4N & BST Depth Sum ===\n";
    std::vector<std::pair<int64_t, int64_t>> doc_fracs = {
        {0, 1}, {1, 1}, {8, 3}, {29, 6}, {37, 5}, {103, 10}, {472, 35}, {2369, 140}
    };
    int64_t H_num = 0, H_den = 1; // Exact rational H(N)
    for (int n = 1; n <= 8; ++n) {
        // H(n) = H(n-1) + 1/n
        int64_t nn = H_num * n + H_den;
        int64_t dd = H_den * n;
        int64_t g = gcd64(nn, dd);
        H_num = nn / g;
        H_den = dd / g;

        // Formula: 2(n+1)*H(n) - 4n
        int64_t f_num = 2 * (n + 1) * H_num - 4 * n * H_den;
        int64_t f_den = H_den;
        int64_t fg = gcd64(std::abs(f_num), f_den);
        f_num /= fg;
        f_den /= fg;

        std::vector<int> p(n);
        std::iota(p.begin(), p.end(), 1);
        int64_t sum_comps = 0;
        int64_t sum_bst = 0;
        int64_t fact = 0;
        do {
            fact++;
            std::vector<int> arr = p;
            int64_t c = 0;
            quicksort_lomuto<true>(arr, 0, n - 1, c);
            for (int i = 0; i < n; ++i) assert(arr[i] == i + 1);
            sum_comps += c;
            sum_bst += bst_depth_sum(p);
        } while (std::next_permutation(p.begin(), p.end()));

        int64_t sg = gcd64(sum_comps, fact);
        int64_t s_num = sum_comps / sg;
        int64_t s_den = fact / sg;

        int64_t bg = gcd64(sum_bst, fact);
        int64_t b_num = sum_bst / bg;
        int64_t b_den = fact / bg;

        std::cout << "N=" << n << ": sim=" << s_num << "/" << s_den
                  << " | formula=" << f_num << "/" << f_den
                  << " | doc=" << doc_fracs[n - 1].first << "/" << doc_fracs[n - 1].second
                  << " | BST_depth_sum=" << b_num << "/" << b_den << "\n";
        assert(s_num == f_num && s_den == f_den);
        assert(s_num == doc_fracs[n - 1].first && s_den == doc_fracs[n - 1].second);
        assert(b_num == f_num && b_den == f_den);
    }

    // 2. Four equal keys [7, 7, 7, 7]
    {
        std::vector<int> eq4 = {7, 7, 7, 7};
        int64_t c_le = 0, c_lt = 0;
        auto eq4_b = eq4;
        quicksort_lomuto<true>(eq4, 0, 3, c_le);
        quicksort_lomuto<false>(eq4_b, 0, 3, c_lt);
        std::cout << "\n[7,7,7,7] comparisons: (<=)=" << c_le << ", (<)=" << c_lt << " (doc=6)\n";
        assert(c_le == 6 && c_lt == 6);
    }

    // 3. N = 1,000,000 exact formula ratio and 3 random permutations
    const int N = 1000000;
    long double H = 0.0L;
    for (int i = N; i >= 1; --i) H += 1.0L / (long double)i; // sum small to large for accuracy
    long double exact_A = 2.0L * (N + 1) * H - 4.0L * N;
    long double nlog2n = (long double)N * std::log2((long double)N);
    long double exact_ratio = exact_A / nlog2n;

    std::cout << std::fixed << std::setprecision(6);
    std::cout << "\n=== N = 1,000,000 Distinct Keys ===\n";
    std::cout << "H(10^6) = " << (double)H << "\n";
    std::cout << "Exact A(10^6) = " << (double)exact_A << "\n";
    std::cout << "N log2(N) = " << (double)nlog2n << "\n";
    std::cout << "Exact A(N) / (N log2 N) = " << (double)exact_ratio
              << " (rounded 2 decimals: " << std::setprecision(2) << (double)exact_ratio << ")\n";
    std::cout << std::setprecision(4);

    std::vector<int> base(N);
    std::iota(base.begin(), base.end(), 1);
    for (int s = 1; s <= 5; ++s) {
        std::mt19937 rng(s);
        std::vector<int> arr = base;
        std::shuffle(arr.begin(), arr.end(), rng);
        int64_t comps = 0;
        quicksort_lomuto<true>(arr, 0, N - 1, comps);
        std::cout << "  Random permutation seed " << s << ": comps=" << comps
                  << ", comps/(N log2 N)=" << (double)(comps / nlog2n) << "\n";
    }

    // 4. Duplicate keys: N = 1,000,000, uniform in 0..M-1 for M = 1000, 10000, 100000
    std::cout << "\n=== N = 1,000,000 Duplicate Keys (Denominator = Exact A(10^6)) ===\n";
    for (int M : {1000, 10000, 100000}) {
        double sum_le = 0.0, sum_lt = 0.0;
        double s1_le = 0.0, s1_lt = 0.0;
        int SEEDS = 5;
        for (int s = 1; s <= SEEDS; ++s) {
            std::mt19937 rng(s);
            std::uniform_int_distribution<int> dist(0, M - 1);
            std::vector<int> a1(N);
            for (int i = 0; i < N; ++i) a1[i] = dist(rng);
            std::vector<int> a2 = a1;

            int64_t c_le = 0, c_lt = 0;
            quicksort_lomuto<true>(a1, 0, N - 1, c_le);
            quicksort_lomuto<false>(a2, 0, N - 1, c_lt);
            double r_le = (double)((long double)c_le / exact_A);
            double r_lt = (double)((long double)c_lt / exact_A);
            if (s == 1) { s1_le = r_le; s1_lt = r_lt; }
            sum_le += r_le;
            sum_lt += r_lt;
        }
        std::cout << std::setprecision(4);
        std::cout << "M=" << M
                  << " | seed1 (<=)=" << s1_le << ", (<)=" << s1_lt
                  << " | 5-seed avg (<=)=" << (sum_le / SEEDS)
                  << " (2-dec: " << std::setprecision(2) << (sum_le / SEEDS) << std::setprecision(4) << ")"
                  << ", (<)=" << (sum_lt / SEEDS)
                  << " (2-dec: " << std::setprecision(2) << (sum_lt / SEEDS) << ")\n";
    }
    return 0;
}
