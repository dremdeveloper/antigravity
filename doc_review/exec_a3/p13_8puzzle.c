#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdbool.h>
#include <stdlib.h>

#define NUM_STATES 362880
#define Q_CAP 32768
#define Q_MASK (Q_CAP - 1)

static const int FACT[9] = {1, 1, 2, 6, 24, 120, 720, 5040, 40320};

static uint32_t encode_perm(const uint8_t p[9]) {
    uint32_t code = 0;
    for (int i = 0; i < 9; i++) {
        int smaller = 0;
        for (int j = i + 1; j < 9; j++) {
            if (p[j] < p[i]) smaller++;
        }
        code += (uint32_t)smaller * (uint32_t)FACT[8 - i];
    }
    return code;
}

static void decode_perm(uint32_t code, uint8_t p[9]) {
    uint8_t avail[9] = {0, 1, 2, 3, 4, 5, 6, 7, 8};
    int rem = 9;
    for (int i = 0; i < 9; i++) {
        int f = FACT[8 - i];
        int idx = (int)(code / (uint32_t)f);
        code %= (uint32_t)f;
        p[i] = avail[idx];
        for (int j = idx; j < rem - 1; j++) {
            avail[j] = avail[j + 1];
        }
        rem--;
    }
}

static int count_inversions(const uint8_t p[9]) {
    int inv = 0;
    for (int i = 0; i < 9; i++) {
        if (p[i] == 0) continue;
        for (int j = i + 1; j < 9; j++) {
            if (p[j] == 0) continue;
            if (p[i] > p[j]) inv++;
        }
    }
    return inv;
}

static const int EXPECTED_COUNTS[32] = {
    1, 2, 4, 8, 16, 20, 39, 62, 116, 152, 286, 396, 748, 1024, 1893, 2512,
    4485, 5638, 9529, 10878, 16993, 17110, 23952, 20224, 24047, 15578, 14560,
    6274, 3910, 760, 221, 2
};

// Static allocation matching problem constraint: 362,880 + 131,072 = 493,952 bytes
static uint8_t dist_arr[NUM_STATES];
static uint32_t queue_arr[Q_CAP];

typedef struct {
    int total_visited;
    int max_dist;
    uint32_t max_q_after_pop;   // current popped element NOT in queue count
    uint32_t max_q_before_pop;  // current popped element STILL counted in queue while pushing
    int counts[40];
} BfsResult;

// dir_order: array of 4 direction indices: 0=Up(-3), 1=Down(+3), 2=Left(-1), 3=Right(+1)
static BfsResult run_bfs(const int dir_order[4], bool check_row_boundary) {
    BfsResult res;
    memset(&res, 0, sizeof(res));
    memset(dist_arr, 255, sizeof(dist_arr));

    uint8_t goal[9] = {1, 2, 3, 4, 5, 6, 7, 8, 0};
    uint32_t goal_id = encode_perm(goal);

    dist_arr[goal_id] = 0;
    uint32_t head = 0, tail = 0;
    queue_arr[tail++] = goal_id;
    res.max_q_after_pop = 1;
    res.max_q_before_pop = 1;

    while (head != tail) {
        uint32_t cur_id = queue_arr[head & Q_MASK];
        // Note: if head is incremented right now (standard pop before expanding):
        uint32_t head_popped = head + 1;
        uint8_t cur_d = dist_arr[cur_id];
        res.total_visited++;
        if (cur_d < 40) res.counts[cur_d]++;
        if (cur_d > res.max_dist) res.max_dist = cur_d;

        uint8_t board[9];
        decode_perm(cur_id, board);
        int z = -1;
        for (int i = 0; i < 9; i++) {
            if (board[i] == 0) { z = i; break; }
        }

        for (int k = 0; k < 4; k++) {
            int d = dir_order[k];
            int nz = -1;
            if (d == 0) { // Up
                if (z >= 3) nz = z - 3;
            } else if (d == 1) { // Down
                if (z < 6) nz = z + 3;
            } else if (d == 2) { // Left
                if (check_row_boundary) {
                    if (z % 3 > 0) nz = z - 1;
                } else {
                    if (z - 1 >= 0) nz = z - 1;
                }
            } else if (d == 3) { // Right
                if (check_row_boundary) {
                    if (z % 3 < 2) nz = z + 1;
                } else {
                    if (z + 1 < 9) nz = z + 1;
                }
            }
            if (nz != -1) {
                uint8_t tmp = board[z];
                board[z] = board[nz];
                board[nz] = tmp;
                uint32_t nxt_id = encode_perm(board);
                board[nz] = board[z];
                board[z] = tmp;

                if (dist_arr[nxt_id] == 255) {
                    dist_arr[nxt_id] = (uint8_t)(cur_d + 1);
                    if ((tail + 1) - head_popped > Q_CAP) {
                        fprintf(stderr, "Queue overflow!\n");
                        exit(1);
                    }
                    queue_arr[tail & Q_MASK] = nxt_id;
                    tail++;
                    uint32_t q_after = tail - head_popped;
                    uint32_t q_before = tail - head;
                    if (q_after > res.max_q_after_pop) res.max_q_after_pop = q_after;
                    if (q_before > res.max_q_before_pop) res.max_q_before_pop = q_before;
                }
            }
        }
        head = head_popped;
    }
    return res;
}

