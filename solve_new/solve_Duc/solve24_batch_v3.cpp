/**
 * Batch Optimized Solver V3 - Layer-based với Pattern Merging
 * 
 * Chiến lược chính dựa trên solve24_first.cpp:
 * 1. Định nghĩa tp_tq_table: thứ tự các cặp vị trí đích cần ghép theo layer
 * 2. Với mỗi cặp mục tiêu (tp, tq): dùng BFS tìm đường xoay
 * 3. Sau khi ghép, xoay rotation batch để "khóa" viền
 * 
 * Tối ưu hóa:
 * - Pattern detection để gộp nhiều pairs cùng lúc
 * - Beam search cho tìm đường tốt nhất
 */

#include <bits/stdc++.h>
#include <omp.h>

using namespace std;

// ============================================================================
// Timer
// ============================================================================
class Timer {
  chrono::high_resolution_clock::time_point t;
public:
  void start() { t = chrono::high_resolution_clock::now(); }
  int now() {
    return chrono::duration_cast<chrono::milliseconds>(
      chrono::high_resolution_clock::now() - t).count();
  }
};

// ============================================================================
// Action - Xoay clockwise khối NxN tại vị trí (ax, ay)
// ============================================================================
class Action {
  int xyn_;
public:
  Action(int x = -1, int y = -1, int n = -1) { xyn_ = x | (y << 8) | (n << 16); }
  
  tuple<int, int, int> decode() const {
    return {xyn_ & 255, (xyn_ >> 8) & 255, (xyn_ >> 16) & 255};
  }
  
  bool operator==(const Action& o) const { return xyn_ == o.xyn_; }
  bool operator<(const Action& o) const { return xyn_ < o.xyn_; }
};

// ============================================================================
// Position
// ============================================================================
struct Pos {
  int y, x;
  Pos(int y = -1, int x = -1) : y(y), x(x) {}
  
  Pos get_pos_after_cw(const Action action) const {
    auto [ax, ay, an] = action.decode();
    if (!(ay <= y && y < ay + an && ax <= x && x < ax + an)) return *this;
    return Pos((x - ax) + ay, (an - 1 - (y - ay)) + ax);
  }
  
  Pos get_pos_after_ccw(const Action action) const {
    auto [ax, ay, an] = action.decode();
    if (!(ay <= y && y < ay + an && ax <= x && x < ax + an)) return *this;
    return Pos((an - 1 - (x - ax)) + ay, (y - ay) + ax);
  }
  
  bool is_in_action(const Action action) const {
    auto [ax, ay, an] = action.decode();
    return ax <= x && x < ax + an && ay <= y && y < ay + an;
  }
  
  int L1dist(const Pos& o) const { return abs(y - o.y) + abs(x - o.x); }
  bool operator==(const Pos& o) const { return y == o.y && x == o.x; }
  bool operator<(const Pos& o) const { return y < o.y || (y == o.y && x < o.x); }
  bool operator>(const Pos& o) const { return o < *this; }
  bool operator!=(const Pos& o) const { return !(*this == o); }
  Pos operator+(const Pos& o) const { return Pos(y + o.y, x + o.x); }
};

// ============================================================================
// Grid rotation (clockwise)
// ============================================================================
inline void cw_grid(vector<vector<int>>& grid, const Action action) {
  auto [lx, ly, n] = action.decode();
  for (int y = 0; y < n; y++) {
    for (int x = y + 1; x < n; x++) {
      swap(grid[y + ly][x + lx], grid[x + ly][y + lx]);
    }
  }
  for (int y = 0; y < n; y++) {
    for (int x = 0; x < n / 2; x++) {
      swap(grid[y + ly][x + lx], grid[y + ly][n - 1 - x + lx]);
    }
  }
}

// ============================================================================
// JSON parsing
// ============================================================================
string read_file_content(const string& path) {
  ifstream f(path);
  if (!f) { cerr << "Cannot open " << path << endl; exit(1); }
  return string((istreambuf_iterator<char>(f)), istreambuf_iterator<char>());
}

void write_file(const string& path, const string& content) {
  ofstream f(path);
  if (!f) { cerr << "Cannot write " << path << endl; exit(1); }
  f << content;
}

int parse_int(const string& json, const string& key) {
  size_t pos = json.find("\"" + key + "\"");
  if (pos == string::npos) return -1;
  pos = json.find(":", pos);
  if (pos == string::npos) return -1;
  while (pos < json.size() && !isdigit(json[pos]) && json[pos] != '-') pos++;
  return stoi(json.substr(pos));
}

vector<vector<int>> parse_grid(const string& json, const string& key) {
  vector<vector<int>> grid;
  size_t pos = json.find("\"" + key + "\"");
  if (pos == string::npos) return grid;
  pos = json.find("[", pos);
  if (pos == string::npos) return grid;
  
  while (pos < json.size()) {
    size_t row_start = json.find("[", pos + 1);
    if (row_start == string::npos) break;
    size_t row_end = json.find("]", row_start);
    if (row_end == string::npos) break;
    
    vector<int> row;
    size_t i = row_start + 1;
    while (i < row_end) {
      while (i < row_end && !isdigit(json[i])) i++;
      if (i >= row_end) break;
      int val = 0;
      while (i < row_end && isdigit(json[i])) val = val * 10 + (json[i++] - '0');
      row.push_back(val);
    }
    if (!row.empty()) grid.push_back(row);
    pos = row_end;
    if (json.find("[", pos + 1) > json.find("]", pos + 1)) break;
  }
  return grid;
}

pair<int, vector<vector<int>>> parse_input(const string& json) {
  int n = parse_int(json, "size");
  if (n > 0) {
    auto grid = parse_grid(json, "entities");
    if (!grid.empty()) return {n, grid};
  }
  n = parse_int(json, "n");
  auto grid = parse_grid(json, "start");
  return {n, grid};
}

// ============================================================================
// Global Variables
// ============================================================================
int N;
int TIME_LIMIT;
vector<pair<Pos, Pos>> tp_tq_table;            // Thứ tự các cặp vị trí đích
vector<vector<Action>> rot_actions_table;      // Actions xoay sau mỗi batch
vector<vector<int>> cell_weight;

