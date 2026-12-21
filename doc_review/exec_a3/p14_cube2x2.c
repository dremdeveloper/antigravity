#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>

#define NUM_PERM 5040
#define NUM_ORI  729
#define NUM_STATES (NUM_PERM * NUM_ORI) // 3,674,160

// 7 movable corners (0..6) and 1 fixed corner (7 = DBL)
// Coordinates (sx, sy, sz) in {-1, +1}: x: L=-1,R=+1; y: D=-1,U=+1; z: B=-1,F=+1
// 0: UFL (-1, +1, +1)
// 1: UFR (+1, +1, +1)
// 2: UBR (+1, +1, -1)
// 3: UBL (-1, +1, -1)
// 4: DFL (-1, -1, +1)
// 5: DFR (+1, -1, +1)
// 6: DBR (+1, -1, -1)
// 7: DBL (-1, -1, -1) [FIXED]

static const int CORNER_POS[8][3] = {
    {-1, +1, +1}, // 0: UFL
    {+1, +1, +1}, // 1: UFR
    {+1, +1, -1}, // 2: UBR
    {-1, +1, -1}, // 3: UBL
    {-1, -1, +1}, // 4: DFL
    {+1, -1, +1}, // 5: DFR
    {+1, -1, -1}, // 6: DBR
    {-1, -1, -1}  // 7: DBL
};

// Faces: 0=U(+y), 1=D(-y), 2=R(+x), 3=L(-x), 4=F(+z), 5=B(-z)
static const int FACE_NORM[6][3] = {
    { 0, +1,  0}, // U
    { 0, -1,  0}, // D
    {+1,  0,  0}, // R
    {-1,  0,  0}, // L
    { 0,  0, +1}, // F
    { 0,  0, -1}  // B
};

// For each corner c (0..7), corner_faces[c][0..2] gives the 3 face indices in
// clockwise order viewed from outside the corner toward origin, starting with U or D at [0].
static int corner_faces[8][3];

// Sticker index: 24 stickers = corner * 3 + dir (0..2)
// Let's build corner_faces geometrically using 3D cross product!
static void init_geometry(void) {
    for (int c = 0; c < 8; c++) {
        int vx = CORNER_POS[c][0], vy = CORNER_POS[c][1], vz = CORNER_POS[c][2];
        int f0 = (vy > 0) ? 0 : 1; // U or D
        int fx = (vx > 0) ? 2 : 3; // R or L
        int fz = (vz > 0) ? 4 : 5; // F or B

        // Cross product n0 x nx
        int n0x = FACE_NORM[f0][0], n0y = FACE_NORM[f0][1], n0z = FACE_NORM[f0][2];
        int nxx = FACE_NORM[fx][0], nxy = FACE_NORM[fx][1], nxz = FACE_NORM[fx][2];
        int cx = n0y * nxz - n0z * nxy;
        int cy = n0z * nxx - n0x * nxz;
        int cz = n0x * nxy - n0y * nxx;
        int dot = cx * vx + cy * vy + cz * vz;
        // Clockwise when looking from +v toward origin iff (n0 x n1) . v < 0
        corner_faces[c][0] = f0;
        if (dot < 0) {
            corner_faces[c][1] = fx;
            corner_faces[c][2] = fz;
        } else {
            corner_faces[c][1] = fz;
            corner_faces[c][2] = fx;
        }
    }
}

// Build independent 24-sticker permutation for 90-degree clockwise rotations of U, R, F
// sticker_perm[face_idx][s] = new sticker slot where sticker at slot s moves to, OR
// state[new_slot] = old_state[s]? Let's define new_sticker[dst] = old_sticker[src], so src_of[dst].
// Let's use 3D rotation of (pos, normal) by 90 deg CW looking down the face normal!
// Looking down +axis (from +axis toward origin), 90 deg CW rotates vector w by:
// w_new = (n_axis . w) n_axis - (n_axis x w)  [Wait: let's check for U = (0,1,0):
//   w = B = (0,0,-1): n x w = (0,1,0) x (0,0,-1) = (-1,0,0); - (n x w) = (+1,0,0) = R!
//   Yes! B -> R -> F -> L! Let's check F = (0,0,1):
//   w = U = (0,1,0): n x w = (0,0,1) x (0,1,0) = (-1,0,0); - (n x w) = (+1,0,0) = R!
//   Yes! U -> R -> D -> L! Let's check R = (1,0,0):
//   w = U = (0,1,0): n x w = (1,0,0) x (0,1,0) = (0,0,1); - (n x w) = (0,0,-1) = B!
//   Yes! U -> B -> D -> F!]
static void rot90_cw_vec(const int axis[3], const int v[3], int out[3]) {
    int dot = axis[0]*v[0] + axis[1]*v[1] + axis[2]*v[2];
    int cx = axis[1]*v[2] - axis[2]*v[1];
    int cy = axis[2]*v[0] - axis[0]*v[2];
    int cz = axis[0]*v[1] - axis[1]*v[0];
    out[0] = dot * axis[0] - cx;
    out[1] = dot * axis[1] - cy;
    out[2] = dot * axis[2] - cz;
}