int main(void) {
    printf("=== Project 13: 8-Puzzle Verification ===\n");
    printf("Memory footprint: dist_arr = %zu bytes, queue_arr = %zu bytes, total = %zu bytes (limit: 1,000,000)\n",
           sizeof(dist_arr), sizeof(queue_arr), sizeof(dist_arr) + sizeof(queue_arr));

    // 1. Test bijection for all 9! = 362,880 permutations
    uint8_t *seen = (uint8_t *)calloc(NUM_STATES, 1);
    int bij_ok = 1;
    for (uint32_t id = 0; id < NUM_STATES; id++) {
        uint8_t p[9];
        decode_perm(id, p);
        uint32_t id2 = encode_perm(p);
        if (id2 != id || seen[id2]) {
            bij_ok = 0;
            break;
        }
        seen[id2] = 1;
    }
    free(seen);
    printf("1. Bijection test over all 362,880 permutations: %s\n", bij_ok ? "PASS" : "FAIL");

    // 2. Standard BFS: Up, Down, Left, Right (0, 1, 2, 3)
    int order_udlr[4] = {0, 1, 2, 3};
    BfsResult res_std = run_bfs(order_udlr, true);
    printf("2. Standard BFS (U, D, L, R): total_visited = %d, max_dist = %d, max_q(after_pop) = %u, max_q(before_pop) = %u\n",
           res_std.total_visited, res_std.max_dist, res_std.max_q_after_pop, res_std.max_q_before_pop);

    bool all_counts_match = true;
    int sum_counts = 0;
    for (int d = 0; d <= 31; d++) {
        sum_counts += res_std.counts[d];
        if (res_std.counts[d] != EXPECTED_COUNTS[d]) {
            printf("   MISMATCH at dist %d: got %d, expected %d\n", d, res_std.counts[d], EXPECTED_COUNTS[d]);
            all_counts_match = false;
        }
    }
    printf("   Distance 0..31 table (all 32 rows) match: %s (sum = %d)\n",
           all_counts_match ? "100% MATCH" : "MISMATCH", sum_counts);

    // Check inversion parity vs reachability
    int parity_ok = 1;
    int even_cnt = 0, odd_cnt = 0;
    printf("   States at distance 31:\n");
    for (uint32_t id = 0; id < NUM_STATES; id++) {
        uint8_t p[9];
        decode_perm(id, p);
        int inv = count_inversions(p);
        if (inv % 2 == 0) {
            even_cnt++;
            if (dist_arr[id] == 255) parity_ok = 0;
        } else {
            odd_cnt++;
            if (dist_arr[id] != 255) parity_ok = 0;
        }
        if (dist_arr[id] == 31) {
            printf("     Board (id=%u): %d %d %d / %d %d %d / %d %d %d\n",
                   id, p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8]);
        }
    }
    printf("   Inversion parity check: %s (even=%d, odd=%d)\n", parity_ok ? "PASS" : "FAIL", even_cnt, odd_cnt);

    // 3. Verify 31-move path from 6 4 7 / 8 5 0 / 3 2 1
    uint8_t b[9] = {6, 4, 7, 8, 5, 0, 3, 2, 1};
    const int moves[31] = {
        7, 4, 5, 8, 3, 2, 8, 7, 1, 8, 7, 5, 6, 3, 2, 7,
        5, 1, 4, 6, 3, 2, 1, 4, 6, 3, 2, 1, 4, 5, 8
    };
    bool path_valid = true;
    bool strictly_decreasing_dist = true;
    for (int step = 0; step < 31; step++) {
        int tile = moves[step];
        int z = -1, t = -1;
        for (int i = 0; i < 9; i++) {
            if (b[i] == 0) z = i;
            if (b[i] == tile) t = i;
        }
        int rz = z / 3, cz = z % 3;
        int rt = t / 3, ct = t % 3;
        if (abs(rz - rt) + abs(cz - ct) != 1) {
            printf("   Move %d (tile %d) INVALID! z=%d, t=%d\n", step + 1, tile, z, t);
            path_valid = false;
            break;
        }
        uint8_t prev_d = dist_arr[encode_perm(b)];
        b[z] = (uint8_t)tile;
        b[t] = 0;
        uint8_t next_d = dist_arr[encode_perm(b)];
        if (next_d != prev_d - 1) strictly_decreasing_dist = false;
    }
    uint8_t goal[9] = {1, 2, 3, 4, 5, 6, 7, 8, 0};
    bool reached_goal = (memcmp(b, goal, 9) == 0);
    printf("3. 31-move path simulation: valid_moves=%s, reaches_goal=%s, shortest_at_each_step=%s\n",
           path_valid ? "YES" : "NO", reached_goal ? "YES" : "NO", strictly_decreasing_dist ? "YES" : "NO");

    // 4. Reverse neighbor exploration order: Right, Left, Down, Up (3, 2, 1, 0)
    int order_rldu[4] = {3, 2, 1, 0};
    BfsResult res_rev = run_bfs(order_rldu, true);
    bool rev_counts_same = (memcmp(res_std.counts, res_rev.counts, sizeof(res_std.counts)) == 0);
    printf("4. Reverse order BFS (R, L, D, U): counts_identical=%s, max_q(after_pop)=%u, max_q(before_pop)=%u\n",
           rev_counts_same ? "YES" : "NO", res_rev.max_q_after_pop, res_rev.max_q_before_pop);

    // Let's also check all 24 permutations of direction orders just in case!
    int perms[24][4] = {
        {0,1,2,3},{0,1,3,2},{0,2,1,3},{0,2,3,1},{0,3,1,2},{0,3,2,1},
        {1,0,2,3},{1,0,3,2},{1,2,0,3},{1,2,3,0},{1,3,0,2},{1,3,2,0},
        {2,0,1,3},{2,0,3,1},{2,1,0,3},{2,1,3,0},{2,3,0,1},{2,3,1,0},
        {3,0,1,2},{3,0,2,1},{3,1,0,2},{3,1,2,0},{3,2,0,1},{3,2,1,0}
    };
    const char *dname[4] = {"U","D","L","R"};
    printf("   Checking queue peaks for notable orders:\n");
    for (int i = 0; i < 24; i++) {
        BfsResult r = run_bfs(perms[i], true);
        if (i == 0 || i == 23 || r.max_q_after_pop == 24054 || r.max_q_after_pop == 24048 ||
            r.max_q_before_pop == 24054 || r.max_q_before_pop == 24048) {
            printf("     Order %s%s%s%s: after_pop=%u, before_pop=%u\n",
                   dname[perms[i][0]], dname[perms[i][1]], dname[perms[i][2]], dname[perms[i][3]],
                   r.max_q_after_pop, r.max_q_before_pop);
        }
    }

    // 5. Remove left/right row boundary check
    BfsResult res_nobound = run_bfs(order_udlr, false);
    printf("5. No row-boundary check BFS: total_visited = %d, max_dist = %d\n",
           res_nobound.total_visited, res_nobound.max_dist);
    for (int d = 0; d <= res_nobound.max_dist; d++) {
        if (res_nobound.counts[d] != EXPECTED_COUNTS[d]) {
            printf("   First distance count discrepancy at dist = %d: standard = %d, no_boundary = %d\n",
                   d, EXPECTED_COUNTS[d], res_nobound.counts[d]);
            break;
        }
    }
    printf("   Dist 0..5 counts (no_boundary): %d, %d, %d, %d, %d, %d\n",
           res_nobound.counts[0], res_nobound.counts[1], res_nobound.counts[2],
           res_nobound.counts[3], res_nobound.counts[4], res_nobound.counts[5]);

    return 0;
}