// BFS cache per thread
thread_local vector<vector<vector<vector<pair<int, Action>>>>> tl_pre_action;

// ============================================================================
// State class
// ============================================================================
struct State {
  int N;
  vector<vector<int>> entity;
  vector<pair<Pos, Pos>> entity_to_poses;
  vector<int> entity_to_confirm_num;
  vector<vector<int>> ban;
  
  int tp_tq_table_id;
  bool is_finished;
  int pair_num;
  vector<Action> history;
  Pos tp, tq;

  State() : N(0), tp_tq_table_id(0), is_finished(true), pair_num(0) {}

  State(const vector<vector<int>>& pgrid) {
    N = pgrid.size();
    entity = pgrid;
    entity_to_poses.assign(N * N / 2, pair<Pos, Pos>());
    entity_to_confirm_num.assign(N * N / 2, 0);
    ban.assign(N, vector<int>(N, 0));
    
    for (int y = 0; y < N; y++) {
      for (int x = 0; x < N; x++) {
        auto& [p1, p2] = entity_to_poses[entity[y][x]];
        if (p1.y == -1) p1 = Pos(y, x);
        else p2 = Pos(y, x);
      }
    }
    
    pair_num = 0;
    for (auto& [p, q] : entity_to_poses) {
      if (p.L1dist(q) == 1) pair_num++;
    }
    
    tp_tq_table_id = 0;
    is_finished = false;
    proceed_to_next_target();
  }

  void reset_sub_grid(const Action action) {
    auto [ax, ay, an] = action.decode();
    for (int y = ay; y < ay + an; y++) {
      for (int x = ax; x < ax + an; x++) {
        auto& [p, q] = entity_to_poses[entity[y][x]];
        if (p.L1dist(q) == 1) pair_num--;
        if (p == Pos(y, x)) p = Pos();
        if (q == Pos(y, x)) q = Pos();
      }
    }
  }

  void set_sub_grid(const Action action) {
    auto [ax, ay, an] = action.decode();
    for (int y = ay; y < ay + an; y++) {
      for (int x = ax; x < ax + an; x++) {
        auto& [p, q] = entity_to_poses[entity[y][x]];
        if (p.y == -1) p = Pos(y, x);
        else if (q.y == -1) q = Pos(y, x);
        if (p.L1dist(q) == 1) pair_num++;
        if (p > q) swap(p, q);
      }
    }
  }

  void advance(const Action action) {
    reset_sub_grid(action);
    cw_grid(entity, action);
    set_sub_grid(action);
  }

  void advance_with_ban(const Action action) {
    reset_sub_grid(action);
    cw_grid(entity, action);
    cw_grid(ban, action);
    set_sub_grid(action);
  }

  void confirm_pos(const Pos& p) {
    int e = entity[p.y][p.x];
    entity_to_confirm_num[e]++;
    ban[p.y][p.x] = 1;
  }

  bool should_skip_current_pair() const {
    if (tp_tq_table_id >= (int)tp_tq_table.size()) return true;
    int e_tp = entity[tp.y][tp.x];
    int e_tq = entity[tq.y][tq.x];
    bool already_banned = ban[tp.y][tp.x] || ban[tq.y][tq.x];
    bool already_confirmed = (e_tp == e_tq) && (entity_to_confirm_num[e_tp] >= 2);
    return already_banned || already_confirmed;
  }

  void proceed_to_next_target() {
    while (tp_tq_table_id < (int)tp_tq_table.size()) {
      tp = tp_tq_table[tp_tq_table_id].first;
      tq = tp_tq_table[tp_tq_table_id].second;
      if (!should_skip_current_pair()) return;
      
      // Apply rot_actions even if skipping
      for (auto action : rot_actions_table[tp_tq_table_id]) {
        advance_with_ban(action);
        history.push_back(action);
      }
      tp_tq_table_id++;
    }
    is_finished = true;
  }

  // BFS to find path bringing entity at tp and tq together
  vector<vector<Action>> bfs_actions(int num) {
    auto check_same = [&](Pos a, Pos b) {
      return entity[a.y][a.x] == entity[b.y][b.x];
    };

    // Initialize thread-local BFS cache
    if ((int)tl_pre_action.size() != N) {
      tl_pre_action.assign(N, vector<vector<vector<pair<int, Action>>>>(
        N, vector<vector<pair<int, Action>>>(
          N, vector<pair<int, Action>>(N))));
    }
    static thread_local int func_cnt = 0;
    func_cnt++;

    // Prefix sum for ban checking
    vector<vector<int>> s(N + 1, vector<int>(N + 1, 0));
    for (int y = 0; y < N; y++)
      for (int x = 0; x < N; x++) 
        s[y + 1][x + 1] = ban[y][x];
    for (int y = 0; y <= N; y++)
      for (int x = 1; x <= N; x++) 
        s[y][x] += s[y][x - 1];
    for (int x = 0; x <= N; x++)
      for (int y = 1; y <= N; y++) 
        s[y][x] += s[y - 1][x];

    auto has_ban = [&](const Action a) {
      auto [ax, ay, an] = a.decode();
      int sum = s[ay + an][ax + an] - s[ay][ax + an] - s[ay + an][ax] + s[ay][ax];
      return sum > 0;
    };

    queue<pair<Pos, Pos>> q;
    tl_pre_action[tp.y][tp.x][tq.y][tq.x].first = func_cnt;
    q.emplace(tp, tq);
    vector<vector<Action>> out;

    if (check_same(tp, tq)) {
      out.emplace_back();
      if ((int)out.size() >= num) return out;
    }

    Timer tm;
    tm.start();

    while (!q.empty()) {
      if (tm.now() > 500 && !out.empty()) return out;
      
      auto [p, r] = q.front();
      q.pop();
      
      for (int x = 0; x < N; x++) {
        for (int y = 0; y < N; y++) {
          for (int n = 2; n <= N; n++) {
            if (x + n > N || y + n > N) break;
            Action a(x, y, n);
            if (has_ban(a)) break;
            
            Pos np = p.get_pos_after_ccw(a);
            Pos nr = r.get_pos_after_ccw(a);
            if (np == p && nr == r) continue;
            
            auto& cell = tl_pre_action[np.y][np.x][nr.y][nr.x];
            if (cell.first < func_cnt) {
              cell.first = func_cnt;
              cell.second = a;
              q.emplace(np, nr);
              
              if (check_same(np, nr)) {
                vector<Action> seq;
                seq.push_back(a);
                Pos wp = p, wq = r;
                while (!(wp == tp && wq == tq)) {
                  Action back = tl_pre_action[wp.y][wp.x][wq.y][wq.x].second;
                  wp = wp.get_pos_after_cw(back);
                  wq = wq.get_pos_after_cw(back);
                  seq.push_back(back);
                }
                out.push_back(seq);
                if ((int)out.size() >= num) return out;
              }
            }
          }
        }
      }
    }
    return out;
  }

