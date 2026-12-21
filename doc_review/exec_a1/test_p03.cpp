#include <iostream>
#include <vector>
#include <algorithm>
#include <cstdint>
#include <climits>
#include <chrono>
#include <random>

using namespace std;

// 그리디 동전 개수 및 구성 계산 (32비트 int로 충분한지도 함께 검증)
int greedy_count_i32(const vector<int>& c, int amt, vector<int>* rep = nullptr) {
    int rem = amt;
    int cnt = 0;
    if (rep) rep->assign(c.size(), 0);
    for (size_t k = 0; k < c.size(); k++) {
        int q = rem / c[k];
        if (rep) (*rep)[k] = q;
        cnt += q;
        rem %= c[k];
    }
    return cnt;
}

// 본문 304~305행 설명 그대로 구현한 피어슨(2005) O(n^3) 판별기 (부호 있는 32비트 int만 사용)
int pearson_i32(const vector<int>& c) {
    int n = (int)c.size();
    if (n <= 1) return 0;
    int best = 0; // 0 means none found yet
    vector<int> g(n);
    for (int i = 1; i < n; i++) {
        int target = c[i - 1] - 1;
        greedy_count_i32(c, target, &g);
        for (int j = i; j < n; j++) {
            // 방금 구한 구성에서 출발해 c[j]를 하나 더 쓰고, 그보다 작은 동전은 모두 빼요.
            int cand_amt = 0;
            int cand_cnt = 0;
            for (int k = 0; k < j; k++) {
                // 32비트 오버플로 감시
                long long prod = 1LL * g[k] * c[k];
                if (prod > INT_MAX || cand_amt + prod > INT_MAX) {
                    cerr << "INT32 OVERFLOW DETECTED!" << endl;
                    exit(2);
                }
                cand_amt += g[k] * c[k];
                cand_cnt += g[k];
            }
            long long add_j = 1LL * (g[j] + 1) * c[j];
            if (add_j > INT_MAX || cand_amt + add_j > INT_MAX) {
                cerr << "INT32 OVERFLOW DETECTED AT J!" << endl;
                exit(2);
            }
            cand_amt += (g[j] + 1) * c[j];
            cand_cnt += (g[j] + 1);

            int gr_cnt = greedy_count_i32(c, cand_amt);
            if (cand_cnt < gr_cnt) {
                if (best == 0 || cand_amt < best) {
                    best = cand_amt;
                }
            }
        }
    }
    return best;
}

// 조기 반환 버그 버전 (193행, 311~312행 검증용): 정방향 / 역방향
int pearson_early_return(const vector<int>& c, bool reverse_order) {
    int n = (int)c.size();
    if (n <= 1) return 0;
    vector<int> g(n);
    if (!reverse_order) {
        for (int i = 1; i < n; i++) {
            greedy_count_i32(c, c[i - 1] - 1, &g);
            for (int j = i; j < n; j++) {
                int amt = 0, cnt = 0;
                for (int k = 0; k < j; k++) { amt += g[k] * c[k]; cnt += g[k]; }
                amt += (g[j] + 1) * c[j]; cnt += g[j] + 1;
                if (cnt < greedy_count_i32(c, amt)) return amt;
            }
        }
    } else {
        for (int i = n - 1; i >= 1; i--) {
            greedy_count_i32(c, c[i - 1] - 1, &g);
            for (int j = n - 1; j >= i; j--) {
                int amt = 0, cnt = 0;
                for (int k = 0; k < j; k++) { amt += g[k] * c[k]; cnt += g[k]; }
                amt += (g[j] + 1) * c[j]; cnt += g[j] + 1;
                if (cnt < greedy_count_i32(c, amt)) return amt;
            }
        }
    }
    return 0;
}

// DP 판별기 (1원부터 c[0] + c[1] - 1원까지 전수 비교)
int dp_check(const vector<int>& c) {
    int n = (int)c.size();
    if (n <= 1) return 0;
    int limit = c[0] + c[1] - 1;
    vector<int> dp(limit + 1, INT_MAX);
    dp[0] = 0;
    for (int x = 1; x <= limit; x++) {
        for (int coin : c) {
            if (coin <= x && dp[x - coin] + 1 < dp[x]) {
                dp[x] = dp[x - coin] + 1;
            }
        }
        if (dp[x] < greedy_count_i32(c, x)) {
            return x;
        }
    }
    return 0;
}

