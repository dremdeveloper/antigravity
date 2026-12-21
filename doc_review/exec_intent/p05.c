#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <limits.h>

// RNG
static uint32_t rng_state;
static uint32_t next_u32(void) {
    uint32_t x = rng_state;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    rng_state = x;
    return x;
}

// Catalan numbers C(0)..C(12)
static long long CAT[13];
void init_catalan(void) {
    CAT[0] = 1;
    for (int n = 1; n <= 12; n++) {
        CAT[n] = 0;
        for (int k = 0; k < n; k++) CAT[n] += CAT[k] * CAT[n - 1 - k];
    }
}

typedef struct Node {
    int key;
    struct Node *left, *right;
} Node;

static Node pool[64];
static int pool_idx;

Node *gen_uniform_shape(int n) {
    if (n == 0) return NULL;
    long long r = (long long)(next_u32() % (uint32_t)CAT[n]);
    int k = 0;
    for (; k < n; k++) {
        long long ways = CAT[k] * CAT[n - 1 - k];
        if (r < ways) break;
        r -= ways;
    }
    Node *u = &pool[pool_idx++];
    u->key = 0;
    u->left = gen_uniform_shape(k);
    u->right = gen_uniform_shape(n - 1 - k);
    return u;
}

void serialize_shape(const Node *u, char *buf, int *pos) {
    if (!u) { buf[(*pos)++] = '.'; return; }
    buf[(*pos)++] = '(';
    serialize_shape(u->left, buf, pos);
    buf[(*pos)++] = ',';
    serialize_shape(u->right, buf, pos);
    buf[(*pos)++] = ')';
}

// Reference BST check (all descendants)
int collect_min(const Node *u) {
    int m = u->key;
    if (u->left) { int lm = collect_min(u->left); if (lm < m) m = lm; }
    if (u->right) { int rm = collect_min(u->right); if (rm < m) m = rm; }
    return m;
}
int collect_max(const Node *u) {
    int m = u->key;
    if (u->left) { int lm = collect_max(u->left); if (lm > m) m = lm; }
    if (u->right) { int rm = collect_max(u->right); if (rm > m) m = rm; }
    return m;
}
int ref_is_bst(const Node *u) {
    if (!u) return 1;
    if (u->left && collect_max(u->left) >= u->key) return 0;
    if (u->right && collect_min(u->right) <= u->key) return 0;
    return ref_is_bst(u->left) && ref_is_bst(u->right);
}

// Fast correct BST check
int fast_is_bst_rec(const Node *u, long long lo, long long hi) {
    if (!u) return 1;
    if (u->key <= lo || u->key >= hi) return 0;
    return fast_is_bst_rec(u->left, lo, u->key) && fast_is_bst_rec(u->right, u->key, hi);
}
int fast_is_bst(const Node *u) {
    return fast_is_bst_rec(u, LLONG_MIN, LLONG_MAX);
}

// Buggy BST check: parent vs direct children only! (line 237)
int buggy_is_bst(const Node *u) {
    if (!u) return 1;
    if (u->left && u->left->key >= u->key) return 0;
    if (u->right && u->right->key <= u->key) return 0;
    return buggy_is_bst(u->left) && buggy_is_bst(u->right);
}

void assign_inorder_keys(Node *u, const int vals[], int *idx) {
    if (!u) return;
    assign_inorder_keys(u->left, vals, idx);
    u->key = vals[(*idx)++];
    assign_inorder_keys(u->right, vals, idx);
}

void assign_preorder_keys(Node *u, const int vals[], int *idx) {
    if (!u) return;
    u->key = vals[(*idx)++];
    assign_preorder_keys(u->left, vals, idx);
    assign_preorder_keys(u->right, vals, idx);
}

int count_nodes(const Node *u) {
    return u ? 1 + count_nodes(u->left) + count_nodes(u->right) : 0;
}

// 1-minimal tree reducer (line 251: empty a subtree or hoist one child subtree)
int reduce_tree_step(Node **root_ptr) {
    Node *u = *root_ptr;
    if (!u) return 0;
    // Try emptying *root_ptr
    *root_ptr = NULL;
    if (ref_is_bst(*root_ptr) != buggy_is_bst(*root_ptr)) return 1; // wait: checked on overall root!
    *root_ptr = u;
    return 0;
}

int reduce_tree_on_root(Node **overall_root, Node **cur_ptr) {
    Node *u = *cur_ptr;
    if (!u) return 0;
    // 1. Empty this subtree
    *cur_ptr = NULL;
    if (ref_is_bst(*overall_root) != buggy_is_bst(*overall_root)) return 1;
    // 2. Replace with left child
    *cur_ptr = u->left;
    if (ref_is_bst(*overall_root) != buggy_is_bst(*overall_root)) return 1;
    // 3. Replace with right child
    *cur_ptr = u->right;
    if (ref_is_bst(*overall_root) != buggy_is_bst(*overall_root)) return 1;
    // Restore and recurse
    *cur_ptr = u;
    if (reduce_tree_on_root(overall_root, &u->left)) return 1;
    if (reduce_tree_on_root(overall_root, &u->right)) return 1;
    return 0;
}

