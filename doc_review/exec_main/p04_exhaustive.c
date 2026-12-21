// Problem 04: for n <= 10, enumerate all r sequences (r_i in [i, n-1], 0-based),
// interval i = [i, r_i+1). i<j overlap iff j <= r_i.
// Check whether the best tie-breaking of dynamic min-overlap greedy reaches optimum.
#include <stdio.h>
#include <string.h>
#include <stdint.h>

static int n;
static uint16_t adj[16];
static signed char memoG[1 << 12], memoO[1 << 12];

static int opt(int mask) {
    if (!mask) return 0;
    if (memoO[mask] >= 0) return memoO[mask];
    int i = __builtin_ctz(mask);
    int a = opt(mask & ~(1 << i));
    int b = 1 + opt(mask & ~(1 << i) & ~adj[i]);
    return memoO[mask] = (a > b ? a : b);
}
static int greedyMax(int mask) {
    if (!mask) return 0;
    if (memoG[mask] >= 0) return memoG[mask];
    int best = 1 << 30, res = 0;
    for (int i = 0; i < n; i++) if (mask >> i & 1) {
        int d = __builtin_popcount(adj[i] & mask);
        if (d < best) best = d;
    }
    for (int i = 0; i < n; i++) if ((mask >> i & 1) && __builtin_popcount(adj[i] & mask) == best) {
        int v = 1 + greedyMax(mask & ~(1 << i) & ~adj[i]);
        if (v > res) res = v;
    }
    return memoG[mask] = res;
}
static int r[16];
static long long cnt, bad;
static void rec(int i) {
    if (i == n) {
        memset(adj, 0, sizeof adj);
        for (int a = 0; a < n; a++)
            for (int b = a + 1; b <= r[a]; b++) { adj[a] |= 1 << b; adj[b] |= 1 << a; }
        memset(memoG, -1, sizeof(signed char) << n);
        memset(memoO, -1, sizeof(signed char) << n);
        int full = (1 << n) - 1;
        cnt++;
        if (greedyMax(full) < opt(full)) bad++;
        return;
    }
    for (int v = i; v < n; v++) { r[i] = v; rec(i + 1); }
}
int main(void) {
    for (n = 1; n <= 10; n++) {
        cnt = bad = 0;
        rec(0);
        printf("n=%2d configs=%lld counterexamples=%lld\n", n, cnt, bad);
        fflush(stdout);
    }
    return 0;
}