  vector<vector<Action>> cand(int num) {
    if (is_finished) return {};
    tp = tp_tq_table[tp_tq_table_id].first;
    tq = tp_tq_table[tp_tq_table_id].second;
    if (should_skip_current_pair()) return {{}};
    return bfs_actions(num);
  }

  void update(vector<Action> actions) {
    if (is_finished) return;
    
    if (!should_skip_current_pair()) {
      for (auto& a : actions) {
        advance(a);
        history.push_back(a);
      }
      assert(entity[tp.y][tp.x] == entity[tq.y][tq.x]);
      confirm_pos(tp);
      confirm_pos(tq);
    }
    
    for (auto action : rot_actions_table[tp_tq_table_id]) {
      advance_with_ban(action);
      history.push_back(action);
    }
    tp_tq_table_id++;
    proceed_to_next_target();
  }

  int count_confirmed_pairs() const {
    int cnt = 0;
    for (int e = 0; e < N * N / 2; e++) {
      if (entity_to_confirm_num[e] >= 2) cnt++;
    }
    return cnt;
  }
};

// ============================================================================
// Weighted score calculation
// ============================================================================
long long calc_weighted_score(const State& st) {
  long long score = 0;
  for (int y = 0; y < st.N; y++) {
    for (int x = 0; x < st.N; x++) {
      if (y + 1 < st.N && st.entity[y][x] == st.entity[y + 1][x]) {
        score += cell_weight[y][x] + cell_weight[y + 1][x];
      }
      if (x + 1 < st.N && st.entity[y][x] == st.entity[y][x + 1]) {
        score += cell_weight[y][x] + cell_weight[y][x + 1];
      }
    }
  }
  return score;
}

// ============================================================================
// Build Batch Table for 24x24 - Exact copy from solve24_first.cpp
// ============================================================================
void build_batch_table_24() {
  tp_tq_table.clear();
  rot_actions_table.clear();

  // Batch 1: columns 0..11, rows 10 & 11
  for (int c = 0; c <= 11; c++) {
    tp_tq_table.emplace_back(Pos(10, c), Pos(11, c));
    rot_actions_table.push_back({});
  }
  rot_actions_table.back() = {Action(0, 0, 12)};
  
  // Batch 1.1: 
  for (int c = 23; c >= 12; c--) {
    tp_tq_table.emplace_back(Pos(c, 10), Pos(c, 11));
    rot_actions_table.push_back({});
  }
  rot_actions_table.back() = {Action(0, 12, 12)};

  // Batch 1.2
  for (int c = 21; c >= 12; c--) {
    tp_tq_table.emplace_back(Pos(c, 10), Pos(c, 11));
    rot_actions_table.push_back({});
  }
  rot_actions_table.back() = {Action(0, 12, 12)};

  // Batch 2:
  for (int c = 23; c >= 12; c--) {
    tp_tq_table.emplace_back(Pos(12, c), Pos(13, c));
    rot_actions_table.push_back({});
  }
  rot_actions_table.back() = {Action(12, 12, 12)};

  // Batch 2.1:
  for (int c = 21; c >= 12; c--) {
    tp_tq_table.emplace_back(Pos(12, c), Pos(13, c));
    rot_actions_table.push_back({});
  }
  rot_actions_table.back() = {Action(12, 12, 12)};

  // Batch 3:
  for (int c = 0; c <= 11; c++) {
    tp_tq_table.emplace_back(Pos(c, 12), Pos(c, 13));
    rot_actions_table.push_back({});
  }
  rot_actions_table.back() = {Action(12, 0, 12)};
  
  // Batch 3.1:
  for (int c = 2; c <= 11; c++) {
    tp_tq_table.emplace_back(Pos(c, 12), Pos(c, 13));
    rot_actions_table.push_back({});
  }
  rot_actions_table.back() = {Action(12, 0, 12)};

  // Batch 4
  for (int c = 2; c <= 11; c++) {
    tp_tq_table.emplace_back(Pos(10, c), Pos(11, c));
    rot_actions_table.push_back({});
  }
  rot_actions_table.back() = {Action(0, 0, 12)};
  
  //-------------------------------------SIZE 10---------------------------------
  // Batch 5
  for (int c = 2; c <= 11; c++) {
    tp_tq_table.emplace_back(Pos(10, c), Pos(11, c));
    rot_actions_table.push_back({});
  }
  rot_actions_table.back() = {Action(2, 2, 10)};

  // Batch 6
  for (int c = 21; c >= 12; c--) {
    tp_tq_table.emplace_back(Pos(c, 10), Pos(c, 11));
    rot_actions_table.push_back({});
  }
  rot_actions_table.back() = {Action(2, 12, 10)};

  // Batch 6.1
  for (int c = 19; c >= 12; c--) {
    tp_tq_table.emplace_back(Pos(c, 10), Pos(c, 11));
    rot_actions_table.push_back({});
  }
  rot_actions_table.back() = {Action(2, 12, 10)};

  // Batch 7:
  for (int c = 21; c >= 12; c--) {
    tp_tq_table.emplace_back(Pos(12, c), Pos(13, c));
    rot_actions_table.push_back({});
  }
  rot_actions_table.back() = {Action(12, 12, 10)};

  // Batch 7.1:
  for (int c = 19; c >= 12; c--) {
    tp_tq_table.emplace_back(Pos(12, c), Pos(13, c));
    rot_actions_table.push_back({});
  }
  rot_actions_table.back() = {Action(12, 12, 10)};

  // Batch 8:
  for (int c = 2; c <= 11; c++) {
    tp_tq_table.emplace_back(Pos(c, 12), Pos(c, 13));
    rot_actions_table.push_back({});
  }
  rot_actions_table.back() = {Action(12, 2, 10)};
  
  // Batch 8.1:
  for (int c = 4; c <= 11; c++) {
    tp_tq_table.emplace_back(Pos(c, 12), Pos(c, 13));
    rot_actions_table.push_back({});
  }
  rot_actions_table.back() = {Action(12, 2, 10)};

  // Batch 9
  for (int c = 4; c <= 11; c++) {
    tp_tq_table.emplace_back(Pos(10, c), Pos(11, c));
    rot_actions_table.push_back({});
  }
  rot_actions_table.back() = {Action(2, 2, 10)};
  
  //--------------------------SIZE 8---------------------------------
  // Batch 5 (size 8)
  for (int c = 4; c <= 11; c++) {
    tp_tq_table.emplace_back(Pos(10, c), Pos(11, c));
    rot_actions_table.push_back({});
  }
  rot_actions_table.back() = {Action(4, 4, 8)};

  // Batch 6 (size 8)
  for (int c = 19; c >= 12; c--) {
    tp_tq_table.emplace_back(Pos(c, 10), Pos(c, 11));
    rot_actions_table.push_back({});
  }
  rot_actions_table.back() = {Action(4, 12, 8)};

  // Batch 6.1 (size 8)
  for (int c = 17; c >= 12; c--) {
    tp_tq_table.emplace_back(Pos(c, 10), Pos(c, 11));
    rot_actions_table.push_back({});
  }
  rot_actions_table.back() = {Action(4, 12, 8)};

  // Batch 7 (size 8):
  for (int c = 19; c >= 12; c--) {
    tp_tq_table.emplace_back(Pos(12, c), Pos(13, c));
    rot_actions_table.push_back({});
  }
  rot_actions_table.back() = {Action(12, 12, 8)};

  // Batch 7.1 (size 8):
  for (int c = 17; c >= 12; c--) {
    tp_tq_table.emplace_back(Pos(12, c), Pos(13, c));
    rot_actions_table.push_back({});
  }
  rot_actions_table.back() = {Action(12, 12, 8)};

  // Batch 8 (size 8):
  for (int c = 4; c <= 11; c++) {
    tp_tq_table.emplace_back(Pos(c, 12), Pos(c, 13));
    rot_actions_table.push_back({});
  }
  rot_actions_table.back() = {Action(12, 4, 8)};
  
  // Batch 8.1 (size 8):
  for (int c = 6; c <= 11; c++) {
    tp_tq_table.emplace_back(Pos(c, 12), Pos(c, 13));
    rot_actions_table.push_back({});
  }
  rot_actions_table.back() = {Action(12, 4, 8)};

  // Batch 9 (size 8)
  for (int c = 6; c <= 11; c++) {
    tp_tq_table.emplace_back(Pos(10, c), Pos(11, c));
    rot_actions_table.push_back({});
  }
  rot_actions_table.back() = {Action(4, 4, 8)};

  assert(tp_tq_table.size() == rot_actions_table.size());
  cout << "Built " << tp_tq_table.size() << " target pairs" << endl;
}