void print_tree(const Node *u) {
    if (!u) { printf("."); return; }
    printf("(%d ", u->key);
    print_tree(u->left);
    printf(" ");
    print_tree(u->right);
    printf(")");
}

// Interval overlap check: slow O(n^2) vs fast O(n log n) sort
typedef struct { int s, e; } Iv;
int cmp_iv(const void *a, const void *b) {
    const Iv *x = a, *y = b;
    if (x->s != y->s) return (x->s > y->s) - (x->s < y->s);
    return (x->e > y->e) - (x->e < y->e);
}
int ref_has_overlap(const Iv a[], int n) {
    for (int i = 0; i < n; i++)
        for (int j = i + 1; j < n; j++)
            if (a[i].s < a[j].e && a[j].s < a[i].e) return 1;
    return 0;
}
int fast_has_overlap(const Iv a[], int n) {
    if (n <= 1) return 0;
    Iv tmp[16];
    memcpy(tmp, a, n * sizeof(Iv));
    qsort(tmp, n, sizeof(Iv), cmp_iv);
    for (int i = 0; i + 1 < n; i++)
        if (tmp[i + 1].s < tmp[i].e) return 1;
    return 0;
}

// Min coin count: slow recursion/BFS vs DP (including no 1-won coin -> -1)
int ref_min_coins_dfs(const int c[], int n, int idx, int rem) {
    if (rem == 0) return 0;
    if (idx == n) return 1000000;
    int best = 1000000;
    for (int k = 0; k * c[idx] <= rem; k++) {
        int sub = ref_min_coins_dfs(c, n, idx + 1, rem - k * c[idx]);
        if (sub + k < best) best = sub + k;
    }
    return best;
}
int ref_min_coins(const int c[], int n, int target) {
    int ans = ref_min_coins_dfs(c, n, 0, target);
    return ans >= 1000000 ? -1 : ans;
}
int fast_min_coins(const int c[], int n, int target) {
    int dp[64];
    dp[0] = 0;
    for (int x = 1; x <= target; x++) {
        dp[x] = 1000000;
        for (int i = 0; i < n; i++)
            if (c[i] <= x && dp[x - c[i]] + 1 < dp[x]) dp[x] = dp[x - c[i]] + 1;
    }
    return dp[target] >= 1000000 ? -1 : dp[target];
}

// Chi-squared test for uniform tree generator (lines 265-271)
void run_chi_sq(int n, int trials, double threshold) {
    char shapes[45][32];
    int n_shapes = 0;
    int counts[45] = {0};
    for (int t = 0; t < trials; t++) {
        pool_idx = 0;
        Node *root = gen_uniform_shape(n);
        char buf[32]; int pos = 0;
        serialize_shape(root, buf, &pos);
        buf[pos] = '\0';
        int id = -1;
        for (int i = 0; i < n_shapes; i++) {
            if (strcmp(shapes[i], buf) == 0) { id = i; break; }
        }
        if (id == -1) {
            strcpy(shapes[n_shapes], buf);
            id = n_shapes++;
        }
        counts[id]++;
    }
    double E = (double)trials / (double)CAT[n];
    double chi2 = 0.0;
    for (int i = 0; i < n_shapes; i++) {
        double diff = counts[i] - E;
        chi2 += (diff * diff) / E;
    }
    for (int i = n_shapes; i < CAT[n]; i++) chi2 += E;
    printf("Chi-sq n=%d (shapes=%d/%lld, trials=%d): chi2=%.3f (threshold=%.2f) -> %s\n",
           n, n_shapes, CAT[n], trials, chi2, threshold, chi2 <= threshold ? "PASS" : "FAIL");
}

