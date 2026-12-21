#include <iostream>
#include <vector>
#include <queue>
#include <numeric>
#include <algorithm>
#include <cstdint>
#include <cassert>

// Dynamic AVL tree for actual insertion & rotation counting
struct AVLTree {
    struct Node {
        int key;
        int height; // leaf = 1, empty = 0
        int left = -1, right = -1;
    };
    std::vector<Node> pool;
    int root = -1;
    int left_rotations = 0;
    int right_rotations = 0;

    int h(int u) const { return u == -1 ? 0 : pool[u].height; }
    void upd(int u) {
        pool[u].height = 1 + std::max(h(pool[u].left), h(pool[u].right));
    }
    int bf(int u) const { return u == -1 ? 0 : h(pool[u].left) - h(pool[u].right); }

    int rotate_right(int y) {
        right_rotations++;
        int x = pool[y].left;
        int T2 = pool[x].right;
        pool[x].right = y;
        pool[y].left = T2;
        upd(y);
        upd(x);
        return x;
    }

    int rotate_left(int x) {
        left_rotations++;
        int y = pool[x].right;
        int T2 = pool[y].left;
        pool[y].left = x;
        pool[x].right = T2;
        upd(x);
        upd(y);
        return y;
    }

    int insert_rec(int u, int key) {
        if (u == -1) {
            pool.push_back({key, 1, -1, -1});
            return (int)pool.size() - 1;
        }
        if (key < pool[u].key) {
            pool[u].left = insert_rec(pool[u].left, key);
        } else if (key > pool[u].key) {
            pool[u].right = insert_rec(pool[u].right, key);
        }
        upd(u);
        int b = bf(u);
        // LL
        if (b > 1 && key < pool[pool[u].left].key)
            return rotate_right(u);
        // RR
        if (b < -1 && key > pool[pool[u].right].key)
            return rotate_left(u);
        // LR (double rotation = 1 left + 1 right)
        if (b > 1 && key > pool[pool[u].left].key) {
            pool[u].left = rotate_left(pool[u].left);
            return rotate_right(u);
        }
        // RL (double rotation = 1 right + 1 left)
        if (b < -1 && key < pool[pool[u].right].key) {
            pool[u].right = rotate_right(pool[u].right);
            return rotate_left(u);
        }
        return u;
    }

    void insert(int key) {
        root = insert_rec(root, key);
    }

    int total_rotations() const { return left_rotations + right_rotations; }

    int check_invariants_rec(int u, std::vector<int>& inorder) const {
        if (u == -1) return 0;
        int hl = check_invariants_rec(pool[u].left, inorder);
        inorder.push_back(pool[u].key);
        int hr = check_invariants_rec(pool[u].right, inorder);
        assert(std::abs(hl - hr) <= 1);
        int real_h = 1 + std::max(hl, hr);
        assert(real_h == pool[u].height);
        return real_h;
    }

    void verify_invariants() const {
        std::vector<int> in;
        check_invariants_rec(root, in);
        for (size_t i = 1; i < in.size(); ++i) assert(in[i - 1] < in[i]);
    }
};

// Fixed left-heavy minimum AVL tree structure
struct FixedMinAVL {
    struct Node {
        int left = -1, right = -1, parent = -1;
        int key = 0;
        int sub_size = 1;
    };
    std::vector<Node> nodes;
    int root = -1;

    int build_shape(int height, int parent) {
        if (height <= 0) return -1;
        int id = (int)nodes.size();
        nodes.push_back({});
        nodes[id].parent = parent;
        int l = build_shape(height - 1, id);
        int r = build_shape(height - 2, id);
        nodes[id].left = l;
        nodes[id].right = r;
        nodes[id].sub_size = 1 + (l == -1 ? 0 : nodes[l].sub_size) + (r == -1 ? 0 : nodes[r].sub_size);
        return id;
    }

    void assign_inorder(int u, int& cur_key) {
        if (u == -1) return;
        assign_inorder(nodes[u].left, cur_key);
        nodes[u].key = ++cur_key;
        assign_inorder(nodes[u].right, cur_key);
    }

    FixedMinAVL(int height) {
        root = build_shape(height, -1);
        int k = 0;
        assign_inorder(root, k);
    }

    std::vector<int> level_order_keys() const {
        std::vector<int> res;
        if (root == -1) return res;
        std::queue<int> q;
        q.push(root);
        while (!q.empty()) {
            int u = q.front(); q.pop();
            res.push_back(nodes[u].key);
            if (nodes[u].left != -1) q.push(nodes[u].left);
            if (nodes[u].right != -1) q.push(nodes[u].right);
        }
        return res;
    }

    void preorder_rec(int u, std::vector<int>& res) const {
        if (u == -1) return;
        res.push_back(nodes[u].key);
        preorder_rec(nodes[u].left, res);
        preorder_rec(nodes[u].right, res);
    }

