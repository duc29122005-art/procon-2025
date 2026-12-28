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
//  Khởi tạo tham số cột — không tạo sẵn danh sách cặp
// =====================================================================
int COL_LEFT, COL_RIGHT;  // cột mục tiêu (giữa bảng) — vertical rounds
int ROW_TOP, ROW_BOT;     // phạm vi hàng — vertical rounds
int COL_HEIGHT;           // chiều cao cột — vertical rounds

// Horizontal round params (Rounds 3 & 4)
int ROW_TOP_H, ROW_BOT_H;  // 2 hàng mục tiêu (giữa bảng)
int COL_L, COL_R;           // phạm vi cột
int ROW_WIDTH;              // chiều rộng hàng (số cặp)
bool IS_HORIZONTAL_ROUND = false;  // flag phân biệt round ngang/dọc

void init_column_params() {
    COL_LEFT = N / 2 - 2;
    COL_RIGHT = N / 2 - 1;
    COL_HEIGHT = N / 2;
    ROW_BOT = N - 1;
    ROW_TOP = N - COL_HEIGHT;

    cout << "Board " << N << "x" << N
         << " | Cot tai cols " << COL_LEFT << "-" << COL_RIGHT
         << ", rows " << ROW_TOP << "-" << ROW_BOT
         << " (cao " << COL_HEIGHT << ")\n";
}

// =====================================================================
//  Chọn cặp ứng viên động — ngang hoặc dọc
// =====================================================================
// Trả về danh sách cặp ứng viên dựa trên trạng thái ban hiện tại
struct CandidatePair {
    pair<int,int> tp, tq;
    bool is_vertical;  // true = cặp dọc
};

