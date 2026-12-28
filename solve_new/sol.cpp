#include <bits/stdc++.h>
using namespace std;

// =====================================================================
//  Simple JSON parser (no external dependency needed)
// =====================================================================
struct SimpleJsonParser {
    const string& s;
    size_t i;
    explicit SimpleJsonParser(const string& src, size_t start = 0)
        : s(src), i(start) {}

    void skip_ws() {
        while (i < s.size() && isspace((unsigned char)s[i])) i++;
    }

    bool consume(char c) {
        skip_ws();
        if (i < s.size() && s[i] == c) { ++i; return true; }
        return false;
    }

    bool parse_int(int& out) {
        skip_ws();
        bool neg = false;
        if (i < s.size() && s[i] == '-') { neg = true; ++i; }
        if (i >= s.size() || !isdigit((unsigned char)s[i])) return false;
        long long v = 0;
        while (i < s.size() && isdigit((unsigned char)s[i])) {
            v = v * 10 + (s[i] - '0'); ++i;
        }
        out = (int)(neg ? -v : v);
        return true;
    }

    bool parse_row(vector<int>& row) {
        if (!consume('[')) return false;
        skip_ws();
        if (consume(']')) return true;
        while (true) {
            int v = 0;
            if (!parse_int(v)) return false;
            row.push_back(v);
            skip_ws();
            if (consume(']')) break;
            if (!consume(',')) return false;
        }
        return true;
    }

    bool parse_entities(vector<vector<int>>& grid) {
        if (!consume('[')) return false;
        skip_ws();
        if (consume(']')) return true;
        while (true) {
            vector<int> row;
            if (!parse_row(row)) return false;
            grid.push_back(move(row));
            skip_ws();
            if (consume(']')) break;
            if (!consume(',')) return false;
        }
        return true;
    }
};

bool parse_input_json(const string& text, int& N, vector<vector<int>>& grid) {
    size_t size_pos = text.find("\"size\"");
    if (size_pos == string::npos) return false;
    size_pos = text.find(':', size_pos);
    if (size_pos == string::npos) return false;
    SimpleJsonParser sp(text, size_pos + 1);
    if (!sp.parse_int(N)) return false;

    size_t ent_pos = text.find("\"entities\"");
    if (ent_pos == string::npos) return false;
    ent_pos = text.find('[', ent_pos);
    if (ent_pos == string::npos) return false;
    SimpleJsonParser ep(text, ent_pos);
    if (!ep.parse_entities(grid)) return false;

    if (N <= 0 || (int)grid.size() != N) return false;
    for (auto& row : grid)
        if ((int)row.size() != N) return false;
    return true;
}

// =====================================================================
//  Globals
// =====================================================================
int N;                              // board size
vector<vector<int>> table_new;      // current grid state
vector<vector<bool>> table_check;   // locked cells (ban)

struct Action {
    int x, y, n;  // x=col, y=row, n=size of sub-square
};

vector<Action> all_actions;         // all rotations applied so far

// (Removed fixed tp_tq_table — pairs are now chosen dynamically)

// =====================================================================
//  Rotation helpers
// =====================================================================

// Apply CW 90° rotation of sub-square at (x,y) with size n on grid
void apply_rotation(int x, int y, int n, vector<vector<int>>& grid) {
    // Transpose
    for (int i = 0; i < n; i++)
        for (int j = i + 1; j < n; j++)
            swap(grid[y + i][x + j], grid[y + j][x + i]);
    // Reverse each row
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n / 2; j++)
            swap(grid[y + i][x + j], grid[y + i][x + n - 1 - j]);
}

void apply_rotation(Action a, vector<vector<int>>& grid) {
    apply_rotation(a.x, a.y, a.n, grid);
}

// Also rotate the ban (table_check) grid
void apply_rotation_ban(int x, int y, int n, vector<vector<bool>>& ban) {
    // Transpose
    for (int i = 0; i < n; i++)
        for (int j = i + 1; j < n; j++)
            swap(ban[y + i][x + j], ban[y + j][x + i]);
    // Reverse each row
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n / 2; j++)
            swap(ban[y + i][x + j], ban[y + i][x + n - 1 - j]);
}

void apply_rotation_ban(Action a, vector<vector<bool>>& ban) {
    apply_rotation_ban(a.x, a.y, a.n, ban);
}