    std::vector<int> preorder_keys() const {
        std::vector<int> res;
        preorder_rec(root, res);
        return res;
    }
};

bool same_shape_and_keys(const AVLTree& avl, int u_avl, const FixedMinAVL& fix, int u_fix) {
    if (u_avl == -1 && u_fix == -1) return true;
    if (u_avl == -1 || u_fix == -1) return false;
    if (avl.pool[u_avl].key != fix.nodes[u_fix].key) return false;
    return same_shape_and_keys(avl, avl.pool[u_avl].left, fix, fix.nodes[u_fix].left) &&
           same_shape_and_keys(avl, avl.pool[u_avl].right, fix, fix.nodes[u_fix].right);
}

int main() {
    // 0. [1,2,3] vs [2,1,3]
    {
        AVLTree t1, t2;
        for (int x : {1, 2, 3}) t1.insert(x);
        for (int x : {2, 1, 3}) t2.insert(x);
        std::cout << "[1,2,3]: rot=" << t1.total_rotations() << " (L=" << t1.left_rotations << ", R=" << t1.right_rotations << "), root=" << t1.pool[t1.root].key << "\n";
        std::cout << "[2,1,3]: rot=" << t2.total_rotations() << ", root=" << t2.pool[t2.root].key << "\n";
        assert(t1.left_rotations == 1 && t1.right_rotations == 0);
        assert(t2.total_rotations() == 0);
    }

    // 1. S(h) for h = 0..10 and level-order rotation-free check up to h = 10 (143 nodes)
    std::cout << "\n=== S(h) for h = 1..10 & Level-Order Zero-Rotation Verification ===\n";
    std::vector<int> S(11, 0);
    S[0] = 0; S[1] = 1;
    for (int h = 2; h <= 10; ++h) S[h] = 1 + S[h - 1] + S[h - 2];
    for (int h = 1; h <= 10; ++h) {
        FixedMinAVL fm(h);
        assert((int)fm.nodes.size() == S[h]);
        auto lvl = fm.level_order_keys();
        AVLTree avl;
        for (int k : lvl) {
            avl.insert(k);
            avl.verify_invariants();
        }
        std::cout << "h=" << h << ": S(h)=" << S[h]
                  << ", final_height=" << avl.h(avl.root)
                  << ", rotations=" << avl.total_rotations() << "\n";
        assert(avl.h(avl.root) == h && avl.total_rotations() == 0);
    }

    // 2. Check h = 6 (n = 20) level-order sequence vs document line 694
    FixedMinAVL fm6(6);
    std::vector<int> doc_lvl = {13, 8, 18, 5, 11, 16, 20, 3, 7, 10, 12, 15, 17, 19, 2, 4, 6, 9, 14, 1};
    auto lvl6 = fm6.level_order_keys();
    std::cout << "\n=== Height 6 (20 nodes) Level Order ===\nComputed: ";
    for (size_t i = 0; i < lvl6.size(); ++i) std::cout << (i ? ", " : "") << lvl6[i];
    std::cout << "\nMatches doc line 694: " << (lvl6 == doc_lvl ? "YES" : "NO") << "\n";
    assert(lvl6 == doc_lvl);

    // 3. Preorder insertion of height 6 tree vs document line 696
    auto pre6 = fm6.preorder_keys();
    std::cout << "\n=== Height 6 Preorder Insertion ===\nPreorder: ";
    for (size_t i = 0; i < pre6.size(); ++i) std::cout << (i ? ", " : "") << pre6[i];
    std::cout << "\n";
    AVLTree avl_pre;
    int first_rot_step = -1;
    for (size_t i = 0; i < pre6.size(); ++i) {
        avl_pre.insert(pre6[i]);
        avl_pre.verify_invariants();
        if (first_rot_step == -1 && avl_pre.total_rotations() > 0) {
            first_rot_step = (int)i + 1;
        }
    }
    std::cout << "First rotation at insertion #" << first_rot_step
              << " (key=" << pre6[first_rot_step - 1] << ")"
              << ", total rotations=" << avl_pre.total_rotations()
              << " (L=" << avl_pre.left_rotations << ", R=" << avl_pre.right_rotations << ")"
              << ", final height=" << avl_pre.h(avl_pre.root) << "\n";
    assert(first_rot_step == 3 && avl_pre.total_rotations() == 18 && avl_pre.h(avl_pre.root) == 5);

    // 4. Exhaustive check for h = 3 (n = 4) and h = 4 (n = 7)
    for (int h : {3, 4}) {
        FixedMinAVL fm(h);
        int n = (int)fm.nodes.size();
        std::vector<int> p(n);
        std::iota(p.begin(), p.end(), 1);
        int64_t zero_rot_exact_shape = 0;
        int64_t zero_rot_any_height_h = 0;
        do {
            AVLTree avl;
            for (int x : p) avl.insert(x);
            if (avl.total_rotations() == 0) {
                if (same_shape_and_keys(avl, avl.root, fm, fm.root)) {
                    zero_rot_exact_shape++;
                }
                if (avl.h(avl.root) == h) {
                    zero_rot_any_height_h++;
                }
            }
        } while (std::next_permutation(p.begin(), p.end()));
        std::cout << "Exhaustive h=" << h << " (n=" << n << "): zero_rot_fixed_left_heavy_shape="
                  << zero_rot_exact_shape << " (any_orientation_height_" << h << "=" << zero_rot_any_height_h << ")\n";
        if (n == 4) assert(zero_rot_exact_shape == 2);
        if (n == 7) assert(zero_rot_exact_shape == 12);
    }

    // 5. Bitmask DP for h = 3 (n=4), h = 4 (n=7), and h = 6 (n=20)
    std::cout << "\n=== Bitmask DP for Topological Orders & Rotation-Free AVL Orders ===\n";
    for (int h : {3, 4, 6}) {
        FixedMinAVL fm(h);
        int n = (int)fm.nodes.size();
        // Notice: nodes in FixedMinAVL are indexed 0..n-1 in preorder (so parent < child always!)
        // Precompute validity of each mask:
        // A mask is a valid topological prefix iff for every u in mask, parent(u) is in mask.
        // A topological prefix mask is AVL-balanced iff for every u in mask, |height_mask(L) - height_mask(R)| <= 1.
        int total_masks = 1 << n;
        std::vector<uint8_t> valid_topo(total_masks, 0);
        std::vector<uint8_t> valid_avl(total_masks, 0);

        // Compute postorder so children heights are computed before parents
        std::vector<int> postorder;
        auto dfs_post = [&](auto& self, int u) -> void {
            if (u == -1) return;
            self(self, fm.nodes[u].left);
            self(self, fm.nodes[u].right);
            postorder.push_back(u);
        };
        dfs_post(dfs_post, fm.root);

        int h_node[25];
        for (int mask = 0; mask < total_masks; ++mask) {
            bool topo = true;
            for (int u = 0; u < n; ++u) {
                if ((mask >> u) & 1) {
                    int p = fm.nodes[u].parent;
                    if (p != -1 && !((mask >> p) & 1)) {
                        topo = false;
                        break;
                    }
                }
            }
            if (!topo) continue;
            valid_topo[mask] = 1;

            bool bal = true;
            for (int u : postorder) {
                if (!((mask >> u) & 1)) {
                    h_node[u] = 0;
                } else {
                    int l = fm.nodes[u].left;
                    int r = fm.nodes[u].right;
                    int hl = (l == -1) ? 0 : h_node[l];
                    int hr = (r == -1) ? 0 : h_node[r];
                    if (std::abs(hl - hr) > 1) {
                        bal = false;
                        break;
                    }
                    h_node[u] = 1 + std::max(hl, hr);
                }
            }
            if (bal) valid_avl[mask] = 1;
        }

        std::vector<int64_t> dp_topo(total_masks, 0);
        std::vector<int64_t> dp_avl(total_masks, 0);
        dp_topo[0] = 1;
        dp_avl[0] = 1;

        for (int mask = 0; mask < total_masks; ++mask) {
            if (!valid_topo[mask]) continue;
            int64_t ways_t = dp_topo[mask];
            int64_t ways_a = dp_avl[mask];
            if (ways_t == 0 && ways_a == 0) continue;

            for (int u = 0; u < n; ++u) {
                if (!((mask >> u) & 1)) {
                    int p = fm.nodes[u].parent;
                    if (p == -1 || ((mask >> p) & 1)) {
                        int nmask = mask | (1 << u);
                        dp_topo[nmask] += ways_t;
                        if (ways_a > 0 && valid_avl[nmask]) {
                            dp_avl[nmask] += ways_a;
                        }
                    }
                }
            }
        }

        // Also check closed-form tree hook-length formula n! / prod(sub_size)
        __int128 fact = 1;
        for (int i = 1; i <= n; ++i) fact *= i;
        for (int u = 0; u < n; ++u) fact /= fm.nodes[u].sub_size;
        int64_t formula_topo = (int64_t)fact;

        int full = total_masks - 1;
        std::cout << "h=" << h << " (n=" << n << "): topo_DP=" << dp_topo[full]
                  << " (hook_formula=" << formula_topo << ")"
                  << " | rotation_free_AVL_DP=" << dp_avl[full] << "\n";
        assert(dp_topo[full] == formula_topo);
        if (n == 4) assert(dp_avl[full] == 2);
        if (n == 7) assert(dp_avl[full] == 12);
        if (n == 20) {
            assert(dp_topo[full] == 101015343000LL);
            assert(dp_avl[full] == 253808640LL);
        }
    }
    std::cout << "ALL ASSERTIONS PASSED FOR PROBLEM 10!\n";
    return 0;
}