static int find_sticker_slot(const int pos[3], const int norm[3]) {
    for (int c = 0; c < 8; c++) {
        if (CORNER_POS[c][0] == pos[0] && CORNER_POS[c][1] == pos[1] && CORNER_POS[c][2] == pos[2]) {
            for (int k = 0; k < 3; k++) {
                int f = corner_faces[c][k];
                if (FACE_NORM[f][0] == norm[0] && FACE_NORM[f][1] == norm[1] && FACE_NORM[f][2] == norm[2]) {
                    return c * 3 + k;
                }
            }
        }
    }
    fprintf(stderr, "Sticker slot not found!\n");
    exit(1);
}

// Moves: 0:U, 1:U', 2:U2, 3:R, 4:R', 5:R2, 6:F, 7:F', 8:F2
// sticker_src[m][dst]: after move m, sticker at slot dst comes from slot sticker_src[m][dst]
static int sticker_src[9][24];

static void compose_sticker_perm(const int a[24], const int b[24], int out[24]) {
    // apply a first, then b: new2[dst] = new1[b[dst]] = old[a[b[dst]]]
    for (int i = 0; i < 24; i++) out[i] = a[b[i]];
}

static void init_sticker_model(void) {
    const int move_faces[3] = {0, 2, 4}; // U, R, F
    for (int m = 0; m < 3; m++) {
        int f = move_faces[m];
        const int *axis = FACE_NORM[f];
        int cw[24];
        for (int c = 0; c < 8; c++) {
            int dot = CORNER_POS[c][0]*axis[0] + CORNER_POS[c][1]*axis[1] + CORNER_POS[c][2]*axis[2];
            for (int k = 0; k < 3; k++) {
                int s = c * 3 + k;
                if (dot > 0) { // on the rotated layer!
                    int npos[3], nnorm[3];
                    rot90_cw_vec(axis, CORNER_POS[c], npos);
                    rot90_cw_vec(axis, FACE_NORM[corner_faces[c][k]], nnorm);
                    int dst = find_sticker_slot(npos, nnorm);
                    cw[dst] = s;
                } else {
                    cw[s] = s;
                }
            }
        }
        int half[24], ccw[24];
        compose_sticker_perm(cw, cw, half);
        compose_sticker_perm(half, cw, ccw);
        memcpy(sticker_src[m * 3 + 0], cw, sizeof(cw));
        memcpy(sticker_src[m * 3 + 1], ccw, sizeof(ccw));
        memcpy(sticker_src[m * 3 + 2], half, sizeof(half));
    }
}

// Extract (perm[7], ori[7]) from a 24-sticker array where solved sticker value at slot s is s (0..23)
static void stickers_to_corner_state(const uint8_t st[24], uint8_t perm[7], uint8_t ori[7]) {
    // Check fixed corner 7 (DBL)
    if (st[21] != 21 || st[22] != 22 || st[23] != 23) {
        fprintf(stderr, "Fixed corner DBL moved!\n");
        exit(1);
    }
    for (int pos = 0; pos < 7; pos++) {
        // Which sticker at slot pos*3+k is a U/D reference sticker (i.e. sticker_id % 3 == 0)?
        int found_k = -1;
        int piece = -1;
        for (int k = 0; k < 3; k++) {
            uint8_t sid = st[pos * 3 + k];
            if (sid % 3 == 0) {
                found_k = k;
                piece = sid / 3;
                break;
            }
        }
        if (found_k == -1) {
            fprintf(stderr, "Invalid sticker state at corner %d\n", pos);
            exit(1);
        }
        perm[pos] = (uint8_t)piece;
        ori[pos] = (uint8_t)found_k;
    }
}