// Position after CW rotation
// p = {row, col}; action at (ax=col, ay=row) with size an
pair<int,int> get_pos_after_cw(pair<int,int> p, int ax, int ay, int an) {
    int r = p.first, c = p.second;
    if (r >= ay && r < ay + an && c >= ax && c < ax + an) {
        int dr = r - ay;
        int dc = c - ax;
        return {ay + dc, ax + an - 1 - dr};
    }
    return p;
}

// Position after CCW rotation (inverse of CW)
// CCW: (dr, dc) -> (n-1-dc, dr)
pair<int,int> get_pos_after_ccw(pair<int,int> p, int ax, int ay, int an) {
    int r = p.first, c = p.second;
    if (r >= ay && r < ay + an && c >= ax && c < ax + an) {
        int dr = r - ay;
        int dc = c - ax;
        return {ay + an - 1 - dc, ax + dr};
    }
    return p;
}

// =====================================================================
//  Prefix‐sum for fast ban check
// =====================================================================
vector<vector<int>> ban_prefix;

void rebuild_ban_prefix() {
    ban_prefix.assign(N + 1, vector<int>(N + 1, 0));
    for (int y = 0; y < N; y++)
        for (int x = 0; x < N; x++)
            ban_prefix[y + 1][x + 1] = (table_check[y][x] ? 1 : 0);
    for (int y = 0; y <= N; y++)
        for (int x = 1; x <= N; x++)
            ban_prefix[y][x] += ban_prefix[y][x - 1];
    for (int x = 0; x <= N; x++)
        for (int y = 1; y <= N; y++)
            ban_prefix[y][x] += ban_prefix[y - 1][x];
}

// Check if sub-square (ax, ay, an) contains any locked cell
bool has_ban(int ax, int ay, int an) {
    int sum = ban_prefix[ay + an][ax + an]
            - ban_prefix[ay][ax + an]
            - ban_prefix[ay + an][ax]
            + ban_prefix[ay][ax];
    return sum > 0;
}

// =====================================================================
//  Japanese-style BFS: given target positions tp, tq (adjacent cells),
//  find a sequence of rotations so that table_new[tp] == table_new[tq].
//
//  Key idea: Instead of simulating rotations on the grid, we track where
//  tp and tq would "come from" if we applied the inverse (CCW) rotation.
//  Then we check if the values at those source positions on the CURRENT
//  grid are equal.
//
//  State: (pos_p, pos_q)  — "virtual" positions being tracked
//  Transition: for each rotation Action a, compute new positions via CCW
//  Goal: table_new[pos_p] == table_new[pos_q]
//  Backtrack: walk from goal → start using CW to reconstruct the sequence
// =====================================================================

// Visited: pre_action[py][px][qy][qx] = {generation, action_that_led_here}
static vector<vector<vector<vector<pair<int, Action>>>>> pre_action;
static int bfs_generation = 0;

// Returns multiple solution sequences (up to `max_results`)
vector<vector<Action>> bfs_japan(pair<int,int> tp, pair<int,int> tq, int max_results = 1) {
    bfs_generation++;

    // Rebuild prefix sum for current ban state
    rebuild_ban_prefix();

    auto check_same = [&](pair<int,int> a, pair<int,int> b) {
        return table_new[a.first][a.second] == table_new[b.first][b.second];
    };

    queue<pair<pair<int,int>, pair<int,int>>> q;
    pre_action[tp.first][tp.second][tq.first][tq.second].first = bfs_generation;
    q.push({tp, tq});

    vector<vector<Action>> results;

    // Check if already matched
    if (check_same(tp, tq)) {
        results.push_back({});  // empty sequence = already done
        return results;
    }

    while (!q.empty()) {
        auto [p, r] = q.front();
        q.pop();

        // Try all possible rotations
        for (int y = 0; y < N; y++) {
            for (int x = 0; x < N; x++) {
                for (int n = 2; n <= N; n++) {
                    if (x + n > N || y + n > N) break;
                    if (has_ban(x, y, n)) break;  // if any banned cell inside, skip bigger sizes too

                    // Compute new positions via CCW (inverse of CW that will be applied)
                    auto np = get_pos_after_ccw(p, x, y, n);
                    auto nr = get_pos_after_ccw(r, x, y, n);

                    // Skip if neither point moved
                    if (np == p && nr == r) continue;

                    auto& cell = pre_action[np.first][np.second][nr.first][nr.second];
                    if (cell.first < bfs_generation) {
                        cell.first = bfs_generation;
                        cell.second = {x, y, n};
                        q.push({np, nr});

                        // Check goal: values at these positions (on current grid) are equal
                        if (check_same(np, nr)) {
                            // Backtrack to reconstruct action sequence
                            vector<Action> seq;
                            seq.push_back({x, y, n});
                            auto wp = p, wq = r;
                            while (!(wp == tp && wq == tq)) {
                                Action back = pre_action[wp.first][wp.second][wq.first][wq.second].second;
                                wp = get_pos_after_cw(wp, back.x, back.y, back.n);
                                wq = get_pos_after_cw(wq, back.x, back.y, back.n);
                                seq.push_back(back);
                            }
                            results.push_back(seq);
                            if ((int)results.size() >= max_results) return results;
                        }
                    }
                }
            }
        }
    }
    return results;
}

