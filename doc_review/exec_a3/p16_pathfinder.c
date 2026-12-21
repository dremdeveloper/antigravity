#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <time.h>

static double now_sec(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec * 1e-9;
}

// Exact PRNG from clean_document.md lines 930-938
static uint64_t state = 99;
int road_time(int low) {
    state ^= state << 13;
    state ^= state >> 7;
    state ^= state << 17;
    uint32_t x = (uint32_t)(state >> 16);
    return low + (int)(x % (101 - low));
}

typedef struct {
    int to;
    int w;
    int next;
} Edge;

typedef struct {
    int S;
    int V;
    int E;
    int *head;
    Edge *edges;
} Graph;

// prepend=true: standard C linked-list head insertion
// prepend=false: append in exact creation order
static Graph build_city(int S, int low, bool prepend) {
    Graph g;
    g.S = S;
    g.V = S * S;
    int max_edges = 4 * S * (S - 1);
    g.E = 0;
    g.head = (int *)malloc((size_t)g.V * sizeof(int));
    g.edges = (Edge *)malloc((size_t)(max_edges > 0 ? max_edges : 1) * sizeof(Edge));
    for (int i = 0; i < g.V; i++) g.head[i] = -1;

    int *tail = NULL;
    if (!prepend) {
        tail = (int *)malloc((size_t)g.V * sizeof(int));
        for (int i = 0; i < g.V; i++) tail[i] = -1;
    }

    state = 99; // Reset before creating every city!
    for (int r = 0; r < S; r++) {
        for (int c = 0; c < S; c++) {
            int u = r * S + c;
            if (c + 1 < S) {
                int v = u + 1;
                int w = road_time(low);
                if (prepend) {
                    g.edges[g.E] = (Edge){v, w, g.head[u]}; g.head[u] = g.E++;
                    g.edges[g.E] = (Edge){u, w, g.head[v]}; g.head[v] = g.E++;
                } else {
                    int e1 = g.E++; g.edges[e1] = (Edge){v, w, -1};
                    if (tail[u] == -1) g.head[u] = e1; else g.edges[tail[u]].next = e1;
                    tail[u] = e1;
                    int e2 = g.E++; g.edges[e2] = (Edge){u, w, -1};
                    if (tail[v] == -1) g.head[v] = e2; else g.edges[tail[v]].next = e2;
                    tail[v] = e2;
                }
            }
            if (r + 1 < S) {
                int v = u + S;
                int w = road_time(low);
                if (prepend) {
                    g.edges[g.E] = (Edge){v, w, g.head[u]}; g.head[u] = g.E++;
                    g.edges[g.E] = (Edge){u, w, g.head[v]}; g.head[v] = g.E++;
                } else {
                    int e1 = g.E++; g.edges[e1] = (Edge){v, w, -1};
                    if (tail[u] == -1) g.head[u] = e1; else g.edges[tail[u]].next = e1;
                    tail[u] = e1;
                    int e2 = g.E++; g.edges[e2] = (Edge){u, w, -1};
                    if (tail[v] == -1) g.head[v] = e2; else g.edges[tail[v]].next = e2;
                    tail[v] = e2;
                }
            }
        }
    }
    if (tail) free(tail);
    return g;
}

static void free_city(Graph *g) {
    free(g->head);
    free(g->edges);
}

#define INF 1000000000

// Array-scan Dijkstra (with optional timeout)
static bool dijkstra_array(const Graph *g, int src, int *dist, double timeout_sec, double *elapsed_out) {
    int V = g->V;
    uint8_t *done = (uint8_t *)calloc((size_t)V, 1);
    for (int i = 0; i < V; i++) dist[i] = INF;
    dist[src] = 0;

    double t0 = now_sec();
    for (int step = 0; step < V; step++) {
        if ((step & 255) == 0 && timeout_sec > 0.0) {
            double dt = now_sec() - t0;
            if (dt > timeout_sec) {
                *elapsed_out = dt;
                free(done);
                return false; // timed out
            }
        }
        int best_u = -1;
        int best_d = INF;
        for (int i = 0; i < V; i++) {
            if (!done[i] && dist[i] < best_d) {
                best_d = dist[i];
                best_u = i;
            }
        }
        if (best_u == -1) break;
        done[best_u] = 1;
        for (int e = g->head[best_u]; e != -1; e = g->edges[e].next) {
            int v = g->edges[e].to;
            int nd = best_d + g->edges[e].w;
            if (!done[v] && nd < dist[v]) {
                dist[v] = nd;
            }
        }
    }
    *elapsed_out = now_sec() - t0;
    free(done);
    return true;
}