static void corner_state_to_stickers(const uint8_t perm[7], const uint8_t ori[7], uint8_t st[24]) {
    for (int pos = 0; pos < 7; pos++) {
        int piece = perm[pos];
        int o = ori[pos];
        // The U/D sticker of `piece` (piece*3 + 0) sits at slot pos*3 + o.
        // Because parity of 3D rigid rotation preserves clockwise order of the 3 stickers on a corner:
        for (int j = 0; j < 3; j++) {
            st[pos * 3 + ((o + j) % 3)] = (uint8_t)(piece * 3 + j);
        }
    }
    st[21] = 21; st[22] = 22; st[23] = 23;
}

// Algebraic Corner Position + Orientation Model (independent explicit tables!)
// 0:UFL, 1:UFR, 2:UBR, 3:UBL, 4:DFL, 5:DFR, 6:DBR
// U CW: UBL(3) -> UBR(2) -> UFR(1) -> UFL(0) -> UBL(3), twists: 0, 0, 0, 0
// R CW: UFR(1) -> UBR(2) -> DBR(6) -> DFR(5) -> UFR(1)
//   Let's verify R CW twists algebraically:
//   At UFR(1), stickers CW are [U, R, F]. Moving to UBR(2) [U, B, R]:
//   U sticker goes to B! At UBR(2), B is index 1 -> twist +1!
//   At UBR(2) [U, B, R] -> DBR(6) [D, R, B]: U goes to D? No, R CW sends B -> D! And U -> B!
//   Wait: at DBR(6), stickers CW: v=(+1,-1,-1), f0=D(0,-1,0), fx=R(+1,0,0):
//   D x R = (0,-1,0) x (1,0,0) = (0,0,1), dot (+1,-1,-1) = -1 < 0 => [D, R, B]!
//   So at DBR(6), B is index 2! Since U sticker at UBR(index 0) moves to B(index 2), twist is +2!
//   Thus R CW twists for pieces landing at (2, 6, 5, 1) are (+1, +2, +1, +2)!
// F CW: UFL(0) -> UFR(1) -> DFR(5) -> DFL(4) -> UFL(0)
//   At UFL(0) [U, F, L] -> UFR(1) [U, R, F]: U goes to R (index 1 at UFR) -> twist +1!
//   Thus F CW twists for pieces landing at (1, 5, 4, 0) are (+1, +2, +1, +2)!

typedef struct {
    uint8_t src_pos[7];   // piece at dst `i` came from `src_pos[i]`
    uint8_t twist_add[7]; // added to orientation of piece landing at `i` (mod 3)
} CornerMove;

static CornerMove alg_moves[9];

static CornerMove compose_corner_move(CornerMove a, CornerMove b) {
    CornerMove c;
    for (int i = 0; i < 7; i++) {
        int mid = b.src_pos[i];
        c.src_pos[i] = a.src_pos[mid];
        c.twist_add[i] = (uint8_t)((a.twist_add[mid] + b.twist_add[i]) % 3);
    }
    return c;
}

static void init_algebraic_model(void) {
    // U CW: 3 -> 2 -> 1 -> 0 -> 3
    CornerMove u_cw = {{0, 1, 2, 3, 4, 5, 6}, {0, 0, 0, 0, 0, 0, 0}};
    u_cw.src_pos[2] = 3; u_cw.src_pos[1] = 2; u_cw.src_pos[0] = 1; u_cw.src_pos[3] = 0;

    // R CW: 1 -> 2 -> 6 -> 5 -> 1
    CornerMove r_cw = {{0, 1, 2, 3, 4, 5, 6}, {0, 0, 0, 0, 0, 0, 0}};
    r_cw.src_pos[2] = 1; r_cw.twist_add[2] = 1;
    r_cw.src_pos[6] = 2; r_cw.twist_add[6] = 2;
    r_cw.src_pos[5] = 6; r_cw.twist_add[5] = 1;
    r_cw.src_pos[1] = 5; r_cw.twist_add[1] = 2;

    // F CW: 0 -> 1 -> 5 -> 4 -> 0
    CornerMove f_cw = {{0, 1, 2, 3, 4, 5, 6}, {0, 0, 0, 0, 0, 0, 0}};
    f_cw.src_pos[1] = 0; f_cw.twist_add[1] = 1;
    f_cw.src_pos[5] = 1; f_cw.twist_add[5] = 2;
    f_cw.src_pos[4] = 5; f_cw.twist_add[4] = 1;
    f_cw.src_pos[0] = 4; f_cw.twist_add[0] = 2;

    CornerMove bases[3] = {u_cw, r_cw, f_cw};
    for (int m = 0; m < 3; m++) {
        CornerMove cw = bases[m];
        CornerMove half = compose_corner_move(cw, cw);
        CornerMove ccw = compose_corner_move(half, cw);
        alg_moves[m * 3 + 0] = cw;
        alg_moves[m * 3 + 1] = ccw;
        alg_moves[m * 3 + 2] = half;
    }
}