// =====================================================================
//  Apply actions with ban rotation (rotate both grid and ban)
// =====================================================================
void advance_with_ban(Action a) {
    apply_rotation(a, table_new);
    apply_rotation_ban(a, table_check);
}

void confirm_pos(pair<int,int> p) {
    table_check[p.first][p.second] = true;
}

// =====================================================================
//  Edge-based target system (spiral border building)
// =====================================================================
// Danh sách cặp target cho edge hiện tại
typedef pair<pair<int,int>, pair<int,int>> TargetPair;
vector<TargetPair> cur_edge_pairs;
int edge_r0, edge_r1, edge_c0, edge_c1;  // bounding box cho move generation

struct CandidatePair {
    pair<int,int> tp, tq;
    bool is_vertical;
};

// Trả về cặp tiếp theo chưa ghép trên edge hiện tại
vector<CandidatePair> get_next_candidates() {
    vector<CandidatePair> candidates;
    for (auto& [p, q] : cur_edge_pairs) {
        if (table_check[p.first][p.second] && table_check[q.first][q.second])
            continue;  // đã ghép rồi
        candidates.push_back({p, q, false});
        break;
    }
    return candidates;
}

// =====================================================================
//  Output
// =====================================================================
void write_actions_json(const string& filename) {
    ofstream os(filename);
    if (!os.is_open()) {
        cerr << "Failed to open output file: " << filename << endl;
        return;
    }
    os << "{\n  \"ops\": [";
    for (size_t i = 0; i < all_actions.size(); i++) {
        os << (i == 0 ? "\n" : ",\n") << "    {\"x\": " << all_actions[i].x
           << ", \"y\": " << all_actions[i].y << ", \"n\": " << all_actions[i].n << "}";
    }
    if (!all_actions.empty()) os << "\n";
    os << "  ]\n}\n";
    cout << "Written " << all_actions.size() << " actions to " << filename << endl;
}

// =====================================================================
//  Count pairs on current grid
// =====================================================================
int count_pairs() {
    int cnt = 0;
    for (int y = 0; y < N; y++) {
        for (int x = 0; x < N; x++) {
            if (y + 1 < N && table_new[y][x] == table_new[y + 1][x]) cnt++;
            if (x + 1 < N && table_new[y][x] == table_new[y][x + 1]) cnt++;
        }
    }
    return cnt;
}

// In bảng với các ô đã ban (matched) tô sáng xanh
void print_grid_with_targets(const vector<vector<int>>& grid) {
    for (int i = 0; i < N; i++) {
        for (int j = 0; j < N; j++) {
            if (table_check[i][j])
                cout << "\033[42m" << setw(4) << grid[i][j] << "\033[0m";
            else
                cout << setw(4) << grid[i][j];
        }
        cout << '\n';
    }
}

// Print progress bar
void print_progress(int current, int total, int ops, long long ms) {
    int bar_width = 20;
    int filled = (total > 0) ? (current * bar_width / total) : 0;
    cout << "\r[";
    for (int i = 0; i < bar_width; i++) {
        if (i < filled) cout << "█";
        else if (i == filled) cout << "▓";
        else cout << "░";
    }
    cout << "] " << current << "/" << total
         << " pairs | " << ops << " ops"
         << " | " << ms << "ms" << flush;
}

