#!/usr/bin/env python3
import math
import subprocess
from fractions import Fraction

print("=== Comprehensive Verification of revised_document.md ===")

# 1. Check P01 arithmetic & formulas
assert 65 * 31 + 97 == 2112 and 66 * 31 + 66 == 2112
assert 2**14 == 16384 and 2**15 == 32768
assert round(32768 * (2**32) / 1e12) == 141  # 약 141조
assert 26**4 == 456976 and 26**5 == 11881376
print("[P01] Arithmetic & hash31('Aa')==hash31('BB')==2112: PASS")

# 2. Check P02 table ratios (lines 285-301)
N = 20000
nlogn = N * math.log2(N)
assert round(nlogn) == 285754
assert round(4 * nlogn) == 1143017
assert 2 * int(math.log2(N)) == 28

p02_table = [
    ("무작위", 327063, "1.14", 327063, "1.14"),
    ("정렬됨", 282672, "0.99", 282672, "0.99"),
    ("역순", 518623, "1.81", 517179, "1.81"),
    ("모두 같은 값", 200049997, "700", 619588, "2.17"),
    ("올라갔다 내려감", 7768759, "27.2", 881682, "3.09"),
    ("머서의 킬러 수열", 25255919, "88.4", 745383, "2.61"),
    ("적대적 비교 함수", 100030000, "350", 1051832, "3.68"),
]
for name, q_cnt, q_str, i_cnt, i_str in p02_table:
    qr = q_cnt / nlogn
    ir = i_cnt / nlogn
    # format to match significant digits in string
    q_dec = len(q_str.split(".")[1]) if "." in q_str else 0
    i_dec = len(i_str.split(".")[1]) if "." in i_str else 0
    assert f"{qr:.{q_dec}f}" == q_str, f"Mismatch {name} quick: {qr} vs {q_str}"
    assert f"{ir:.{i_dec}f}" == i_str, f"Mismatch {name} intro: {ir} vs {i_str}"
    assert i_cnt <= 4 * nlogn
print("[P02] All 14 table ratios & bounds: PASS")

# 3. Check P03 numbers
assert 999999997 + 999999937 == 1999999934
assert 1000000000 + 999999999 - 1 == 1999999998 < 2**31 - 1
assert 999999997 + 7 + 1 + 1 == 1000000006 == 500000003 * 2
assert math.comb(45, 2) == 990 and 990 + 22 == 1012
assert 326 + 686 == 1012
print("[P03] All bounds and arithmetic: PASS")

# 4. Check P04 all interval examples in lines 314-323
def check_intervals(ivs, closed=False):
    n = len(ivs)
    adj = [0] * n
    for i in range(n):
        for j in range(i + 1, n):
            s1, e1 = ivs[i]
            s2, e2 = ivs[j]
            ov = (max(s1, s2) <= min(e1, e2)) if closed else (max(s1, s2) < min(e1, e2))
            if ov:
                adj[i] |= 1 << j
                adj[j] |= 1 << i

    memo_opt = {}
    def opt(mask):
        if mask == 0: return 0
        if mask in memo_opt: return memo_opt[mask]
        i = (mask & -mask).bit_length() - 1
        res = max(opt(mask & ~(1 << i)), 1 + opt(mask & ~(1 << i) & ~adj[i]))
        memo_opt[mask] = res
        return res

    memo_dyn = {}
    def dyn(mask):
        if mask == 0: return (0, 0)
        if mask in memo_dyn: return memo_dyn[mask]
        degs = [(i, (adj[i] & mask).bit_count()) for i in range(n) if (mask >> i) & 1]
        mdeg = min(d for _, d in degs)
        lo, hi = 10**9, -1
        for i, d in degs:
            if d == mdeg:
                a, b = dyn(mask & ~(1 << i) & ~adj[i])
                lo = min(lo, 1 + a)
                hi = max(hi, 1 + b)
        memo_dyn[mask] = (lo, hi)
        return (lo, hi)

    init_deg = [adj[i].bit_count() for i in range(n)]
    memo_stat = {}
    def stat(avail_mask):
        if avail_mask == 0: return (0, 0)
        if avail_mask in memo_stat: return memo_stat[avail_mask]
        mdeg = min(init_deg[i] for i in range(n) if (avail_mask >> i) & 1)
        lo, hi = 10**9, -1
        for i in range(n):
            if ((avail_mask >> i) & 1) and init_deg[i] == mdeg:
                a, b = stat(avail_mask & ~(1 << i) & ~adj[i])
                lo = min(lo, 1 + a)
                hi = max(hi, 1 + b)
        memo_stat[avail_mask] = (lo, hi)
        return (lo, hi)

    full = (1 << n) - 1
    return opt(full), dyn(full), stat(full), init_deg, adj