static const int FACT7[7] = {1, 1, 2, 6, 24, 120, 720};

static uint16_t encode_perm7(const uint8_t p[7]) {
    uint16_t code = 0;
    for (int i = 0; i < 7; i++) {
        int s = 0;
        for (int j = i + 1; j < 7; j++) if (p[j] < p[i]) s++;
        code = (uint16_t)(code + s * FACT7[6 - i]);
    }
    return code;
}

static void decode_perm7(uint16_t code, uint8_t p[7]) {
    uint8_t avail[7] = {0, 1, 2, 3, 4, 5, 6};
    int rem = 7;
    for (int i = 0; i < 7; i++) {
        int f = FACT7[6 - i];
        int idx = code / f;
        code = (uint16_t)(code % f);
        p[i] = avail[idx];
        for (int j = idx; j < rem - 1; j++) avail[j] = avail[j + 1];
        rem--;
    }
}

static uint16_t encode_ori7(const uint8_t o[7]) {
    uint16_t code = 0;
    for (int i = 0; i < 6; i++) code = (uint16_t)(code * 3 + o[i]);
    return code;
}

static void decode_ori7(uint16_t code, uint8_t o[7]) {
    int sum = 0;
    for (int i = 5; i >= 0; i--) {
        o[i] = (uint8_t)(code % 3);
        sum += o[i];
        code /= 3;
    }
    o[6] = (uint8_t)((3 - (sum % 3)) % 3);
}

static uint32_t encode_state(const uint8_t p[7], const uint8_t o[7]) {
    return (uint32_t)encode_perm7(p) * NUM_ORI + encode_ori7(o);
}

static void decode_state(uint32_t id, uint8_t p[7], uint8_t o[7]) {
    decode_perm7((uint16_t)(id / NUM_ORI), p);
    decode_ori7((uint16_t)(id % NUM_ORI), o);
}

// Transition tables for fast BFS (excluded from 4MB distance limit per spec)
static uint16_t perm_trans[NUM_PERM][9];
static uint16_t ori_trans[NUM_ORI][9];

static void build_trans_tables(const CornerMove moves[9]) {
    for (uint16_t pid = 0; pid < NUM_PERM; pid++) {
        uint8_t p[7], np[7];
        decode_perm7(pid, p);
        for (int m = 0; m < 9; m++) {
            for (int i = 0; i < 7; i++) np[i] = p[moves[m].src_pos[i]];
            perm_trans[pid][m] = encode_perm7(np);
        }
    }
    for (uint16_t oid = 0; oid < NUM_ORI; oid++) {
        uint8_t o[7], no[7];
        decode_ori7(oid, o);
        for (int m = 0; m < 9; m++) {
            for (int i = 0; i < 7; i++) {
                no[i] = (uint8_t)((o[moves[m].src_pos[i]] + moves[m].twist_add[i]) % 3);
            }
            ori_trans[oid][m] = encode_ori7(no);
        }
    }
}

static inline uint32_t next_state(uint32_t s, int m) {
    uint16_t pid = (uint16_t)(s / NUM_ORI);
    uint16_t oid = (uint16_t)(s % NUM_ORI);
    return (uint32_t)perm_trans[pid][m] * NUM_ORI + ori_trans[oid][m];
}

// Distance array <= 4,000,000 bytes!
static uint8_t dist_cube[NUM_STATES];
// Queue array (excluded from 4MB limit per spec, size logged separately)
static uint32_t queue_cube[NUM_STATES];

typedef struct {
    int total_visited;
    int max_dist;
    uint32_t max_q_after_pop;
    uint32_t max_q_before_pop;
    int counts[20];
} CubeBfsRes;