// ============================================================================
// Beam Search
// ============================================================================
struct BeamNode {
  int turn;
  State state;
  long long score;
  
  BeamNode() : turn(0), state(), score(0) {}
  BeamNode(int t, State s, long long sc) : turn(t), state(move(s)), score(sc) {}
};

State beam_search(const State& init_state, int time_limit) {
  Timer total;
  total.start();

  auto priority = [](const BeamNode& n) {
    // Priority: ưu tiên tiến nhanh qua table (table_id cao), ít ops, score cao
    // ops_per_pair = turn / max(1, table_id)
    double ops_per_pair = (double)n.turn / max(1, n.state.tp_tq_table_id + 1);
    double score_bonus = 0.035 * n.score;
    double pair_bonus = 0.5 * n.state.pair_num;
    double pseudo_turn = ops_per_pair * 50 + n.turn - score_bonus - pair_bonus;
    double gap = n.state.tp.L1dist(n.state.tq);
    return make_tuple(pseudo_turn, gap, n.turn, -n.state.tp_tq_table_id);
  };
  
  auto better = [&](const BeamNode& a, const BeamNode& b) {
    return priority(a) < priority(b);
  };

  vector<BeamNode> beam;
  beam.push_back({0, init_state, calc_weighted_score(init_state)});
  State best_state = init_state;

  for (int depth = 0; !beam.empty(); depth++) {
    if (time_limit > 0 && total.now() > time_limit) break;
    
    // Beam width scale với depth
    const int BW = 35 * (10 + depth / 10);
    
    // Prune beam
    int nth = min((int)beam.size(), BW);
    nth_element(beam.begin(), beam.begin() + nth, beam.end(), better);
    beam.resize(nth);

    vector<BeamNode> next;
    next.reserve(beam.size() * 20);

    #pragma omp parallel
    {
      vector<BeamNode> local;
      local.reserve(64);
      
      #pragma omp for schedule(dynamic)
      for (int i = 0; i < (int)beam.size(); i++) {
        auto node = beam[i];
        if (node.state.is_finished) continue;
        
        auto cands = node.state.cand(20);
        for (auto& seq : cands) {
          State ns = node.state;
          ns.update(seq);
          int nt = node.turn + (int)seq.size();
          long long sc = calc_weighted_score(ns);
          local.push_back({nt, move(ns), sc});
        }
      }
      
      #pragma omp critical
      next.insert(next.end(), local.begin(), local.end());
    }

    // Track best state
    for (auto& node : next) {
      if (node.state.tp_tq_table_id > best_state.tp_tq_table_id ||
          (node.state.tp_tq_table_id == best_state.tp_tq_table_id && 
           node.state.pair_num > best_state.pair_num)) {
        best_state = node.state;
      }
    }

    // Prune next
    int keep = min((int)next.size(), BW);
    if (keep > 0) {
      nth_element(next.begin(), next.begin() + keep, next.end(), better);
      next.resize(keep);
    }

    if (depth % 5 == 0) {
      cout << "[DEP " << depth << "] gen=" << next.size() 
           << " pairs=" << best_state.pair_num
           << " confirmed=" << best_state.count_confirmed_pairs()
           << " table_id=" << best_state.tp_tq_table_id << "/" << tp_tq_table.size()
           << " ops=" << best_state.history.size()
           << " elapsed=" << total.now() << "ms" << endl;
    }

    beam.swap(next);
    
    if (best_state.is_finished) break;
  }
  
  return best_state;
}