// Binary Min-Heap for Dijkstra / A* (using double priority or int64 priority)
// Notice for weight 1.0, 1.5, 2.0: 2*f = 2*g + (2*weight)*h is an EXACT integer,
// AND double has 53-bit significand so g + 1.5*h (around 100,000.5) is 100% exact in double!
typedef struct {
    double f;
    int g_dist;
    int u;
} HeapNode;

typedef struct {
    HeapNode *data;
    int size;
    int cap;
    int tie_mode; // 0: strict f1 < f2 only; 1: (f, u); 2: (f, -g)
} MinHeap;

static inline bool heap_less(HeapNode a, HeapNode b, int tie_mode) {
    if (a.f != b.f) return a.f < b.f;
    if (tie_mode == 1) return a.u < b.u;
    if (tie_mode == 2) return a.g_dist > b.g_dist;
    return false;
}

static void heap_init(MinHeap *h, int cap, int tie_mode) {
    h->data = (HeapNode *)malloc((size_t)cap * sizeof(HeapNode));
    h->size = 0;
    h->cap = cap;
    h->tie_mode = tie_mode;
}

static void heap_free(MinHeap *h) {
    free(h->data);
}

static void heap_push(MinHeap *h, HeapNode val) {
    if (h->size == h->cap) {
        h->cap *= 2;
        h->data = (HeapNode *)realloc(h->data, (size_t)h->cap * sizeof(HeapNode));
    }
    int i = h->size++;
    while (i > 0) {
        int p = (i - 1) >> 1;
        if (heap_less(val, h->data[p], h->tie_mode)) {
            h->data[i] = h->data[p];
            i = p;
        } else {
            break;
        }
    }
    h->data[i] = val;
}

static HeapNode heap_pop(MinHeap *h) {
    HeapNode ret = h->data[0];
    HeapNode last = h->data[--h->size];
    int i = 0;
    while (1) {
        int l = (i << 1) + 1;
        if (l >= h->size) break;
        int r = l + 1;
        int best = l;
        if (r < h->size && heap_less(h->data[r], h->data[l], h->tie_mode)) best = r;
        if (heap_less(h->data[best], last, h->tie_mode)) {
            h->data[i] = h->data[best];
            i = best;
        } else {
            break;
        }
    }
    if (h->size > 0) h->data[i] = last;
    return ret;
}

typedef struct {
    int target_dist;
    int settled_count;
    uint64_t total_pops;
    uint64_t stale_pops;
    uint64_t neighbor_checks;
    double elapsed;
} SearchStats;

static SearchStats run_search(const Graph *g, int src, int target,
                              bool use_astar, int low, double h_weight,
                              bool skip_stale, bool stop_at_target,
                              int tie_mode, int *dist_out, int *parent_out, uint8_t *closed_out) {
    int V = g->V;
    int S = g->S;
    int tr = (target >= 0) ? (target / S) : 0;
    int tc = (target >= 0) ? (target % S) : 0;

    int *dist = dist_out ? dist_out : (int *)malloc((size_t)V * sizeof(int));
    uint8_t *closed = closed_out ? closed_out : (uint8_t *)malloc((size_t)V);
    for (int i = 0; i < V; i++) {
        dist[i] = INF;
        closed[i] = 0;
        if (parent_out) parent_out[i] = -1;
    }

    MinHeap heap;
    heap_init(&heap, V * 2, tie_mode);

    SearchStats st;
    memset(&st, 0, sizeof(st));

    double t0 = now_sec();
    dist[src] = 0;
    double h0 = 0.0;
    if (use_astar && target >= 0) {
        int sr = src / S, sc = src % S;
        int manh = abs(sr - tr) + abs(sc - tc);
        h0 = h_weight * (double)(manh * low);
    }
    heap_push(&heap, (HeapNode){h0, 0, src});

    while (heap.size > 0) {
        HeapNode cur = heap_pop(&heap);
        st.total_pops++;
        int u = cur.u;

        bool is_stale = (cur.g_dist > dist[u]) || closed[u];
        if (cur.g_dist > dist[u]) {
            st.stale_pops++;
        }
        if (skip_stale) {
            if (is_stale) continue;
        }
        if (!closed[u]) {
            closed[u] = 1;
            st.settled_count++;
        }
        if (stop_at_target && u == target) {
            break;
        }

        int base_d = skip_stale ? dist[u] : cur.g_dist;
        for (int e = g->head[u]; e != -1; e = g->edges[e].next) {
            st.neighbor_checks++;
            int v = g->edges[e].to;
            if (skip_stale && closed[v]) continue; // Note: Wait! Does neighbor_checks count closed[v] check? We incremented BEFORE continue!
            int nd = base_d + g->edges[e].w;
            if (!closed[v] && nd < dist[v]) {
                dist[v] = nd;
                if (parent_out) parent_out[v] = u;
                double hv = 0.0;
                if (use_astar && target >= 0) {
                    int vr = v / S, vc = v % S;
                    int manh = abs(vr - tr) + abs(vc - tc);
                    hv = h_weight * (double)(manh * low);
                }
                heap_push(&heap, (HeapNode){(double)nd + hv, nd, v});
            }
        }
    }
    st.elapsed = now_sec() - t0;
    if (target >= 0) st.target_dist = dist[target];

    heap_free(&heap);
    if (!dist_out) free(dist);
    if (!closed_out) free(closed);
    return st;
}