// Coin reduction order test on {1, 3, 4, 5, 6}, target=8 (line 275)
int greedy_coins_desc(const int c[], int n, int target) {
    int cnt = 0;
    for (int i = n - 1; i >= 0; i--) {
        cnt += target / c[i];
        target %= c[i];
    }
    return cnt;
}
void test_coin_reduction(int first_remove_val) {
    int c[5] = {1, 3, 4, 5, 6};
    int n = 5, target = 8;
    // Remove first_remove_val first if error persists
    for (int i = 0; i < n; i++) {
        if (c[i] == first_remove_val) {
            int tmp[5], m = 0;
            for (int j = 0; j < n; j++) if (j != i) tmp[m++] = c[j];
            if (greedy_coins_desc(tmp, m, target) != fast_min_coins(tmp, m, target)) {
                memcpy(c, tmp, m * sizeof(int)); n = m;
            }
            break;
        }
    }
    // Continue 1-minimal reduction keeping 1
    int changed = 1;
    while (changed) {
        changed = 0;
        for (int i = 0; i < n; i++) {
            if (c[i] == 1) continue;
            int tmp[5], m = 0;
            for (int j = 0; j < n; j++) if (j != i) tmp[m++] = c[j];
            if (greedy_coins_desc(tmp, m, target) != fast_min_coins(tmp, m, target)) {
                memcpy(c, tmp, m * sizeof(int)); n = m;
                changed = 1;
                break;
            }
        }
    }
    printf("Reduce {1,3,4,5,6} (target 8) removing %d first -> size %d: {", first_remove_val, n);
    for (int i = 0; i < n; i++) printf("%d%s", c[i], i + 1 == n ? "}\n" : ", ");
}

int main(void) {
    init_catalan();

    // 1. 200,000 random stress tests for all 3 correct functions (line 255)
    rng_state = 777;
    int bst_err = 0, iv_err = 0, coin_err = 0;
    for (int t = 0; t < 200000; t++) {
        int n = next_u32() % 9; // 0..8 nodes
        pool_idx = 0;
        Node *root = gen_uniform_shape(n);
        int keys[16];
        for (int i = 0; i < 16; i++) keys[i] = (i + 1) * 3;
        if (t & 1) {
            // valid BST keys
            int idx = 0;
            assign_inorder_keys(root, keys, &idx);
        } else {
            // shuffled distinct keys
            for (int i = 0; i < n; i++) {
                int j = i + (next_u32() % (16 - i));
                int tmp = keys[i]; keys[i] = keys[j]; keys[j] = tmp;
            }
            int idx = 0;
            assign_preorder_keys(root, keys, &idx);
        }
        if (ref_is_bst(root) != fast_is_bst(root)) bst_err++;
    }
    for (int t = 0; t < 200000; t++) {
        int n = next_u32() % 8;
        Iv a[8];
        for (int i = 0; i < n; i++) {
            int s = next_u32() % 12;
            int len = 1 + (next_u32() % 5);
            a[i].s = s; a[i].e = s + len;
        }
        if (ref_has_overlap(a, n) != fast_has_overlap(a, n)) iv_err++;
    }
    for (int t = 0; t < 200000; t++) {
        int n = 1 + (next_u32() % 4);
        int pool_c[9] = {1, 2, 3, 4, 5, 6, 7, 8, 9}; // allows systems WITHOUT 1!
        for (int i = 0; i < n; i++) {
            int j = i + (next_u32() % (9 - i));
            int tmp = pool_c[i]; pool_c[i] = pool_c[j]; pool_c[j] = tmp;
        }
        int target = next_u32() % 20;
        if (ref_min_coins(pool_c, n, target) != fast_min_coins(pool_c, n, target)) coin_err++;
    }
    printf("200k stress test errors: bst=%d, iv=%d, coin=%d\n", bst_err, iv_err, coin_err);

    // 2. Intentional buggy BST check + deterministic 1-minimal reduction (lines 237, 255)
    for (int run = 0; run < 2; run++) {
        rng_state = 202605;
        for (int t = 1; t <= 1000; t++) {
            int n = 1 + (next_u32() % 8);
            pool_idx = 0;
            Node *root = gen_uniform_shape(n);
            int keys[16];
            for (int i = 0; i < 16; i++) keys[i] = i + 1;
            for (int i = 0; i < n; i++) {
                int j = i + (next_u32() % (16 - i));
                int tmp = keys[i]; keys[i] = keys[j]; keys[j] = tmp;
            }
            int idx = 0;
            assign_preorder_keys(root, keys, &idx);
            if (ref_is_bst(root) != buggy_is_bst(root)) {
                int orig_nodes = count_nodes(root);
                while (reduce_tree_on_root(&root, &root)) {}
                printf("Run %d: Buggy BST caught at trial %d (orig nodes=%d -> reduced nodes=%d): ",
                       run + 1, t, orig_nodes, count_nodes(root));
                print_tree(root);
                printf("\n");
                break;
            }
        }
    }

    // 3. Chi-squared test for uniform tree generator (lines 268-270)
    rng_state = 987654321u;
    run_chi_sq(3, 20000, 18.47);
    run_chi_sq(4, 56000, 34.53);
    run_chi_sq(5, 168000, 74.74);

    // 4. Coin 1-minimal reduction order test (line 275)
    test_coin_reduction(3);
    test_coin_reduction(4);

    return 0;
}