// Đếm số cặp liên tục đã ghép trên edge, bắt đầu từ vị trí `done`
int count_stacked_edge(const vector<vector<int>>& grid, int done) {
    int cnt = 0;
    for (int i = done; i < (int)cur_edge_pairs.size(); i++) {
        auto& [p, q] = cur_edge_pairs[i];
        if (grid[p.first][p.second] == grid[q.first][q.second])
            cnt++;
        else break;
    }
    return cnt;
}

// Đếm tất cả cặp khớp trên edge (không cần liên tục)
int count_all_edge_pairs(const vector<vector<int>>& grid, int done) {
    int cnt = 0;
    for (int i = done; i < (int)cur_edge_pairs.size(); i++) {
        auto& [p, q] = cur_edge_pairs[i];
        if (grid[p.first][p.second] == grid[q.first][q.second])
            cnt++;
    }
    return cnt;
}

struct BeamNode {
    vector<vector<int>> grid;
    vector<Action> history;
    long long score;
    int matches;
};

// Tạo rotation ứng viên chồng lấn vùng edge target
vector<Action> generate_candidate_moves() {
    vector<Action> moves;
    const int t_r0 = max(0, edge_r0 - 2);
    const int t_r1 = min(N - 1, edge_r1 + 2);
    const int t_c0 = max(0, edge_c0 - 2);
    const int t_c1 = min(N - 1, edge_c1 + 2);

    for (int rn = 2; rn <= N; rn++) {
        for (int ry = max(0, t_r0 - rn + 1); ry <= min(N - rn, t_r1); ry++) {
            for (int rx = max(0, t_c0 - rn + 1); rx <= min(N - rn, t_c1); rx++) {
                int ry_end = ry + rn - 1, rx_end = rx + rn - 1;
                if (ry_end < t_r0 || ry > t_r1 || rx_end < t_c0 || rx > t_c1) continue;
                moves.push_back({rx, ry, rn});
            }
        }
    }
    return moves;
}