static bool verify_triangle_ineq(const Graph *g, const int *dist, const uint8_t *closed, int target_d, bool clamp_unsettled) {
    for (int u = 0; u < g->V; u++) {
        int du = (!clamp_unsettled || closed[u]) ? dist[u] : target_d;
        for (int e = g->head[u]; e != -1; e = g->edges[e].next) {
            int v = g->edges[e].to;
            int dv = (!clamp_unsettled || closed[v]) ? dist[v] : target_d;
            if (dv > du + g->edges[e].w) {
                return false;
            }
        }
    }
    return true;
}

int main(void) {
    printf("=== Project 16: 1,000,000-Intersection Pathfinding Engine Verification ===\n");
    printf("Theoretical adjacency matrix memory: 1,000,000 * 1,000,000 * 4 = %llu bytes\n",
           1000000ULL * 1000000ULL * 4ULL);

    // 1. Compare Array-scan vs Min-Heap on S = 100, 316, 1000
    printf("\n1. Array-scan vs Min-Heap Comparison:\n");
    int sizes[3] = {100, 316, 1000};
    for (int k = 0; k < 3; k++) {
        int S = sizes[k];
        Graph g = build_city(S, 1, false);
        int *d_arr = (int *)malloc((size_t)g.V * sizeof(int));
        int *d_heap = (int *)malloc((size_t)g.V * sizeof(int));
        double t_arr = 0.0;
        double timeout = (S == 1000) ? 2.0 : 0.0; // 2s timeout on S=1000 per line 924
        bool finished = dijkstra_array(&g, 0, d_arr, timeout, &t_arr);
        SearchStats st_h = run_search(&g, 0, -1, false, 1, 0.0, true, false, 0, d_heap, NULL, NULL);

        bool match = true;
        if (finished) {
            for (int i = 0; i < g.V; i++) {
                if (d_arr[i] != d_heap[i]) { match = false; break; }
            }
        }
        if (finished) {
            printf("   S = %4d (V = %7d): Array = %.4fs, Heap = %.4fs, All distances match = %s\n",
                   S, g.V, t_arr, st_h.elapsed, match ? "YES" : "NO");
        } else {
            printf("   S = %4d (V = %7d): Array = TIMEOUT (> %.2fs), Heap = %.4fs\n",
                   S, g.V, t_arr, st_h.elapsed);
        }
        free(d_arr);
        free(d_heap);
        free_city(&g);
    }

    // 2. Standard City (S = 1000, low = 1): Path restoration, verification inequality, stale entries
    printf("\n2. Standard City (1000 x 1000, low = 1):\n");
    for (int prep = 0; prep <= 1; prep++) {
        Graph g1 = build_city(1000, 1, prep == 1);
        size_t adj_bytes = (size_t)g1.V * sizeof(int) + (size_t)g1.E * sizeof(Edge);
        printf("   [AdjList mode: %s | Memory: %zu bytes (%.2f MB) | Directed edges: %d]\n",
               prep ? "prepend" : "append", adj_bytes, adj_bytes / 1e6, g1.E);

        int *dist = (int *)malloc((size_t)g1.V * sizeof(int));
        int *parent = (int *)malloc((size_t)g1.V * sizeof(int));
        uint8_t *closed = (uint8_t *)malloc((size_t)g1.V);

        // Early stop at target (999, 999)
        SearchStats st_early = run_search(&g1, 0, 999999, false, 1, 0.0, true, true, 0, dist, parent, closed);
        bool tri_early = verify_triangle_ineq(&g1, dist, closed, st_early.target_dist, true);

        // Reconstruct path
        int path_nodes = 0;
        int sum_w = 0;
        bool step_ok = true;
        int cur = 999999;
        while (cur != -1) {
            path_nodes++;
            int p = parent[cur];
            if (p != -1) {
                int r1 = cur / 1000, c1 = cur % 1000;
                int r2 = p / 1000, c2 = p % 1000;
                if (abs(r1 - r2) + abs(c1 - c2) != 1) step_ok = false;
                int w_edge = -1;
                for (int e = g1.head[p]; e != -1; e = g1.edges[e].next) {
                    if (g1.edges[e].to == cur) { w_edge = g1.edges[e].w; break; }
                }
                sum_w += w_edge;
            } else {
                if (cur != 0) step_ok = false;
            }
            cur = p;
        }
        printf("     (0,0)->(999,999): dist = %d, path_intersections = %d, sum_road_times = %d, valid_steps = %s, d(0)==0: %s, tri_ineq(early_clamped) = %s\n",
               st_early.target_dist, path_nodes, sum_w, step_ok ? "YES" : "NO",
               (dist[0] == 0) ? "YES" : "NO", tri_early ? "PASS" : "FAIL");

        // Full exhaustion (skip_stale = true vs false)
        SearchStats st_skip = run_search(&g1, 0, -1, false, 1, 0.0, true, false, 0, dist, NULL, closed);
        bool tri_full = verify_triangle_ineq(&g1, dist, closed, 0, false);
        SearchStats st_noskip = run_search(&g1, 0, -1, false, 1, 0.0, false, false, 0, NULL, NULL, NULL);
        double stale_pct = 100.0 * (double)st_skip.stale_pops / (double)st_skip.total_pops;
        printf("     Full heap exhaustion: total_pops = %llu, stale_pops = %llu (%.2f%%), tri_ineq(full) = %s\n",
               (unsigned long long)st_skip.total_pops, (unsigned long long)st_skip.stale_pops, stale_pct,
               tri_full ? "PASS" : "FAIL");
        printf("     Neighbor checks: skip_stale = %llu (%.4fs) vs no_skip = %llu (%.4fs)\n",
               (unsigned long long)st_skip.neighbor_checks, st_skip.elapsed,
               (unsigned long long)st_noskip.neighbor_checks, st_noskip.elapsed);

        free(dist);
        free(parent);
        free(closed);
        free_city(&g1);
    }

    // 3. A* vs Dijkstra on City 1 (low = 1) and City 2 (low = 50)
    printf("\n3. Dijkstra vs A* Comparison (low = 1 and low = 50):\n");
    int lows[2] = {1, 50};
    int starts[2] = {0, 250 * 1000 + 250};
    int targets[2] = {999 * 1000 + 999, 750 * 1000 + 750};
    const char *rnames[2] = {"Full (0,0)->(999,999)", "Center (250,250)->(750,750)"};

    for (int li = 0; li < 2; li++) {
        int low = lows[li];
        Graph g = build_city(1000, low, false);
        for (int ri = 0; ri < 2; ri++) {
            SearchStats d_st = run_search(&g, starts[ri], targets[ri], false, low, 0.0, true, true, 0, NULL, NULL, NULL);
            SearchStats a_st = run_search(&g, starts[ri], targets[ri], true, low, 1.0, true, true, 0, NULL, NULL, NULL);
            double pct = 100.0 * (double)a_st.settled_count / (double)d_st.settled_count;
            printf("   low=%2d | %-27s | Dijk: dist=%6d, settled=%7d | A*: dist=%6d, settled=%7d (%.2f%%)\n",
                   low, rnames[ri], d_st.target_dist, d_st.settled_count,
                   a_st.target_dist, a_st.settled_count, pct);
        }
        free_city(&g);
    }

    // 4. Weighted A* (1.5x and 2.0x) on City 2 (low = 50), Center (250,250)->(750,750)
    printf("\n4. Weighted A* on City 2 (low = 50), Center (250,250)->(750,750):\n");
    for (int prep = 0; prep <= 1; prep++) {
        Graph g50 = build_city(1000, 50, prep == 1);
        SearchStats d_base = run_search(&g50, 250250, 750750, false, 50, 0.0, true, true, 0, NULL, NULL, NULL);
        double weights[2] = {1.5, 2.0};
        for (int wi = 0; wi < 2; wi++) {
            for (int tm = 0; tm <= 2; tm++) {
                SearchStats w_st = run_search(&g50, 250250, 750750, true, 50, weights[wi], true, true, tm, NULL, NULL, NULL);
                double pct = 100.0 * (double)w_st.settled_count / (double)d_base.settled_count;
                printf("   adj=%s, tie=%d, weight=%.1f: dist = %d (> 61727: %s), settled = %d / %d (%.3f%%)\n",
                       prep ? "prepend" : "append ", tm, weights[wi],
                       w_st.target_dist, (w_st.target_dist > 61727) ? "YES" : "NO",
                       w_st.settled_count, d_base.settled_count, pct);
            }
        }
        free_city(&g50);
    }

    return 0;
}