vector<CandidatePair> get_next_candidates() {
    vector<CandidatePair> candidates;

    // Tìm hàng thấp nhất (từ dưới lên) có ít nhất 1 ô trống
    for (int row = ROW_BOT; row >= ROW_TOP; row--) {
        bool left_free = !table_check[row][COL_LEFT];
        bool right_free = !table_check[row][COL_RIGHT];

        if (!left_free && !right_free) continue;  // hàng đã đầy

        if (left_free && right_free) {
            // Cả hai ô trống → 2 lựa chọn:
            // 1. Cặp ngang: (row, L)-(row, R)
            candidates.push_back({{row, COL_LEFT}, {row, COL_RIGHT}, false});

            // 2. Cặp dọc đôi (nếu hàng trên còn trong phạm vi và cũng trống)
            if (row - 1 >= ROW_TOP &&
                !table_check[row - 1][COL_LEFT] &&
                !table_check[row - 1][COL_RIGHT]) {
                // Trả về cặp dọc trái trước (cặp phải sẽ giải sau)
                candidates.push_back({{row, COL_LEFT}, {row - 1, COL_LEFT}, true});
            }
        } else if (left_free) {
            // Chỉ trái trống → buộc dọc trái
            if (row - 1 >= ROW_TOP && !table_check[row - 1][COL_LEFT])
                candidates.push_back({{row, COL_LEFT}, {row - 1, COL_LEFT}, true});
        } else {
            // Chỉ phải trống → buộc dọc phải
            if (row - 1 >= ROW_TOP && !table_check[row - 1][COL_RIGHT])
                candidates.push_back({{row, COL_RIGHT}, {row - 1, COL_RIGHT}, true});
        }
        break;  // chỉ xét hàng thấp nhất còn trống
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

// Đếm số hàng đã lấp đầy liên tục từ dưới lên (dùng ban state)
int count_stacked_rows() {
    int cnt = 0;
    for (int row = ROW_BOT; row >= ROW_TOP; row--) {
        if (table_check[row][COL_LEFT] && table_check[row][COL_RIGHT])
            cnt++;
        else
            break;
    }
    return cnt;
}

// Đếm tổng số ô đã ban trong cột
int count_column_filled() {
    int cnt = 0;
    for (int row = ROW_BOT; row >= ROW_TOP; row--) {
        if (table_check[row][COL_LEFT]) cnt++;
        if (table_check[row][COL_RIGHT]) cnt++;
    }
    return cnt;
}

// Score: ưu tiên stacking từ dưới + bonus adjacency
long long beam_score(const vector<vector<int>>& grid, int ops) {
    int stacked = count_stacked_rows();
    long long score = (long long)stacked * 100000;

    // Bonus: adjacency gần hàng chưa lấp tiếp theo
    int next_row = ROW_BOT - stacked;
    if (next_row >= ROW_TOP) {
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

    // Bonus adjacency tổng thể
    for (int y = 0; y < N; y++) {
        for (int x = 0; x < N; x++) {
            if (x + 1 < N && grid[y][x] == grid[y][x + 1]) {
                score += 20;
                if (x == COL_LEFT && x + 1 == COL_RIGHT) score += 100;
                if (abs(x - COL_LEFT) <= 3 || abs(x + 1 - COL_RIGHT) <= 3) score += 40;
            }
            if (y + 1 < N && grid[y][x] == grid[y + 1][x]) {
                score += 20;
                if (x == COL_LEFT || x == COL_RIGHT) score += 80;
                if (abs(x - COL_LEFT) <= 3 || abs(x - COL_RIGHT) <= 3) score += 40;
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

// Tạo các rotation ứng viên chồng lấn vùng cột mục tiêu
vector<Action> generate_candidate_moves() {
    vector<Action> moves;
    const int t_r0 = max(0, ROW_TOP - 2);
    const int t_r1 = min(N - 1, ROW_BOT);
    const int t_c0 = max(0, COL_LEFT - 2);
    const int t_c1 = min(N - 1, COL_RIGHT + 2);

    for (int rn = 2; rn <= N; rn++) {  // cho phép mọi kích thước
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

// =====================================================================
//  Đếm stacked rows linh hoạt (ngang hoặc dọc) trên 1 grid
//  Bắt đầu từ first_free_row đi lên
// =====================================================================
int count_stacked_on_grid(const vector<vector<int>>& grid, int first_free_row) {
    int row = first_free_row;
    int cnt = 0;
    while (row >= ROW_TOP) {
        // Thử ngang
        if (grid[row][COL_LEFT] == grid[row][COL_RIGHT]) {
            cnt++; row--; continue;
        }
        // Thử dọc đôi
        if (row - 1 >= ROW_TOP &&
            grid[row][COL_LEFT] == grid[row - 1][COL_LEFT] &&
            grid[row][COL_RIGHT] == grid[row - 1][COL_RIGHT]) {
            cnt += 2; row -= 2; continue;
        }
        break;
    }
    return cnt;
}

// Đếm tất cả cặp kề nhau trong vùng cột (không cần liên tục)
int count_all_col_pairs(const vector<vector<int>>& grid, int first_free_row) {
    int cnt = 0;
    for (int row = first_free_row; row >= ROW_TOP; row--) {
        if (grid[row][COL_LEFT] == grid[row][COL_RIGHT]) cnt++;
        if (row - 1 >= ROW_TOP) {
            if (grid[row][COL_LEFT] == grid[row - 1][COL_LEFT]) cnt++;
            if (grid[row][COL_RIGHT] == grid[row - 1][COL_RIGHT]) cnt++;
        }
    }
    return cnt;
}

// =====================================================================
//  HORIZONTAL helpers — cho Rounds 3 & 4 (xây ngang từ trái qua phải)
//  "Cột ngang" = 2 hàng ROW_TOP_H và ROW_BOT_H, xếp cặp dọc từ trái→phải
// =====================================================================

// Đếm số cột đã lấp liên tục từ trái qua phải
// Mỗi cột (col) cần: grid[ROW_TOP_H][col] == grid[ROW_BOT_H][col] (cặp dọc)
int count_stacked_on_grid_horizontal(const vector<vector<int>>& grid, int first_free_col) {
    int col = first_free_col;
    int cnt = 0;
    while (col <= COL_R) {
        // Thử cặp dọc (primary): 2 ô trên cùng cột
        if (grid[ROW_TOP_H][col] == grid[ROW_BOT_H][col]) {
            cnt++; col++; continue;
        }
        // Thử cặp ngang đôi (2 cặp ngang liên tiếp trên 2 hàng)
        if (col + 1 <= COL_R &&
            grid[ROW_TOP_H][col] == grid[ROW_TOP_H][col + 1] &&
            grid[ROW_BOT_H][col] == grid[ROW_BOT_H][col + 1]) {
            cnt += 2; col += 2; continue;
        }
        break;
    }
    return cnt;
}

// Đếm tất cả cặp kề trong vùng hàng ngang (không cần liên tục)
int count_all_row_pairs(const vector<vector<int>>& grid, int first_free_col) {
    int cnt = 0;
    for (int col = first_free_col; col <= COL_R; col++) {
        // Cặp dọc (primary)
        if (grid[ROW_TOP_H][col] == grid[ROW_BOT_H][col]) cnt++;
        // Cặp ngang kề
        if (col + 1 <= COL_R) {
            if (grid[ROW_TOP_H][col] == grid[ROW_TOP_H][col + 1]) cnt++;
            if (grid[ROW_BOT_H][col] == grid[ROW_BOT_H][col + 1]) cnt++;
        }
    }
    return cnt;
}

// Đếm số cột đã ban liên tục từ trái qua phải
int count_stacked_cols_h() {
    int cnt = 0;
    for (int col = COL_L; col <= COL_R; col++) {
        if (table_check[ROW_TOP_H][col] && table_check[ROW_BOT_H][col])
            cnt++;
        else
            break;
    }
    return cnt;
}

// Ứng viên cặp tiếp theo (ngang) — tìm cột đầu tiên chưa lấp, từ trái qua phải
struct CandidatePairH {
    pair<int,int> tp, tq;
    bool is_horizontal;  // true = cặp ngang
};

vector<CandidatePairH> get_next_candidates_horizontal() {
    vector<CandidatePairH> candidates;

    for (int col = COL_L; col <= COL_R; col++) {
        bool top_free = !table_check[ROW_TOP_H][col];
        bool bot_free = !table_check[ROW_BOT_H][col];

        if (!top_free && !bot_free) continue;  // cột đã đầy

        if (top_free && bot_free) {
            // Cả hai ô trống → cặp dọc (primary)
            candidates.push_back({{ROW_TOP_H, col}, {ROW_BOT_H, col}, false});

            // Cặp ngang đôi (nếu cột kế còn trống)
            if (col + 1 <= COL_R &&
                !table_check[ROW_TOP_H][col + 1] &&
                !table_check[ROW_BOT_H][col + 1]) {
                candidates.push_back({{ROW_TOP_H, col}, {ROW_TOP_H, col + 1}, true});
            }
        } else if (top_free) {
            if (col + 1 <= COL_R && !table_check[ROW_TOP_H][col + 1])
                candidates.push_back({{ROW_TOP_H, col}, {ROW_TOP_H, col + 1}, true});
        } else {
            if (col + 1 <= COL_R && !table_check[ROW_BOT_H][col + 1])
                candidates.push_back({{ROW_BOT_H, col}, {ROW_BOT_H, col + 1}, true});
        }
        break;  // chỉ xét cột trái nhất còn trống
    }
    return candidates;
}

// Tạo rotation ứng viên chồng lấn vùng hàng ngang mục tiêu
vector<Action> generate_candidate_moves_horizontal() {
    vector<Action> moves;
    const int t_r0 = max(0, ROW_TOP_H - 2);
    const int t_r1 = min(N - 1, ROW_BOT_H + 2);
    const int t_c0 = max(0, COL_L - 2);
    const int t_c1 = min(N - 1, COL_R);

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


// =====================================================================
//  RIGHT-TO-LEFT horizontal helpers — cho Rounds 7 & 8
//  Xây ngang từ COL_R đi sang trái về COL_L
// =====================================================================
bool IS_RIGHT_TO_LEFT = false;

int count_stacked_on_grid_horizontal_rtl(const vector<vector<int>>& grid, int first_free_col) {
    int col = first_free_col;
    int cnt = 0;
    while (col >= COL_L) {
        if (grid[ROW_TOP_H][col] == grid[ROW_BOT_H][col]) {
            cnt++; col--; continue;
        }
        if (col - 1 >= COL_L &&
            grid[ROW_TOP_H][col] == grid[ROW_TOP_H][col - 1] &&
            grid[ROW_BOT_H][col] == grid[ROW_BOT_H][col - 1]) {
            cnt += 2; col -= 2; continue;
        }
        break;
    }
    return cnt;
}

int count_all_row_pairs_rtl(const vector<vector<int>>& grid, int first_free_col) {
    int cnt = 0;
    for (int col = first_free_col; col >= COL_L; col--) {
        if (grid[ROW_TOP_H][col] == grid[ROW_BOT_H][col]) cnt++;
        if (col - 1 >= COL_L) {
            if (grid[ROW_TOP_H][col] == grid[ROW_TOP_H][col - 1]) cnt++;
            if (grid[ROW_BOT_H][col] == grid[ROW_BOT_H][col - 1]) cnt++;
        }
    }
    return cnt;
}

vector<CandidatePairH> get_next_candidates_horizontal_rtl() {
    vector<CandidatePairH> candidates;
    for (int col = COL_R; col >= COL_L; col--) {
        if (table_check[ROW_TOP_H][col] && table_check[ROW_BOT_H][col]) continue;
        pair<int,int> tp = {ROW_TOP_H, col}, tq = {ROW_BOT_H, col};
        candidates.push_back({tp, tq, false});
        if (col - 1 >= COL_L &&
            !table_check[ROW_TOP_H][col - 1] && !table_check[ROW_BOT_H][col - 1]) {
            pair<int,int> tp2 = {ROW_TOP_H, col - 1};
            candidates.push_back({tp, tp2, true});
        }
        break;
    }
    return candidates;
}

// =====================================================================
//  TOP-TO-BOTTOM vertical helpers — cho Rounds 5 & 6
//  Cột dọc xây từ ROW_TOP đi xuống ROW_BOT
// =====================================================================
bool IS_TOP_TO_BOTTOM = false;  // flag phân biệt hướng xây dọc

// Đếm stacked rows từ first_free_row đi XUỐNG
int count_stacked_on_grid_topdown(const vector<vector<int>>& grid, int first_free_row) {
    int row = first_free_row;
    int cnt = 0;
    while (row <= ROW_BOT) {
        // Thử ngang
        if (grid[row][COL_LEFT] == grid[row][COL_RIGHT]) {
            cnt++; row++; continue;
        }
        // Thử dọc đôi
        if (row + 1 <= ROW_BOT &&
            grid[row][COL_LEFT] == grid[row + 1][COL_LEFT] &&
            grid[row][COL_RIGHT] == grid[row + 1][COL_RIGHT]) {
            cnt += 2; row += 2; continue;
        }
        break;
    }
    return cnt;
}

// Đếm tất cả cặp kề trong vùng cột (top-to-bottom, không cần liên tục)
int count_all_col_pairs_topdown(const vector<vector<int>>& grid, int first_free_row) {
    int cnt = 0;
    for (int row = first_free_row; row <= ROW_BOT; row++) {
        if (grid[row][COL_LEFT] == grid[row][COL_RIGHT]) cnt++;
        if (row + 1 <= ROW_BOT) {
            if (grid[row][COL_LEFT] == grid[row + 1][COL_LEFT]) cnt++;
            if (grid[row][COL_RIGHT] == grid[row + 1][COL_RIGHT]) cnt++;
        }
    }
    return cnt;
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

    // Tham số cột chung
    COL_LEFT = N / 2 - 2;
    COL_RIGHT = N / 2 - 1;
    int half = N / 2;

    // Cấu hình từng round
    struct RoundCfg {
        int row_top, row_bot;
        int big_x, big_y;
        bool is_horizontal;
        bool is_top_to_bottom;
        bool is_right_to_left;       // true = xây ngang phải->trái (Rounds 7 & 8)
        int v_col_left, v_col_right;
        int h_row_top, h_row_bot;
        int h_col_l, h_col_r;
        string name;
    };
    vector<RoundCfg> rounds;

    // --- Rounds 1 & 2: Vertical column, bottom-left, big rotation (0, N/2, N/2) ---
    // Round 2 cũng span full N/2 cặp vì 2 cặp đầu đã có sẵn từ big rotation Round 1
    for (int r = 0; r < 2; r++) {
        int col_h = half;
        RoundCfg cfg;
        cfg.row_top = half; cfg.row_bot = half + col_h - 1;
        cfg.big_x = 0; cfg.big_y = half;
        cfg.is_horizontal = false;
        cfg.is_top_to_bottom = false;
        cfg.is_right_to_left = false;
        cfg.v_col_left = COL_LEFT; cfg.v_col_right = COL_RIGHT;
        cfg.h_row_top = 0; cfg.h_row_bot = 0; cfg.h_col_l = 0; cfg.h_col_r = 0;
        cfg.name = "Round " + to_string(r + 1) + " (xay doc " + to_string(col_h)
            + " cap, rows " + to_string(half) + "-" + to_string(half + col_h - 1) + ")";
        rounds.push_back(cfg);
    }

    // --- Rounds 3 & 4: Horizontal row, upper-left, big rotation (0, 0, N/2) ---
    // Round 4 cũng span full N/2 cặp vì 2 cặp đầu đã có sẵn từ big rotation Round 3
    for (int r = 0; r < 2; r++) {
        int row_w = half;
        RoundCfg cfg;
        cfg.row_top = 0; cfg.row_bot = 0;
        cfg.big_x = 0; cfg.big_y = 0;
        cfg.is_horizontal = true;
        cfg.is_top_to_bottom = false;
        cfg.is_right_to_left = false;
        cfg.v_col_left = 0; cfg.v_col_right = 0;
        cfg.h_row_top = half - 2; cfg.h_row_bot = half - 1;
        cfg.h_col_l = 0; cfg.h_col_r = row_w - 1;
        cfg.name = "Round " + to_string(r + 3) + " (xay ngang " + to_string(row_w)
            + " cap, cols 0-" + to_string(row_w - 1) + ")";
        rounds.push_back(cfg);
    }

    // --- Rounds 5 & 6: Vertical column top-to-bottom, upper-right, big rotation (N/2, 0, N/2) ---
    // Cột tại cols N/2, N/2+1, xây từ trên xuống, big rotation ở góc trên phải
    for (int r = 0; r < 2; r++) {
        int col_h = half;  // 12 cặp (Round 6: 2 sẵn + 10 mới)
        RoundCfg cfg;
        cfg.row_top = 0; cfg.row_bot = col_h - 1;  // rows 0..11
        cfg.big_x = half; cfg.big_y = 0;            // big rotation tại (N/2, 0, N/2)
        cfg.is_horizontal = false;
        cfg.is_top_to_bottom = true;
        cfg.is_right_to_left = false;
        cfg.v_col_left = half; cfg.v_col_right = half + 1;  // cols 12, 13
        cfg.h_row_top = 0; cfg.h_row_bot = 0; cfg.h_col_l = 0; cfg.h_col_r = 0;
        cfg.name = "Round " + to_string(r + 5) + " (xay doc top-down " + to_string(col_h)
            + " cap, rows 0-" + to_string(col_h - 1) + ", cols "
            + to_string(half) + "-" + to_string(half + 1) + ")";
        rounds.push_back(cfg);
    }

    // --- Rounds 7 & 8: Horizontal row right-to-left, bottom-right, big rotation (N/2, N/2, N/2) ---
    for (int r = 0; r < 2; r++) {
        int row_w = half;
        RoundCfg cfg;
        cfg.row_top = 0; cfg.row_bot = 0;
        cfg.big_x = half; cfg.big_y = half;
        cfg.is_horizontal = true;
        cfg.is_top_to_bottom = false;
        cfg.is_right_to_left = true;
        cfg.v_col_left = 0; cfg.v_col_right = 0;
        cfg.h_row_top = half; cfg.h_row_bot = half + 1;
        cfg.h_col_l = half; cfg.h_col_r = N - 1;
        cfg.name = "Round " + to_string(r + 7) + " (xay ngang RTL " + to_string(row_w)
            + " cap, cols " + to_string(half) + "-" + to_string(N - 1) + ")";
        rounds.push_back(cfg);
    }
    // Lưu tất cả vùng đã ban qua các round
    struct BanRegion { int r0, r1, c0, c1; };
    vector<BanRegion> all_bans;

    int stacked_rows = 0;
    int stacked_cols = 0;  // cho horizontal rounds

  for (int ri = 0; ri < (int)rounds.size(); ri++) {
    auto& rcfg = rounds[ri];
    IS_HORIZONTAL_ROUND = rcfg.is_horizontal;
    stacked_rows = 0;
    stacked_cols = 0;
    int total_to_stack = 0;

    if (!IS_HORIZONTAL_ROUND) {
        // Vertical round setup
        ROW_TOP = rcfg.row_top;
        ROW_BOT = rcfg.row_bot;
        COL_LEFT = rcfg.v_col_left;
        COL_RIGHT = rcfg.v_col_right;
        IS_TOP_TO_BOTTOM = rcfg.is_top_to_bottom;
        COL_HEIGHT = ROW_BOT - ROW_TOP + 1;
        total_to_stack = COL_HEIGHT;

        // Count pre-existing banned rows in the column (from previous rounds)
        if (!IS_TOP_TO_BOTTOM) {
            for (int row = ROW_BOT; row >= ROW_TOP; row--) {
                if (table_check[row][COL_LEFT] && table_check[row][COL_RIGHT])
                    stacked_rows++;
                else
                    break;
            }
        } else {
            for (int row = ROW_TOP; row <= ROW_BOT; row++) {
                if (table_check[row][COL_LEFT] && table_check[row][COL_RIGHT])
                    stacked_rows++;
                else
                    break;
            }
        }
    } else {
        // Horizontal round setup
        ROW_TOP_H = rcfg.h_row_top;
        ROW_BOT_H = rcfg.h_row_bot;
        COL_L = rcfg.h_col_l;
        COL_R = rcfg.h_col_r;
        IS_RIGHT_TO_LEFT = rcfg.is_right_to_left;
        ROW_WIDTH = COL_R - COL_L + 1;
        total_to_stack = ROW_WIDTH;

        // Count pre-existing banned cols in the row (from previous rounds)
        if (!IS_RIGHT_TO_LEFT) {
            for (int col = COL_L; col <= COL_R; col++) {
                if (table_check[ROW_TOP_H][col] && table_check[ROW_BOT_H][col])
                    stacked_cols++;
                else
                    break;
            }
        } else {
            for (int col = COL_R; col >= COL_L; col--) {
                if (table_check[ROW_TOP_H][col] && table_check[ROW_BOT_H][col])
                    stacked_cols++;
                else
                    break;
            }
        }
    }

    cout << "\n\n============================================================" << endl;
    cout << "  " << rcfg.name << endl;
    if (!IS_HORIZONTAL_ROUND) {
        cout << "  Cot tai cols " << COL_LEFT << "-" << COL_RIGHT
             << ", rows " << ROW_TOP << "-" << ROW_BOT
             << " (cao " << COL_HEIGHT << ")" << endl;
    } else {
        cout << "  Hang tai rows " << ROW_TOP_H << "-" << ROW_BOT_H
             << ", cols " << COL_L << "-" << COL_R
             << " (rong " << ROW_WIDTH << ")" << endl;
    }
    cout << "============================================================" << endl;

    // ================================================================
    //  Ban các hàng/cột đã ghép liên tục
    // ================================================================
    auto ban_stacked = [&]() -> int {
        if (!IS_HORIZONTAL_ROUND) {
            if (!IS_TOP_TO_BOTTOM) {
                // --- VERTICAL bottom-to-top: ban rows từ dưới lên ---
                int first_free = ROW_BOT - stacked_rows;
                int new_st = count_stacked_on_grid(table_new, first_free);
                if (new_st == 0) return 0;
                int row = first_free;
                int remaining = new_st;
                while (remaining > 0 && row >= ROW_TOP) {
                    if (table_new[row][COL_LEFT] == table_new[row][COL_RIGHT]) {
                        confirm_pos({row, COL_LEFT});
                        confirm_pos({row, COL_RIGHT});
                        remaining--; row--;
                    } else {
                        confirm_pos({row, COL_LEFT});
                        confirm_pos({row, COL_RIGHT});
                        confirm_pos({row - 1, COL_LEFT});
                        confirm_pos({row - 1, COL_RIGHT});
                        remaining -= 2; row -= 2;
                    }
                }
                stacked_rows += new_st;
                return new_st;
            } else {
                // --- VERTICAL top-to-bottom: ban rows từ trên xuống ---
                int first_free = ROW_TOP + stacked_rows;
                int new_st = count_stacked_on_grid_topdown(table_new, first_free);
                if (new_st == 0) return 0;
                int row = first_free;
                int remaining = new_st;
                while (remaining > 0 && row <= ROW_BOT) {
                    if (table_new[row][COL_LEFT] == table_new[row][COL_RIGHT]) {
                        confirm_pos({row, COL_LEFT});
                        confirm_pos({row, COL_RIGHT});
                        remaining--; row++;
                    } else {
                        confirm_pos({row, COL_LEFT});
                        confirm_pos({row, COL_RIGHT});
                        confirm_pos({row + 1, COL_LEFT});
                        confirm_pos({row + 1, COL_RIGHT});
                        remaining -= 2; row += 2;
                    }
                }
                stacked_rows += new_st;
                return new_st;
            }
        } else {
            if (!IS_RIGHT_TO_LEFT) {
                // --- HORIZONTAL LTR: ban cols từ trái qua phải ---
                int first_free_col = COL_L + stacked_cols;
                int new_st = count_stacked_on_grid_horizontal(table_new, first_free_col);
                if (new_st == 0) return 0;
                int col = first_free_col;
                int remaining = new_st;
                while (remaining > 0 && col <= COL_R) {
                    if (table_new[ROW_TOP_H][col] == table_new[ROW_BOT_H][col]) {
                        confirm_pos({ROW_TOP_H, col});
                        confirm_pos({ROW_BOT_H, col});
                        remaining--; col++;
                    } else {
                        confirm_pos({ROW_TOP_H, col});
                        confirm_pos({ROW_TOP_H, col + 1});
                        confirm_pos({ROW_BOT_H, col});
                        confirm_pos({ROW_BOT_H, col + 1});
                        remaining -= 2; col += 2;
                    }
                }
                stacked_cols += new_st;
                return new_st;
            } else {
                // --- HORIZONTAL RTL: ban cols từ phải qua trái ---
                int first_free_col = COL_R - stacked_cols;
                int new_st = count_stacked_on_grid_horizontal_rtl(table_new, first_free_col);
                if (new_st == 0) return 0;
                int col = first_free_col;
                int remaining = new_st;
                while (remaining > 0 && col >= COL_L) {
                    if (table_new[ROW_TOP_H][col] == table_new[ROW_BOT_H][col]) {
                        confirm_pos({ROW_TOP_H, col});
                        confirm_pos({ROW_BOT_H, col});
                        remaining--; col--;
                    } else {
                        confirm_pos({ROW_TOP_H, col});
                        confirm_pos({ROW_TOP_H, col - 1});
                        confirm_pos({ROW_BOT_H, col});
                        confirm_pos({ROW_BOT_H, col - 1});
                        remaining -= 2; col -= 2;
                    }
                }
                stacked_cols += new_st;
                return new_st;
            }
        }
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

    // Scoring cho beam search — thưởng mạnh stacked, all_pairs, cặp toàn bảng
    auto beam_score_fn = [&](const vector<vector<int>>& grid, int ops) -> long long {
        long long score = 0;

        if (!IS_HORIZONTAL_ROUND) {
            // --- VERTICAL scoring ---
            int first_free = IS_TOP_TO_BOTTOM
                ? (ROW_TOP + stacked_rows)
                : (ROW_BOT - stacked_rows);
            int st = IS_TOP_TO_BOTTOM
                ? count_stacked_on_grid_topdown(grid, first_free)
                : count_stacked_on_grid(grid, first_free);
            int all_pairs = IS_TOP_TO_BOTTOM
                ? count_all_col_pairs_topdown(grid, first_free)
                : count_all_col_pairs(grid, first_free);
            score = (long long)st * 1000000 + (long long)all_pairs * 100000;

            for (int r = 0; r < N; r++) {
                for (int c = 0; c < N; c++) {
                    if (c + 1 < N && grid[r][c] == grid[r][c + 1]) {
                        int dist = min(abs(c - COL_LEFT), abs(c + 1 - COL_RIGHT));
                        if (dist <= 5) {
                            score += max(1, 200 - dist * 40);
                            if (c == COL_LEFT && c + 1 == COL_RIGHT) score += 500;
                        } else score += 50;
                    }
                    if (r + 1 < N && grid[r][c] == grid[r + 1][c]) {
                        int dist = min(abs(c - COL_LEFT), abs(c - COL_RIGHT));
                        if (dist <= 5) {
                            score += max(1, 200 - dist * 40);
                            if (c == COL_LEFT || c == COL_RIGHT) score += 500;
                        } else score += 50;
                    }
                }
            }
        } else {
            // --- HORIZONTAL scoring ---
            int first_free_col = IS_RIGHT_TO_LEFT
                ? (COL_R - stacked_cols)
                : (COL_L + stacked_cols);
            int st = IS_RIGHT_TO_LEFT
                ? count_stacked_on_grid_horizontal_rtl(grid, first_free_col)
                : count_stacked_on_grid_horizontal(grid, first_free_col);
            int all_pairs = IS_RIGHT_TO_LEFT
                ? count_all_row_pairs_rtl(grid, first_free_col)
                : count_all_row_pairs(grid, first_free_col);
            score = (long long)st * 1000000 + (long long)all_pairs * 100000;

            for (int r = 0; r < N; r++) {
                for (int c = 0; c < N; c++) {
                    // Cặp dọc — primary cho horizontal round
                    if (r + 1 < N && grid[r][c] == grid[r + 1][c]) {
                        int dist = min(abs(r - ROW_TOP_H), abs(r + 1 - ROW_BOT_H));
                        if (dist <= 5) {
                            score += max(1, 200 - dist * 40);
                            if (r == ROW_TOP_H && r + 1 == ROW_BOT_H) score += 500;
                        } else score += 50;
                    }
                    // Cặp ngang
                    if (c + 1 < N && grid[r][c] == grid[r][c + 1]) {
                        int dist = min(abs(r - ROW_TOP_H), abs(r - ROW_BOT_H));
                        if (dist <= 5) {
                            score += max(1, 200 - dist * 40);
                            if (r == ROW_TOP_H || r == ROW_BOT_H) score += 500;
                        } else score += 50;
                    }
                }
            }
        }

        score -= (long long)ops * 300;
        return score;
    };

    // Hash vùng mục tiêu để dedup beam
    auto col_hash = [&](const vector<vector<int>>& grid) -> size_t {
        size_t h = 0;
        if (!IS_HORIZONTAL_ROUND) {
            for (int r = ROW_TOP; r <= ROW_BOT; r++) {
                h ^= hash<int>()(grid[r][COL_LEFT]) + 0x9e3779b9 + (h << 6) + (h >> 2);
                h ^= hash<int>()(grid[r][COL_RIGHT]) + 0x9e3779b9 + (h << 6) + (h >> 2);
            }
        } else {
            for (int c = COL_L; c <= COL_R; c++) {
                h ^= hash<int>()(grid[ROW_TOP_H][c]) + 0x9e3779b9 + (h << 6) + (h >> 2);
                h ^= hash<int>()(grid[ROW_BOT_H][c]) + 0x9e3779b9 + (h << 6) + (h >> 2);
            }
        }
        return h;
    };

    auto get_current_stacked = [&]() -> int {
        return IS_HORIZONTAL_ROUND ? stacked_cols : stacked_rows;
    };

    // Helper: count stacked cho vertical round (tự chọn direction)
    auto count_stacked_v = [&](const vector<vector<int>>& grid, int ff) -> int {
        return IS_TOP_TO_BOTTOM
            ? count_stacked_on_grid_topdown(grid, ff)
            : count_stacked_on_grid(grid, ff);
    };

    // Helper: count stacked cho horizontal round (tự chọn LTR/RTL)
    auto count_stacked_h = [&](const vector<vector<int>>& grid, int ff) -> int {
        return IS_RIGHT_TO_LEFT
            ? count_stacked_on_grid_horizontal_rtl(grid, ff)
            : count_stacked_on_grid_horizontal(grid, ff);
    };

    while (get_current_stacked() < total_to_stack) {
        auto ms = chrono::duration_cast<chrono::milliseconds>(
            chrono::steady_clock::now() - t0).count();
        // no timeout

        int auto_ban = ban_stacked();
        if (auto_ban > 0) {
            cout << "  Auto-ban +" << auto_ban
                 << (IS_HORIZONTAL_ROUND ? " cot" : " hang") << " -> "
                 << get_current_stacked() << "/" << total_to_stack << endl;
        }
        if (get_current_stacked() >= total_to_stack) break;

        int first_free;
        if (IS_HORIZONTAL_ROUND) {
            first_free = IS_RIGHT_TO_LEFT ? (COL_R - stacked_cols) : (COL_L + stacked_cols);
        } else if (IS_TOP_TO_BOTTOM) {
            first_free = ROW_TOP + stacked_rows;
        } else {
            first_free = ROW_BOT - stacked_rows;
        }

        print_progress(get_current_stacked(), total_to_stack, (int)all_actions.size(), ms);
        cout << endl;


        // Tạo moves hợp lệ (không chạm ô ban)
        rebuild_ban_prefix();
        auto all_moves = IS_HORIZONTAL_ROUND
            ? generate_candidate_moves_horizontal()
            : generate_candidate_moves();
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
        //  PHASE 1: "1-op collect" — quét tất cả rotation đơn
        //  Tìm rotation tạo nhiều stacked nhất chỉ với 1 phép xoay
        // ============================================================
        Action best_1op;
        int best_1op_st = 0;
        long long best_1op_score = -1;

        for (auto& move : valid_moves) {
            auto temp = table_new;
            apply_rotation(move, temp);
            int st = IS_HORIZONTAL_ROUND
                ? count_stacked_h(temp, first_free)
                : count_stacked_v(temp, first_free);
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
            cout << "  1-op collect: +" << best_1op_st
                 << (IS_HORIZONTAL_ROUND ? " cot!" : " hang!") << endl;
            apply_rotation(best_1op, table_new);
            apply_rotation_ban(best_1op, table_check);
            all_actions.push_back(best_1op);
            continue;  // ban sẽ xảy ra ở đầu vòng lặp
        }

        // ============================================================
        //  PHASE 2: Beam search khi 1-op không đủ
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
                    long long score = beam_score_fn(new_grid, new_ops);

                    auto new_hist = node.history;
                    new_hist.push_back(move);
                    new_beam.push_back({std::move(new_grid),
                                        std::move(new_hist), score});
                }
            }

            if (new_beam.empty()) break;

            // Sắp xếp theo score giảm dần
            sort(new_beam.begin(), new_beam.end(),
                 [](const BNode& a, const BNode& b) {
                     return a.score > b.score;
                 });

            // Dedup bằng col_hash, giữ top BEAM_WIDTH unique
            vector<BNode> deduped;
            unordered_set<size_t> seen;
            for (auto& node : new_beam) {
                size_t h = col_hash(node.grid);
                if (seen.insert(h).second) {
                    deduped.push_back(std::move(node));
                    if ((int)deduped.size() >= BEAM_WIDTH) break;
                }
            }

            beam = std::move(deduped);

            // Cập nhật best
            if (!beam.empty() && beam[0].score > best_overall.score)
                best_overall = beam[0];

            // Dừng sớm nếu ghép đủ
            int best_st = IS_HORIZONTAL_ROUND
                ? count_stacked_h(beam[0].grid, first_free)
                : count_stacked_v(beam[0].grid, first_free);
            if (get_current_stacked() + best_st >= total_to_stack) {
                cout << "    Depth " << depth + 1 << ": DONE!" << endl;
                break;
            }

            // Theo dõi cải thiện — dừng nếu không cải thiện 3 depth liên tiếp
            int best_st_all = IS_HORIZONTAL_ROUND
                ? count_stacked_h(best_overall.grid, first_free)
                : count_stacked_v(best_overall.grid, first_free);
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

        int gained = IS_HORIZONTAL_ROUND
            ? count_stacked_on_grid_horizontal(best_overall.grid, first_free)
            : count_stacked_v(best_overall.grid, first_free);
        cout << "  => Ket qua beam: +" << gained
             << (IS_HORIZONTAL_ROUND ? " cot, " : " hang, ")
             << best_overall.history.size() << " ops" << endl;

        if (gained > 0) {
            cout << "  Chi tiet tung op:\n";
            auto temp_grid = table_new;
            for (int i = 0; i < (int)best_overall.history.size(); i++) {
                auto& act = best_overall.history[i];
                int before_st = IS_HORIZONTAL_ROUND
                    ? count_stacked_h(temp_grid, first_free)
                    : count_stacked_v(temp_grid, first_free);
                apply_rotation(act, temp_grid);
                int after_st = IS_HORIZONTAL_ROUND
                    ? count_stacked_h(temp_grid, first_free)
                    : count_stacked_v(temp_grid, first_free);
                int area_pairs = IS_HORIZONTAL_ROUND
                    ? (IS_RIGHT_TO_LEFT
                        ? count_all_row_pairs_rtl(temp_grid, first_free)
                        : count_all_row_pairs(temp_grid, first_free))
                    : (IS_TOP_TO_BOTTOM
                        ? count_all_col_pairs_topdown(temp_grid, first_free)
                        : count_all_col_pairs(temp_grid, first_free));
                cout << "    Op " << i + 1 << ": rot(" << act.x << "," << act.y
                     << " " << act.n << "x" << act.n << ") stacked: "
                     << before_st << "->" << after_st
                     << " (+" << (after_st - before_st) << ")"
                     << " area_pairs=" << area_pairs << endl;
            }
            // Áp dụng thực tế
            for (auto& act : best_overall.history) {
                apply_rotation(act, table_new);
                apply_rotation_ban(act, table_check);
                all_actions.push_back(act);
            }
        } else {
            // Beam search không tìm được → fallback pair-by-pair
            cout << "  Beam khong cai thien → fallback pair-by-pair" << endl;

            // Fallback: chọn candidates tùy theo round type
            pair<int,int> fb_tp, fb_tq;
            bool has_fallback_pair = false;
            if (!IS_HORIZONTAL_ROUND) {
                auto candidates = get_next_candidates();
                if (!candidates.empty()) {
                    fb_tp = candidates[0].tp;
                    fb_tq = candidates[0].tq;
                    has_fallback_pair = true;
                }
            } else {
                auto candidates = IS_RIGHT_TO_LEFT
                    ? get_next_candidates_horizontal_rtl()
                    : get_next_candidates_horizontal();
                if (!candidates.empty()) {
                    fb_tp = candidates[0].tp;
                    fb_tq = candidates[0].tq;
                    has_fallback_pair = true;
                }
            }
            if (!has_fallback_pair) break;

            cout << "    Pair: (" << fb_tp.first << "," << fb_tp.second
                 << ")-(" << fb_tq.first << "," << fb_tq.second << ") ";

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
                        if (fb_tp.first >= ry && fb_tp.first < ry + rn &&
                            fb_tp.second >= rx && fb_tp.second < rx + rn) covers = true;
                        if (fb_tq.first >= ry && fb_tq.first < ry + rn &&
                            fb_tq.second >= rx && fb_tq.second < rx + rn) covers = true;
                        if (!covers) continue;
                        if (has_ban(rx, ry, rn)) continue;
                        auto temp = table_new;
                        apply_rotation(rx, ry, rn, temp);
                        if (temp[fb_tp.first][fb_tp.second] !=
                            temp[fb_tq.first][fb_tq.second]) continue;
                        int st = IS_HORIZONTAL_ROUND
                            ? count_stacked_h(temp, first_free)
                            : count_stacked_v(temp, first_free);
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
                auto results = bfs_japan(fb_tp, fb_tq, 5);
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

    // Ban cuối cùng của round này
    ban_stacked();

    // ================================================================
    //  BIG ROTATION: Xoay N/2 x N/2 để đưa cột/hàng ra viền ngoài
    // ================================================================
    bool round_done = IS_HORIZONTAL_ROUND
        ? (stacked_cols >= ROW_WIDTH)
        : (stacked_rows >= COL_HEIGHT);

    if (round_done) {
        Action big_rot = {rcfg.big_x, rcfg.big_y, half};
        int sx = rcfg.big_x, sy = rcfg.big_y;
        int ban_r0, ban_r1, ban_c0, ban_c1;

        if (!IS_HORIZONTAL_ROUND) {
            // Vertical round: cột ở dc=COL_LEFT-sx, COL_RIGHT-sx → sau CW thành rows
            ban_r0 = sy + (COL_LEFT - sx);
            ban_r1 = sy + (COL_RIGHT - sx);
            ban_c0 = sx + (half - COL_HEIGHT);
            ban_c1 = sx + half - 1;
        } else {
            // Horizontal round: hàng ở dr=ROW_TOP_H-sy, ROW_BOT_H-sy → sau CW
            // CW: (dr, dc) → (dc, n-1-dr)
            // Hàng nằm ở dr=ROW_TOP_H-sy và ROW_BOT_H-sy, dc=COL_L-sx..COL_R-sx
            // Sau CW: new_dr = dc (= COL_L-sx..COL_R-sx)
            //         new_dc = half-1-dr
            int dr0 = ROW_TOP_H - sy;  // row nhỏ hơn
            int dr1 = ROW_BOT_H - sy;  // row lớn hơn
            int dc0 = COL_L - sx;
            int dc1 = COL_R - sx;
            // Sau CW: rows = sy + dc0 .. sy + dc1
            //         cols = sx + (half-1-dr1) .. sx + (half-1-dr0)
            ban_r0 = sy + dc0;
            ban_r1 = sy + dc1;
            ban_c0 = sx + (half - 1 - dr1);
            ban_c1 = sx + (half - 1 - dr0);
        }

        cout << "\n  BIG ROTATION: rot(" << sx << "," << sy
             << " " << half << "x" << half
             << ") -> vien moi tai rows " << ban_r0 << "-" << ban_r1
             << ", cols " << ban_c0 << "-" << ban_c1 << endl;

        // Transform existing ban regions that overlap with the rotation area
        // CW rotation: (dr, dc) -> (dc, n-1-dr)
        // Rectangle (r0,r1,c0,c1) in rotation (sx,sy,n) ->
        //   new_rows = [sy+dc0, sy+dc1], new_cols = [sx+(n-1-dr1), sx+(n-1-dr0)]
        for (auto& b : all_bans) {
            // Check if ban region is inside the rotation area
            if (b.r0 >= sy && b.r1 < sy + half &&
                b.c0 >= sx && b.c1 < sx + half) {
                int dr0 = b.r0 - sy, dr1 = b.r1 - sy;
                int dc0 = b.c0 - sx, dc1 = b.c1 - sx;
                b.r0 = sy + dc0;
                b.r1 = sy + dc1;
                b.c0 = sx + (half - 1 - dr1);
                b.c1 = sx + (half - 1 - dr0);
                cout << "    Ban cu -> rotated to rows " << b.r0 << "-" << b.r1
                     << ", cols " << b.c0 << "-" << b.c1 << endl;
            }
        }

        apply_rotation(big_rot, table_new);
        all_actions.push_back(big_rot);

        // Add new ban region
        all_bans.push_back({ban_r0, ban_r1, ban_c0, ban_c1});

        // Reset ban and re-apply ALL ban regions
        table_check.assign(N, vector<bool>(N, false));
        for (auto& b : all_bans)
            for (int r = b.r0; r <= b.r1; r++)
                for (int c = b.c0; c <= b.c1; c++)
                    table_check[r][c] = true;

        cout << "  Ban: KHOA " << all_bans.size() << " vung vien"
             << " | MO KHOA toan bo vi tri cu" << endl;
    }

    auto ms_round = chrono::duration_cast<chrono::milliseconds>(
        chrono::steady_clock::now() - t0).count();
    cout << "\n  " << rcfg.name << " hoan thanh: "
         << get_current_stacked() << "/" << total_to_stack
         << (IS_HORIZONTAL_ROUND ? " cot, " : " hang, ")
         << all_actions.size() << " ops, " << ms_round << "ms" << endl;

  } // end for round

    // ================================================================
    //  KET QUA TONG
    // ================================================================
    auto ms_total = chrono::duration_cast<chrono::milliseconds>(
        chrono::steady_clock::now() - t0).count();

    cout << "\n\n========================================" << endl;
    cout << "  KET QUA TONG:" << endl;
    cout << "  So phep xoay: " << all_actions.size() << endl;
    cout << "  Tong cap ke: " << count_pairs() << endl;
    cout << "  Vung vien da xay: " << all_bans.size() << " vung" << endl;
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