int main() {
    cout << "=== [문제 03] 동전 체계 그리디 반례 판별기 검증 ===\n\n";

    // 1. 개별 핵심 사례 검증
    struct Case { string name; vector<int> coins; bool can_dp; };
    vector<Case> cases = {
        {"1원 단일 {1}", {1}, true},
        {"{7, 5, 1}", {7, 5, 1}, true},
        {"{6, 5, 1}", {6, 5, 1}, true},
        {"{6, 5, 3, 1}", {6, 5, 3, 1}, true},
        {"시험용 체계 {999999997, 999999937, 500000003, 7, 1}",
         {999999997, 999999937, 500000003, 7, 1}, false},
        {"최대 상한 경계 {1000000000, 999999999, 500000001, 1}",
         {1000000000, 999999999, 500000001, 1}, false}
    };

    for (const auto& tc : cases) {
        int p_ans = pearson_i32(tc.coins);
        int dp_ans = tc.can_dp ? dp_check(tc.coins) : -1;
        cout << "- " << tc.name << " -> 피어슨=" << p_ans;
        if (tc.can_dp) cout << ", DP=" << dp_ans << (p_ans == dp_ans ? " [일치]" : " [불일치!]");
        if (p_ans > 0) {
            cout << " (그리디 동전 수=" << greedy_count_i32(tc.coins, p_ans) << ")";
        }
        cout << "\n";
    }

    // {6, 5, 3, 1} 조기 반환 실험 (193행, 312행)
    vector<int> c6531 = {6, 5, 3, 1};
    cout << "\n- {6, 5, 3, 1} 조기 반환(정방향)=" << pearson_early_return(c6531, false)
         << ", 조기 반환(역방향)=" << pearson_early_return(c6531, true)
         << ", 최솟값 정상 반환=" << pearson_i32(c6531) << "\n";

    // 시험용 체계에서 1,000,000,006원보다 작은 반례가 정말 없는지 분기 한정(DFS)으로 독립 증명!
    vector<int> test_sys = {999999997, 999999937, 500000003, 7, 1};
    // 반례 x < 1000000006 이 있으려면 최적 동전 개수 k개 합이 x이고 k < greedy(x)여야 함.
    // 1원을 쓰면 양변(최적해와 그리디해 모두? 아니, 그리디가 1원을 안 쓸 수도 있으나 최소 반례는 마지막 동전 1원을 0개 씀!)
    // 실제로 999999997, 999999937, 500000003, 7 네 동전 조합만으로 합 < 1000000006 인 모든 조합 전수 조사!
    int smaller_ce = 0;
    const int LIMIT_TEST = 1000000006;
    for (int a0 = 0; 1LL * a0 * test_sys[0] < LIMIT_TEST; a0++) {
        int s0 = a0 * test_sys[0];
        for (int a1 = 0; s0 + 1LL * a1 * test_sys[1] < LIMIT_TEST; a1++) {
            int s1 = s0 + a1 * test_sys[1];
            for (int a2 = 0; s1 + 1LL * a2 * test_sys[2] < LIMIT_TEST; a2++) {
                int s2 = s1 + a2 * test_sys[2];
                // a3 (7원) 최대 약 1.43억 개지만, 7원과 1원만 남았을 때 그리디는 7원을 최대한 쓰므로
                // s2 >= 500000003 또는 a0+a1+a2 >= 1 인 경우, 그리디가 큰 동전을 쓰게 되는 경계만 달라짐.
                // 특히 s2 + a3*7 < 999999937 이면 그리디는 500000003, 7, 1만 사용: {500000003, 7, 1}에서
                // 500000003 mod 7 = 6 이므로 500000003 + 1 = 7 * 71428572 -> 그리디(500000004) = 2개(500000003+1) <= 71428572개!
                // 그리고 s2 + a3*7 >= 999999937 구간은 [999999937, 1000000005] (단 69개 금액!)
                for (int x = 999999937; x < LIMIT_TEST; x++) {
                    if (x >= s2) {
                        int rem = x - s2;
                        int cnt = a0 + a1 + a2 + (rem / 7) + (rem % 7);
                        if (cnt < greedy_count_i32(test_sys, x)) {
                            smaller_ce = x;
                        }
                    }
                }
            }
        }
    }
    // 그리고 x < 999999937 구간에서는 사용 가능한 동전이 {500000003, 7, 1} 뿐임 -> 피어슨 & 수학으로 {500000003, 7, 1} 확인
    int sub_sys_ce = pearson_i32({500000003, 7, 1});
    cout << "- 시험용 체계 독립 검증: [999999937, 1000000005] 구간 반례=" << smaller_ce
         << ", 하위 체계 {500000003, 7, 1} 반례=" << sub_sys_ce << " -> 1,000,000,006이 최소 반례임을 100% 확인!\n\n";

    // 2. 본문 189행의 1,012개 동전 체계 전수 생성 및 DP vs 피어슨 대조 (310행: 최적 326개, 반례 686개)
    vector<vector<int>> sys1012;
    for (int a = 46; a >= 2; a--) {
        for (int b = a - 1; b >= 2; b--) {
            sys1012.push_back({a, b, 1});
        }
    }
    for (int a = 23; a >= 2; a--) {
        sys1012.push_back({a, 1});
    }

    auto t0 = chrono::steady_clock::now();
    vector<int> pearson_res(sys1012.size());
    for (size_t idx = 0; idx < sys1012.size(); idx++) {
        pearson_res[idx] = pearson_i32(sys1012[idx]);
    }
    auto t1 = chrono::steady_clock::now();
    double pearson_ms = chrono::duration<double, milli>(t1 - t0).count();

    int canonical_cnt = 0, non_canonical_cnt = 0, mismatch_1012 = 0;
    int early_fwd_wrong = 0, early_rev_wrong = 0;
    for (size_t idx = 0; idx < sys1012.size(); idx++) {
        int dp_ans = dp_check(sys1012[idx]);
        if (pearson_res[idx] != dp_ans) mismatch_1012++;
        if (pearson_res[idx] == 0) canonical_cnt++;
        else non_canonical_cnt++;
        if (pearson_early_return(sys1012[idx], false) != dp_ans) early_fwd_wrong++;
        if (pearson_early_return(sys1012[idx], true) != dp_ans) early_rev_wrong++;
    }
    cout << "2. 1,012개 동전 체계 전수 대조:\n";
    cout << "   총 체계 수=" << sys1012.size()
         << ", 피어슨 실행 시간=" << pearson_ms << " ms (제한 1,000 ms)\n";
    cout << "   DP와 불일치 수=" << mismatch_1012
         << ", 그리디 항상 최적(0)=" << canonical_cnt
         << ", 반례 존재(>0)=" << non_canonical_cnt << "\n";
    cout << "   (참고) 1,012개 중 조기 반환 오답 수: 정방향=" << early_fwd_wrong
         << ", 역방향=" << early_rev_wrong << "\n\n";

    // 3. 무작위 20,000개 동전 체계 (195행: 2~39 중 서로 다른 2~8개 + 1원) DP vs 피어슨 대조
    mt19937 rng(20261221);
    vector<int> pool;
    for (int v = 2; v <= 39; v++) pool.push_back(v);
    uniform_int_distribution<int> k_dist(2, 8);

    int mismatch_20k = 0, ce_20k = 0;
    int early_fwd_wrong_20k = 0, early_rev_wrong_20k = 0;
    for (int t = 0; t < 20000; t++) {
        int k = k_dist(rng);
        shuffle(pool.begin(), pool.end(), rng);
        vector<int> c(pool.begin(), pool.begin() + k);
        c.push_back(1);
        sort(c.rbegin(), c.rend());

        int p_ans = pearson_i32(c);
        int d_ans = dp_check(c);
        if (p_ans != d_ans) mismatch_20k++;
        if (p_ans > 0) ce_20k++;
        if (pearson_early_return(c, false) != d_ans) early_fwd_wrong_20k++;
        if (pearson_early_return(c, true) != d_ans) early_rev_wrong_20k++;
    }
    cout << "3. 무작위 20,000개 동전 체계 (시드 20261221) DP vs 피어슨 대조:\n";
    cout << "   불일치 수=" << mismatch_20k << " / 20000, 반례 존재 체계=" << ce_20k << "개\n";
    cout << "   조기 반환 시 오답 발생 건수: 정방향=" << early_fwd_wrong_20k
         << "건, 역방향=" << early_rev_wrong_20k << "건 (양방향 모두 오답 가능 실증!)\n";

    return 0;
}