void solution(int n, vector<vector<int>>& table) {
    N = n;
    table_new = table;
    table_check.assign(n, vector<bool>(n, false));

    // Khởi tạo BFS visited table
    pre_action.assign(N, vector<vector<vector<pair<int, Action>>>>(
        N, vector<vector<pair<int, Action>>>(
            N, vector<pair<int, Action>>(N, {0, {-1, -1, -1}})
        )
    ));

    const int BEAM_WIDTH = 400;
    const int MAX_DEPTH = 50;
    auto t0 = chrono::steady_clock::now();

    const int THICKNESS = 2;

    // ================================================================
    //  Tạo danh sách edge pairs theo thứ tự xoắn ốc (viền dày 2)
    // ================================================================
    struct EdgeConfig {
        vector<TargetPair> pairs;
        int r0, r1, c0, c1;  // bounding box
        string name;
    };

    vector<EdgeConfig> edges;

    // ---- PHASE 1: Giải 4 GÓC trước (khi chưa ban gì, rotation tự do) ----

    // Góc Top-Left (2x2)
    {
        EdgeConfig e;
        e.name = "Corner Top-Left";
        e.r0 = 0; e.r1 = 1; e.c0 = 0; e.c1 = 1;
        e.pairs.push_back({{0, 0}, {1, 0}});
        e.pairs.push_back({{0, 1}, {1, 1}});
        edges.push_back(e);
    }

    // Góc Top-Right (2x2)
    {
        EdgeConfig e;
        e.name = "Corner Top-Right";
        e.r0 = 0; e.r1 = 1; e.c0 = N - 2; e.c1 = N - 1;
        e.pairs.push_back({{0, N - 2}, {1, N - 2}});
        e.pairs.push_back({{0, N - 1}, {1, N - 1}});
        edges.push_back(e);
    }

    // Góc Bottom-Right (2x2)
    {
        EdgeConfig e;
        e.name = "Corner Bottom-Right";
        e.r0 = N - 2; e.r1 = N - 1; e.c0 = N - 2; e.c1 = N - 1;
        e.pairs.push_back({{N - 2, N - 2}, {N - 1, N - 2}});
        e.pairs.push_back({{N - 2, N - 1}, {N - 1, N - 1}});
        edges.push_back(e);
    }

    // Góc Bottom-Left (2x2)
    {
        EdgeConfig e;
        e.name = "Corner Bottom-Left";
        e.r0 = N - 2; e.r1 = N - 1; e.c0 = 0; e.c1 = 1;
        e.pairs.push_back({{N - 2, 0}, {N - 1, 0}});
        e.pairs.push_back({{N - 2, 1}, {N - 1, 1}});
        edges.push_back(e);
    }

    // ---- PHASE 2: Giải 4 CẠNH (bỏ qua góc đã giải) ----

    // Top edge: rows 0-1, cols 2..N-3 (bỏ 2 góc)
    {
        EdgeConfig e;
        e.name = "Top (rows 0-1, cols 2-" + to_string(N-3) + ")";
        e.r0 = 0; e.r1 = 1; e.c0 = 2; e.c1 = N - 3;
        for (int c = N - 3; c >= 2; c--)
            e.pairs.push_back({{0, c}, {1, c}});
        edges.push_back(e);
    }

    // Right edge: cols N-2..N-1, rows 2..N-3 (bỏ 2 góc)
    {
        EdgeConfig e;
        e.name = "Right (cols " + to_string(N-2) + "-" + to_string(N-1) + ", rows 2-" + to_string(N-3) + ")";
        e.r0 = 2; e.r1 = N - 3; e.c0 = N - 2; e.c1 = N - 1;
        for (int r = N - 3; r >= 2; r--)
            e.pairs.push_back({{r, N - 2}, {r, N - 1}});
        edges.push_back(e);
    }

    // Bottom edge: rows N-2..N-1, cols N-3..2 (bỏ 2 góc)
    {
        EdgeConfig e;
        e.name = "Bottom (rows " + to_string(N-2) + "-" + to_string(N-1) + ", cols 2-" + to_string(N-3) + ")";
        e.r0 = N - 2; e.r1 = N - 1; e.c0 = 2; e.c1 = N - 3;
        for (int c = N - 3; c >= 2; c--)
            e.pairs.push_back({{N - 2, c}, {N - 1, c}});
        edges.push_back(e);
    }

    // Left edge: cols 0..1, rows N-3..2 (bỏ 2 góc)
    {
        EdgeConfig e;
        e.name = "Left (cols 0-1, rows 2-" + to_string(N-3) + ")";
        e.r0 = 2; e.r1 = N - 3; e.c0 = 0; e.c1 = 1;
        for (int r = 2; r <= N - 3; r++)
            e.pairs.push_back({{r, 0}, {r, 1}});
        edges.push_back(e);
    }

    int total_pairs = 0;
    for (auto& e : edges) total_pairs += (int)e.pairs.size();
    int solved_pairs = 0;

    // ================================================================
    //  Giải từng edge theo thứ tự xoắn ốc
    // ================================================================
    for (int ei = 0; ei < (int)edges.size(); ei++) {
        auto& ecfg = edges[ei];
        cur_edge_pairs = ecfg.pairs;
        edge_r0 = ecfg.r0;
        edge_r1 = ecfg.r1;
        edge_c0 = ecfg.c0;
        edge_c1 = ecfg.c1;
        int done = 0;

        cout << "\n\n============================================================" << endl;
        cout << "  Edge " << ei + 1 << ": " << ecfg.name << endl;
        cout << "  " << cur_edge_pairs.size() << " cap can giai" << endl;
        cout << "  Bounding box: rows " << edge_r0 << "-" << edge_r1
             << ", cols " << edge_c0 << "-" << edge_c1 << endl;
        cout << "============================================================" << endl;

        // Ban các cặp đã khớp liên tục từ đầu
        auto ban_stacked_edge_fn = [&]() -> int {
            int new_st = count_stacked_edge(table_new, done);
            if (new_st == 0) return 0;
            for (int i = done; i < done + new_st && i < (int)cur_edge_pairs.size(); i++) {
                auto& [p, q] = cur_edge_pairs[i];
                confirm_pos(p);
                confirm_pos(q);
            }
            done += new_st;
            return new_st;
        };

        // Đếm tổng cặp kề toàn bộ bảng
        auto count_global_pairs = [&](const vector<vector<int>>& grid) -> int {
            int cnt = 0;
            for (int y = 0; y < N; y++)
                for (int x = 0; x < N; x++) {
                    if (x + 1 < N && grid[y][x] == grid[y][x + 1]) cnt++;
                    if (y + 1 < N && grid[y][x] == grid[y + 1][x]) cnt++;
                }
            return cnt;
        };

        // Scoring cho beam search — thưởng edge stacked + proximity
        auto beam_score_fn = [&](const vector<vector<int>>& grid, int ops) -> long long {
            int st = count_stacked_edge(grid, done);
            int all = count_all_edge_pairs(grid, done);

            long long score = (long long)st * 1000000
                            + (long long)all * 100000;

            // Cặp kề trên toàn bộ bảng, bonus theo khoảng cách tới edge
            for (int r = 0; r < N; r++) {
                for (int c = 0; c < N; c++) {
                    if (c + 1 < N && grid[r][c] == grid[r][c + 1]) {
                        bool in_edge = (r >= edge_r0 && r <= edge_r1 &&
                                        c >= edge_c0 && c + 1 <= edge_c1);
                        if (in_edge) score += 300;
                        else {
                            int dr = min(abs(r - edge_r0), abs(r - edge_r1));
                            int dc = min(abs(c - edge_c0), abs(c + 1 - edge_c1));
                            int dist = min(dr, dc);
                            if (dist <= 5) score += max(1, 200 - dist * 40);
                            else score += 50;
                        }
                    }
                    if (r + 1 < N && grid[r][c] == grid[r + 1][c]) {
                        bool in_edge = (r >= edge_r0 && r + 1 <= edge_r1 &&
                                        c >= edge_c0 && c <= edge_c1);
                        if (in_edge) score += 300;
                        else {
                            int dr = min(abs(r - edge_r0), abs(r + 1 - edge_r1));
                            int dc = min(abs(c - edge_c0), abs(c - edge_c1));
                            int dist = min(dr, dc);
                            if (dist <= 5) score += max(1, 200 - dist * 40);
                            else score += 50;
                        }
                    }
                }
            }

            score -= (long long)ops * 300;
            return score;
        };

        // Hash vùng edge để dedup beam
        auto edge_hash_fn = [&](const vector<vector<int>>& grid) -> size_t {
            size_t h = 0;
            for (int i = done; i < (int)cur_edge_pairs.size(); i++) {
                auto& [p, q] = cur_edge_pairs[i];
                h ^= hash<int>()(grid[p.first][p.second]) + 0x9e3779b9 + (h << 6) + (h >> 2);
                h ^= hash<int>()(grid[q.first][q.second]) + 0x9e3779b9 + (h << 6) + (h >> 2);
            }
            return h;
        };

        // ================================================================
        //  VÒNG LẶP CHÍNH CHO EDGE NÀY
        // ================================================================
        while (done < (int)cur_edge_pairs.size()) {
            auto ms = chrono::duration_cast<chrono::milliseconds>(
                chrono::steady_clock::now() - t0).count();
            if (ms > 120000) { cout << "Timeout.\n"; break; }

            // Ban mọi cặp đã khớp liên tục
            int auto_ban = ban_stacked_edge_fn();
            if (auto_ban > 0) {
                cout << "  Auto-ban +" << auto_ban << " cap → "
                     << done << "/" << cur_edge_pairs.size() << endl;
            }
            if (done >= (int)cur_edge_pairs.size()) break;

            print_progress(solved_pairs + done, total_pairs, (int)all_actions.size(), ms);
            cout << endl;

            // Tạo moves hợp lệ (không chạm ô ban)
            rebuild_ban_prefix();
            auto all_moves = generate_candidate_moves();
            vector<Action> valid_moves;
            for (auto& m : all_moves) {
                if (!has_ban(m.x, m.y, m.n))
                    valid_moves.push_back(m);
            }
            if (valid_moves.empty()) {
                cout << "  Khong co move hop le!" << endl;
                break;
            }

            // ============================================================
            //  PHASE 1: "1-op collect" — tìm rotation đơn tạo stacked
            // ============================================================
            Action best_1op;
            int best_1op_st = 0;
            long long best_1op_score = -1;

            for (auto& move : valid_moves) {
                auto temp = table_new;
                apply_rotation(move, temp);
                int st = count_stacked_edge(temp, done);
                if (st > 0) {
                    long long sc = (long long)st * 1000000 + beam_score_fn(temp, 1);
                    if (st > best_1op_st || (st == best_1op_st && sc > best_1op_score)) {
                        best_1op_st = st;
                        best_1op_score = sc;
                        best_1op = move;
                    }
                }
            }

            if (best_1op_st > 0) {
                cout << "  1-op collect: +" << best_1op_st << " cap!" << endl;
                apply_rotation(best_1op, table_new);
                apply_rotation_ban(best_1op, table_check);
                all_actions.push_back(best_1op);
                continue;
            }

            // ============================================================
            //  PHASE 2: Beam search
            // ============================================================
            cout << "  Beam search: " << valid_moves.size() << " moves, "
                 << "beam=" << BEAM_WIDTH << ", depth=" << MAX_DEPTH << endl;

            struct BNode {
                vector<vector<int>> grid;
                vector<Action> history;
                long long score;
            };

            vector<BNode> beam;
            beam.push_back({table_new, {}, beam_score_fn(table_new, 0)});
            BNode best_overall = beam[0];

            for (int depth = 0; depth < MAX_DEPTH; depth++) {
                vector<BNode> new_beam;

                for (auto& node : beam) {
                    for (auto& move : valid_moves) {
                        auto new_grid = node.grid;
                        apply_rotation(move, new_grid);

                        int new_ops = (int)node.history.size() + 1;
                        long long sc = beam_score_fn(new_grid, new_ops);

                        auto new_hist = node.history;
                        new_hist.push_back(move);
                        new_beam.push_back({std::move(new_grid),
                                            std::move(new_hist), sc});
                    }
                }

                if (new_beam.empty()) break;

                sort(new_beam.begin(), new_beam.end(),
                     [](const BNode& a, const BNode& b) {
                         return a.score > b.score;
                     });

                // Dedup bằng edge_hash, giữ top BEAM_WIDTH unique
                vector<BNode> deduped;
                unordered_set<size_t> seen;
                for (auto& node : new_beam) {
                    size_t h = edge_hash_fn(node.grid);
                    if (seen.insert(h).second) {
                        deduped.push_back(std::move(node));
                        if ((int)deduped.size() >= BEAM_WIDTH) break;
                    }
                }

                beam = std::move(deduped);

                if (!beam.empty() && beam[0].score > best_overall.score)
                    best_overall = beam[0];

                int best_st = count_stacked_edge(beam[0].grid, done);
                if (done + best_st >= (int)cur_edge_pairs.size()) {
                    cout << "    Depth " << depth + 1 << ": DONE!" << endl;
                    break;
                }

                int best_st_all = count_stacked_edge(best_overall.grid, done);
                static int prev_best_st = -1;
                static int no_improve_count = 0;
                if (depth == 0) { prev_best_st = -1; no_improve_count = 0; }

                if (best_st_all > prev_best_st) {
                    prev_best_st = best_st_all;
                    no_improve_count = 0;
                } else {
                    no_improve_count++;
                }

                if (no_improve_count >= 3 && best_st_all > 0) {
                    cout << "    Depth " << depth + 1
                         << ": stacked=+" << best_st_all
                         << " (khong cai thien 3 depth), dung!" << endl;
                    break;
                }

                if (depth % 2 == 0 || depth < 3) {
                    cout << "    Depth " << depth + 1
                         << ": stacked=+" << best_st
                         << " (overall=+" << best_st_all
                         << ") ops=" << beam[0].history.size() << endl;
                }
            }

            int gained = count_stacked_edge(best_overall.grid, done);
            cout << "  => Ket qua beam: +" << gained << " cap, "
                 << best_overall.history.size() << " ops" << endl;

            if (gained > 0) {
                for (auto& act : best_overall.history) {
                    apply_rotation(act, table_new);
                    apply_rotation_ban(act, table_check);
                    all_actions.push_back(act);
                }
            } else {
                // Beam không cải thiện → fallback pair-by-pair
                cout << "  Beam khong cai thien → fallback pair-by-pair" << endl;

                // Lấy cặp tiếp theo chưa ghép
                if (done >= (int)cur_edge_pairs.size()) break;
                auto& [tp, tq] = cur_edge_pairs[done];
                cout << "    Pair: (" << tp.first << "," << tp.second
                     << ")-(" << tq.first << "," << tq.second << ") ";

                // Direct 1-op scan
                rebuild_ban_prefix();
                bool found = false;
                Action best_act;
                int best_adj = -1;
                int best_global = -1;
                for (int rn = 2; rn <= N; rn++)
                    for (int ry = 0; ry <= N - rn; ry++)
                        for (int rx = 0; rx <= N - rn; rx++) {
                            bool covers = false;
                            if (tp.first >= ry && tp.first < ry + rn &&
                                tp.second >= rx && tp.second < rx + rn) covers = true;
                            if (tq.first >= ry && tq.first < ry + rn &&
                                tq.second >= rx && tq.second < rx + rn) covers = true;
                            if (!covers) continue;
                            if (has_ban(rx, ry, rn)) continue;
                            auto temp = table_new;
                            apply_rotation(rx, ry, rn, temp);
                            if (temp[tp.first][tp.second] !=
                                temp[tq.first][tq.second]) continue;
                            int st = count_stacked_edge(temp, done);
                            int gp = count_global_pairs(temp);
                            if (st > best_adj || (st == best_adj && gp > best_global)) {
                                best_adj = st;
                                best_global = gp;
                                best_act = {rx, ry, rn};
                                found = true;
                            }
                        }

                if (found) {
                    advance_with_ban(best_act);
                    all_actions.push_back(best_act);
                    cout << "DIRECT (stacked+" << best_adj
                         << ", global_pairs=" << best_global << ")" << endl;
                } else {
                    // BFS fallback
                    rebuild_ban_prefix();
                    auto results = bfs_japan(tp, tq, 5);
                    if (!results.empty()) {
                        int best_idx = 0;
                        int best_gp = -1;
                        for (int ri = 0; ri < (int)results.size(); ri++) {
                            auto temp = table_new;
                            for (auto& act : results[ri])
                                apply_rotation(act, temp);
                            int gp = count_global_pairs(temp);
                            if (gp > best_gp) {
                                best_gp = gp;
                                best_idx = ri;
                            }
                        }
                        for (auto& act : results[best_idx]) {
                            advance_with_ban(act);
                            all_actions.push_back(act);
                        }
                        cout << "BFS " << results[best_idx].size()
                             << " ops (global_pairs=" << best_gp << ")" << endl;
                    } else {
                        cout << "FAIL" << endl;
                        break;
                    }
                }
            }
        }

        // Ban cuối cùng cho edge này
        ban_stacked_edge_fn();
        solved_pairs += done;

        auto ms_edge = chrono::duration_cast<chrono::milliseconds>(
            chrono::steady_clock::now() - t0).count();
        cout << "\n  Edge " << ei + 1 << " (" << ecfg.name << ") hoan thanh: "
             << done << "/" << cur_edge_pairs.size() << " cap, "
             << all_actions.size() << " ops, " << ms_edge << "ms" << endl;
    }

    // ================================================================
    //  KET QUA TONG
    // ================================================================
    auto ms_total = chrono::duration_cast<chrono::milliseconds>(
        chrono::steady_clock::now() - t0).count();

    cout << "\n\n========================================" << endl;
    cout << "  KET QUA TONG:" << endl;
    cout << "  So phep xoay: " << all_actions.size() << endl;
    cout << "  Tong cap ke: " << count_pairs() << endl;
    cout << "  Cap vien da giai: " << solved_pairs << "/" << total_pairs << endl;
    cout << "  Thoi gian: " << ms_total << "ms" << endl;
    cout << "========================================\n" << endl;
    cout << "Bang voi cac o da ghep (xanh):" << endl;
    print_grid_with_targets(table_new);
}

