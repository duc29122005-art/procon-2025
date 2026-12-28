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

// Target pairs table: each entry is (tp, tq) where tp and tq are adjacent
// cells that we want to have the same value.
vector<pair<pair<int,int>, pair<int,int>>> tp_tq_table;
// After solving each pair, optional rotation actions to apply
vector<vector<Action>> rot_actions_table;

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
//  Build target pair table — dynamic based on board size N
// =====================================================================
// Column target globals (set by build_tp_tq_table)
int COL_LEFT, COL_RIGHT;  // target columns (center of board)
int ROW_TOP, ROW_BOT;     // target row range
int COL_HEIGHT;           // height of target column

void build_tp_tq_table() {
    tp_tq_table.clear();
    rot_actions_table.clear();

    // Dynamic: columns shifted left by 1 so N/2 × N/2 square fits
    // For N=24: cols 10-11, so 12×12 at (x=0,y=12) includes cols 0-11
    COL_LEFT = N / 2 - 2;
    COL_RIGHT = N / 2 - 1;
    COL_HEIGHT = N / 2;
    ROW_BOT = N - 1;
    ROW_TOP = N - COL_HEIGHT;

    // Build from BOTTOM to TOP
    for (int row = ROW_BOT; row >= ROW_TOP; row--) {
        pair<int,int> tp = {row, COL_LEFT};
        pair<int,int> tq = {row, COL_RIGHT};
        tp_tq_table.push_back({tp, tq});
        rot_actions_table.push_back({});
    }

    cout << "Board " << N << "x" << N
         << " | Column at cols " << COL_LEFT << "-" << COL_RIGHT
         << ", rows " << ROW_TOP << "-" << ROW_BOT
         << " (height " << COL_HEIGHT << ")\n";
    cout << "Built " << tp_tq_table.size() << " target pairs.\n";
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

// Print grid with matched target pairs highlighted [XX]
void print_grid_with_targets(const vector<vector<int>>& grid) {
    // Mark target positions that are matched
    set<pair<int,int>> matched_cells;
    for (auto& [tp, tq] : tp_tq_table) {
        if (grid[tp.first][tp.second] == grid[tq.first][tq.second]) {
            matched_cells.insert(tp);
            matched_cells.insert(tq);
        }
    }
    for (int i = 0; i < N; i++) {
        for (int j = 0; j < N; j++) {
            if (matched_cells.count({i, j}))
                cout << "\033[42m" << setw(4) << grid[i][j] << "\033[0m";  // green bg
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

// Count consecutive matched pairs from BOTTOM of target strip.
// tp_tq_table[0] = row 23 (bottom), tp_tq_table[11] = row 12 (top).
// A pair at index k only counts if ALL pairs 0..k-1 are also matched.
// This enforces "brick stacking" order.
int count_stacked_matches(const vector<vector<int>>& grid) {
    int cnt = 0;
    for (auto& [tp, tq] : tp_tq_table) {
        if (grid[tp.first][tp.second] == grid[tq.first][tq.second])
            cnt++;
        else
            break;  // stop at first gap — no credit for matches above a gap
    }
    return cnt;
}

// Also count total matches for logging
int count_target_matches(const vector<vector<int>>& grid) {
    int cnt = 0;
    for (auto& [tp, tq] : tp_tq_table) {
        if (grid[tp.first][tp.second] == grid[tq.first][tq.second])
            cnt++;
    }
    return cnt;
}

// Count total adjacent pairs on entire board
int count_global_pairs_grid(const vector<vector<int>>& grid, int n) {
    int cnt = 0;
    for (int y = 0; y < n; y++)
        for (int x = 0; x < n; x++) {
            if (x + 1 < n && grid[y][x] == grid[y][x + 1]) cnt++;
            if (y + 1 < n && grid[y][x] == grid[y + 1][x]) cnt++;
        }
    return cnt;
}

// Score enforcing bottom-up stacking order + strongly rewarding side-effect pairs
long long beam_score(const vector<vector<int>>& grid, int ops) {
    int stacked = count_stacked_matches(grid);
    long long score = (long long)stacked * 100000;

    // Bonus: adjacency near the NEXT unmatched target row (very strong)
    if (stacked < (int)tp_tq_table.size()) {
        auto& [tp, tq] = tp_tq_table[stacked];
        int next_row = tp.first;
        int c_min = max(0, COL_LEFT - 3);
        int c_max = min(N - 1, COL_RIGHT + 3);
        for (int dy = -4; dy <= 4; dy++) {
            int r = next_row + dy;
            if (r < 0 || r >= N) continue;
            for (int c = c_min; c <= c_max; c++) {
                if (c + 1 < N && grid[r][c] == grid[r][c + 1]) score += 100;
                if (r + 1 < N && grid[r][c] == grid[r + 1][c]) score += 100;
            }
        }
    }

    // Đếm cặp kề trên TOÀN BỘ bảng, với bonus theo khoảng cách tới cột
    for (int y = 0; y < N; y++) {
        for (int x = 0; x < N; x++) {
            // Cặp ngang
            if (x + 1 < N && grid[y][x] == grid[y][x + 1]) {
                int dist = min(abs(x - COL_LEFT), abs(x + 1 - COL_RIGHT));
                if (dist <= 5) {
                    score += max(1, 200 - dist * 40);
                    if (x == COL_LEFT && x + 1 == COL_RIGHT) score += 500;
                } else {
                    score += 50;  // cặp xa cột vẫn có giá trị
                }
            }
            // Cặp dọc
            if (y + 1 < N && grid[y][x] == grid[y + 1][x]) {
                int dist = min(abs(x - COL_LEFT), abs(x - COL_RIGHT));
                if (dist <= 5) {
                    score += max(1, 200 - dist * 40);
                    if (x == COL_LEFT || x == COL_RIGHT) score += 500;
                } else {
                    score += 50;
                }
            }
        }
    }

    score -= (long long)ops * 10;
    return score;
}

struct BeamNode {
    vector<vector<int>> grid;
    vector<Action> history;
    long long score;
    int matches;
};

// Generate candidate rotations overlapping with target area
vector<Action> generate_candidate_moves() {
    vector<Action> moves;
    // Dynamic margins around target region
    const int t_r0 = max(0, ROW_TOP - 2);
    const int t_r1 = min(N - 1, ROW_BOT);
    const int t_c0 = max(0, COL_LEFT - 2);
    const int t_c1 = min(N - 1, COL_RIGHT + 2);

    for (int rn = 2; rn <= min(N, COL_HEIGHT + 4); rn++) {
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

    build_tp_tq_table();

    int total_targets = (int)tp_tq_table.size();
    int initial_stacked = count_stacked_matches(table_new);
    cout << "Initial stacked: " << initial_stacked << "/" << total_targets << "\n";

    auto candidate_moves = generate_candidate_moves();
    cout << "Candidate rotations per step: " << candidate_moves.size() << "\n";

    const int BEAM_WIDTH = 300;
    const int MAX_DEPTH = 40;

    // Initialize beam
    vector<BeamNode> beam;
    beam.push_back({table_new, {}, beam_score(table_new, 0), initial_stacked});
    BeamNode best = beam[0];

    auto t0 = chrono::steady_clock::now();

    for (int depth = 0; depth < MAX_DEPTH; depth++) {
        auto ms = chrono::duration_cast<chrono::milliseconds>(
            chrono::steady_clock::now() - t0).count();

        if (best.matches >= total_targets) {
            cout << "[D" << depth << "] DONE! " << total_targets
                 << " pairs, ops=" << best.history.size()
                 << " t=" << ms << "ms\n";
            break;
        }

        print_progress(best.matches, total_targets, (int)best.history.size(), ms);
        cout << "  [D" << depth << "] beam=" << beam.size();

        if (ms > 60000) { cout << " Timeout.\n"; break; }

        // ==============================================================
        // Pre-check: Direct placement of existing pair into target
        // Scan ALL rotations on best node's grid for 1-op direct match
        // ==============================================================
        {
            int next_t = best.matches;  // next unmatched target (bottom-up)
            if (next_t < total_targets) {
                auto& [tp, tq] = tp_tq_table[next_t];
                Action direct_act;
                int direct_mc = 0;  // how many targets this matches
                long long direct_sc = -1;
                bool found_direct = false;

                for (int rn = 2; rn <= N; rn++) {
                    for (int ry = 0; ry <= N - rn; ry++) {
                        for (int rx = 0; rx <= N - rn; rx++) {
                            // Must overlap current target
                            bool covers = false;
                            if (tp.first >= ry && tp.first < ry + rn &&
                                tp.second >= rx && tp.second < rx + rn) covers = true;
                            if (tq.first >= ry && tq.first < ry + rn &&
                                tq.second >= rx && tq.second < rx + rn) covers = true;
                            if (!covers) continue;

                            auto temp = best.grid;
                            apply_rotation(rx, ry, rn, temp);

                            // Must match current target
                            if (temp[tp.first][tp.second] != temp[tq.first][tq.second])
                                continue;

                            // Must not break already-stacked pairs
                            int ns = count_stacked_matches(temp);
                            if (ns <= best.matches) continue;  // must gain

                            // Count bonus targets matched
                            int mc = ns - best.matches;
                            long long sc = beam_score(temp, (int)best.history.size() + 1);
                            int gp = count_global_pairs_grid(temp, N);

                            if (mc > direct_mc || (mc == direct_mc && gp > direct_sc)) {
                                direct_mc = mc;
                                direct_sc = gp;
                                direct_act = {rx, ry, rn};
                                found_direct = true;
                            }
                        }
                    }
                }

                if (found_direct) {
                    auto nh = best.history;
                    nh.push_back(direct_act);
                    auto ng = best.grid;
                    apply_rotation(direct_act, ng);
                    int nm = count_stacked_matches(ng);
                    long long sc = beam_score(ng, (int)nh.size());
                    best = {ng, nh, sc, nm};

                    // Replace beam with just this node
                    beam.clear();
                    beam.push_back(best);

                    cout << " → DIRECT +" << direct_mc
                         << " (now " << nm << "/" << total_targets << ")\n";
                    continue;
                }
            }
        }
        cout << "\n";

        vector<BeamNode> next;
        next.reserve(beam.size() * 20);

        for (auto& node : beam) {
            if (node.matches >= total_targets) {
                next.push_back(node);
                continue;
            }
            for (auto& mv : candidate_moves) {
                auto ng = node.grid;
                apply_rotation(mv.x, mv.y, mv.n, ng);

                int nm = count_stacked_matches(ng);
                if (nm < node.matches - 1) continue;  // prune losers

                int nops = (int)node.history.size() + 1;
                long long sc = beam_score(ng, nops);

                auto nh = node.history;
                nh.push_back(mv);
                next.push_back({std::move(ng), std::move(nh), sc, nm});
            }
        }

        if (next.empty()) { cout << "Dead end.\n"; break; }

        // Sort: more matches > higher score > fewer ops
        sort(next.begin(), next.end(), [](const BeamNode& a, const BeamNode& b) {
            if (a.matches != b.matches) return a.matches > b.matches;
            if (a.score != b.score) return a.score > b.score;
            return a.history.size() < b.history.size();
        });

        // Dedup by grid hash, keep top BEAM_WIDTH
        vector<BeamNode> kept;
        set<size_t> seen;
        for (auto& nd : next) {
            size_t h = 0;
            for (auto& [tp, tq] : tp_tq_table) {
                h ^= std::hash<int>()(nd.grid[tp.first][tp.second] * 997 +
                                      nd.grid[tq.first][tq.second]);
                h = (h << 7) | (h >> 57);
            }
            if (seen.insert(h).second) {
                if (nd.matches > best.matches ||
                    (nd.matches == best.matches && nd.history.size() < best.history.size()))
                    best = nd;
                kept.push_back(std::move(nd));
                if ((int)kept.size() >= BEAM_WIDTH) break;
            }
        }
        beam = std::move(kept);

        // === LOCK-ON-MATCH: ban cells of stacked consecutive pairs ===
        bool new_locks = false;
        for (int k = 0; k < best.matches; k++) {
            auto& [tp, tq] = tp_tq_table[k];
            if (!table_check[tp.first][tp.second]) {
                table_check[tp.first][tp.second] = true;
                table_check[tq.first][tq.second] = true;
                new_locks = true;
            }
        }
        if (new_locks) {
            rebuild_ban_prefix();
            // Re-filter candidate moves
            candidate_moves.clear();
            auto refreshed = generate_candidate_moves();
            for (auto& mv : refreshed) {
                if (!has_ban(mv.x, mv.y, mv.n))
                    candidate_moves.push_back(mv);
            }
        }
    }

    // Apply best solution
    table_new = best.grid;
    all_actions = best.history;

    cout << "\n\n========================================\n";
    cout << "  COLUMN RESULT: " << best.matches << "/" << total_targets << " pairs matched\n";
    cout << "  Column Rotations: " << all_actions.size() << "\n";
    cout << "========================================\n\n";
    cout << "Grid after column build (before big rotate):\n";
    print_grid_with_targets(table_new);

    // =================================================================
    // BIG ROTATION: Move column from center to bottom edge
    // CW rotate N/2 × N/2 square at (x=0, y=N/2)
    // This moves the column (at right edge of square) to the bottom edge
    // =================================================================
    int big_n = N / 2;  // 12 for 24×24
    int big_x = 0;
    int big_y = N / 2;  // 12 for 24×24
    Action big_rot = {big_x, big_y, big_n};

    apply_rotation(big_rot, table_new);
    all_actions.push_back(big_rot);

    cout << "BIG ROTATION: CW " << big_n << "x" << big_n
         << " at (" << big_x << "," << big_y << ")\n";
    cout << "Column moved to bottom edge!\n\n";

    cout << "========================================\n";
    cout << "  Round 1 RESULT:\n";
    cout << "  Total Rotations so far: " << all_actions.size() << "\n";
    cout << "========================================\n\n";
    cout << "Grid after big rotation:\n";
    print_grid_with_targets(table_new);

    // =================================================================
    // ROUND 2: Build second column at cols 10-11 going upward
    // Ban bottom rows (22-23) so beam search doesn't break them
    // The L-shape: bottom rows + vertical column
    // =================================================================
    cout << "\n===== ROUND 2: Build column above bottom rows =====\n";

    // Reset table_check to clear Round 1's dynamic locks
    table_check.assign(N, vector<bool>(N, false));

    // Ban bottom 2 rows that were matched in round 1
    int ban_row1 = N - 2;  // 22
    int ban_row2 = N - 1;  // 23
    for (int c = 0; c < N / 2; c++) {
        table_check[ban_row1][c] = true;
        table_check[ban_row2][c] = true;
    }
    cout << "Banned rows " << ban_row1 << "-" << ban_row2
         << ", cols 0-" << (N / 2 - 1) << "\n";

     // Rebuild target pairs: same columns, 10 rows above banned area
    // Column at cols 10-11, from row 21 down to row 12 (10 pairs)
    // These 10 + the 2 from bottom = 12 total column height
    tp_tq_table.clear();
    rot_actions_table.clear();
    int r2_bot = ban_row1 - 1;  // 21
    int r2_top = N / 2;         // 12 (same as round 1 top)
    ROW_TOP = r2_top;
    ROW_BOT = r2_bot;

    for (int row = r2_bot; row >= r2_top; row--) {
        pair<int,int> tp2 = {row, COL_LEFT};
        pair<int,int> tq2 = {row, COL_RIGHT};
        tp_tq_table.push_back({tp2, tq2});
        rot_actions_table.push_back({});
    }
    int total_targets2 = (int)tp_tq_table.size();
    cout << "Column cols " << COL_LEFT << "-" << COL_RIGHT
         << ", rows " << r2_top << "-" << r2_bot
         << " (" << total_targets2 << " new pairs, +2 existing = 12 total)\n";

    // Generate candidate moves that avoid banned cells
    rebuild_ban_prefix();
    auto all_candidates2 = generate_candidate_moves();
    // Filter out moves that touch banned cells
    vector<Action> candidate_moves2;
    for (auto& mv : all_candidates2) {
        if (!has_ban(mv.x, mv.y, mv.n))
            candidate_moves2.push_back(mv);
    }
    int initial2 = count_stacked_matches(table_new);
    cout << "Initial stacked: " << initial2 << "/" << total_targets2
         << "  Candidates: " << candidate_moves2.size()
         << " (filtered from " << all_candidates2.size() << ")\n";

    // Beam search for round 2
    const int BEAM_WIDTH2 = 350;
    const int MAX_DEPTH2 = 50;

    vector<BeamNode> beam2;
    beam2.push_back({table_new, {}, beam_score(table_new, 0), initial2});
    BeamNode best2 = beam2[0];

    auto t2 = chrono::steady_clock::now();

    for (int depth = 0; depth < MAX_DEPTH2; depth++) {
        auto ms = chrono::duration_cast<chrono::milliseconds>(
            chrono::steady_clock::now() - t2).count();

        if (best2.matches >= total_targets2) {
            cout << "[D" << depth << "] DONE! ops=" << best2.history.size()
                 << " t=" << ms << "ms\n";
            break;
        }

        print_progress(best2.matches, total_targets2, (int)best2.history.size(), ms);
        cout << "  [D" << depth << "] beam=" << beam2.size();

        if (ms > 60000) { cout << " Timeout.\n"; break; }

        // Direct pre-check for round 2
        {
            int next_t = best2.matches;
            if (next_t < total_targets2) {
                auto& [tp2, tq2] = tp_tq_table[next_t];
                Action direct_act;
                int direct_mc = 0;
                long long direct_sc = -1;
                bool found_direct = false;

                rebuild_ban_prefix();
                for (int rn = 2; rn <= N; rn++) {
                    for (int ry = 0; ry <= N - rn; ry++) {
                        for (int rx = 0; rx <= N - rn; rx++) {
                            bool covers = false;
                            if (tp2.first >= ry && tp2.first < ry + rn &&
                                tp2.second >= rx && tp2.second < rx + rn) covers = true;
                            if (tq2.first >= ry && tq2.first < ry + rn &&
                                tq2.second >= rx && tq2.second < rx + rn) covers = true;
                            if (!covers) continue;
                            if (has_ban(rx, ry, rn)) continue;  // don't touch banned!

                            auto temp = best2.grid;
                            apply_rotation(rx, ry, rn, temp);

                            if (temp[tp2.first][tp2.second] != temp[tq2.first][tq2.second])
                                continue;

                            int ns = count_stacked_matches(temp);
                            if (ns <= best2.matches) continue;

                            int mc = ns - best2.matches;
                            long long sc = beam_score(temp, (int)best2.history.size() + 1);
                            int gp = count_global_pairs_grid(temp, N);

                            if (mc > direct_mc || (mc == direct_mc && gp > direct_sc)) {
                                direct_mc = mc;
                                direct_sc = gp;
                                direct_act = {rx, ry, rn};
                                found_direct = true;
                            }
                        }
                    }
                }

                if (found_direct) {
                    auto nh = best2.history;
                    nh.push_back(direct_act);
                    auto ng = best2.grid;
                    apply_rotation(direct_act, ng);
                    int nm = count_stacked_matches(ng);
                    long long sc = beam_score(ng, (int)nh.size());
                    best2 = {ng, nh, sc, nm};

                    beam2.clear();
                    beam2.push_back(best2);

                    cout << " → DIRECT +" << direct_mc
                         << " (now " << nm << "/" << total_targets2 << ")\n";
                    continue;
                }
            }
        }
        cout << "\n";

        vector<BeamNode> next;
        next.reserve(beam2.size() * 20);

        for (auto& node : beam2) {
            if (node.matches >= total_targets2) {
                next.push_back(node);
                continue;
            }
            for (auto& mv : candidate_moves2) {
                // candidate_moves2 already filtered, but double-check
                auto ng = node.grid;
                apply_rotation(mv.x, mv.y, mv.n, ng);

                int nm = count_stacked_matches(ng);
                if (nm < node.matches - 1) continue;

                int nops = (int)node.history.size() + 1;
                long long sc = beam_score(ng, nops);

                auto nh = node.history;
                nh.push_back(mv);
                next.push_back({std::move(ng), std::move(nh), sc, nm});
            }
        }

        if (next.empty()) { cout << "Dead end.\n"; break; }

        sort(next.begin(), next.end(), [](const BeamNode& a, const BeamNode& b) {
            if (a.matches != b.matches) return a.matches > b.matches;
            if (a.score != b.score) return a.score > b.score;
            return a.history.size() < b.history.size();
        });

        vector<BeamNode> kept;
        set<size_t> seen;
        for (auto& nd : next) {
            size_t h = 0;
            for (auto& [tp2, tq2] : tp_tq_table) {
                h ^= std::hash<int>()(nd.grid[tp2.first][tp2.second] * 997 +
                                      nd.grid[tq2.first][tq2.second]);
                h = (h << 7) | (h >> 57);
            }
            if (seen.insert(h).second) {
                if (nd.matches > best2.matches ||
                    (nd.matches == best2.matches && nd.history.size() < best2.history.size()))
                    best2 = nd;
                kept.push_back(std::move(nd));
                if ((int)kept.size() >= BEAM_WIDTH2) break;
            }
        }
        beam2 = std::move(kept);

        // === LOCK-ON-MATCH: ban cells of stacked consecutive pairs ===
        bool new_locks2 = false;
        for (int k = 0; k < best2.matches; k++) {
            auto& [tp2, tq2] = tp_tq_table[k];
            if (!table_check[tp2.first][tp2.second]) {
                table_check[tp2.first][tp2.second] = true;
                table_check[tq2.first][tq2.second] = true;
                new_locks2 = true;
            }
        }
        if (new_locks2) {
            rebuild_ban_prefix();
            // Re-filter candidate moves
            candidate_moves2.clear();
            auto refreshed2 = generate_candidate_moves();
            for (auto& mv : refreshed2) {
                if (!has_ban(mv.x, mv.y, mv.n))
                    candidate_moves2.push_back(mv);
            }
        }
    }

    // Apply round 2 solution
    table_new = best2.grid;
    for (auto& act : best2.history)
        all_actions.push_back(act);

    cout << "\n  Round 2 column: " << best2.matches << "/" << total_targets2
         << " matched, " << best2.history.size() << " ops\n";
    cout << "Grid after round 2 column build:\n";
    print_grid_with_targets(table_new);

    // =================================================================
    // SECOND BIG ROTATION: Move column+bottom to form L-shape
    // CW rotate N/2 × N/2 square at (x=0, y=N/2)
    // - 10 new pairs at cols 10-11, rows 12-21 → bottom rows 22-23
    // - 2 old pairs at rows 22-23 → left cols 0-1
    // = L-shape at bottom-left corner
    // =================================================================
    Action big_rot2 = {0, N / 2, N / 2};
    apply_rotation(big_rot2, table_new);
    all_actions.push_back(big_rot2);

    cout << "\n  BIG ROTATE #2: CW " << (N/2) << "x" << (N/2)
         << " at (0," << (N/2) << ")\n";

    // =================================================================
    // BAN ALL L-shape cells after big rotate #2
    // After CW 12×12 at (0,12):
    //   Old bottom rows (22-23, cols 0-11) → left cols 0-1, rows 12-23
    //   Column (cols 10-11, rows 12-21) → bottom rows 22-23, cols 2-11
    // Combined L-shape at bottom-left corner
    // =================================================================
    table_check.assign(N, vector<bool>(N, false));

    // Left strip: cols 0-1, rows 12-23 (from old bottom rows)
    for (int r = N / 2; r < N; r++) {
        table_check[r][0] = true;
        table_check[r][1] = true;
    }
    // Bottom strip: rows 22-23, cols 2-11 (from column pairs)
    for (int c = 2; c < N / 2; c++) {
        table_check[N - 2][c] = true;
        table_check[N - 1][c] = true;
    }
    cout << "  Banned L-shape: cols 0-1 rows " << (N/2) << "-" << (N-1)
         << " + rows " << (N-2) << "-" << (N-1) << " cols 2-" << (N/2-1) << "\n";

    // =================================================================
    // ROUND 3: Horizontal row at rows 10-11, cols 0-11 (12 pairs)
    // Vertical neighbors: (row 10, col c) == (row 11, col c)
    // Left to right, then big rotate CW at (0,0)
    // =================================================================
    cout << "\n===== ROUND 3: Horizontal row at rows "
         << (N/2-2) << "-" << (N/2-1) << ", cols 0-" << (N/2-1) << " =====\n";

    table_check.assign(N, vector<bool>(N, false));
    // Keep L-shape ban from rounds 1-2
    for (int r = N/2; r < N; r++) { table_check[r][0] = true; table_check[r][1] = true; }
    for (int c = 2; c < N/2; c++) { table_check[N-2][c] = true; table_check[N-1][c] = true; }

    tp_tq_table.clear(); rot_actions_table.clear();
    ROW_TOP = N/2-2; ROW_BOT = N/2-1; COL_LEFT = 0; COL_RIGHT = N/2-1; COL_HEIGHT = N/2;
    for (int col = 0; col < N/2; col++) {
        tp_tq_table.push_back({{N/2-2, col}, {N/2-1, col}});
        rot_actions_table.push_back({});
    }
    int total_targets3 = (int)tp_tq_table.size();

    rebuild_ban_prefix();
    auto all_cands3 = generate_candidate_moves();
    vector<Action> cand3;
    for (auto& mv : all_cands3) if (!has_ban(mv.x, mv.y, mv.n)) cand3.push_back(mv);
    int init3 = count_stacked_matches(table_new);
    cout << "Targets: " << total_targets3 << "  Candidates: " << cand3.size() << "\n";

    vector<BeamNode> beam3; beam3.push_back({table_new, {}, beam_score(table_new, 0), init3});
    BeamNode best3 = beam3[0];
    auto t3 = chrono::steady_clock::now();

    for (int depth = 0; depth < 50; depth++) {
        auto ms = chrono::duration_cast<chrono::milliseconds>(chrono::steady_clock::now()-t3).count();
        if (best3.matches >= total_targets3) { cout << "[D" << depth << "] DONE! ops=" << best3.history.size() << " t=" << ms << "ms\n"; break; }
        print_progress(best3.matches, total_targets3, (int)best3.history.size(), ms);
        cout << "  [D" << depth << "] beam=" << beam3.size();
        if (ms > 60000) { cout << " Timeout.\n"; break; }

        { // Direct check
            int nt = best3.matches;
            if (nt < total_targets3) {
                auto& [tp3,tq3] = tp_tq_table[nt];
                Action da; int dmc=0; long long dsc=-1; bool fd=false;
                rebuild_ban_prefix();
                for (int rn=2;rn<=N;rn++) for (int ry=0;ry<=N-rn;ry++) for (int rx=0;rx<=N-rn;rx++) {
                    bool cov=false;
                    if (tp3.first>=ry&&tp3.first<ry+rn&&tp3.second>=rx&&tp3.second<rx+rn) cov=true;
                    if (tq3.first>=ry&&tq3.first<ry+rn&&tq3.second>=rx&&tq3.second<rx+rn) cov=true;
                    if (!cov) continue; if (has_ban(rx,ry,rn)) continue;
                    auto tmp=best3.grid; apply_rotation(rx,ry,rn,tmp);
                    if (tmp[tp3.first][tp3.second]!=tmp[tq3.first][tq3.second]) continue;
                    int ns=count_stacked_matches(tmp); if (ns<=best3.matches) continue;
                    int mc=ns-best3.matches; long long sc=beam_score(tmp,(int)best3.history.size()+1);
                    if (mc>dmc||(mc==dmc&&sc>dsc)) { dmc=mc; dsc=sc; da={rx,ry,rn}; fd=true; }
                }
                if (fd) {
                    auto nh=best3.history; nh.push_back(da);
                    auto ng=best3.grid; apply_rotation(da,ng);
                    int nm=count_stacked_matches(ng); long long sc=beam_score(ng,(int)nh.size());
                    best3={ng,nh,sc,nm}; beam3.clear(); beam3.push_back(best3);
                    cout << " → DIRECT +" << dmc << " (now " << nm << "/" << total_targets3 << ")\n"; continue;
                }
            }
        }
        cout << "\n";
        vector<BeamNode> next; next.reserve(beam3.size()*20);
        for (auto& node : beam3) {
            if (node.matches>=total_targets3) { next.push_back(node); continue; }
            for (auto& mv : cand3) {
                auto ng=node.grid; apply_rotation(mv.x,mv.y,mv.n,ng);
                int nm=count_stacked_matches(ng); if (nm<node.matches-1) continue;
                auto nh=node.history; nh.push_back(mv);
                long long sc=beam_score(ng,(int)nh.size()); next.push_back({std::move(ng),std::move(nh),sc,nm});
            }
        }
        if (next.empty()) { cout << "Dead end.\n"; break; }
        sort(next.begin(),next.end(),[](const BeamNode&a,const BeamNode&b){
            if(a.matches!=b.matches) return a.matches>b.matches; if(a.score!=b.score) return a.score>b.score; return a.history.size()<b.history.size(); });
        vector<BeamNode> kept; set<size_t> seen;
        for (auto& nd : next) {
            size_t h=0; for (auto&[t,q]:tp_tq_table){h^=std::hash<int>()(nd.grid[t.first][t.second]*997+nd.grid[q.first][q.second]);h=(h<<7)|(h>>57);}
            if (seen.insert(h).second) { if(nd.matches>best3.matches||(nd.matches==best3.matches&&nd.history.size()<best3.history.size())) best3=nd; kept.push_back(std::move(nd)); if((int)kept.size()>=350) break; }
        }
        beam3=std::move(kept);
        // Lock-on-match
        bool nl3=false;
        for(int k=0;k<best3.matches;k++){auto&[t,q]=tp_tq_table[k];if(!table_check[t.first][t.second]){table_check[t.first][t.second]=true;table_check[q.first][q.second]=true;nl3=true;}}
        if(nl3){rebuild_ban_prefix();cand3.clear();auto r3=generate_candidate_moves();for(auto&mv:r3)if(!has_ban(mv.x,mv.y,mv.n))cand3.push_back(mv);}
    }
    table_new=best3.grid; for(auto&a:best3.history) all_actions.push_back(a);
    cout << "\n  Round 3: " << best3.matches << "/" << total_targets3 << " matched, " << best3.history.size() << " ops\n";

    // Big rotate #3
    Action big_rot3={0,0,N/2}; apply_rotation(big_rot3,table_new); all_actions.push_back(big_rot3);
    cout << "  BIG ROTATE #3: CW " << (N/2) << "x" << (N/2) << " at (0,0)\n";

    // =================================================================
    // ROUND 4: Horizontal row at rows 10-11, cols 2-11 (10 pairs)
    // =================================================================
    cout << "\n===== ROUND 4: Horizontal row at rows "
         << (N/2-2) << "-" << (N/2-1) << ", cols 2-" << (N/2-1) << " =====\n";

    table_check.assign(N, vector<bool>(N, false));
    for (int r=N/2;r<N;r++){table_check[r][0]=true;table_check[r][1]=true;}
    for (int c=2;c<N/2;c++){table_check[N-2][c]=true;table_check[N-1][c]=true;}
    for (int r=0;r<N/2;r++){table_check[r][0]=true;table_check[r][1]=true;}

    tp_tq_table.clear(); rot_actions_table.clear();
    ROW_TOP=N/2-2; ROW_BOT=N/2-1; COL_LEFT=2; COL_RIGHT=N/2-1; COL_HEIGHT=N/2;
    for (int col=2;col<N/2;col++) {
        tp_tq_table.push_back({{N/2-2,col},{N/2-1,col}});
        rot_actions_table.push_back({});
    }
    int total_targets4=(int)tp_tq_table.size();

    rebuild_ban_prefix();
    auto all_cands4=generate_candidate_moves();
    vector<Action> cand4;
    for(auto&mv:all_cands4) if(!has_ban(mv.x,mv.y,mv.n)) cand4.push_back(mv);
    int init4=count_stacked_matches(table_new);
    cout << "Targets: " << total_targets4 << "  Candidates: " << cand4.size() << "\n";

    vector<BeamNode> beam4; beam4.push_back({table_new,{},beam_score(table_new,0),init4});
    BeamNode best4=beam4[0]; auto t4=chrono::steady_clock::now();

    for (int depth=0;depth<50;depth++) {
        auto ms=chrono::duration_cast<chrono::milliseconds>(chrono::steady_clock::now()-t4).count();
        if(best4.matches>=total_targets4){cout<<"[D"<<depth<<"] DONE! ops="<<best4.history.size()<<" t="<<ms<<"ms\n";break;}
        print_progress(best4.matches,total_targets4,(int)best4.history.size(),ms);
        cout<<"  [D"<<depth<<"] beam="<<beam4.size();
        if(ms>60000){cout<<" Timeout.\n";break;}
        {int nt=best4.matches;if(nt<total_targets4){
            auto&[tp4,tq4]=tp_tq_table[nt]; Action da;int dmc=0;long long dsc=-1;bool fd=false;
            rebuild_ban_prefix();
            for(int rn=2;rn<=N;rn++)for(int ry=0;ry<=N-rn;ry++)for(int rx=0;rx<=N-rn;rx++){
                bool cov=false;
                if(tp4.first>=ry&&tp4.first<ry+rn&&tp4.second>=rx&&tp4.second<rx+rn)cov=true;
                if(tq4.first>=ry&&tq4.first<ry+rn&&tq4.second>=rx&&tq4.second<rx+rn)cov=true;
                if(!cov)continue;if(has_ban(rx,ry,rn))continue;
                auto tmp=best4.grid;apply_rotation(rx,ry,rn,tmp);
                if(tmp[tp4.first][tp4.second]!=tmp[tq4.first][tq4.second])continue;
                int ns=count_stacked_matches(tmp);if(ns<=best4.matches)continue;
                int mc=ns-best4.matches;long long sc=beam_score(tmp,(int)best4.history.size()+1);
                if(mc>dmc||(mc==dmc&&sc>dsc)){dmc=mc;dsc=sc;da={rx,ry,rn};fd=true;}
            }
            if(fd){auto nh=best4.history;nh.push_back(da);auto ng=best4.grid;apply_rotation(da,ng);
                int nm=count_stacked_matches(ng);long long sc=beam_score(ng,(int)nh.size());
                best4={ng,nh,sc,nm};beam4.clear();beam4.push_back(best4);
                cout<<" → DIRECT +"<<dmc<<" (now "<<nm<<"/"<<total_targets4<<")\n";continue;}
        }}
        cout<<"\n";
        vector<BeamNode> next;next.reserve(beam4.size()*20);
        for(auto&node:beam4){if(node.matches>=total_targets4){next.push_back(node);continue;}
            for(auto&mv:cand4){auto ng=node.grid;apply_rotation(mv.x,mv.y,mv.n,ng);
                int nm=count_stacked_matches(ng);if(nm<node.matches-1)continue;
                auto nh=node.history;nh.push_back(mv);
                long long sc=beam_score(ng,(int)nh.size()); next.push_back({std::move(ng),std::move(nh),sc,nm});}}
        if(next.empty()){cout<<"Dead end.\n";break;}
        sort(next.begin(),next.end(),[](const BeamNode&a,const BeamNode&b){
            if(a.matches!=b.matches)return a.matches>b.matches;if(a.score!=b.score)return a.score>b.score;return a.history.size()<b.history.size();});
        vector<BeamNode> kept;set<size_t> seen;
        for(auto&nd:next){size_t h=0;for(auto&[t,q]:tp_tq_table){h^=std::hash<int>()(nd.grid[t.first][t.second]*997+nd.grid[q.first][q.second]);h=(h<<7)|(h>>57);}
            if(seen.insert(h).second){if(nd.matches>best4.matches||(nd.matches==best4.matches&&nd.history.size()<best4.history.size()))best4=nd;kept.push_back(std::move(nd));if((int)kept.size()>=350)break;}}
        beam4=std::move(kept);
        bool nl4=false;for(int k=0;k<best4.matches;k++){auto&[t,q]=tp_tq_table[k];if(!table_check[t.first][t.second]){table_check[t.first][t.second]=true;table_check[q.first][q.second]=true;nl4=true;}}
        if(nl4){rebuild_ban_prefix();cand4.clear();auto r4=generate_candidate_moves();for(auto&mv:r4)if(!has_ban(mv.x,mv.y,mv.n))cand4.push_back(mv);}
    }
    table_new=best4.grid;for(auto&a:best4.history)all_actions.push_back(a);
    cout<<"\n  Round 4: "<<best4.matches<<"/"<<total_targets4<<" matched, "<<best4.history.size()<<" ops\n";

    // Big rotate #4
    Action big_rot4={0,0,N/2};apply_rotation(big_rot4,table_new);all_actions.push_back(big_rot4);
    cout<<"  BIG ROTATE #4: CW "<<(N/2)<<"x"<<(N/2)<<" at (0,0)\n";

    // =================================================================
    // ROUND 5: Column at cols 12-13, rows 0-11 (12 pairs, bottom-to-top)
    // =================================================================
    cout << "\n===== ROUND 5: Column at cols " << (N/2) << "-" << (N/2+1) << ", rows 0-" << (N/2-1) << " =====\n";

    table_check.assign(N,vector<bool>(N,false));
    for(int r=0;r<N;r++){table_check[r][0]=true;table_check[r][1]=true;}
    for(int c=2;c<N/2;c++){table_check[N-2][c]=true;table_check[N-1][c]=true;}
    for(int c=2;c<N/2;c++){table_check[0][c]=true;table_check[1][c]=true;}

    tp_tq_table.clear();rot_actions_table.clear();
    COL_LEFT=N/2;COL_RIGHT=N/2+1;COL_HEIGHT=N/2;ROW_BOT=N/2-1;ROW_TOP=0;
    for(int row=ROW_TOP;row<=ROW_BOT;row++){
        tp_tq_table.push_back({{row,COL_LEFT},{row,COL_RIGHT}});
        rot_actions_table.push_back({});
    }
    int total_targets5=(int)tp_tq_table.size();

    rebuild_ban_prefix();
    auto all_cands5=generate_candidate_moves();
    vector<Action> cand5;
    for(auto&mv:all_cands5) if(!has_ban(mv.x,mv.y,mv.n)) cand5.push_back(mv);
    int init5=count_stacked_matches(table_new);
    cout<<"Targets: "<<total_targets5<<"  Candidates: "<<cand5.size()<<"\n";

    vector<BeamNode> beam5;beam5.push_back({table_new,{},beam_score(table_new,0),init5});
    BeamNode best5=beam5[0];auto t5=chrono::steady_clock::now();

    for(int depth=0;depth<50;depth++){
        auto ms=chrono::duration_cast<chrono::milliseconds>(chrono::steady_clock::now()-t5).count();
        if(best5.matches>=total_targets5){cout<<"[D"<<depth<<"] DONE! ops="<<best5.history.size()<<" t="<<ms<<"ms\n";break;}
        print_progress(best5.matches,total_targets5,(int)best5.history.size(),ms);
        cout<<"  [D"<<depth<<"] beam="<<beam5.size();
        if(ms>60000){cout<<" Timeout.\n";break;}
        {int nt=best5.matches;if(nt<total_targets5){
            auto&[tp5,tq5]=tp_tq_table[nt];Action da;int dmc=0;long long dsc=-1;bool fd=false;
            rebuild_ban_prefix();
            for(int rn=2;rn<=N;rn++)for(int ry=0;ry<=N-rn;ry++)for(int rx=0;rx<=N-rn;rx++){
                bool cov=false;
                if(tp5.first>=ry&&tp5.first<ry+rn&&tp5.second>=rx&&tp5.second<rx+rn)cov=true;
                if(tq5.first>=ry&&tq5.first<ry+rn&&tq5.second>=rx&&tq5.second<rx+rn)cov=true;
                if(!cov)continue;if(has_ban(rx,ry,rn))continue;
                auto tmp=best5.grid;apply_rotation(rx,ry,rn,tmp);
                if(tmp[tp5.first][tp5.second]!=tmp[tq5.first][tq5.second])continue;
                int ns=count_stacked_matches(tmp);if(ns<=best5.matches)continue;
                int mc=ns-best5.matches;long long sc=beam_score(tmp,(int)best5.history.size()+1);
                if(mc>dmc||(mc==dmc&&sc>dsc)){dmc=mc;dsc=sc;da={rx,ry,rn};fd=true;}
            }
            if(fd){auto nh=best5.history;nh.push_back(da);auto ng=best5.grid;apply_rotation(da,ng);
                int nm=count_stacked_matches(ng);long long sc=beam_score(ng,(int)nh.size());
                best5={ng,nh,sc,nm};beam5.clear();beam5.push_back(best5);
                cout<<" → DIRECT +"<<dmc<<" (now "<<nm<<"/"<<total_targets5<<")\n";continue;}
        }}
        cout<<"\n";
        vector<BeamNode> next;next.reserve(beam5.size()*20);
        for(auto&node:beam5){if(node.matches>=total_targets5){next.push_back(node);continue;}
            for(auto&mv:cand5){auto ng=node.grid;apply_rotation(mv.x,mv.y,mv.n,ng);
                int nm=count_stacked_matches(ng);if(nm<node.matches-1)continue;
                auto nh=node.history;nh.push_back(mv);
                long long sc=beam_score(ng,(int)nh.size()); next.push_back({std::move(ng),std::move(nh),sc,nm});}}
        if(next.empty()){cout<<"Dead end.\n";break;}
        sort(next.begin(),next.end(),[](const BeamNode&a,const BeamNode&b){
            if(a.matches!=b.matches)return a.matches>b.matches;if(a.score!=b.score)return a.score>b.score;return a.history.size()<b.history.size();});
        vector<BeamNode> kept;set<size_t> seen;
        for(auto&nd:next){size_t h=0;for(auto&[t,q]:tp_tq_table){h^=std::hash<int>()(nd.grid[t.first][t.second]*997+nd.grid[q.first][q.second]);h=(h<<7)|(h>>57);}
            if(seen.insert(h).second){if(nd.matches>best5.matches||(nd.matches==best5.matches&&nd.history.size()<best5.history.size()))best5=nd;kept.push_back(std::move(nd));if((int)kept.size()>=300)break;}}
        beam5=std::move(kept);
        bool nl5=false;for(int k=0;k<best5.matches;k++){auto&[t,q]=tp_tq_table[k];if(!table_check[t.first][t.second]){table_check[t.first][t.second]=true;table_check[q.first][q.second]=true;nl5=true;}}
        if(nl5){rebuild_ban_prefix();cand5.clear();auto r5=generate_candidate_moves();for(auto&mv:r5)if(!has_ban(mv.x,mv.y,mv.n))cand5.push_back(mv);}
    }
    table_new=best5.grid;for(auto&a:best5.history)all_actions.push_back(a);
    cout<<"\n  Round 5: "<<best5.matches<<"/"<<total_targets5<<" matched, "<<best5.history.size()<<" ops\n";

    // Big rotate #5
    Action big_rot5={N/2,0,N/2};apply_rotation(big_rot5,table_new);all_actions.push_back(big_rot5);
    cout<<"  BIG ROTATE #5: CW "<<(N/2)<<"x"<<(N/2)<<" at ("<<(N/2)<<",0)\n";

    // =================================================================
    // ROUND 6: Column at cols 12-13, rows 2-11 (10 pairs, bottom-to-top)
    // =================================================================
    cout << "\n===== ROUND 6: Column at cols " << (N/2) << "-" << (N/2+1) << ", rows 2-" << (N/2-1) << " =====\n";

    table_check.assign(N,vector<bool>(N,false));
    for(int r=0;r<N;r++){table_check[r][0]=true;table_check[r][1]=true;}
    for(int c=2;c<N/2;c++){table_check[N-2][c]=true;table_check[N-1][c]=true;}
    for(int c=2;c<N/2;c++){table_check[0][c]=true;table_check[1][c]=true;}
    for(int c=N/2;c<N;c++){table_check[0][c]=true;table_check[1][c]=true;}

    tp_tq_table.clear();rot_actions_table.clear();
    COL_LEFT=N/2;COL_RIGHT=N/2+1;COL_HEIGHT=N/2;ROW_BOT=N/2-1;ROW_TOP=2;
    for(int row=ROW_TOP;row<=ROW_BOT;row++){
        tp_tq_table.push_back({{row,COL_LEFT},{row,COL_RIGHT}});
        rot_actions_table.push_back({});
    }
    int total_targets6=(int)tp_tq_table.size();

    rebuild_ban_prefix();
    auto all_cands6=generate_candidate_moves();
    vector<Action> cand6;
    for(auto&mv:all_cands6) if(!has_ban(mv.x,mv.y,mv.n)) cand6.push_back(mv);
    int init6=count_stacked_matches(table_new);
    cout<<"Targets: "<<total_targets6<<"  Candidates: "<<cand6.size()<<"\n";

    vector<BeamNode> beam6;beam6.push_back({table_new,{},beam_score(table_new,0),init6});
    BeamNode best6=beam6[0];auto t6=chrono::steady_clock::now();

    for(int depth=0;depth<50;depth++){
        auto ms=chrono::duration_cast<chrono::milliseconds>(chrono::steady_clock::now()-t6).count();
        if(best6.matches>=total_targets6){cout<<"[D"<<depth<<"] DONE! ops="<<best6.history.size()<<" t="<<ms<<"ms\n";break;}
        print_progress(best6.matches,total_targets6,(int)best6.history.size(),ms);
        cout<<"  [D"<<depth<<"] beam="<<beam6.size();
        if(ms>60000){cout<<" Timeout.\n";break;}
        {int nt=best6.matches;if(nt<total_targets6){
            auto&[tp6,tq6]=tp_tq_table[nt];Action da;int dmc=0;long long dsc=-1;bool fd=false;
            rebuild_ban_prefix();
            for(int rn=2;rn<=N;rn++)for(int ry=0;ry<=N-rn;ry++)for(int rx=0;rx<=N-rn;rx++){
                bool cov=false;
                if(tp6.first>=ry&&tp6.first<ry+rn&&tp6.second>=rx&&tp6.second<rx+rn)cov=true;
                if(tq6.first>=ry&&tq6.first<ry+rn&&tq6.second>=rx&&tq6.second<rx+rn)cov=true;
                if(!cov)continue;if(has_ban(rx,ry,rn))continue;
                auto tmp=best6.grid;apply_rotation(rx,ry,rn,tmp);
                if(tmp[tp6.first][tp6.second]!=tmp[tq6.first][tq6.second])continue;
                int ns=count_stacked_matches(tmp);if(ns<=best6.matches)continue;
                int mc=ns-best6.matches;long long sc=beam_score(tmp,(int)best6.history.size()+1);
                if(mc>dmc||(mc==dmc&&sc>dsc)){dmc=mc;dsc=sc;da={rx,ry,rn};fd=true;}
            }
            if(fd){auto nh=best6.history;nh.push_back(da);auto ng=best6.grid;apply_rotation(da,ng);
                int nm=count_stacked_matches(ng);long long sc=beam_score(ng,(int)nh.size());
                best6={ng,nh,sc,nm};beam6.clear();beam6.push_back(best6);
                cout<<" → DIRECT +"<<dmc<<" (now "<<nm<<"/"<<total_targets6<<")\n";continue;}
        }}
        cout<<"\n";
        vector<BeamNode> next;next.reserve(beam6.size()*20);
        for(auto&node:beam6){if(node.matches>=total_targets6){next.push_back(node);continue;}
            for(auto&mv:cand6){auto ng=node.grid;apply_rotation(mv.x,mv.y,mv.n,ng);
                int nm=count_stacked_matches(ng);if(nm<node.matches-1)continue;
                auto nh=node.history;nh.push_back(mv);
                long long sc=beam_score(ng,(int)nh.size()); next.push_back({std::move(ng),std::move(nh),sc,nm});}}
        if(next.empty()){cout<<"Dead end.\n";break;}
        sort(next.begin(),next.end(),[](const BeamNode&a,const BeamNode&b){
            if(a.matches!=b.matches)return a.matches>b.matches;if(a.score!=b.score)return a.score>b.score;return a.history.size()<b.history.size();});
        vector<BeamNode> kept;set<size_t> seen;
        for(auto&nd:next){size_t h=0;for(auto&[t,q]:tp_tq_table){h^=std::hash<int>()(nd.grid[t.first][t.second]*997+nd.grid[q.first][q.second]);h=(h<<7)|(h>>57);}
            if(seen.insert(h).second){if(nd.matches>best6.matches||(nd.matches==best6.matches&&nd.history.size()<best6.history.size()))best6=nd;kept.push_back(std::move(nd));if((int)kept.size()>=350)break;}}
        beam6=std::move(kept);
        bool nl6=false;for(int k=0;k<best6.matches;k++){auto&[t,q]=tp_tq_table[k];if(!table_check[t.first][t.second]){table_check[t.first][t.second]=true;table_check[q.first][q.second]=true;nl6=true;}}
        if(nl6){rebuild_ban_prefix();cand6.clear();auto r6=generate_candidate_moves();for(auto&mv:r6)if(!has_ban(mv.x,mv.y,mv.n))cand6.push_back(mv);}
    }
    table_new=best6.grid;for(auto&a:best6.history)all_actions.push_back(a);
    cout<<"\n  Round 6: "<<best6.matches<<"/"<<total_targets6<<" matched, "<<best6.history.size()<<" ops\n";

    // Big rotate #6
    Action big_rot6={N/2,0,N/2};apply_rotation(big_rot6,table_new);all_actions.push_back(big_rot6);
    cout<<"  BIG ROTATE #6: CW "<<(N/2)<<"x"<<(N/2)<<" at ("<<(N/2)<<",0)\n";

    // =================================================================
    // ROUND 7: Horizontal row at rows N/2 to N/2+1, cols N/2 to N-1
    // Vertical pairs: (row N/2, col c) == (row N/2+1, col c)
    // Right-to-left stacking, then big rotate CW at (N/2, N/2)
    // =================================================================
    cout << "\n===== ROUND 7: Horizontal row at rows "
         << (N/2) << "-" << (N/2+1) << ", cols " << (N/2) << "-" << (N-1) << " =====\n";

    table_check.assign(N,vector<bool>(N,false));
    // Ban left edge (cols 0-1, all rows)
    for(int r=0;r<N;r++){table_check[r][0]=true;table_check[r][1]=true;}
    // Ban right edge top half (cols N-2 to N-1, rows 0 to N/2-1)
    for(int r=0;r<N/2;r++){table_check[r][N-2]=true;table_check[r][N-1]=true;}
    // Ban top rows (rows 0-1, cols 2 to N-3)
    for(int c=2;c<N-2;c++){table_check[0][c]=true;table_check[1][c]=true;}
    // Ban bottom rows left half (rows N-2 to N-1, cols 2 to N/2-1)
    for(int c=2;c<N/2;c++){table_check[N-2][c]=true;table_check[N-1][c]=true;}

    tp_tq_table.clear();rot_actions_table.clear();
    ROW_TOP=N/2;ROW_BOT=N/2+1;COL_LEFT=N/2;COL_RIGHT=N-1;COL_HEIGHT=N/2;
    for(int col=N-1;col>=N/2;col--){
        tp_tq_table.push_back({{N/2,col},{N/2+1,col}});
        rot_actions_table.push_back({});
    }
    int total_targets7=(int)tp_tq_table.size();

    rebuild_ban_prefix();
    auto all_cands7=generate_candidate_moves();
    vector<Action> cand7;
    for(auto&mv:all_cands7) if(!has_ban(mv.x,mv.y,mv.n)) cand7.push_back(mv);
    int init7=count_stacked_matches(table_new);
    cout<<"Targets: "<<total_targets7<<"  Candidates: "<<cand7.size()<<"\n";

    vector<BeamNode> beam7;beam7.push_back({table_new,{},beam_score(table_new,0),init7});
    BeamNode best7=beam7[0];auto t7=chrono::steady_clock::now();

    for(int depth=0;depth<50;depth++){
        auto ms=chrono::duration_cast<chrono::milliseconds>(chrono::steady_clock::now()-t7).count();
        if(best7.matches>=total_targets7){cout<<"[D"<<depth<<"] DONE! ops="<<best7.history.size()<<" t="<<ms<<"ms\n";break;}
        print_progress(best7.matches,total_targets7,(int)best7.history.size(),ms);
        cout<<"  [D"<<depth<<"] beam="<<beam7.size();
        if(ms>60000){cout<<" Timeout.\n";break;}
        {int nt=best7.matches;if(nt<total_targets7){
            auto&[tp7,tq7]=tp_tq_table[nt];Action da;int dmc=0;long long dsc=-1;bool fd=false;
            rebuild_ban_prefix();
            for(int rn=2;rn<=N;rn++)for(int ry=0;ry<=N-rn;ry++)for(int rx=0;rx<=N-rn;rx++){
                bool cov=false;
                if(tp7.first>=ry&&tp7.first<ry+rn&&tp7.second>=rx&&tp7.second<rx+rn)cov=true;
                if(tq7.first>=ry&&tq7.first<ry+rn&&tq7.second>=rx&&tq7.second<rx+rn)cov=true;
                if(!cov)continue;if(has_ban(rx,ry,rn))continue;
                auto tmp=best7.grid;apply_rotation(rx,ry,rn,tmp);
                if(tmp[tp7.first][tp7.second]!=tmp[tq7.first][tq7.second])continue;
                int ns=count_stacked_matches(tmp);if(ns<=best7.matches)continue;
                int mc=ns-best7.matches;long long sc=beam_score(tmp,(int)best7.history.size()+1);
                if(mc>dmc||(mc==dmc&&sc>dsc)){dmc=mc;dsc=sc;da={rx,ry,rn};fd=true;}
            }
            if(fd){auto nh=best7.history;nh.push_back(da);auto ng=best7.grid;apply_rotation(da,ng);
                int nm=count_stacked_matches(ng);long long sc=beam_score(ng,(int)nh.size());
                best7={ng,nh,sc,nm};beam7.clear();beam7.push_back(best7);
                cout<<" → DIRECT +"<<dmc<<" (now "<<nm<<"/"<<total_targets7<<")\n";continue;}
        }}
        cout<<"\n";
        vector<BeamNode> next;next.reserve(beam7.size()*20);
        for(auto&node:beam7){if(node.matches>=total_targets7){next.push_back(node);continue;}
            for(auto&mv:cand7){auto ng=node.grid;apply_rotation(mv.x,mv.y,mv.n,ng);
                int nm=count_stacked_matches(ng);if(nm<node.matches-1)continue;
                auto nh=node.history;nh.push_back(mv);
                long long sc=beam_score(ng,(int)nh.size()); next.push_back({std::move(ng),std::move(nh),sc,nm});}}
        if(next.empty()){cout<<"Dead end.\n";break;}
        sort(next.begin(),next.end(),[](const BeamNode&a,const BeamNode&b){
            if(a.matches!=b.matches)return a.matches>b.matches;if(a.score!=b.score)return a.score>b.score;return a.history.size()<b.history.size();});
        vector<BeamNode> kept;set<size_t> seen;
        for(auto&nd:next){size_t h=0;for(auto&[t,q]:tp_tq_table){h^=std::hash<int>()(nd.grid[t.first][t.second]*997+nd.grid[q.first][q.second]);h=(h<<7)|(h>>57);}
            if(seen.insert(h).second){if(nd.matches>best7.matches||(nd.matches==best7.matches&&nd.history.size()<best7.history.size()))best7=nd;kept.push_back(std::move(nd));if((int)kept.size()>=350)break;}}
        beam7=std::move(kept);
        bool nl7=false;for(int k=0;k<best7.matches;k++){auto&[t,q]=tp_tq_table[k];if(!table_check[t.first][t.second]){table_check[t.first][t.second]=true;table_check[q.first][q.second]=true;nl7=true;}}
        if(nl7){rebuild_ban_prefix();cand7.clear();auto r7=generate_candidate_moves();for(auto&mv:r7)if(!has_ban(mv.x,mv.y,mv.n))cand7.push_back(mv);}
    }
    table_new=best7.grid;for(auto&a:best7.history)all_actions.push_back(a);
    cout<<"\n  Round 7: "<<best7.matches<<"/"<<total_targets7<<" matched, "<<best7.history.size()<<" ops\n";

    // Big rotate #7: CW N/2×N/2 at (N/2, N/2)
    Action big_rot7={N/2,N/2,N/2};apply_rotation(big_rot7,table_new);all_actions.push_back(big_rot7);
    cout<<"  BIG ROTATE #7: CW "<<(N/2)<<"x"<<(N/2)<<" at ("<<(N/2)<<","<<(N/2)<<")\n";

    // =================================================================
    // ROUND 8: Horizontal row at rows N/2 to N/2+1, cols N/2 to N-3
    // Right-to-left stacking (10 pairs), then big rotate CW at (N/2, N/2)
    // Cols N-2,N-1 are banned (matched right edge from Round 7)
    // After big rotate #8: row → right cols, old right cols → bottom rows
    // =================================================================
    cout << "\n===== ROUND 8: Horizontal row at rows "
         << (N/2) << "-" << (N/2+1) << ", cols " << (N/2) << "-" << (N-3) << " =====\n";

    table_check.assign(N,vector<bool>(N,false));
    // Ban left edge (cols 0-1, all rows)
    for(int r=0;r<N;r++){table_check[r][0]=true;table_check[r][1]=true;}
    // Ban right edge bottom half (cols N-2 to N-1, rows N/2 to N-1) — from big rotate #7
    for(int r=N/2;r<N;r++){table_check[r][N-2]=true;table_check[r][N-1]=true;}
    // Ban right edge top half (cols N-2 to N-1, rows 0 to N/2-1)
    for(int r=0;r<N/2;r++){table_check[r][N-2]=true;table_check[r][N-1]=true;}
    // Ban top rows (rows 0-1, cols 2 to N-3)
    for(int c=2;c<N-2;c++){table_check[0][c]=true;table_check[1][c]=true;}
    // Ban bottom rows left half (rows N-2 to N-1, cols 2 to N/2-1)
    for(int c=2;c<N/2;c++){table_check[N-2][c]=true;table_check[N-1][c]=true;}

    tp_tq_table.clear();rot_actions_table.clear();
    ROW_TOP=N/2;ROW_BOT=N/2+1;COL_LEFT=N/2;COL_RIGHT=N-3;COL_HEIGHT=N/2;
    for(int col=N-3;col>=N/2;col--){
        tp_tq_table.push_back({{N/2,col},{N/2+1,col}});
        rot_actions_table.push_back({});
    }
    int total_targets8=(int)tp_tq_table.size();

    rebuild_ban_prefix();
    auto all_cands8=generate_candidate_moves();
    vector<Action> cand8;
    for(auto&mv:all_cands8) if(!has_ban(mv.x,mv.y,mv.n)) cand8.push_back(mv);
    int init8=count_stacked_matches(table_new);
    cout<<"Targets: "<<total_targets8<<"  Candidates: "<<cand8.size()<<"\n";

    vector<BeamNode> beam8;beam8.push_back({table_new,{},beam_score(table_new,0),init8});
    BeamNode best8=beam8[0];auto t8=chrono::steady_clock::now();

    for(int depth=0;depth<50;depth++){
        auto ms=chrono::duration_cast<chrono::milliseconds>(chrono::steady_clock::now()-t8).count();
        if(best8.matches>=total_targets8){cout<<"[D"<<depth<<"] DONE! ops="<<best8.history.size()<<" t="<<ms<<"ms\n";break;}
        print_progress(best8.matches,total_targets8,(int)best8.history.size(),ms);
        cout<<"  [D"<<depth<<"] beam="<<beam8.size();
        if(ms>60000){cout<<" Timeout.\n";break;}
        {int nt=best8.matches;if(nt<total_targets8){
            auto&[tp8,tq8]=tp_tq_table[nt];Action da;int dmc=0;long long dsc=-1;bool fd=false;
            rebuild_ban_prefix();
            for(int rn=2;rn<=N;rn++)for(int ry=0;ry<=N-rn;ry++)for(int rx=0;rx<=N-rn;rx++){
                bool cov=false;
                if(tp8.first>=ry&&tp8.first<ry+rn&&tp8.second>=rx&&tp8.second<rx+rn)cov=true;
                if(tq8.first>=ry&&tq8.first<ry+rn&&tq8.second>=rx&&tq8.second<rx+rn)cov=true;
                if(!cov)continue;if(has_ban(rx,ry,rn))continue;
                auto tmp=best8.grid;apply_rotation(rx,ry,rn,tmp);
                if(tmp[tp8.first][tp8.second]!=tmp[tq8.first][tq8.second])continue;
                int ns=count_stacked_matches(tmp);if(ns<=best8.matches)continue;
                int mc=ns-best8.matches;long long sc=beam_score(tmp,(int)best8.history.size()+1);
                if(mc>dmc||(mc==dmc&&sc>dsc)){dmc=mc;dsc=sc;da={rx,ry,rn};fd=true;}
            }
            if(fd){auto nh=best8.history;nh.push_back(da);auto ng=best8.grid;apply_rotation(da,ng);
                int nm=count_stacked_matches(ng);long long sc=beam_score(ng,(int)nh.size());
                best8={ng,nh,sc,nm};beam8.clear();beam8.push_back(best8);
                cout<<" → DIRECT +"<<dmc<<" (now "<<nm<<"/"<<total_targets8<<")\n";continue;}
        }}
        cout<<"\n";
        vector<BeamNode> next;next.reserve(beam8.size()*20);
        for(auto&node:beam8){if(node.matches>=total_targets8){next.push_back(node);continue;}
            for(auto&mv:cand8){auto ng=node.grid;apply_rotation(mv.x,mv.y,mv.n,ng);
                int nm=count_stacked_matches(ng);if(nm<node.matches-1)continue;
                auto nh=node.history;nh.push_back(mv);
                long long sc=beam_score(ng,(int)nh.size()); next.push_back({std::move(ng),std::move(nh),sc,nm});}}
        if(next.empty()){cout<<"Dead end.\n";break;}
        sort(next.begin(),next.end(),[](const BeamNode&a,const BeamNode&b){
            if(a.matches!=b.matches)return a.matches>b.matches;if(a.score!=b.score)return a.score>b.score;return a.history.size()<b.history.size();});
        vector<BeamNode> kept;set<size_t> seen;
        for(auto&nd:next){size_t h=0;for(auto&[t,q]:tp_tq_table){h^=std::hash<int>()(nd.grid[t.first][t.second]*997+nd.grid[q.first][q.second]);h=(h<<7)|(h>>57);}
            if(seen.insert(h).second){if(nd.matches>best8.matches||(nd.matches==best8.matches&&nd.history.size()<best8.history.size()))best8=nd;kept.push_back(std::move(nd));if((int)kept.size()>=350)break;}}
        beam8=std::move(kept);
        bool nl8=false;for(int k=0;k<best8.matches;k++){auto&[t,q]=tp_tq_table[k];if(!table_check[t.first][t.second]){table_check[t.first][t.second]=true;table_check[q.first][q.second]=true;nl8=true;}}
        if(nl8){rebuild_ban_prefix();cand8.clear();auto r8=generate_candidate_moves();for(auto&mv:r8)if(!has_ban(mv.x,mv.y,mv.n))cand8.push_back(mv);}
    }
    table_new=best8.grid;for(auto&a:best8.history)all_actions.push_back(a);
    cout<<"\n  Round 8: "<<best8.matches<<"/"<<total_targets8<<" matched, "<<best8.history.size()<<" ops\n";

    // Big rotate #8: CW N/2×N/2 at (N/2, N/2)
    Action big_rot8={N/2,N/2,N/2};apply_rotation(big_rot8,table_new);all_actions.push_back(big_rot8);
    cout<<"  BIG ROTATE #8: CW "<<(N/2)<<"x"<<(N/2)<<" at ("<<(N/2)<<","<<(N/2)<<")\n";

    // Final ban state after all 8 rounds
    table_check.assign(N,vector<bool>(N,false));
    // Full perimeter is now matched
    for(int r=0;r<N;r++){table_check[r][0]=true;table_check[r][1]=true;}       // left edge
    for(int r=0;r<N;r++){table_check[r][N-2]=true;table_check[r][N-1]=true;}   // right edge
    for(int c=2;c<N-2;c++){table_check[0][c]=true;table_check[1][c]=true;}     // top edge
    for(int c=2;c<N-2;c++){table_check[N-2][c]=true;table_check[N-1][c]=true;} // bottom edge

    cout << "\n========================================\n";
    cout << "  FINAL RESULT (after Round 8):\n";
    cout << "  Round 1: 12-pair column + big rotate (" << (int)best.history.size() << " + 1 ops)\n";
    cout << "  Round 2: 10-pair column + big rotate (" << (int)best2.history.size() << " + 1 ops)\n";
    cout << "  Round 3: " << total_targets3 << "-pair row + big rotate (" << (int)best3.history.size() << " + 1 ops)\n";
    cout << "  Round 4: " << total_targets4 << "-pair row + big rotate (" << (int)best4.history.size() << " + 1 ops)\n";
    cout << "  Round 5: " << total_targets5 << "-pair column + big rotate (" << (int)best5.history.size() << " + 1 ops)\n";
    cout << "  Round 6: " << total_targets6 << "-pair column + big rotate (" << (int)best6.history.size() << " + 1 ops)\n";
    cout << "  Round 7: " << total_targets7 << "-pair row + big rotate (" << (int)best7.history.size() << " + 1 ops)\n";
    cout << "  Round 8: " << total_targets8 << "-pair row + big rotate (" << (int)best8.history.size() << " + 1 ops)\n";
    cout << "  Total Rotations: " << all_actions.size() << "\n";
    cout << "  Adjacency pairs: " << count_pairs() << "\n";
    cout << "========================================\n\n";
    cout << "Grid after Round 8:\n";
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