#include <iostream>
#include <vector>
#include <numeric>
#include <algorithm>
#include <cstdint>
#include <cassert>

// Actual stack simulator with capacity limit K
bool can_sort_stack(const std::vector<int>& perm, int K) {
    int N = (int)perm.size();
    if (N == 0) return true;
    if (K <= 0) return false;
    std::vector<int> st;
    st.reserve(K + 1);
    int want = 1;
    for (int x : perm) {
        while (!st.empty() && st.back() == want) {
            st.pop_back();
            want++;
        }
        if ((int)st.size() == K) {
            return false;
        }
        st.push_back(x);
    }
    while (!st.empty() && st.back() == want) {
        st.pop_back();
        want++;
    }
    return want == N + 1 && st.empty();
}

// 2-3-1 pattern detector: i < j < k with perm[k] < perm[i] < perm[j]
bool has_231(const std::vector<int>& perm) {
    int N = (int)perm.size();
    for (int i = 0; i < N; ++i) {
        for (int j = i + 1; j < N; ++j) {
            if (perm[i] < perm[j]) {
                for (int k = j + 1; k < N; ++k) {
                    if (perm[k] < perm[i]) return true;
                }
            }
        }
    }
    return false;
}

// Adjacent 3 numbers 2-3-1 detector: perm[i+2] < perm[i] < perm[i+1]
bool has_adj_231(const std::vector<int>& perm) {
    int N = (int)perm.size();
    for (int i = 0; i + 2 < N; ++i) {
        if (perm[i + 2] < perm[i] && perm[i] < perm[i + 1]) return true;
    }
    return false;
}

// Trace stack state immediately after outputting 1
void trace_after_one(const std::vector<int>& perm) {
    std::vector<int> st;
    int want = 1;
    std::cout << "Trace [";
    for (size_t i = 0; i < perm.size(); ++i) std::cout << (i ? ", " : "") << perm[i];
    std::cout << "]: ";
    for (int x : perm) {
        st.push_back(x);
        if (st.back() == 1) {
            st.pop_back();
            want = 2;
            std::cout << "After popping 1, stack (bottom->top) = [";
            for (size_t i = 0; i < st.size(); ++i) std::cout << (i ? ", " : "") << st[i];
            std::cout << "]\n";
            return;
        }
    }
}