// =====================================================================
//  Main
// =====================================================================
int main(int argc, char* argv[]) {
    ios_base::sync_with_stdio(0);
    cin.tie(0);
    cout.tie(0);

    string input_path = "input.json";
    string output_path = "output.json";
    if (argc >= 2) input_path = argv[1];
    if (argc >= 3) output_path = argv[2];

    // Read JSON file into string
    ifstream input_file(input_path);
    if (!input_file.is_open()) {
        cerr << "Cannot open input file: " << input_path << endl;
        return 1;
    }
    string text((istreambuf_iterator<char>(input_file)),
                 istreambuf_iterator<char>());
    input_file.close();

    int n = 0;
    vector<vector<int>> table;
    if (!parse_input_json(text, n, table)) {
        cerr << "Failed to parse input JSON" << endl;
        return 1;
    }

    cout << "Board size: " << n << "x" << n << "\n";
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            cout << setw(4) << table[i][j];
        }
        cout << '\n';
    }
    cout << "_____________________________________________\n";

    solution(n, table);

    // Write output
    write_actions_json(output_path);

    // Print final grid
    cout << "\nFinal grid:\n";
    for (int i = 0; i < N; i++) {
        for (int j = 0; j < N; j++) {
            cout << setw(4) << table_new[i][j];
        }
        cout << '\n';
    }

    return 0;
}