static CubeBfsRes run_cube_bfs(bool htm) {
    CubeBfsRes res;
    memset(&res, 0, sizeof(res));
    memset(dist_cube, 255, sizeof(dist_cube));

    // Moves for HTM: all 9 (0..8). Moves for QTM: 6 quarter turns (0,1, 3,4, 6,7)
    const int htm_moves[9] = {0, 1, 2, 3, 4, 5, 6, 7, 8};
    const int qtm_moves[6] = {0, 1, 3, 4, 6, 7};
    const int *mv = htm ? htm_moves : qtm_moves;
    int nmv = htm ? 9 : 6;

    dist_cube[0] = 0; // state 0 is identity perm (0..6) and ori (0..0)
    uint32_t head = 0, tail = 0;
    queue_cube[tail++] = 0;
    res.max_q_after_pop = 1;
    res.max_q_before_pop = 1;

    while (head < tail) {
        uint32_t cur = queue_cube[head];
        uint32_t head_popped = head + 1;
        uint8_t d = dist_cube[cur];
        res.total_visited++;
        if (d < 20) res.counts[d]++;
        if (d > res.max_dist) res.max_dist = d;

        for (int k = 0; k < nmv; k++) {
            uint32_t nxt = next_state(cur, mv[k]);
            if (dist_cube[nxt] == 255) {
                dist_cube[nxt] = (uint8_t)(d + 1);
                queue_cube[tail++] = nxt;
            }
        }
        uint32_t qa = tail - head_popped;
        uint32_t qb = tail - head;
        if (qa > res.max_q_after_pop) res.max_q_after_pop = qa;
        if (qb > res.max_q_before_pop) res.max_q_before_pop = qb;
        head = head_popped;
    }
    return res;
}

static const int EXP_HTM[12] = {
    1, 9, 54, 321, 1847, 9992, 50136, 227536, 870072, 1887748, 623800, 2644
};
static const int EXP_QTM[15] = {
    1, 6, 27, 120, 534, 2256, 8969, 33058, 114149, 360508, 930588, 1350852, 782536, 90280, 276
};