// ============================================================================
// N12Solver - Center 12x12 beam search
// ============================================================================
namespace N12Solver {
using ll = long long;

static vector<int> opss;

static void michibiki(int x, int y, int r, int E[][24], int N) {
  int tmpfield[24][24];
  for (int i = x; i < x + r; i++) {
    for (int j = y; j < y + r; j++) {
      tmpfield[i][j] = E[i][j];
    }
  }
  for (int i = x; i < x + r; i++) {
    for (int j = y; j < y + r; j++) {
      int dx = i - x;
      int dy = j - y;
      E[i][j] = tmpfield[x + dy][y + r - 1 - dx];
    }
  }
}

static string michibiki(int x, int y, int r, string str, int W, int H) {
  string res = "";
  for (int i = 0; i < W; i++) {
    for (int j = 0; j < H; j++) {
      if (x <= i && i < x + r && y <= j && j < y + r) {
        int dx = i - x;
        int dy = j - y;
        res += str[(x + dy) * H + y + r - 1 - dx];
      } else {
        res += str[i * H + j];
      }
    }
  }
  return res;
}

static void conq(int offx, int offy, int E[][24], int W, int H,
                 bool fast_mode = false) {
  int begin[24][24];
  if (H > 16 || W > 16 || (H * W) % 2 == 1) return;
  int NN = min(H, W);

  const int loop_cap = fast_mode ? 80 : 100;
  int beamW = 3000;
  if (NN <= 8) beamW = fast_mode ? 20000 : 32766;
  else if (NN <= 12) beamW = fast_mode ? 8000 : 12000;
  else if (NN <= 16) beamW = fast_mode ? 6000 : 8000;

  int scoreWeight[24][24];
  int goalScore = 0;
  map<int, int> compQ;
  for (int i = 0; i < W; i++) {
    for (int j = 0; j < H; j++) {
      if (min(i, W - 1 - i) == 0 && min(j, H - 1 - j) == 0)
        scoreWeight[i][j] = 2000;
      else if (min(min(i, W - 1 - i), min(j, H - 1 - j)) == 0)
        scoreWeight[i][j] = ((NN >= 10) ? 3 : 1);
      else if (min(min(i, W - 1 - i), min(j, H - 1 - j)) == 1)
        scoreWeight[i][j] = ((NN >= 10) ? 2 : 1);
      else
        scoreWeight[i][j] = 1;
      goalScore += scoreWeight[i][j];
      begin[i][j] = E[i][j];
      compQ[begin[i][j]] = -1;
    }
  }
  int compCnt = 0;
  auto itr = compQ.begin();
  int exCheck[288] = {0};
  while (itr != compQ.end()) {
    (*itr).second = compCnt;
    exCheck[compCnt] = 2;
    compCnt++;
    itr++;
  }
  if (compQ.size() != static_cast<size_t>(H * W / 2)) return;
  for (int i = 0; i < W; i++) {
    for (int j = 0; j < H; j++) {
      begin[i][j] = compQ[begin[i][j]];
      exCheck[begin[i][j]]--;
      if (exCheck[begin[i][j]] == -1) return;
    }
  }
  unordered_map<string, pair<int, pair<string, int>>> M;
  priority_queue<pair<int, pair<string, int>>> Q;
  string firstField = "";
  for (int i = 0; i < W; i++) {
    for (int j = 0; j < H; j++) {
      firstField += static_cast<char>((begin[i][j]) + 0x30);
    }
  }
  M[firstField] = {0, {"", 0x00FFFFFF}};
  vector<pair<int, string>> B;
  int firstScore = 0;
  for (int i = 0; i < W; i++) {
    for (int j = 0; j < H;) {
      if (i != W - 1) {
        if (begin[i][j] == begin[i + 1][j]) {
          firstScore += scoreWeight[i][j];
          firstScore += scoreWeight[i + 1][j];
        }
      }
      if (j != H - 1 && begin[i][j] == begin[i][j + 1]) {
        firstScore += scoreWeight[i][j];
        firstScore += scoreWeight[i][j + 1];
        j += 2;
      } else {
        j++;
      }
    }
  }
  B.push_back({firstScore, firstField});
  int loop = 0;
  const int beamLvUp_N12[4] = {8000, 8110, 8210, 998244353};
  const int beamWidth_N12[4] = {6000, 14000, 32766, -1};
  const int beamWidth_N12_fast[4] = {4000, 8000, 12000, -1};
  const int* beamWidth_N12_use = fast_mode ? beamWidth_N12_fast : beamWidth_N12;
  int beamLv = -1;
  while (B[B.size() - 1].first != goalScore) {
    if (loop++ >= loop_cap) break;
    if (NN == 12) {
      if (beamLvUp_N12[beamLv + 1] <= B[B.size() - 1].first) {
        beamLv++;
        beamW = beamWidth_N12_use[beamLv];
      }
    }
    priority_queue<pair<int, pair<string, int>>> Qpala[21];
#ifdef _OPENMP
#pragma omp parallel for
#endif
    for (int q = 0; q < static_cast<int>(B.size()); q++) {
      int nowScore = B[q].first;
      string now = B[q].second;
      string F = now;
      for (int r = NN - 1; r >= 2; r--) {
        for (int x = 0; x + r <= W; x++) {
          for (int y = 0; y + r <= H; y++) {
#ifdef _OPENMP
            int th = omp_get_thread_num();
#else
            int th = 0;
#endif
            int delta = 0;
            bool edge = 0;
            if (x != 0) {
              for (int ii = 0; ii < r; ii++) {
                if (F[(x - 1) * H + y + ii] == F[x * H + y + ii]) {
                  delta -= scoreWeight[x - 1][y + ii] + scoreWeight[x][y + ii];
                } else if (F[(x - 1) * H + y + ii] == F[(x + ii) * H + y + r - 1]) {
                  delta += scoreWeight[x - 1][y + ii] + scoreWeight[x][y + ii];
                }
              }
            } else {
              edge = 1;
            }
            if (y != 0) {
              for (int ii = 0; ii < r; ii++) {
                if (F[(x + ii) * H + y - 1] == F[(x + ii) * H + y]) {
                  delta -= scoreWeight[x + ii][y - 1] + scoreWeight[x + ii][y];
                } else if (F[(x + ii) * H + y - 1] == F[x * H + y + r - 1 - ii]) {
                  delta += scoreWeight[x + ii][y - 1] + scoreWeight[x + ii][y];
                }
              }
            } else {
              edge = 1;
            }
            if (x + r != W) {
              for (int ii = 0; ii < r; ii++) {
                if (F[(x + r) * H + y + ii] == F[(x + r - 1) * H + y + ii]) {
                  delta -= scoreWeight[x + r][y + ii] + scoreWeight[x + r - 1][y + ii];
                } else if (F[(x + r) * H + y + ii] == F[(x + ii) * H + y]) {
                  delta += scoreWeight[x + r][y + ii] + scoreWeight[x + r - 1][y + ii];
                }
              }
            } else {
              edge = 1;
            }
            if (y + r != H) {
              for (int ii = 0; ii < r; ii++) {
                if (F[(x + ii) * H + y + r] == F[(x + ii) * H + y + r - 1]) {
                  delta -= scoreWeight[x + ii][y + r] + scoreWeight[x + ii][y + r - 1];
                } else if (F[(x + ii) * H + y + r] == F[(x + r - 1) * H + y + r - 1 - ii]) {
                  delta += scoreWeight[x + ii][y + r] + scoreWeight[x + ii][y + r - 1];
                }
              }
            } else {
              edge = 1;
            }
            if (!edge) {
              if (x == 1 || y == 1 || x + r == W - 1 || y + r == H - 1) edge = 1;
            }
            if (edge) {
              for (int j = 0; j < r; j++) {
                if (F[x * H + y + j] == F[(x + 1) * H + y + j] ||
                    (j != 0 && F[x * H + y + j] == F[x * H + y + j - 1]) ||
                    (j != r - 1 && F[x * H + y + j] == F[x * H + y + j + 1])) {
                  delta -= scoreWeight[x][y + j];
                  delta += scoreWeight[x + r - 1 - j][y];
                }
              }
              for (int ii = 1; ii < r - 1; ii++) {
                if (F[(x + ii) * H + y] == F[(x + ii - 1) * H + y] ||
                    F[(x + ii) * H + y] == F[(x + ii + 1) * H + y] ||
                    F[(x + ii) * H + y] == F[(x + ii) * H + y + 1]) {
                  delta -= scoreWeight[x + ii][y];
                  delta += scoreWeight[x + r - 1][y + ii];
                }
                if (F[(x + ii) * H + y + r - 1] == F[(x + ii - 1) * H + y + r - 1] ||
                    F[(x + ii) * H + y + r - 1] == F[(x + ii + 1) * H + y + r - 1] ||
                    F[(x + ii) * H + y + r - 1] == F[(x + ii) * H + y + r - 2]) {
                  delta -= scoreWeight[x + ii][y + r - 1];
                  delta += scoreWeight[x][y + ii];
                }
              }
              for (int j = 0; j < r; j++) {
                if (F[(x + r - 1) * H + y + j] == F[(x + r - 2) * H + y + j] ||
                    (j != 0 && F[(x + r - 1) * H + y + j] == F[(x + r - 1) * H + y + j - 1]) ||
                    (j != r - 1 && F[(x + r - 1) * H + y + j] == F[(x + r - 1) * H + y + j + 1])) {
                  delta -= scoreWeight[x + r - 1][y + j];
                  delta += scoreWeight[x + r - 1 - j][y + r - 1];
                }
              }
              for (int j = 1; j < r - 1; j++) {
                if (F[(x + 1) * H + y + j] == F[x * H + y + j] ||
                    F[(x + 1) * H + y + j] == F[(x + 2) * H + y + j] ||
                    F[(x + 1) * H + y + j] == F[(x + 1) * H + y + j - 1] ||
                    F[(x + 1) * H + y + j] == F[(x + 1) * H + y + j + 1]) {
                  delta -= scoreWeight[x + 1][y + j];
                  delta += scoreWeight[x + r - 1 - j][y + 1];
                }
              }
              for (int ii = 2; ii < r - 2; ii++) {
                if (F[(x + ii) * H + y + 1] == F[(x + ii) * H + y] ||
                    F[(x + ii) * H + y + 1] == F[(x + ii) * H + y + 2] ||
                    F[(x + ii) * H + y + 1] == F[(x + ii - 1) * H + y + 1] ||
                    F[(x + ii) * H + y + 1] == F[(x + ii + 1) * H + y + 1]) {
                  delta -= scoreWeight[x + ii][y + 1];
                  delta += scoreWeight[x + r - 2][y + ii];
                }
                if (F[(x + ii) * H + y + r - 2] == F[(x + ii) * H + y + r - 3] ||
                    F[(x + ii) * H + y + r - 2] == F[(x + ii) * H + y + r - 1] ||
                    F[(x + ii) * H + y + r - 2] == F[(x + ii - 1) * H + y + r - 2] ||
                    F[(x + ii) * H + y + r - 2] == F[(x + ii + 1) * H + y + r - 2]) {
                  delta -= scoreWeight[x + ii][y + r - 2];
                  delta += scoreWeight[x + 1][y + ii];
                }
              }
              for (int j = 1; j < r - 1; j++) {
                if (F[(x + r - 2) * H + y + j] == F[(x + r - 3) * H + y + j] ||
                    F[(x + r - 2) * H + y + j] == F[(x + r - 1) * H + y + j] ||
                    F[(x + r - 2) * H + y + j] == F[(x + r - 2) * H + y + j - 1] ||
                    F[(x + r - 2) * H + y + j] == F[(x + r - 2) * H + y + j + 1]) {
                  delta -= scoreWeight[x + r - 2][y + j];
                  delta += scoreWeight[x + r - 1 - j][y + r - 2];
                }
              }
            }
            if (Qpala[th].size() < static_cast<size_t>(beamW) ||
                -(nowScore + delta) < Qpala[th].top().first) {
              Qpala[th].push({-(nowScore + delta), {now, x * 65536 + y * 256 + r}});
            }
            while (Qpala[th].size() >= static_cast<size_t>(beamW)) {
              Qpala[th].pop();
            }
          }
        }
      }
    }
    B.clear();
    for (int ii = 0; ii < 21; ii++) {
      while (!Qpala[ii].empty()) {
        if (Q.size() < static_cast<size_t>(beamW) ||
            Qpala[ii].top().first < Q.top().first) {
          Q.push(Qpala[ii].top());
        }
        while (Q.size() >= static_cast<size_t>(beamW)) {
          Q.pop();
        }
        Qpala[ii].pop();
      }
    }
    while (!Q.empty()) {
      string F = Q.top().second.first;
      string G = michibiki(Q.top().second.second >> 16, (Q.top().second.second >> 8) & 0xFF,
                           Q.top().second.second & 0xFF, F, W, H);
      if (M.try_emplace(G, make_pair(M[Q.top().second.first].first + 1,
                                     Q.top().second)).second) {
        B.push_back({-Q.top().first, G});
      }
      Q.pop();
    }
  }
  string now = B[B.size() - 1].second;
  stack<int> ST;
  while (now != "") {
    ST.push(M[now].second.second);
    now = M[now].second.first;
  }
  ST.pop();
  while (!ST.empty()) {
    opss.push_back(ST.top() + offx * 65536 + offy * 256);
    ST.pop();
  }
}

static void solveN12(int begin[][24], int NN, bool fast_mode = false) {
  opss.clear();
  if (NN > 12) return;
  int smallField[24][24] = {};
  for (int i = 0; i < NN; ++i) {
    for (int j = 0; j < NN; ++j) {
      smallField[i][j] = begin[i][j];
    }
  }
  conq(0, 0, smallField, NN, NN, fast_mode);
}

// Global beam search for center (works even with incomplete pairs)
vector<Action> solve_center_global(const vector<vector<int>>& grid, int offset, int size) {
  vector<Action> result;
  if (offset < 0 || (int)grid.size() < offset + size) return result;
  
  // Extract center subgrid
  vector<vector<int>> center(size, vector<int>(size));
  for (int y = 0; y < size; y++) {
    for (int x = 0; x < size; x++) {
      center[y][x] = grid[offset + y][offset + x];
    }
  }
  
  // Count initial pairs
  auto count_pairs = [&](const vector<vector<int>>& g) {
    int cnt = 0;
    for (int y = 0; y < size; y++) {
      for (int x = 0; x < size; x++) {
        if (y + 1 < size && g[y][x] == g[y + 1][x]) cnt++;
        if (x + 1 < size && g[y][x] == g[y][x + 1]) cnt++;
      }
    }
    return cnt;
  };
  
  // Calculate weighted score for center
  auto calc_score = [&](const vector<vector<int>>& g) {
    long long score = 0;
    for (int y = 0; y < size; y++) {
      for (int x = 0; x < size; x++) {
        int w = 1;
        int edge = min({y, x, size - 1 - y, size - 1 - x});
        if (edge == 0) w = 5;
        else if (edge == 1) w = 3;
        
        if (y + 1 < size && g[y][x] == g[y + 1][x]) score += w;
        if (x + 1 < size && g[y][x] == g[y][x + 1]) score += w;
      }
    }
    return score;
  };
  
  // Simple greedy with beam search
  struct Node {
    vector<vector<int>> grid;
    vector<Action> ops;
    long long score;
    int pairs;
  };
  
  auto cmp = [](const Node& a, const Node& b) {
    if (a.pairs != b.pairs) return a.pairs > b.pairs;
    if (a.score != b.score) return a.score > b.score;
    return a.ops.size() < b.ops.size();
  };
  
  vector<Node> beam;
  Node init_node;
  init_node.grid = center;
  init_node.score = calc_score(center);
  init_node.pairs = count_pairs(center);
  beam.push_back(init_node);
  
  int target_pairs = size * size / 2;
  cout << "Center global search: initial pairs = " << init_node.pairs << "/" << target_pairs << endl;
  
  Timer tm;
  tm.start();
  const int BEAM_WIDTH = 500;
  const int MAX_DEPTH = 200;
  
  Node best = init_node;
  
  for (int depth = 0; depth < MAX_DEPTH && tm.now() < 30000; depth++) {
    if (beam.empty()) break;
    
    // Check if we're done
    bool all_done = true;
    for (auto& node : beam) {
      if (node.pairs < target_pairs) all_done = false;
      if (node.pairs > best.pairs || 
          (node.pairs == best.pairs && node.score > best.score)) {
        best = node;
      }
    }
    if (all_done) break;
    
    vector<Node> next;
    
    for (auto& node : beam) {
      if (node.pairs >= target_pairs) {
        next.push_back(node);
        continue;
      }
      
      // Try all rotations
      for (int n = 2; n <= size; n++) {
        for (int y = 0; y + n <= size; y++) {
          for (int x = 0; x + n <= size; x++) {
            Node child;
            child.grid = node.grid;
            Action a(x, y, n);
            cw_grid(child.grid, a);
            child.score = calc_score(child.grid);
            child.pairs = count_pairs(child.grid);
            child.ops = node.ops;
            child.ops.emplace_back(x + offset, y + offset, n);
            
            // Only keep if it improves or maintains
            if (child.score >= node.score - 10 || child.pairs > node.pairs) {
              next.push_back(move(child));
            }
          }
        }
      }
    }
    
    // Sort and keep top BEAM_WIDTH
    if ((int)next.size() > BEAM_WIDTH) {
      partial_sort(next.begin(), next.begin() + BEAM_WIDTH, next.end(), cmp);
      next.resize(BEAM_WIDTH);
    }
    
    beam.swap(next);
    
    if (depth % 10 == 0) {
      cout << "  [Depth " << depth << "] beam=" << beam.size() 
           << " best_pairs=" << best.pairs << "/" << target_pairs
           << " best_ops=" << best.ops.size() << endl;
    }
  }
  
  cout << "Center global search done: " << best.pairs << "/" << target_pairs 
       << " pairs with " << best.ops.size() << " ops" << endl;
  
  return best.ops;
}

vector<Action> solve_center12(const vector<vector<int>>& grid, int offset) {
  vector<Action> result;
  if (offset < 0 || (int)grid.size() < offset + 12) return result;
  int center[24][24] = {};
  
  // Check entities in center
  map<int, int> center_entities;
  for (int y = 0; y < 12; ++y) {
    if ((int)grid[offset + y].size() < offset + 12) return {};
    for (int x = 0; x < 12; ++x) {
      center[x][y] = grid[offset + y][offset + x];
      center_entities[grid[offset + y][offset + x]]++;
    }
  }
  
  // Debug: print entity distribution
  int pairs_with_2 = 0, bad_entities = 0;
  for (auto& [e, cnt] : center_entities) {
    if (cnt == 2) pairs_with_2++;
    else bad_entities++;
  }
  cout << "Center 12x12 has " << center_entities.size() << " unique entities, " 
       << pairs_with_2 << " with count=2, " << bad_entities << " with other counts" << endl;
  
  // If all entities appear exactly twice, use N12Solver
  if ((int)center_entities.size() == 72) {
    solveN12(center, 12, false);
    result.reserve(opss.size());
    for (int code : opss) {
      int xx = (code >> 16) + offset;
      int yy = ((code >> 8) & 0xFF) + offset;
      int nn = code & 0xFF;
      result.emplace_back(xx, yy, nn);
    }
    return result;
  }
  
  // Otherwise use global beam search
  cout << "Using global beam search for center..." << endl;
  return solve_center_global(grid, offset, 12);
}

}  // namespace N12Solver