# Line 314 basic 3-meeting examples
ivs_short = [(0, 4), (3, 5), (4, 8)]
assert check_intervals(ivs_short)[0] == 2
ivs_early = [(0, 8), (1, 3), (3, 5)]
assert check_intervals(ivs_early)[0] == 2

# Line 315 11-meeting dup
ivs_11_dup = [(0,2),(3,5),(6,8),(9,11),(1,4),(1,4),(1,4),(4,7),(7,10),(7,10),(7,10)]
o, d_lh, _, degs, adj = check_intervals(ivs_11_dup, closed=False)
assert o == 4 and d_lh == (3, 3) and degs[7] == 2 and sorted(degs)[0] == 2 and sorted(degs)[1] == 3
# Check remaining degrees after choosing index 7 ([4,7))
rem_mask = ((1 << 11) - 1) & ~(1 << 7) & ~adj[7]
rem_degs = [((adj[i] & rem_mask).bit_count()) for i in range(11) if (rem_mask >> i) & 1]
assert rem_degs == [3]*8, f"Expected all 8 remaining to have degree 3, got {rem_degs}"

# Line 322-323 closed touch=overlap on 11-meeting dup
o_c, d_c, _, degs_c, _ = check_intervals(ivs_11_dup, closed=True)
assert o_c == 4 and d_c == (4, 4) and degs_c[7] == 8

# Line 316 11-meeting distinct
ivs_11_dist = [(0,20),(30,50),(60,80),(90,110),(10,40),(11,39),(12,38),(40,70),(70,100),(71,101),(72,102)]
assert len(set(ivs_11_dist)) == 11
o_d, d_d, _, degs_d, _ = check_intervals(ivs_11_dist, closed=False)
assert o_d == 4 and d_d == (3, 3) and degs_d[7] == 2 and sorted(degs_d)[1] == 3

# Line 319 5-meeting chain
ivs_5 = [(0,2),(1,3),(2,4),(3,5),(4,6)]
assert check_intervals(ivs_5)[0] == 3 and check_intervals(ivs_5)[1] == (3, 3)

# Line 320-321 9-meeting static counterexample
ivs_9 = [(0,3),(1,5),(2,6),(4,8),(7,10),(9,13),(11,15),(12,16),(14,17)]
o9, d9, s9, _, _ = check_intervals(ivs_9, closed=False)
o9c, d9c, s9c, _, _ = check_intervals(ivs_9, closed=True)
assert o9 == 4 and s9 == (3, 3) and d9 == (3, 4)
assert o9c == 4 and s9c == (3, 3)
# Verify no endpoints touch in ivs_9
endpoints9 = [x for iv in ivs_9 for x in iv]
assert len(set(endpoints9)) == 18

print("[P04] All interval examples, degrees, static/dynamic/touch claims: PASS")

# 5. Check P05 claims: delta debugging 1997 vs 56, chi-square critical values, coin reduction
# Chi-square df = 5-1=4, 14-1=13, 42-1=41 at alpha=0.001
# Also check coin reduction {1,3,4,5,6} target 8
def greedy_coins(coins, target):
    cnt = 0
    for c in sorted(coins, reverse=True):
        cnt += target // c
        target %= c
    return cnt if target == 0 else -1

def opt_coins(coins, target):
    dp = [10**9] * (target + 1)
    dp[0] = 0
    for x in range(1, target + 1):
        for c in coins:
            if x >= c:
                dp[x] = min(dp[x], dp[x - c] + 1)
    return dp[target] if dp[target] < 10**9 else -1

def differs8(coins):
    return greedy_coins(coins, 8) != opt_coins(coins, 8)