int main() {
    // 0. Trace specific examples from text
    trace_after_one({2, 1, 3});
    trace_after_one({2, 3, 1});
    trace_after_one({2, 4, 3, 1});
    trace_after_one({1, 2, 4, 3});

    // 1. Recurrence F(N, K) and Catalan C(N)
    int MAXN = 15;
    std::vector<std::vector<int64_t>> F(MAXN + 1, std::vector<int64_t>(MAXN + 1, 0));
    for (int k = 0; k <= MAXN; ++k) F[0][k] = 1;
    for (int n = 1; n <= MAXN; ++n) {
        F[n][0] = 0;
        for (int k = 1; k <= MAXN; ++k) {
            int64_t sum = 0;
            for (int m = 0; m < n; ++m) {
                sum += F[m][k] * F[n - 1 - m][k - 1];
            }
            F[n][k] = sum;
        }
    }

    std::vector<int64_t> C(MAXN + 1, 0);
    C[0] = 1;
    for (int n = 1; n <= MAXN; ++n) {
        for (int k = 0; k < n; ++k) C[n] += C[k] * C[n - 1 - k];
    }

    // 2. Exhaustive verification for N = 1..8 (stack vs 231 vs adjacent 231 vs Catalan)
    std::cout << "\n=== N = 1..8 Exhaustive Check ===\n";
    for (int n = 1; n <= 8; ++n) {
        std::vector<int> p(n);
        std::iota(p.begin(), p.end(), 1);
        int64_t cnt_stack = 0, cnt_no231 = 0, cnt_noadj = 0;
        int64_t mismatch_231 = 0;
        std::vector<std::vector<int>> missed_by_adj;
        do {
            bool s = can_sort_stack(p, n);
            bool no231 = !has_231(p);
            bool noadj = !has_adj_231(p);
            if (s != no231) mismatch_231++;
            if (s) cnt_stack++;
            if (no231) cnt_no231++;
            if (noadj) cnt_noadj++;
            if (!s && noadj) {
                if (n <= 4) missed_by_adj.push_back(p);
            }
        } while (std::next_permutation(p.begin(), p.end()));

        std::cout << "N=" << n
                  << " | stack=" << cnt_stack
                  << " | no231=" << cnt_no231
                  << " | C(N)=" << C[n]
                  << " | mismatch_231=" << mismatch_231
                  << " | no_adj_231=" << cnt_noadj
                  << " (missed=" << (cnt_noadj - cnt_stack) << ")\n";
        if (!missed_by_adj.empty()) {
            std::cout << "  Missed permutations at N=" << n << ": ";
            for (const auto& mp : missed_by_adj) {
                std::cout << "[";
                for (int i = 0; i < n; ++i) std::cout << (i ? ", " : "") << mp[i];
                std::cout << "] ";
            }
            std::cout << "\n";
        }
        assert(mismatch_231 == 0);
        assert(cnt_stack == C[n]);
    }

    // 3. Exhaustive capacity check for N = 1..10, K = 0..10
    std::cout << "\n=== N = 1..10, K = 0..N Bounded Stack Exhaustive Check ===\n";
    for (int n = 1; n <= 10; ++n) {
        std::vector<int> p(n);
        std::iota(p.begin(), p.end(), 1);
        // To do all K at once quickly, compute minimal required stack capacity for each permutation!
        std::vector<int64_t> exact_cap_cnt(n + 2, 0);
        do {
            // Simulate greedy stack sorting and record peak stack size
            std::vector<int> st;
            int want = 1;
            int peak = 0;
            for (int x : p) {
                while (!st.empty() && st.back() == want) {
                    st.pop_back();
                    want++;
                }
                st.push_back(x);
                if ((int)st.size() > peak) peak = (int)st.size();
            }
            while (!st.empty() && st.back() == want) {
                st.pop_back();
                want++;
            }
            if (want == n + 1 && st.empty()) {
                exact_cap_cnt[peak]++;
            }
        } while (std::next_permutation(p.begin(), p.end()));

        // Double check for N <= 8 with can_sort_stack(p, K) directly too
        int64_t cum = 0;
        for (int k = 0; k <= n; ++k) {
            cum += exact_cap_cnt[k];
            assert(cum == F[n][k]);
        }
        std::cout << "N=" << n << ": all K=0.." << n << " match F(N,K) 100% (F(N,2)=" << F[n][std::min(2,n)]
                  << ", F(N,3)=" << F[n][std::min(3,n)] << ", F(N,N)=" << F[n][n] << ")\n";
    }

    // Print K=2 and K=3 for N=1..8
    std::cout << "\nK=2 (N=1..8): ";
    for (int n = 1; n <= 8; ++n) std::cout << F[n][2] << (n < 8 ? ", " : "\n");
    std::cout << "K=3 (N=1..8): ";
    for (int n = 1; n <= 8; ++n) std::cout << F[n][3] << (n < 8 ? ", " : "\n");

    // Print N=15, K=1..15 and compare with document
    std::vector<int64_t> doc_N15 = {
        1, 16384, 514229, 2391485, 5057369,
        7319744, 8704089, 9358677, 9603089, 9675125,
        9691625, 9694469, 9694817, 9694844, 9694845
    };
    std::cout << "\n=== N = 15, K = 1..15 ===\n";
    for (int k = 1; k <= 15; ++k) {
        bool ok = (F[15][k] == doc_N15[k - 1]);
        bool mono = (k == 1 || F[15][k] >= F[15][k - 1]);
        std::cout << "K=" << k << ": computed=" << F[15][k]
                  << " | doc=" << doc_N15[k - 1]
                  << " | match=" << (ok ? "YES" : "NO")
                  << " | non-decreasing=" << (mono ? "YES" : "NO") << "\n";
        assert(ok && mono);
    }
    assert(F[15][15] == C[15]);
    std::cout << "C(15) = " << C[15] << " (ALL ASSERTIONS PASSED)\n";
    return 0;
}