// ============================================================================
// Main Solver
// ============================================================================
void init(int n, int tl) {
  N = n;
  TIME_LIMIT = tl;
  
  cell_weight.assign(N, vector<int>(N, 1));
  for (int y = 0; y < N; y++) {
    for (int x = 0; x < N; x++) {
      int edge = min({y, x, N - 1 - y, N - 1 - x});
      if (edge == 0) cell_weight[y][x] = 5;
      else if (edge == 1) cell_weight[y][x] = 3;
      else cell_weight[y][x] = 1;
    }
  }
}

// ============================================================================
// Main
// ============================================================================
int main(int argc, char* argv[]) {
  if (argc < 3) {
    cerr << "Usage: " << argv[0] << " <input.json> <output.json> [time_limit_ms]" << endl;
    return 1;
  }
  
  int time_limit_ms = 60000;
  if (argc >= 4) time_limit_ms = stoi(argv[3]);
  
  cout << "=== Batch Optimized Solver V3 ===" << endl;
  cout << "Time limit: " << time_limit_ms << "ms" << endl;
  
  // Parse input
  string json = read_file_content(argv[1]);
  auto [n, start] = parse_input(json);
  
  if (n <= 0 || start.empty()) {
    cerr << "Failed to parse input JSON" << endl;
    return 1;
  }
  
  cout << "Grid: " << n << "x" << n << endl;
  
  init(n, time_limit_ms);
  
  if (n == 24) {
    build_batch_table_24();
  } else {
    cerr << "Only 24x24 grid is supported" << endl;
    return 1;
  }
  
  State init_state(start);
  cout << "Initial pairs: " << init_state.pair_num << "/" << (n * n / 2) << endl;
  
  // Run beam search for outer batches
  State result = beam_search(init_state, time_limit_ms);
  
  cout << "\n=== OUTER PHASE RESULT ===" << endl;
  cout << "Pairs: " << result.pair_num << "/" << (n * n / 2) << endl;
  cout << "Confirmed: " << result.count_confirmed_pairs() << endl;
  cout << "Operations: " << result.history.size() << endl;
  cout << "Table progress: " << result.tp_tq_table_id << "/" << tp_tq_table.size() << endl;
  
  // Solve center 12x12
  vector<Action> center_actions;
  if (n == 24) {
    const int offset = (n - 12) / 2;  // offset = 6
    auto center_ops = N12Solver::solve_center12(result.entity, offset);
    center_actions = move(center_ops);
    cout << "\nCenter 12x12 ops: " << center_actions.size() << " (offset " << offset << ")" << endl;
  }
  
  // Merge all operations
  vector<Action> all_ops = result.history;
  for (auto& a : center_actions) {
    all_ops.push_back(a);
  }
  
  // Count final pairs
  auto final_grid = start;
  for (auto& a : all_ops) {
    cw_grid(final_grid, a);
  }
  int final_pairs = 0;
  for (int y = 0; y < n; y++) {
    for (int x = 0; x < n; x++) {
      if (y + 1 < n && final_grid[y][x] == final_grid[y + 1][x]) final_pairs++;
      if (x + 1 < n && final_grid[y][x] == final_grid[y][x + 1]) final_pairs++;
    }
  }
  
  cout << "\n=== FINAL RESULT ===" << endl;
  cout << "Total pairs: " << final_pairs << "/" << (n * n / 2) << endl;
  cout << "Outer ops: " << result.history.size() << endl;
  cout << "Center ops: " << center_actions.size() << endl;
  cout << "Total ops: " << all_ops.size() << endl;
  
  // Write output
  ostringstream oss;
  oss << "{\n  \"n\": " << n << ",\n  \"ops\": [\n";
  for (size_t i = 0; i < all_ops.size(); i++) {
    auto [x, y, s] = all_ops[i].decode();
    oss << "    {\"x\": " << x << ", \"y\": " << y << ", \"n\": " << s << "}";
    if (i + 1 < all_ops.size()) oss << ",";
    oss << "\n";
  }
  oss << "  ]\n}";
  
  write_file(argv[2], oss.str());
  cout << "\nOutput written to: " << argv[2] << endl;
  
  return 0;
}