assert greedy_coins([1,3,4,5,6], 8) == 3 and opt_coins([1,3,4,5,6], 8) == 2
assert differs8([1,4,5,6])  # remove 3
assert differs8([1,4,5]) and not any(differs8([c for c in [1,4,5] if c != x]) for x in [4,5])
assert differs8([1,4,6]) and not any(differs8([c for c in [1,4,6] if c != x]) for x in [4,6])
assert differs8([1,3,5,6])  # remove 4
assert not any(differs8([c for c in [1,3,5,6] if c != x]) for x in [3,5,6])
print("[P05] Coin 1-minimal reduction order dependence ({1,4,5}/{1,4,6} vs {1,3,5,6}): PASS")

# 6. Check P08 exact formula & BST depth formula (line 675)
H = [Fraction(0)]
for n in range(1, 9):
    H.append(H[-1] + Fraction(1, n))
expected_p08 = [Fraction(0), Fraction(1), Fraction(8,3), Fraction(29,6), Fraction(37,5), Fraction(103,10), Fraction(472,35), Fraction(2369,140)]
for n in range(1, 9):
    an = 2 * (n + 1) * H[n] - 4 * n
    assert an == expected_p08[n-1]
    bst_avg_depth = 2 * (1 + Fraction(1, n)) * H[n] - 4
    assert bst_avg_depth == an / n
print("[P08] Exact fractions and BST average depth formula: PASS")

# 7. Check P11 line 722, 737, 738
prod_36_23 = math.prod(range(23, 37))
ratio_u64 = prod_36_23 / (2**64 - 1)
assert round(ratio_u64, 1) == 17.9, f"Got {ratio_u64}"
assert (9 * 11 + 911) / 10 == 101
assert (17 + 9 + 5 + 5) / 4 == 9
print("[P11] Knuth estimator examples & overflow ratio 17.9x: PASS")

# 8. Check P12 line 742, 770, 771
assert round(1513715 / 700000, 5) == 2.16245
assert round((50001 + 2 * 40000) / 90001, 2) == 1.44
# Check line 771 formula for g in [1, 2, 4, 5, 10, 20, 25, 50, 100]
doc_g_avgs = {1: 1.00, 2: 1.44, 4: 2.33, 5: 2.78, 10: 5.00, 20: 9.50, 25: 11.76, 50: 23.00, 100: 45.50}
for m_cand in range(100000, 100100):
    g = math.gcd(100, m_cand)
    if g in doc_g_avgs:
        n_keys = int(0.9 * m_cand)
        buckets = m_cand // g
        q, r = divmod(n_keys, buckets)
        total_probes = r * ((q + 1) * (q + 2) // 2) + (buckets - r) * (q * (q + 1) // 2)
        avg = round(total_probes / n_keys, 2)
        assert avg == doc_g_avgs[g], f"m={m_cand}, g={g}: got {avg}, expected {doc_g_avgs[g]}"
print("[P12] Formula for GCD(100, m) across all 9 divisors & m near 100,000: PASS")

# 9. Check P15 speedup ratios in table lines 1096-1098!
p15_times = [
    (15, 1.06, 0.59, 1.79, 0.30, 3.55),
    (16, 7.12, 3.53, 2.02, 1.82, 3.92),
    (17, 49.82, 26.79, 1.86, 13.30, 3.75),
]
for n_q, base_t, sym_t, sym_sp, par_t, par_sp in p15_times:
    print(f"[P15] N={n_q}: base/sym = {base_t/sym_t:.4f} (doc {sym_sp}), base/par = {base_t/par_t:.4f} (doc {par_sp})")

# 10. Check P16 line 1109, 1110, 1111, 1112, 1113
print(f"[P16] 47006 / 2094 = {47006 / 2094:.4f} (doc 22.4)")
print(f"[P16] 999995 / 999996 = {999995 / 999996 * 100:.2f}% (doc 100.0%)")
print(f"[P16] 794276 / 820386 = {794276 / 820386 * 100:.2f}% (doc 96.8%)")
print(f"[P16] 338962 / 871149 = {338962 / 871149 * 100:.2f}% (doc 38.9%)")
print(f"[P16] 1155 / 871153 = {1155 / 871153 * 100:.4f}% (doc 0.13%)")