int main(void) {
    printf("=== Project 14: 2x2 Cube Verification ===\n");
    printf("Memory sizes:\n");
    printf("  dist_cube   = %zu bytes (limit: 4,000,000 bytes)\n", sizeof(dist_cube));
    printf("  queue_cube  = %zu bytes (excluded from 4MB limit)\n", sizeof(queue_cube));
    printf("  trans_table = %zu bytes (perm_trans=%zu + ori_trans=%zu)\n",
           sizeof(perm_trans) + sizeof(ori_trans), sizeof(perm_trans), sizeof(ori_trans));

    init_geometry();
    init_sticker_model();
    init_algebraic_model();
    build_trans_tables(alg_moves);

    // 1. Check bijection over all 3,674,160 states
    bool bij_ok = true;
    for (uint32_t s = 0; s < NUM_STATES; s++) {
        uint8_t p[7], o[7];
        decode_state(s, p, o);
        int sum_o = 0;
        for (int i = 0; i < 7; i++) sum_o += o[i];
        if ((sum_o % 3) != 0 || encode_state(p, o) != s) {
            bij_ok = false;
            break;
        }
    }
    printf("1. Bijection & orientation mod-3 invariant over all %d states: %s\n",
           NUM_STATES, bij_ok ? "PASS" : "FAIL");

    // 2. Check 4x 90deg = identity and 90deg + (-90deg) = identity on ALL 3,674,160 states
    bool order4_ok = true, inv_ok = true;
    for (uint32_t s = 0; s < NUM_STATES; s++) {
        for (int f = 0; f < 3; f++) {
            int cw = f * 3 + 0, ccw = f * 3 + 1;
            uint32_t s4 = next_state(next_state(next_state(next_state(s, cw), cw), cw), cw);
            if (s4 != s) { order4_ok = false; break; }
            if (next_state(next_state(s, cw), ccw) != s) { inv_ok = false; break; }
        }
        if (!order4_ok || !inv_ok) break;
    }
    printf("2. 4x90deg=id (%s) and CW*CCW=id (%s) across all 3,674,160 states\n",
           order4_ok ? "PASS" : "FAIL", inv_ok ? "PASS" : "FAIL");

    // 3. Cross-validate Algebraic Corner Model vs Independent 24-Sticker Geometric Model
    // Test across ALL 3,674,160 states x all 9 moves = 33,067,440 transitions!
    bool sticker_match = true;
    for (uint32_t s = 0; s < NUM_STATES; s++) {
        uint8_t p[7], o[7], st[24], nst[24], np[7], no[7];
        decode_state(s, p, o);
        corner_state_to_stickers(p, o, st);
        for (int m = 0; m < 9; m++) {
            for (int i = 0; i < 24; i++) nst[i] = st[sticker_src[m][i]];
            stickers_to_corner_state(nst, np, no);
            uint32_t st_next = encode_state(np, no);
            uint32_t alg_next = next_state(s, m);
            if (st_next != alg_next) {
                printf("   MISMATCH at state %u move %d: sticker=%u vs alg=%u\n", s, m, st_next, alg_next);
                sticker_match = false;
                break;
            }
        }
        if (!sticker_match) break;
    }
    printf("3. Full 24-Sticker vs Corner-Orientation cross-check (all 3,674,160 states x 9 moves = 33,067,440 transitions): %s\n",
           sticker_match ? "100% EXACT MATCH" : "FAIL");

    // 4. HTM BFS
    CubeBfsRes htm_res = run_cube_bfs(true);
    uint32_t u2_state = next_state(next_state(0, 0), 0); // U CW twice
    uint8_t u2_htm_dist = dist_cube[u2_state];
    bool htm_match = (htm_res.total_visited == NUM_STATES && htm_res.max_dist == 11);
    for (int d = 0; d <= 11; d++) {
        if (htm_res.counts[d] != EXP_HTM[d]) {
            printf("   HTM MISMATCH at d=%d: got %d, expected %d\n", d, htm_res.counts[d], EXP_HTM[d]);
            htm_match = false;
        }
    }
    printf("4. HTM BFS: total=%d, max_dist=%d, table_match=%s, dist(U^2)=%u, peak_q(after_pop)=%u (%.2f MB), peak_q(before_pop)=%u\n",
           htm_res.total_visited, htm_res.max_dist, htm_match ? "100% MATCH" : "FAIL",
           u2_htm_dist, htm_res.max_q_after_pop, (htm_res.max_q_after_pop * 4.0) / 1e6, htm_res.max_q_before_pop);

    // 5. QTM BFS (reusing same dist_cube array!)
    CubeBfsRes qtm_res = run_cube_bfs(false);
    uint8_t u2_qtm_dist = dist_cube[u2_state];
    bool qtm_match = (qtm_res.total_visited == NUM_STATES && qtm_res.max_dist == 14);
    for (int d = 0; d <= 14; d++) {
        if (qtm_res.counts[d] != EXP_QTM[d]) {
            printf("   QTM MISMATCH at d=%d: got %d, expected %d\n", d, qtm_res.counts[d], EXP_QTM[d]);
            qtm_match = false;
        }
    }
    printf("5. QTM BFS: total=%d, max_dist=%d, table_match=%s, dist(U^2)=%u, peak_q(after_pop)=%u (%.2f MB), peak_q(before_pop)=%u\n",
           qtm_res.total_visited, qtm_res.max_dist, qtm_match ? "100% MATCH" : "FAIL",
           u2_qtm_dist, qtm_res.max_q_after_pop, (qtm_res.max_q_after_pop * 4.0) / 1e6, qtm_res.max_q_before_pop);

    // 6. Mutation test example: swap U_CW and U_CCW names
    CornerMove mut_moves[9];
    memcpy(mut_moves, alg_moves, sizeof(alg_moves));
    mut_moves[0] = alg_moves[1];
    mut_moves[1] = alg_moves[0];
    build_trans_tables(mut_moves);
    CubeBfsRes mut1_res = run_cube_bfs(true);
    bool mut1_dist_same = (memcmp(mut1_res.counts, htm_res.counts, sizeof(htm_res.counts)) == 0);
    bool mut1_caught_by_sticker = (next_state(0, 0) != u2_state); // check move 0 against sticker move 0
    {
        uint8_t st[24], nst[24], np[7], no[7], p0[7]={0,1,2,3,4,5,6}, o0[7]={0};
        corner_state_to_stickers(p0, o0, st);
        for (int i = 0; i < 24; i++) nst[i] = st[sticker_src[0][i]];
        stickers_to_corner_state(nst, np, no);
        mut1_caught_by_sticker = (encode_state(np, no) != next_state(0, 0));
    }
    printf("6. Mutation test (swapping U CW/CCW): HTM dist distribution identical=%s, caught by 24-sticker check=%s\n",
           mut1_dist_same ? "YES" : "NO", mut1_caught_by_sticker ? "YES" : "NO");

    return 0;
}
