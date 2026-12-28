#include <algorithm>
#include <array>
#include <atomic>
#include <cassert>
#include <chrono>
#include <cctype>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <queue>
#include <set>
#include <stack>
#include <string>
#include <thread>
#include <tuple>
#include <utility>
#include <unordered_map>
#include <vector>

#ifdef _OPENMP
#include <omp.h>
#endif

// Action ----------------------------------------------------------------------
class Action {
  int xyn_;

 public:
  Action(int x = -1, int y = -1, int n = -1) { xyn_ = x | (y << 8) | (n << 16); }

  std::tuple<int, int, int> decode() const {
    return {xyn_ & 255, (xyn_ >> 8) & 255, (xyn_ >> 16) & 255};
  }

  auto operator<=>(const Action&) const = default;
};

inline void cw_grid(std::vector<std::vector<int>>& grid, const Action action) {
  auto [lx, ly, n] = action.decode();
  for (int y = 0; y < n; y++) {
    for (int x = y + 1; x < n; x++) {
      std::swap(grid[y + ly][x + lx], grid[x + ly][y + lx]);
    }
  }
  for (int y = 0; y < n; y++) {
    for (int x = 0; x < n / 2; x++) {
      std::swap(grid[y + ly][x + lx], grid[y + ly][n - 1 - x + lx]);
    }
  }
}

// Pos -------------------------------------------------------------------------
struct Pos {
  int y, x;
  Pos(int y = -1, int x = -1) : y(y), x(x) {}

  Pos get_pos_after_cw(const Action action) const {
    auto [x, y, n] = action.decode();
    Pos t = Pos(this->y, this->x);
    if (y <= this->y && this->y < y + n && x <= this->x && this->x < x + n) {
      t.y = (this->x - x) + y;
      t.x = (n - 1 - (this->y - y)) + x;
    }
    return t;
  }

  Pos get_pos_after_ccw(const Action action) const {
    const auto [x, y, n] = action.decode();
    Pos t = Pos(this->y, this->x);
    if (y <= this->y && this->y < y + n && x <= this->x && this->x < x + n) {
      t.y = (n - 1 - (this->x - x)) + y;
      t.x = (this->y - y) + x;
    }
    return t;
  }

  bool is_in_action(const Action action) const {
    auto [x, y, n] = action.decode();
    return x <= this->x && this->x < x + n && y <= this->y && this->y < y + n;
  }

  Pos up() const { return Pos(y - 1, x); }
  Pos down() const { return Pos(y + 1, x); }
  Pos left() const { return Pos(y, x - 1); }
  Pos right() const { return Pos(y, x + 1); }

  int L1dist(const Pos& q) const {
    int dy = y - q.y;
    int dx = x - q.x;
    return std::abs(dy) + std::abs(dx);
  }
  Pos operator+(const Pos& other) const { return Pos(y + other.y, x + other.x); }
  auto operator<=>(const Pos& other) const = default;
};

// Timer -----------------------------------------------------------------------
class Timer {
  std::chrono::steady_clock::time_point start_time;

 public:
  Timer() { start(); }
  void start() { start_time = std::chrono::steady_clock::now(); }
  int now() const {
    auto end_time = std::chrono::steady_clock::now();
    auto duration = end_time - start_time;
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(duration);
    return static_cast<int>(ms.count());
  }
};

// Hungarian Algorithm for optimal assignment ----------------------------------
class HungarianAlgorithm {
 public:
  // Solve assignment problem: cost[i][j] = cost to assign item i to job j
  // Returns: assignment[i] = j (assign item i to job j)
  static std::vector<int> solve(const std::vector<std::vector<double>>& cost) {
    int n = cost.size();
    if (n == 0) return {};
    
    std::vector<std::vector<double>> c = cost;
    std::vector<double> u(n + 1), v(n + 1);
    std::vector<int> p(n + 1), way(n + 1);
    
    for (int i = 1; i <= n; ++i) {
      p[0] = i;
      int j0 = 0;
      std::vector<double> minv(n + 1, 1e18);
      std::vector<bool> used(n + 1, false);
      
      do {
        used[j0] = true;
        int i0 = p[j0], j1 = 0;
        double delta = 1e18;
        
        for (int j = 1; j <= n; ++j) {
          if (!used[j]) {
            double cur = c[i0 - 1][j - 1] - u[i0] - v[j];
            if (cur < minv[j]) {
              minv[j] = cur;
              way[j] = j0;
            }
            if (minv[j] < delta) {
              delta = minv[j];
              j1 = j;
            }
          }
        }
        
        for (int j = 0; j <= n; ++j) {
          if (used[j]) {
            u[p[j]] += delta;
            v[j] -= delta;
          } else {
            minv[j] -= delta;
          }
        }
        j0 = j1;
      } while (p[j0] != 0);
      
      do {
        int j1 = way[j0];
        p[j0] = p[j1];
        j0 = j1;
      } while (j0);
    }
    
    std::vector<int> assignment(n);
    for (int j = 1; j <= n; ++j) {
      if (p[j] != 0) assignment[p[j] - 1] = j - 1;
    }
    return assignment;
  }
};

// Pair Assignment Cost Estimator ---------------------------------------------
struct PairAssignmentCost {
  int N;
  
  PairAssignmentCost(int n) : N(n) {}
  
  int get_layer(Pos p) const {
    return std::min({p.y, p.x, N - 1 - p.y, N - 1 - p.x});
  }
  
  bool in_same_quadrant(Pos a, Pos b) const {
    return (a.y < N/2) == (b.y < N/2) && (a.x < N/2) == (b.x < N/2);
  }
  
  // Estimate cost to move a pair from current positions to target positions
  double estimate_cost(Pos current_p, Pos current_q, Pos target_p, Pos target_q) const {
    double cost = 0.0;
    
    // 1. Manhattan distance heuristic
    int dist_p = current_p.L1dist(target_p);
    int dist_q = current_q.L1dist(target_q);
    cost += (dist_p + dist_q) * 2.0;
    
    // 2. Layer crossing penalty
    int layer_current_p = get_layer(current_p);
    int layer_current_q = get_layer(current_q);
    int layer_target_p = get_layer(target_p);
    int layer_target_q = get_layer(target_q);
    
    int layer_diff = std::abs(layer_current_p - layer_target_p) + 
                     std::abs(layer_current_q - layer_target_q);
    cost += layer_diff * 8.0;
    
    // 3. Quadrant crossing penalty
    if (!in_same_quadrant(current_p, target_p) || 
        !in_same_quadrant(current_q, target_q)) {
      cost += 15.0;
    }
    
    // 4. Pair separation penalty (if they're far apart)
    int current_pair_dist = current_p.L1dist(current_q);
    int target_pair_dist = target_p.L1dist(target_q);
    if (current_pair_dist > 4) {
      cost += current_pair_dist * 3.0;
    }
    
    // 5. Edge position bonus (easier to manipulate)
    if (layer_target_p <= 2 || layer_target_q <= 2) {
      cost -= 5.0;
    }
    
    return cost;
  }
};

// Connectivity Analyzer -------------------------------------------------------
struct ConnectivityAnalyzer {
  int N;
  
  ConnectivityAnalyzer(int n) : N(n) {}
  
  // Evaluate connectivity/batch potential of a target position within a sequence
  double evaluate_batch_potential(
      const std::vector<std::pair<Pos, Pos>>& target_positions,
      int idx) const {
    
    if (idx < 0 || idx >= (int)target_positions.size()) return 0.0;
    
    auto [tp, tq] = target_positions[idx];
    bool is_vertical = (tp.x == tq.x);
    double score = 0.0;
    
    // Count how many consecutive pairs have same orientation and are adjacent
    int batch_size = 1;
    int consecutive = 0;
    
    for (int i = idx + 1; i < (int)target_positions.size() && consecutive < 12; i++) {
      auto [np, nq] = target_positions[i];
      bool next_vertical = (np.x == nq.x);
      
      if (is_vertical == next_vertical) {
        if (is_vertical) {
          // Same column, adjacent rows
          if (tp.x == np.x && std::abs(tp.y - np.y) <= 2) {
            batch_size++;
            consecutive++;
            tp = np;
          } else {
            break;
          }
        } else {
          // Same row, adjacent columns
          if (tp.y == np.y && std::abs(tp.x - np.x) <= 2) {
            batch_size++;
            consecutive++;
            tp = np;
          } else {
            break;
          }
        }
      } else {
        break;
      }
    }
    
    // Higher batch size = higher potential for rotation optimization
    score += batch_size * 25.0;
    
    // Bonus for positions that can form blocks
    if (batch_size >= 4) score += 50.0;
    if (batch_size >= 8) score += 100.0;
    if (batch_size >= 12) score += 200.0;
    
    return score;
  }
  
  // Check if a position is strategic (good for batch rotation)
  bool is_strategic_position(Pos p, Pos q) const {
    int layer_p = std::min({p.y, p.x, N - 1 - p.y, N - 1 - p.x});
    int layer_q = std::min({q.y, q.x, N - 1 - q.y, N - 1 - q.x});
    
    // Positions in outer layers are strategic
    return layer_p <= 3 || layer_q <= 3;
  }
};

// Dynamic Target Position Generator ------------------------------------------
struct DynamicTargetGenerator {
  int N;
  
  DynamicTargetGenerator(int n) : N(n) {}
  
  // Generate candidate target positions using layer-by-layer strategy
  std::vector<std::pair<Pos, Pos>> generate_layer_based_targets() const {
    std::vector<std::pair<Pos, Pos>> targets;
    
    // Build targets layer by layer from outside to inside
    for (int layer = 0; layer < N/2 - 2; layer++) {
      int start = layer;
      int end = N - 1 - layer;
      
      // Top edge (horizontal pairs)
      for (int x = start; x < end; x++) {
        targets.emplace_back(Pos(start, x), Pos(start, x + 1));
      }
      
      // Right edge (vertical pairs)
      for (int y = start; y < end; y++) {
        targets.emplace_back(Pos(y, end), Pos(y + 1, end));
      }
      
      // Bottom edge (horizontal pairs)
      for (int x = end; x > start; x--) {
        targets.emplace_back(Pos(end, x), Pos(end, x - 1));
      }
      
      // Left edge (vertical pairs)
      for (int y = end; y > start; y--) {
        targets.emplace_back(Pos(y, start), Pos(y - 1, start));
      }
    }
    
    return targets;
  }
  
  // Generate optimized targets for 24x24 specifically
  std::vector<std::pair<Pos, Pos>> generate_24x24_optimized_targets() const {
    std::vector<std::pair<Pos, Pos>> targets;
    
    // Strategy: Build vertical/horizontal strips that can be rotated together
    
    // Central cross strips (rows 10-11, 12-13 and columns 10-11, 12-13)
    // Horizontal strip 1: rows 10-11
    for (int x = 0; x < N; x++) {
      targets.emplace_back(Pos(10, x), Pos(11, x));
    }
    
    // Horizontal strip 2: rows 12-13
    for (int x = 0; x < N; x++) {
      targets.emplace_back(Pos(12, x), Pos(13, x));
    }
    
    // Vertical strip 1: columns 10-11
    for (int y = 0; y < N; y++) {
      if (y == 10 || y == 11 || y == 12 || y == 13) continue; // Skip already added
      targets.emplace_back(Pos(y, 10), Pos(y, 11));
    }
    
    // Vertical strip 2: columns 12-13
    for (int y = 0; y < N; y++) {
      if (y == 10 || y == 11 || y == 12 || y == 13) continue;
      targets.emplace_back(Pos(y, 12), Pos(y, 13));
    }
    
    // Fill remaining positions with layer-based strategy
    for (int layer = 0; layer < 5; layer++) {
      int s = layer;
      int e = N - 1 - layer;
      
      for (int x = s; x < e; x++) {
        if (x >= 10 && x <= 13) continue;
        targets.emplace_back(Pos(s, x), Pos(s, x + 1));
        targets.emplace_back(Pos(e, x), Pos(e, x + 1));
      }
      
      for (int y = s + 1; y < e; y++) {
        if (y >= 10 && y <= 13) continue;
        targets.emplace_back(Pos(y, s), Pos(y, s + 1));
        targets.emplace_back(Pos(y, e - 1), Pos(y, e));
      }
    }
    
    return targets;
  }
};

// Minimal JSON parser for this task ------------------------------------------
struct SimpleJsonParser {
  const std::string& s;
  size_t i;
  explicit SimpleJsonParser(const std::string& src, size_t start = 0)
      : s(src), i(start) {}

  void skip_ws() {
    while (i < s.size() && std::isspace(static_cast<unsigned char>(s[i]))) i++;
  }

  bool consume(char c) {
    skip_ws();
    if (i < s.size() && s[i] == c) {
      ++i;
      return true;
    }
    return false;
  }

  bool parse_int(int& out) {
    skip_ws();
    bool neg = false;
    if (i < s.size() && s[i] == '-') {
      neg = true;
      ++i;
    }
    if (i >= s.size() || !std::isdigit(static_cast<unsigned char>(s[i])))
      return false;
    long long v = 0;
    while (i < s.size() && std::isdigit(static_cast<unsigned char>(s[i]))) {
      v = v * 10 + (s[i] - '0');
      ++i;
    }
    out = static_cast<int>(neg ? -v : v);
    return true;
  }

  bool parse_row(std::vector<int>& row) {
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

  bool parse_entities(std::vector<std::vector<int>>& grid) {
    if (!consume('[')) return false;
    skip_ws();
    if (consume(']')) return true;
    while (true) {
      std::vector<int> row;
      if (!parse_row(row)) return false;
      grid.push_back(std::move(row));
      skip_ws();
      if (consume(']')) break;
      if (!consume(',')) return false;
    }
    return true;
  }
};

bool parse_input_json(const std::string& text, int& N,
                      std::vector<std::vector<int>>& grid) {
  size_t size_pos = text.find("\"size\"");
  if (size_pos == std::string::npos) return false;
  size_pos = text.find(':', size_pos);
  if (size_pos == std::string::npos) return false;
  SimpleJsonParser size_parser(text, size_pos + 1);
  if (!size_parser.parse_int(N)) return false;

  size_t ent_pos = text.find("\"entities\"");
  if (ent_pos == std::string::npos) return false;
  ent_pos = text.find('[', ent_pos);
  if (ent_pos == std::string::npos) return false;
  SimpleJsonParser ent_parser(text, ent_pos);
  if (!ent_parser.parse_entities(grid)) return false;

  if (N <= 0 || static_cast<int>(grid.size()) != N) return false;
  for (const auto& row : grid) {
    if (static_cast<int>(row.size()) != N) return false;
  }
  return true;
}

// Input -----------------------------------------------------------------------
struct Input {
  int N_;
  std::vector<std::vector<int>> grid_;
  Input() : N_(0), grid_() {}
  Input(int n, std::vector<std::vector<int>> grid)
      : N_(n), grid_(std::move(grid)) {}

  bool input(std::istream& is) {
    std::string text((std::istreambuf_iterator<char>(is)),
                     std::istreambuf_iterator<char>());
    return parse_input_json(text, N_, grid_);
  }
};

// BigSolver body (from original header, includes removed) ---------------------
#ifdef _OPENMP
#endif

namespace BigSolver {
//---------------------------------------
int N;           // 
int TIME_LIMIT;  // ms
int seal_tl12_after = -1;  // after this id, forbid Action(0,0,12)
int manual_force_limit = -1;  // indices below this are forced to process
int batch4_start_idx = -1;     // start index of manual batch4 (24x24 only)
int batch4_end_idx = -1;       // end index (exclusive) of manual batch4
int center12_start_idx = -1;   // first tp/tq that lies fully inside center 12x12
//---------------------------------------
template <typename T>
using Vec = std::vector<T>;


std::vector<std::vector<std::vector<std::vector<std::pair<int, Action>>>>> pre_action;
std::vector<std::pair<Pos, Pos>> tp_tq_table;  
std::vector<std::vector<Action>> rot_actions_table;   
static std::vector<std::vector<std::vector<std::vector<uint64_t>>>> hash_table;
static std::vector<std::vector<int>> cell_weight;

// BFS 
thread_local Vec<Vec<Vec<Vec<std::pair<int, Action>>>>> tl_pre_action;

void init(int pN, int tl) {
  N = pN;
  TIME_LIMIT = tl;
  seal_tl12_after = -1;
  manual_force_limit = -1;
  batch4_start_idx = -1;
  batch4_end_idx = -1;
  center12_start_idx = -1;
  pre_action.assign(N, std::vector<std::vector<std::vector<std::pair<int, Action>>>>(N, std::vector<std::vector<std::pair<int, Action>>>(N, std::vector<std::pair<int, Action>>(N))));
  hash_table.assign(N, std::vector<std::vector<std::vector<uint64_t>>>(N, std::vector<std::vector<uint64_t>>(N, std::vector<uint64_t>(N))));
  tp_tq_table.clear();
  rot_actions_table.clear();
  cell_weight.assign(N, std::vector<int>(N, 1));
  for (int y = 0; y < N; y++) {
    for (int x = 0; x < N; x++) {
      int edge = std::min({y, x, N - 1 - y, N - 1 - x});
      if (edge == 0)
        cell_weight[y][x] = 5;
      else if (edge == 1)
        cell_weight[y][x] = 3;
      else
        cell_weight[y][x] = 1;
    }
  }
}


inline void set_parallel_threads(int th) {
#ifdef _OPENMP
  if (th > 0) omp_set_num_threads(th);
#else
  (void)th;
#endif
}

struct State {
  int N;
  Vec<Vec<int>> entity;
  Vec<std::pair<Pos, Pos>> entity_to_poses;
  Vec<int> entity_to_confirm_num;
  Vec<Vec<int>> ban;
  unsigned long long hash;

  int num_layers_completed;
  Pos tp, tq;
  int tp_tq_table_id;
  bool is_finished;
  int pair_num;
  Vec<Action> history;
  bool sealed_tl12;
  bool center12_rotated;

  State(const std::vector<std::vector<int>>& pgrid) {
    N = pgrid.size();
    entity.assign(N, std::vector<int>(N));
    entity_to_poses.assign(N * N / 2, std::pair<Pos, Pos>());
    entity_to_confirm_num.assign(N * N / 2, 0);
    ban.assign(N, std::vector<int>(N));
    for (int y = 0; y < N; y++)
      for (int x = 0; x < N; x++) {
        entity[y][x] = pgrid[y][x];
        ban[y][x] = 0;
      }
    for (int y = 0; y < N; y++)
      for (int x = 0; x < N; x++) {
        auto& pr = entity_to_poses[entity[y][x]];
        if (pr.first.y == -1)
          pr.first = Pos(y, x);
        else
          pr.second = Pos(y, x);
      }
    pair_num = 0;
    for (auto& pq : entity_to_poses) {
      if (pq.first.L1dist(pq.second) == 1) pair_num++;
    }
    rehash();
    tp_tq_table_id = 0;
    is_finished = false;
    sealed_tl12 = false;
    center12_rotated = false;
    proceed_to_next_target();
  }
  State(const Input& input = Input()) : State(input.grid_) {}

  void rehash() {
    hash = 0;
    for (auto [p, q] : entity_to_poses) {
      hash ^= hash_table[p.y][p.x][q.y][q.x];
    }
  }

  void sub_hash(const Action action) {
    auto [ax, ay, an] = action.decode();
    for (int y = ay; y < ay + an; y++)
      for (int x = ax; x < ax + an; x++) {
        auto [p, q] = entity_to_poses.at(entity[y][x]);
        if (p.is_in_action(action) && q.is_in_action(action)) {
          if (p == Pos(y, x)) hash ^= hash_table[p.y][p.x][q.y][q.x];
        } else {
          hash ^= hash_table[p.y][p.x][q.y][q.x];
        }
      }
  }

  void reset_sub_grid(const Action action) {
    sub_hash(action);
    auto [ax, ay, an] = action.decode();
    for (int y = ay; y < ay + an; y++)
      for (int x = ax; x < ax + an; x++) {
        auto& [p, q] = entity_to_poses.at(entity[y][x]);
        if (p.L1dist(q) == 1) pair_num--;
        if (p == Pos(y, x)) p = Pos();
        if (q == Pos(y, x)) q = Pos();
      }
  }

  void set_sub_grid(const Action action) {
    auto [ax, ay, an] = action.decode();
    for (int y = ay; y < ay + an; y++)
      for (int x = ax; x < ax + an; x++) {
        auto& [p, q] = entity_to_poses.at(entity[y][x]);
        bool changed = false;
        if (p == Pos()) {
          p = Pos(y, x);
          changed = true;
        } else if (q == Pos()) {
          q = Pos(y, x);
          changed = true;
        }
        if (changed && p.L1dist(q) == 1) pair_num++;
        if (p > q) std::swap(p, q);
      }
    sub_hash(action);
  }

  void advance(const Action action) {
    reset_sub_grid(action);
    cw_grid(entity, action);
    set_sub_grid(action);
  }

  void advance(const std::vector<Action>& actions) {
    for (auto a : actions) advance(a);
  }

  // thread_local BFS
  std::vector<std::vector<Action>> bfs_actions(int num) {
    Timer tm;
    tm.start();

    auto check_same = [&](Pos a, Pos b) {
      return entity[a.y][a.x] == entity[b.y][b.x];
    };

    // thread_local visited 初期化
    if ((int)tl_pre_action.size() != N) {
      tl_pre_action.assign(N, std::vector<std::vector<std::vector<std::pair<int, Action>>>>(N, std::vector<std::vector<std::pair<int, Action>>>(N, std::vector<std::pair<int, Action>>(N))));
      for (int y = 0; y < N; y++)
        for (int x = 0; x < N; x++)
          for (int yy = 0; yy < N; yy++)
            for (int xx = 0; xx < N; xx++)
              tl_pre_action[y][x][yy][xx].first = 0;
    }
    static thread_local int func_cnt = 0;
    func_cnt++;

    // ban の 2D 累積
    Vec<Vec<int>> s(N + 1, Vec<int>(N + 1, 0));
    for (int y = 0; y < N; y++)
      for (int x = 0; x < N; x++) s[y + 1][x + 1] = ban[y][x];
    for (int y = 0; y <= N; y++)
      for (int x = 1; x <= N; x++) s[y][x] += s[y][x - 1];
    for (int x = 0; x <= N; x++)
      for (int y = 1; y <= N; y++) s[y][x] += s[y - 1][x];

    const bool allow_batch4_ban_override =
        (manual_force_limit >= 0 && batch4_start_idx >= 0 &&
         tp_tq_table_id >= batch4_start_idx &&
         tp_tq_table_id < batch4_end_idx);

    auto has_ban = [&](const Action a) {
      auto [ax, ay, an] = a.decode();
      int sum =
          s[ay + an][ax + an] - s[ay][ax + an] - s[ay + an][ax] + s[ay][ax];
      if (allow_batch4_ban_override) {
        if (tp.is_in_action(a)) sum -= ban[tp.y][tp.x];
        if (tq.is_in_action(a)) sum -= ban[tq.y][tq.x];
        if (sum < 0) sum = 0;
      }
      return sum > 0;
    };

    const bool forbid_tl12 =
        (seal_tl12_after >= 0 && tp_tq_table_id >= seal_tl12_after);

    std::queue<std::pair<Pos, Pos>> q;
    tl_pre_action[tp.y][tp.x][tq.y][tq.x].first = func_cnt;
    q.emplace(tp, tq);
    std::vector<std::vector<Action>> out;

    if (check_same(tp, tq)) {
      out.emplace_back();
      if ((int)out.size() >= num) return out;
    }

    while (!q.empty()) {
      if (tm.now() > 1000 && !out.empty()) return out;
      auto [p, r] = q.front();
      q.pop();
      for (int x = 0; x < N; x++) {
        for (int y = 0; y < N; y++) {
          for (int n = 2; n < N; n++) {
            if (x + n > N || y + n > N) break;
            Action a(x, y, n);
            if (forbid_tl12 && x == 0 && y == 0 && n == 12) continue;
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
                std::vector<Action> seq;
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

  std::vector<std::vector<Action>> cand(int num) {
    if (is_finished) return {};
    tp = tp_tq_table[tp_tq_table_id].first;
    tq = tp_tq_table[tp_tq_table_id].second;
    if (should_skip_current_pair()) return {{}};
    return bfs_actions(num);
  }

  void update_entity(const int e, const int v = 1) {
    if (v > 0 && entity_to_confirm_num[e] >= 2) return;
    assert(entity_to_confirm_num[e] < 2 || v < 0);
    entity_to_confirm_num[e] += v;
  }

  void confirm_pos(const Pos& p) {
    update_entity(entity[p.y][p.x]);
    ban[p.y][p.x] = 1;
  }

  void advance_with_ban(const Action action) {
    reset_sub_grid(action);
    cw_grid(entity, action);
    cw_grid(ban, action);
    set_sub_grid(action);
  }

  bool should_skip_current_pair() const {
    if (tp_tq_table_id >= (int)tp_tq_table.size()) return true;
    const int e_tp = entity[tp.y][tp.x];
    const int e_tq = entity[tq.y][tq.x];
    const bool already_banned = ban[tp.y][tp.x] || ban[tq.y][tq.x];
    const bool already_confirmed =
        (e_tp == e_tq) && (entity_to_confirm_num[e_tp] >= 2);
    if (manual_force_limit >= 0 && tp_tq_table_id < manual_force_limit) {
      if (batch4_start_idx >= 0 && tp_tq_table_id >= batch4_start_idx &&
          tp_tq_table_id < batch4_end_idx) {
        // Batch 4 should always run in order; don't skip even if already
        // confirmed so we don't reverse the row sweep.
        return false;
      }
      // For manual batches: only skip if already confirmed.
      return already_confirmed;
    }
    return already_banned || already_confirmed;
  }

  long long center_score_block(int offset, int size) const {
    long long score = 0;
    int ey = offset + size;
    int ex = offset + size;
    for (int y = offset; y < ey; y++) {
      for (int x = offset; x < ex; x++) {
        if (y + 1 < ey && entity[y][x] == entity[y + 1][x]) score++;
        if (x + 1 < ex && entity[y][x] == entity[y][x + 1]) score++;
      }
    }
    return score;
  }

  void maybe_rotate_center12() {
    if (center12_start_idx < 0 || center12_rotated || N < 12) return;
    if (tp_tq_table_id != center12_start_idx) return;
    const int offset = (N - 12) / 2;
    // Avoid breaking already confirmed pieces inside center12.
    for (int y = offset; y < offset + 12; y++) {
      for (int x = offset; x < offset + 12; x++) {
        if (ban[y][x]) {
          center12_rotated = true;
          return;
        }
      }
    }

    Action rot_center(offset, offset, 12);
    int best_rot = 0;
    long long best_score = center_score_block(offset, 12);

    State sim = *this;
    for (int r = 1; r < 4; r++) {
      sim.advance_with_ban(rot_center);
      long long sc = sim.center_score_block(offset, 12);
      if (sc > best_score) {
        best_score = sc;
        best_rot = r;
      }
    }

    for (int r = 0; r < best_rot; r++) {
      advance_with_ban(rot_center);
      history.push_back(rot_center);
    }
    center12_rotated = true;
  }

  void proceed_to_next_target() {
    maybe_rotate_center12();
    while (tp_tq_table_id < (int)tp_tq_table.size()) {
      if (seal_tl12_after >= 0 && tp_tq_table_id >= seal_tl12_after)
        sealed_tl12 = true;
      tp = tp_tq_table[tp_tq_table_id].first;
      tq = tp_tq_table[tp_tq_table_id].second;
      if (should_skip_current_pair()) {
        for (auto action : rot_actions_table[tp_tq_table_id]) {
          auto [ax, ay, an] = action.decode();
          if (sealed_tl12 && ax == 0 && ay == 0 && an == 12) continue;
          advance_with_ban(action);
          history.push_back(action);
        }
        tp_tq_table_id++;
        continue;
      }
      return;
    }
    if (seal_tl12_after >= 0 && tp_tq_table_id >= seal_tl12_after)
      sealed_tl12 = true;
    if (tp_tq_table_id >= (int)tp_tq_table.size()) is_finished = true;
  }

  void update(std::vector<Action> actions) {
    if (is_finished) return;
    if (seal_tl12_after >= 0 && tp_tq_table_id >= seal_tl12_after)
      sealed_tl12 = true;
    if (!should_skip_current_pair()) {
      history.insert(history.end(), actions.begin(), actions.end());
      advance(actions);
      assert(entity[tp.y][tp.x] == entity[tq.y][tq.x]);
      confirm_pos(tp);
      confirm_pos(tq);
    }
    for (auto action : rot_actions_table[tp_tq_table_id]) {
      auto [ax, ay, an] = action.decode();
      if (sealed_tl12 && ax == 0 && ay == 0 && an == 12) continue;
      advance_with_ban(action);
      history.push_back(action);
    }
    tp_tq_table_id++;
    proceed_to_next_target();
  }

  void print() {
    std::cout << "entity---\n";
    for (int y = 0; y < N; y++) {
      for (int x = 0; x < N; x++) std::cout << std::setw(5) << entity[y][x];
      std::cout << "\n";
    }
    std::cout << "ban---\n";
    for (int y = 0; y < N; y++) {
      for (int x = 0; x < N; x++) std::cout << ban[y][x];
      std::cout << "\n";
    }
  }

  bool operator<(const State& oth) const {
    return tp_tq_table_id < oth.tp_tq_table_id;
  }
  bool operator>(const State& oth) const {
    return tp_tq_table_id > oth.tp_tq_table_id;
  }
};

inline long long calc_weighted_score(const State& st) {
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

// ???????
struct BeamResult {
  State best_state;
  bool timed_out;
};

BeamResult beam_search(const State& init_state) {
  const int time_limit = TIME_LIMIT;  // ms (??????)
  Timer total;
  total.start();

  struct Node {
    int turn;
    State state;
    long long score;
  };
  // Heuristic: uu tien it buoc, tp/tq gan, va score adjacency cao.
  auto priority = [&](const Node& n) {
    constexpr double SCORE_BONUS = 0.035;  // dieu chinh uu tien score adjacency
    const double gap = n.state.tp.L1dist(n.state.tq);

    double pseudo_turn = n.turn - SCORE_BONUS * (double)n.score - (double)(0.5 * n.state.pair_num);
    return std::make_tuple(pseudo_turn, gap, n.turn, n.state.tp_tq_table_id);
  };
  auto better = [&](const Node& a, const Node& b) {
    auto pa = priority(a);
    auto pb = priority(b);
    return pa < pb;
  };

  Vec<Node> beam;
  beam.push_back({0, init_state, calc_weighted_score(init_state)});
  State best_state = init_state;
  bool timed_out = false;

  double prev_throughput = -1.0;

  for (int depth = 0;; depth++) {
    if (time_limit > 0 && total.now() > time_limit) {
      timed_out = true;
      break;
    }
    const int BW = 35 * (10 + depth / 10);
    if (beam.empty()) break;

    Timer layer;
    layer.start();
    Vec<Node> next;
    next.reserve(std::min<int>((int)beam.size(), BW) * 16);

    int nth = std::min<int>(beam.size(), BW);
    std::nth_element(beam.begin(), beam.begin() + nth, beam.end(),
                     [&](auto& A, auto& B) { return better(A, B); });
    beam.resize(nth);

    std::atomic<int> cand_calls{0};

// beam_search を parallel に(D EBUG_OPMP でのみ表示)
#ifdef DEBUG_OMP
    std::vector<int> thread_counts;
#endif
#pragma omp parallel
    {
#ifdef _OPENMP
      int tid = omp_get_thread_num();
#ifdef DEBUG_OMP
#pragma omp single
      thread_counts.assign(omp_get_max_threads(), 0);
#pragma omp atomic
      thread_counts[tid]++;
#endif
#endif
      Vec<Node> local;
      local.reserve(32);
#pragma omp for schedule(dynamic)
      for (int i = 0; i < (int)beam.size(); i++) {
        auto node = beam[i];
        if (node.state.is_finished) continue;
        cand_calls.fetch_add(1, std::memory_order_relaxed);
        auto cands = node.state.cand(50);
        for (auto& seq : cands) {
          State ns = node.state;
          ns.update(seq);
          int nt = node.turn + (int)seq.size();
          long long sc = calc_weighted_score(ns);
          local.push_back({nt, std::move(ns), sc});
        }
      }
#pragma omp critical
      next.insert(next.end(), local.begin(), local.end());
    }
#ifdef DEBUG_OMP
    if (!thread_counts.empty()) {
      std::cout << " threads_work =";
      for (int v : thread_counts) std::cout << " " << v;
      std::cout << "\n";
    }
#endif

    if (!next.empty()) {
      auto it = std::min_element(
          next.begin(), next.end(),
          [&](const Node& A, const Node& B) { return better(A, B); });
      best_state = it->state;
    }

    int keep = std::min<int>(next.size(), BW);
    if (keep > 0) {
      std::nth_element(next.begin(), next.begin() + keep, next.end(),
                       [&](auto& A, auto& B) { return better(A, B); });
      next.resize(keep);
    }

    double ms = std::max(1.0, (double)layer.now());
    double th = (next.size() * 1000.0) / ms;
    double sp = (prev_throughput > 0) ? th / prev_throughput : 1.0;
    prev_throughput = th;
    std::cout << "[DEP " << depth << "] gen=" << next.size() << " keep=" << keep
              << " cand=" << cand_calls.load() << " ms=" << (int)ms
              << " thr=" << (long long)th << "/s"
              << " sp=" << std::fixed << std::setprecision(2) << sp
              << " elapsed=" << total.now() << "\n";

    beam.swap(next);
    if (time_limit > 0 && total.now() > time_limit) {
      timed_out = true;
      break;
    }
  }
  return {best_state, timed_out};
}

// アクションテーブル構築（元実装そのまま）
void build_action_table_normal() {
  for (int i = 0; i < N - 4; i++) {
    if (i % 2 == 0) {
      for (int di = 0; di < 2; di++) {
        int fj = i - (i % 2);
        int bj = N - 1;
        for (; fj < bj;) {
          Pos p1 = Pos(i + di, fj), q1 = Pos(i + di, fj + 1);
          Pos p2 = Pos(i + di, bj - 1), q2 = Pos(i + di, bj);
          tp_tq_table.emplace_back(p1, q1);
          if (p1 != p2) tp_tq_table.emplace_back(p2, q2);
          fj += 2;
          bj -= 2;
        }
      }
    } else {
      for (int di = 0; di < 2; di++) {
        int fj = i + 2 - (i % 2);
        int bj = N - 1;
        for (; fj < bj;) {
          Pos p1 = Pos(fj, i - 1 + di), q1 = Pos(fj + 1, i - 1 + di);
          Pos p2 = Pos(bj - 1, i - 1 + di), q2 = Pos(bj, i - 1 + di);
          tp_tq_table.emplace_back(p1, q1);
          if (p1 != p2) tp_tq_table.emplace_back(p2, q2);
          fj += 2;
          bj -= 2;
        }
      }
    }
  }
}

void build_action_table_ori() {
  for (Pos b = Pos(0, 0); b.x < N - 4; b = b + Pos(2, 2)) {
    {  // 上
      int mid = (N + b.x) / 2;
      int l_len = N - mid;
      int r_len = (N - b.x) - l_len;
      for (int y = b.y; y < b.y + l_len; y++) {
        Pos p = Pos(y, mid);
        Pos q = Pos(y, mid + 1);
        tp_tq_table.emplace_back(p, q);
        rot_actions_table.push_back({});
      }
      Action rot_action = Action(mid, b.y, l_len);
      rot_actions_table.back() = {rot_action};

      for (int y = b.y; y < b.y + r_len; y++) {
        Pos p = Pos(y, b.x);
        Pos q = Pos(y, b.x + 1);
        tp_tq_table.emplace_back(p, q);
        rot_actions_table.push_back({});
      }
      rot_action = Action(b.x, b.y, r_len);
      rot_actions_table.back() = {rot_action};
    }
    {  // 右
      int mid = (N + (b.y + 2)) / 2;
      int l_len = N - mid;
      int r_len = (N - (b.y + 2)) - l_len;
      for (int x = b.x; x < b.x + l_len; x++) {
        Pos p = Pos(mid - 2, x);
        Pos q = Pos(mid - 1, x);
        tp_tq_table.emplace_back(p, q);
        rot_actions_table.push_back({});
      }
      Action rot_action = Action(b.x, b.y + 2, l_len);
      rot_actions_table.back() = {rot_action};
      for (int x = b.x; x < b.x + r_len; x++) {
        Pos p = Pos(N - 2, x);
        Pos q = Pos(N - 1, x);
        tp_tq_table.emplace_back(p, q);
        rot_actions_table.push_back({});
      }
      rot_action = Action(b.x, mid, r_len);
      rot_actions_table.back() = {rot_action};
    }
  }
}

void build_action_table_ori2() {
  tp_tq_table.clear();
  rot_actions_table.clear();

  if (N < 16) {
    build_action_table_ori();
    return;
  }

  auto push_corner_block = [&](int ox, int oy, int n) {
    Action rot_block = Action(ox, oy, n);
    for (int dx = 0; dx < n; dx++) {
      Pos final_p = Pos(oy, ox + dx);
      Pos final_q = Pos(oy + 1, ox + dx);
      Pos pre_p = final_p.get_pos_after_ccw(rot_block);
      Pos pre_q = final_q.get_pos_after_ccw(rot_block);
      tp_tq_table.emplace_back(pre_p, pre_q);
      rot_actions_table.push_back({});
    }
    if (!rot_actions_table.empty()) rot_actions_table.back() = {rot_block};
  };

  auto push_vertical_strip = [&](int start_y, int len, int x,
                                 const Action& rot_action) {
    for (int y = start_y; y < start_y + len; y++) {
      tp_tq_table.emplace_back(Pos(y, x), Pos(y, x + 1));
      rot_actions_table.push_back({});
    }
    if (len > 0) rot_actions_table.back() = {rot_action};
  };

  auto push_horizontal_strip = [&](int start_x, int len, int y,
                                   const Action& rot_action) {
    for (int x = start_x; x < start_x + len; x++) {
      tp_tq_table.emplace_back(Pos(y, x), Pos(y + 1, x));
      rot_actions_table.push_back({});
    }
    if (len > 0) rot_actions_table.back() = {rot_action};
  };

  auto push_pairs_list = [&](const std::vector<std::pair<Pos, Pos>>& list) {
    for (auto [p, q] : list) {
      tp_tq_table.emplace_back(p, q);
      rot_actions_table.push_back({});
    }
  };

  if (N == 24) {
    seal_tl12_after = -1;
    manual_force_limit = -1;
    // Batch 1: columns 0..11 (1..12 user), rows 10 & 11
    int start = tp_tq_table.size();
    for (int c = 0; c <= 11; c++) {
      tp_tq_table.emplace_back(Pos(10, c), Pos(11, c));
      rot_actions_table.push_back({});
    }
    rot_actions_table.back() = {Action(0, 0, 12)};
    
    // Batch 1.1: 
    start = tp_tq_table.size();
    for (int c = 23; c >= 12; c--) {
      tp_tq_table.emplace_back(Pos(c, 10), Pos(c, 11));
      rot_actions_table.push_back({});
    }
    rot_actions_table.back() = {Action(0, 12, 12)};

    // Batch 1.2
    start = tp_tq_table.size();
    for (int c = 21; c >= 12; c--) {
      tp_tq_table.emplace_back(Pos(c, 10), Pos(c, 11));
      rot_actions_table.push_back({});
    }
    rot_actions_table.back() = {Action(0, 12, 12)};

    // Batch 2:
    start = tp_tq_table.size();
    for (int c = 23; c >= 12; c--) {
      tp_tq_table.emplace_back(Pos(12, c), Pos(13, c));
      rot_actions_table.push_back({});
    }
    rot_actions_table.back() = {Action(12, 12, 12)};

    // Batch 2.1:
    start = tp_tq_table.size();
    for (int c = 21; c >= 12; c--) {
      tp_tq_table.emplace_back(Pos(12, c), Pos(13, c));
      rot_actions_table.push_back({});
    }
    rot_actions_table.back() = {Action(12, 12, 12)};

    // Batch 3:
    start = tp_tq_table.size();
    for (int c = 0; c <= 11; c++) {
      tp_tq_table.emplace_back(Pos(c, 12), Pos(c, 13));
      rot_actions_table.push_back({});
    }
    rot_actions_table.back() = {Action(12, 0, 12)};
    // Batch 3.1:
    start = tp_tq_table.size();
    for (int c = 2; c <= 11; c++) {
      tp_tq_table.emplace_back(Pos(c, 12), Pos(c, 13));
      rot_actions_table.push_back({});
    }
    rot_actions_table.back() = {Action(12, 0, 12)};

    // Batch 4
    start = tp_tq_table.size();
    for (int c = 2; c <= 11; c++) {
      tp_tq_table.emplace_back(Pos(10, c), Pos(11, c));
      rot_actions_table.push_back({});
    }
    rot_actions_table.back() = {Action(0, 0, 12)};
    //-------------------------------------20---------------------------------
    // Batch 5
    start = tp_tq_table.size();
    for (int c = 2; c <= 11; c++) {
      tp_tq_table.emplace_back(Pos(10, c), Pos(11, c));
      rot_actions_table.push_back({});
    }
    rot_actions_table.back() = {Action(2, 2, 10)};

    // Batch 6
    start = tp_tq_table.size();
    for (int c = 21; c >= 12; c--) {
      tp_tq_table.emplace_back(Pos(c, 10), Pos(c, 11));
      rot_actions_table.push_back({});
    }
    rot_actions_table.back() = {Action(2, 12, 10)};

    // Batch 6.1
    start = tp_tq_table.size();
    for (int c = 19; c >= 12; c--) {
      tp_tq_table.emplace_back(Pos(c, 10), Pos(c, 11));
      rot_actions_table.push_back({});
    }
    rot_actions_table.back() = {Action(2, 12, 10)};

    // Batch 7:
    start = tp_tq_table.size();
    for (int c = 21; c >= 12; c--) {
      tp_tq_table.emplace_back(Pos(12, c), Pos(13, c));
      rot_actions_table.push_back({});
    }
    rot_actions_table.back() = {Action(12, 12, 10)};

    // Batch 7.1:
    start = tp_tq_table.size();
    for (int c = 19; c >= 12; c--) {
      tp_tq_table.emplace_back(Pos(12, c), Pos(13, c));
      rot_actions_table.push_back({});
    }
    rot_actions_table.back() = {Action(12, 12, 10)};

    // Batch 8:
    start = tp_tq_table.size();
    for (int c = 2; c <= 11; c++) {
      tp_tq_table.emplace_back(Pos(c, 12), Pos(c, 13));
      rot_actions_table.push_back({});
    }
    rot_actions_table.back() = {Action(12, 2, 10)};
    // Batch 8.1:
    start = tp_tq_table.size();
    for (int c = 4; c <= 11; c++) {
      tp_tq_table.emplace_back(Pos(c, 12), Pos(c, 13));
      rot_actions_table.push_back({});
    }
    rot_actions_table.back() = {Action(12, 2, 10)};

    // Batch 9
    start = tp_tq_table.size();
    for (int c = 4; c <= 11; c++) {
      tp_tq_table.emplace_back(Pos(10, c), Pos(11, c));
      rot_actions_table.push_back({});
    }
    rot_actions_table.back() = {Action(2, 2, 10)};
    //--------------------------16---------------------------------
    // Batch 5
    start = tp_tq_table.size();
    for (int c = 4; c <= 11; c++) {
      tp_tq_table.emplace_back(Pos(10, c), Pos(11, c));
      rot_actions_table.push_back({});
    }
    rot_actions_table.back() = {Action(4, 4, 8)};

    // Batch 6
    start = tp_tq_table.size();
    for (int c = 19; c >= 12; c--) {
      tp_tq_table.emplace_back(Pos(c, 10), Pos(c, 11));
      rot_actions_table.push_back({});
    }
    rot_actions_table.back() = {Action(4, 12, 8)};

    // Batch 6.1
    start = tp_tq_table.size();
    for (int c = 17; c >= 12; c--) {
      tp_tq_table.emplace_back(Pos(c, 10), Pos(c, 11));
      rot_actions_table.push_back({});
    }
    rot_actions_table.back() = {Action(4, 12, 8)};

    // Batch 7:
    start = tp_tq_table.size();
    for (int c = 19; c >= 12; c--) {
      tp_tq_table.emplace_back(Pos(12, c), Pos(13, c));
      rot_actions_table.push_back({});
    }
    rot_actions_table.back() = {Action(12, 12, 8)};

    // Batch 7.1:
    start = tp_tq_table.size();
    for (int c = 17; c >= 12; c--) {
      tp_tq_table.emplace_back(Pos(12, c), Pos(13, c));
      rot_actions_table.push_back({});
    }
    rot_actions_table.back() = {Action(12, 12, 8)};

    // Batch 8:
    start = tp_tq_table.size();
    for (int c = 4; c <= 11; c++) {
      tp_tq_table.emplace_back(Pos(c, 12), Pos(c, 13));
      rot_actions_table.push_back({});
    }
    rot_actions_table.back() = {Action(12, 4, 8)};
    // Batch 8.1:
    start = tp_tq_table.size();
    for (int c = 6; c <= 11; c++) {
      tp_tq_table.emplace_back(Pos(c, 12), Pos(c, 13));
      rot_actions_table.push_back({});
    }
    rot_actions_table.back() = {Action(12, 4, 8)};

    // Batch 9
    start = tp_tq_table.size();
    for (int c = 6; c <= 11; c++) {
      tp_tq_table.emplace_back(Pos(10, c), Pos(11, c));
      rot_actions_table.push_back({});
    }
    rot_actions_table.back() = {Action(4, 4, 8)};

  }

  // for (Pos b = Pos(0, 0); b.x < N - 4; b = b + Pos(2, 2)) {
  //   int side = N - b.x;
  //   int half = side / 2;

  //   if (b.x == 0 && b.y == 0) {
  //     push_corner_block(b.x, b.y, half);                // TL
  //     push_corner_block(b.x + half, b.y, half);         // TR
  //     push_corner_block(b.x, b.y + half, half);         // BL
  //     push_corner_block(b.x + half, b.y + half, half);  // BR
  //     continue;
  //   }

  //   int mid_x = b.x + half;
  //   int l_len = side - half;
  //   int r_len = side - l_len;

  //   Action rot_action = Action(mid_x, b.y, l_len);
  //   push_vertical_strip(b.y, l_len, mid_x, rot_action);

  //   rot_action = Action(b.x, b.y, r_len);
  //   push_vertical_strip(b.y, r_len, b.x, rot_action);

  //   int mid_y = b.y + half + 1;
  //   int upper_len = std::max(0, half - 1);
  //   int lower_len = std::max(0, half - 1);

  //   rot_action = Action(b.x, b.y + 2, upper_len);
  //   push_horizontal_strip(b.x, upper_len, mid_y - 2, rot_action);

  //   rot_action = Action(b.x, mid_y, lower_len);
  //   int bottom_start = b.y + side - 2;
  //   push_horizontal_strip(b.x, lower_len, bottom_start, rot_action);
  // }

  // locate the first pair that is fully inside the center 12x12 block
  center12_start_idx = -1;
  if (N >= 12) {
    const int offset = (N - 12) / 2;
    auto inside_center12 = [&](const Pos& p) {
      return (offset <= p.y && p.y < offset + 12 && offset <= p.x &&
              p.x < offset + 12);
    };
    for (int i = 0; i < (int)tp_tq_table.size(); i++) {
      auto [p, q] = tp_tq_table[i];
      if (inside_center12(p) && inside_center12(q)) {
        center12_start_idx = i;
        break;
      }
    }
  }

  assert(tp_tq_table.size() == rot_actions_table.size());
}

// Hungarian-based Dynamic Assignment -----------------------------------------
void build_action_table_hungarian(const State& init_state) {
  tp_tq_table.clear();
  rot_actions_table.clear();
  
  std::cout << "Using Hungarian-based dynamic assignment for N=" << N << "\n";
  
  // Step 1: Generate candidate target positions
  DynamicTargetGenerator target_gen(N);
  std::vector<std::pair<Pos, Pos>> candidate_targets;
  
  if (N == 24) {
    candidate_targets = target_gen.generate_24x24_optimized_targets();
  } else {
    candidate_targets = target_gen.generate_layer_based_targets();
  }
  
  // Ensure we have exactly N*N/2 targets
  int num_pairs = N * N / 2;
  while ((int)candidate_targets.size() < num_pairs) {
    // Add filler targets if needed
    int y = candidate_targets.size() / N;
    int x = candidate_targets.size() % N;
    if (x < N - 1) {
      candidate_targets.emplace_back(Pos(y, x), Pos(y, x + 1));
    }
  }
  if ((int)candidate_targets.size() > num_pairs) {
    candidate_targets.resize(num_pairs);
  }
  
  std::cout << "Generated " << candidate_targets.size() << " candidate target positions\n";
  
  // Step 2: Build cost matrix
  PairAssignmentCost cost_estimator(N);
  ConnectivityAnalyzer connectivity(N);
  
  std::vector<std::vector<double>> cost_matrix(num_pairs, std::vector<double>(num_pairs, 0.0));
  
  std::cout << "Building cost matrix...\n";
  for (int value = 0; value < num_pairs; value++) {
    auto [current_p, current_q] = init_state.entity_to_poses[value];
    
    for (int target_idx = 0; target_idx < num_pairs; target_idx++) {
      auto [target_p, target_q] = candidate_targets[target_idx];
      
      // Base cost: estimated moves to reach target
      double base_cost = cost_estimator.estimate_cost(current_p, current_q, 
                                                       target_p, target_q);
      
      // Connectivity bonus: positions with high batch potential get discount
      double batch_potential = connectivity.evaluate_batch_potential(
          candidate_targets, target_idx);
      
      // Strategic position bonus
      double strategic_bonus = 0.0;
      if (connectivity.is_strategic_position(target_p, target_q)) {
        strategic_bonus = 10.0;
      }
      
      // Final cost (lower is better)
      cost_matrix[value][target_idx] = base_cost - (batch_potential / 10.0) - strategic_bonus;
    }
  }
  
  // Step 3: Solve Hungarian algorithm
  std::cout << "Solving Hungarian assignment...\n";
  auto assignment = HungarianAlgorithm::solve(cost_matrix);
  
  // Step 4: Build tp_tq_table according to assignment
  // We need to order by target position to maintain spatial locality
  std::vector<std::pair<int, int>> value_target_pairs; // (value, target_idx)
  for (int value = 0; value < num_pairs; value++) {
    value_target_pairs.emplace_back(value, assignment[value]);
  }
  
  // Sort by target index to process spatially adjacent pairs together
  std::sort(value_target_pairs.begin(), value_target_pairs.end(),
            [](const auto& a, const auto& b) {
              return a.second < b.second;
            });
  
  std::cout << "Building tp_tq_table with optimal ordering...\n";
  for (auto [value, target_idx] : value_target_pairs) {
    auto [target_p, target_q] = candidate_targets[target_idx];
    tp_tq_table.emplace_back(target_p, target_q);
    rot_actions_table.push_back({});
  }
  
  // Step 5: Determine batch rotations
  std::cout << "Determining batch rotations... [DISABLED]\n";
  /*
  for (int i = 0; i < (int)tp_tq_table.size(); i++) {
    auto [tp, tq] = tp_tq_table[i];
    bool is_vertical = (tp.x == tq.x);
    
    // Check if this is the end of a batch
    int batch_start = i;
    int batch_size = 1;
    
    // Look backwards to find batch start
    for (int j = i - 1; j >= 0 && batch_size < 24; j--) {
      auto [prev_p, prev_q] = tp_tq_table[j];
      bool prev_vertical = (prev_p.x == prev_q.x);
      
      if (is_vertical == prev_vertical) {
        if (is_vertical) {
          if (prev_p.x == tp.x && std::abs(prev_p.y - tp.y) <= batch_size) {
            batch_start = j;
            batch_size++;
            tp = prev_p;
          } else break;
        } else {
          if (prev_p.y == tp.y && std::abs(prev_p.x - tp.x) <= batch_size) {
            batch_start = j;
            batch_size++;
            tp = prev_p;
          } else break;
        }
      } else break;
    }
    
    // If batch size >= 4, add rotation for the last item in batch
    if (batch_size >= 4 && i - batch_start == batch_size - 1) {
      auto [start_p, start_q] = tp_tq_table[batch_start];
      auto [end_p, end_q] = tp_tq_table[i];
      
      // Determine rotation block
      int min_x = std::min({start_p.x, start_q.x, end_p.x, end_q.x});
      int max_x = std::max({start_p.x, start_q.x, end_p.x, end_q.x});
      int min_y = std::min({start_p.y, start_q.y, end_p.y, end_q.y});
      int max_y = std::max({start_p.y, start_q.y, end_p.y, end_q.y});
      
      int size = std::max(max_x - min_x + 1, max_y - min_y + 1);
      if (size >= 2 && size <= N && min_x + size <= N && min_y + size <= N) {
        Action rot_action(min_x, min_y, size);
        rot_actions_table[i] = {rot_action};
        
        std::cout << "Batch rotation at idx " << i << ": (" << min_x << "," << min_y 
                  << "," << size << ") for " << batch_size << " pairs\n";
      }
    }
  }
  */
  
  std::cout << "Hungarian assignment complete. Total pairs: " << tp_tq_table.size() << "\n";
  assert(tp_tq_table.size() == rot_actions_table.size());
}

Vec<Action> solve(const Input& input, int tl = 800000) {
  BigSolver::init(input.N_, tl);
  
  // Create initial state to analyze current board configuration
  State init_state(input);
  
  // Use Hungarian-based dynamic assignment instead of fixed pattern
  build_action_table_hungarian(init_state);
  
  // Re-create state after building action table
  State state(input);
  int manual_total = manual_force_limit;
  int batch3_last = -1;
  int batch4_last = -1;
  if (N == 24) {
    const int b1 = 12, b2 = 10, b3 = 12, b4 = 10;
    batch3_last = b1 + b2 + b3 - 1;      // 33
    batch4_last = b1 + b2 + b3 + b4 - 1; // 43
  }
  if (manual_force_limit > 0) {
    // Force-run manual prefix (batch1-4) sequentially before beam search.
    while (!state.is_finished &&
           state.tp_tq_table_id < manual_force_limit) {
      auto cands = state.cand(100);  // search deeper for manual batches
      if (!cands.empty()) {
        state.update(cands.front());
      } else {
        // No path found: treat this pair as confirmed and apply its rotations.
        state.confirm_pos(tp_tq_table[state.tp_tq_table_id].first);
        state.confirm_pos(tp_tq_table[state.tp_tq_table_id].second);
        for (auto action : rot_actions_table[state.tp_tq_table_id]) {
          state.advance_with_ban(action);
          state.history.push_back(action);
        }
        state.tp_tq_table_id++;
        state.proceed_to_next_target();
      }
    }
    // If some manual entries remain unprocessed, at least apply their rotations
    // and skip ahead so later batches are not starved.
    if (!state.is_finished && state.tp_tq_table_id < manual_force_limit) {
      for (int idx = state.tp_tq_table_id; idx < manual_force_limit; idx++) {
        for (auto action : rot_actions_table[idx]) {
          state.advance_with_ban(action);
          state.history.push_back(action);
        }
      }
      state.tp_tq_table_id = manual_force_limit;
      state.proceed_to_next_target();
    }
  }
  auto beam_result = beam_search(state);
  State best_state = beam_result.best_state;
  Vec<Action> answer = best_state.history;

  if (N == 24) {
    // Ensure manual block rotations are applied even if beam stopped early.
    auto apply_once = [&](int threshold_idx, const Action& act) {
      if (best_state.tp_tq_table_id <= threshold_idx) {
        best_state.advance_with_ban(act);
        answer.push_back(act);
      }
    };
    if (batch3_last >= 0) apply_once(batch3_last, Action(0, 12, 12));
    if (batch4_last >= 0) apply_once(batch4_last, Action(12, 0, 12));
  }

  if (beam_result.timed_out) {
    std::cout << "beam_search timeout. actions=" << answer.size() << "\n";
    auto print_sample = [&](const Vec<Action>& seq) {
      auto dump = [&](size_t idx) {
        auto [x, y, n] = seq[idx].decode();
        std::cout << idx << ": (" << x << "," << y << "," << n << ")\n";
      };
      if (seq.size() <= 12) {
        for (size_t i = 0; i < seq.size(); i++) dump(i);
      } else {
        for (size_t i = 0; i < 3; i++) dump(i);
        std::cout << "...\n";
        for (size_t i = seq.size() - 3; i < seq.size(); i++) dump(i);
      }
    };
    print_sample(answer);
  }

  best_state.print();
  // std::cout << "4x4 solve\n";
  // {
  //   Vec g4(4, Vec<int>(4));
  //   for (int y = N - 4; y < N; y++)
  //     for (int x = N - 4; x < N; x++)
  //       g4[y - (N - 4)][x - (N - 4)] = best_state.entity[y][x];
  //   auto add_actions = x4Solver::solve(g4);
  //   for (auto action : add_actions) {
  //     auto [x, y, n] = action.decode();
  //     answer.push_back(Action(x + N - 4, y + N - 4, n));
  //   }
  // }
  return answer;
}

}  // namespace BigSolver


// Embedded 12x12 solver ------------------------------------------------------
namespace N12Solver {
using ll = long long;
using namespace std;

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
      E[i][j] = tmpfield[x + dy][y + r - 1 - dx];  // refacted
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
        res += str[(x + dy) * H + y + r - 1 - dx];  // refacted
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
  if (H > 16 || W > 16 || (H * W) % 2 == 1) {
    return;
  }
  int N = min(H, W);

  const int loop_cap = fast_mode ? 80 : 100;

  int beamW = 3000;
  if (N <= 8)
    beamW = fast_mode ? 20000 : 32766;
  else if (N <= 12)
    beamW = fast_mode ? 8000 : 12000;
  else if (N <= 16)
    beamW = fast_mode ? 6000 : 8000;

  int scoreWeight[24][24];
  int goalScore = 0;
  map<int, int> compQ;
  for (int i = 0; i < W; i++) {
    for (int j = 0; j < H; j++) {
      if (min(i, W - 1 - i) == 0 && min(j, H - 1 - j) == 0)
        scoreWeight[i][j] = 2000;
      else if (min(min(i, W - 1 - i), min(j, H - 1 - j)) == 0)
        scoreWeight[i][j] = ((N >= 10) ? 3 : 1);
      else if (min(min(i, W - 1 - i), min(j, H - 1 - j)) == 1)
        scoreWeight[i][j] = ((N >= 10) ? 2 : 1);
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
  if (compQ.size() != static_cast<size_t>(H * W / 2)) {
    return;
  }
  for (int i = 0; i < W; i++) {
    for (int j = 0; j < H; j++) {
      begin[i][j] = compQ[begin[i][j]];
      exCheck[begin[i][j]]--;
      if (exCheck[begin[i][j]] == -1) {
        return;
      }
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
  const int* beamWidth_N12_use =
      fast_mode ? beamWidth_N12_fast : beamWidth_N12;
  int beamLv = -1;
  while (B[B.size() - 1].first != goalScore) {
    if (loop++ >= loop_cap) {
      break;
    }
    if (N == 12) {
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
      string tmp;
      for (int r = N - 1; r >= 2; r--) {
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
              for (int i = 0; i < r; i++) {
                if (F[(x - 1) * H + y + i] == F[x * H + y + i]) {
                  delta -= scoreWeight[x - 1][y + i] + scoreWeight[x][y + i];
                } else if (F[(x - 1) * H + y + i] == F[(x + i) * H + y + r - 1]) {
                  delta += scoreWeight[x - 1][y + i] + scoreWeight[x][y + i];
                }
              }
            } else {
              edge = 1;
            }
            if (y != 0) {
              for (int i = 0; i < r; i++) {
                if (F[(x + i) * H + y - 1] == F[(x + i) * H + y]) {
                  delta -= scoreWeight[x + i][y - 1] + scoreWeight[x + i][y];
                } else if (F[(x + i) * H + y - 1] == F[x * H + y + r - 1 - i]) {
                  delta += scoreWeight[x + i][y - 1] + scoreWeight[x + i][y];
                }
              }
            } else {
              edge = 1;
            }
            if (x + r != W) {
              for (int i = 0; i < r; i++) {
                if (F[(x + r) * H + y + i] == F[(x + r - 1) * H + y + i]) {
                  delta -= scoreWeight[x + r][y + i] + scoreWeight[x + r - 1][y + i];
                } else if (F[(x + r) * H + y + i] == F[(x + i) * H + y]) {
                  delta += scoreWeight[x + r][y + i] + scoreWeight[x + r - 1][y + i];
                }
              }
            } else {
              edge = 1;
            }
            if (y + r != H) {
              for (int i = 0; i < r; i++) {
                if (F[(x + i) * H + y + r] == F[(x + i) * H + y + r - 1]) {
                  delta -= scoreWeight[x + i][y + r] + scoreWeight[x + i][y + r - 1];
                } else if (F[(x + i) * H + y + r] == F[(x + r - 1) * H + y + r - 1 - i]) {
                  delta += scoreWeight[x + i][y + r] + scoreWeight[x + i][y + r - 1];
                }
              }
            } else {
              edge = 1;
            }
            if (!edge) {
              if (x == 1 || y == 1 || x + r == W - 1 || y + r == H - 1) {
                edge = 1;
              }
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
              for (int i = 1; i < r - 1; i++) {
                if (F[(x + i) * H + y] == F[(x + i - 1) * H + y] ||
                    F[(x + i) * H + y] == F[(x + i + 1) * H + y] ||
                    F[(x + i) * H + y] == F[(x + i) * H + y + 1]) {
                  delta -= scoreWeight[x + i][y];
                  delta += scoreWeight[x + r - 1][y + i];
                }
                if (F[(x + i) * H + y + r - 1] == F[(x + i - 1) * H + y + r - 1] ||
                    F[(x + i) * H + y + r - 1] == F[(x + i + 1) * H + y + r - 1] ||
                    F[(x + i) * H + y + r - 1] == F[(x + i) * H + y + r - 2]) {
                  delta -= scoreWeight[x + i][y + r - 1];
                  delta += scoreWeight[x][y + i];
                }
              }
              for (int j = 0; j < r; j++) {
                if (F[(x + r - 1) * H + y + j] == F[(x + r - 2) * H + y + j] ||
                    (j != 0 && F[(x + r - 1) * H + y + j] ==
                                   F[(x + r - 1) * H + y + j - 1]) ||
                    (j != r - 1 && F[(x + r - 1) * H + y + j] ==
                                    F[(x + r - 1) * H + y + j + 1])) {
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
              for (int i = 2; i < r - 2; i++) {
                if (F[(x + i) * H + y + 1] == F[(x + i) * H + y] ||
                    F[(x + i) * H + y + 1] == F[(x + i) * H + y + 2] ||
                    F[(x + i) * H + y + 1] == F[(x + i - 1) * H + y + 1] ||
                    F[(x + i) * H + y + 1] == F[(x + i + 1) * H + y + 1]) {
                  delta -= scoreWeight[x + i][y + 1];
                  delta += scoreWeight[x + r - 2][y + i];
                }
                if (F[(x + i) * H + y + r - 2] == F[(x + i) * H + y + r - 3] ||
                    F[(x + i) * H + y + r - 2] == F[(x + i) * H + y + r - 1] ||
                    F[(x + i) * H + y + r - 2] == F[(x + i - 1) * H + y + r - 2] ||
                    F[(x + i) * H + y + r - 2] == F[(x + i + 1) * H + y + r - 2]) {
                  delta -= scoreWeight[x + i][y + r - 2];
                  delta += scoreWeight[x + 1][y + i];
                }
              }
              for (int j = 1; j < r - 1; j++) {
                if (F[(x + r - 2) * H + y + j] == F[(x + r - 3) * H + y + j] ||
                    F[(x + r - 2) * H + y + j] == F[(x + r - 1) * H + y + j] ||
                    F[(x + r - 2) * H + y + j] ==
                        F[(x + r - 2) * H + y + j - 1] ||
                    F[(x + r - 2) * H + y + j] ==
                        F[(x + r - 2) * H + y + j + 1]) {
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
    for (int i = 0; i < 21; i++) {
      while (!Qpala[i].empty()) {
        if (Q.size() < static_cast<size_t>(beamW) ||
            Qpala[i].top().first < Q.top().first) {
          Q.push(Qpala[i].top());
        }
        while (Q.size() >= static_cast<size_t>(beamW)) {
          Q.pop();
        }
        Qpala[i].pop();
      }
    }
    while (!Q.empty()) {
      string F = Q.top().second.first;
      string G =
          michibiki(Q.top().second.second >> 16, (Q.top().second.second >> 8) & 0xFF,
                    Q.top().second.second & 0xFF, F, W, H);
      if (M.try_emplace(G, make_pair(M[Q.top().second.first].first + 1,
                                     Q.top().second))
              .second) {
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

void solveN12(int begin[][24], int N, bool fast_mode = false) {
  opss.clear();
  if (N > 12) {
    return;
  }

  int smallField[24][24] = {};
  for (int i = 0; i < N; ++i) {
    for (int j = 0; j < N; ++j) {
      smallField[i][j] = begin[i][j];
    }
  }

  conq(0, 0, smallField, N, N, fast_mode);
}

std::vector<Action> solve_center12_block(const std::vector<std::vector<int>>& grid,
                                         int offset) {
  std::vector<Action> result;
  if (offset < 0 || grid.size() < static_cast<size_t>(offset + 12))
    return result;
  int center[24][24] = {};
  for (int y = 0; y < 12; ++y) {
    if (grid[offset + y].size() < static_cast<size_t>(offset + 12))
      return {};
    for (int x = 0; x < 12; ++x) {
      center[x][y] = grid[offset + y][offset + x];
    }
  }

  // Center block is already partially organized by the outer 24x24 solve,
  // so we can run the 12x12 solver in a faster mode.
  solveN12(center, 12, /*fast_mode=*/false);

  result.reserve(opss.size());
  for (int code : opss) {
    int x = (code >> 16) + offset;
    int y = ((code >> 8) & 0xFF) + offset;
    int n = code & 0xFF;
    result.emplace_back(x, y, n);
  }
  return result;
}

}  // namespace N12Solver


// Utilities -------------------------------------------------------------------
bool is_json_path(const std::string& path) {
  return path.size() >= 5 && path.compare(path.size() - 5, 5, ".json") == 0;
}

void write_actions_json(const std::vector<Action>& actions, int board_size,
                        std::ostream& os) {
  os << "{\n  \"ops\": [";
  for (size_t i = 0; i < actions.size(); i++) {
    const auto [x, y, n] = actions[i].decode();
    assert(0 <= x && x + n <= board_size);
    assert(0 <= y && y + n <= board_size);
    assert(n >= 2);
    os << (i == 0 ? "\n" : ",\n") << "    {\"x\": " << x << ", \"y\": " << y
       << ", \"n\": " << n << "}";
  }
  if (!actions.empty()) os << "\n";
  os << "  ]\n}\n";
}

std::vector<std::vector<int>> apply_actions_to_grid(
    const std::vector<std::vector<int>>& grid,
    const std::vector<Action>& actions) {
  auto updated = grid;
  for (const auto& act : actions) {
    cw_grid(updated, act);
  }
  return updated;
}

// Main ------------------------------------------------------------------------
int main(int argc, char* argv[]) {
  std::string file_name_in = "input.json";
  std::string file_name_out = "output.json";
  if (argc >= 2) file_name_in = argv[1];
  if (argc >= 3) file_name_out = argv[2];

  if (!is_json_path(file_name_in) || !is_json_path(file_name_out)) {
    std::cerr << "Input/output paths must end with .json" << std::endl;
    return 1;
  }

  Input input;
  std::ifstream ifs(file_name_in);
  if (!ifs.is_open()) {
    std::cerr << "Failed to open input file: " << file_name_in << std::endl;
    return 1;
  }
  if (!input.input(ifs)) {
    std::cerr << "Failed to parse input JSON" << std::endl;
    return 1;
  }
  if (input.N_ != 24) {
    std::cerr << "Warning: expected a 24x24 instance, got " << input.N_
              << ". Proceeding anyway." << std::endl;
  }

  unsigned int hw_threads = std::thread::hardware_concurrency();
  if (hw_threads > 0) {
    int num_threads_to_use = hw_threads > 1 ? hw_threads - 1 : 1;
    BigSolver::set_parallel_threads(num_threads_to_use);
  }

  auto actions = BigSolver::solve(input);
  size_t outer_ops = actions.size();

  std::vector<Action> center_actions;
  if (input.N_ == 24) {
    const int offset = (input.N_ - 12) / 2;
    auto grid_after_24 = apply_actions_to_grid(input.grid_, actions);
    center_actions = N12Solver::solve_center12_block(grid_after_24, offset);
    actions.insert(actions.end(), center_actions.begin(), center_actions.end());
    std::cout << "Center 12x12 ops: " << center_actions.size()
              << " (offset by " << offset << ")\n";
  }

  std::ofstream ofs(file_name_out);
  if (!ofs.is_open()) {
    std::cerr << "Failed to open output file: " << file_name_out << std::endl;
    return 1;
  }
  write_actions_json(actions, input.N_, ofs);

  std::cout << "Solved " << input.N_ << "x" << input.N_ << " with "
            << outer_ops << " operations for outer/initial solve";
  if (!center_actions.empty()) {
    std::cout << " + " << center_actions.size() << " for center 12x12";
  }
  std::cout << ". Output -> " << file_name_out << std::endl;
  return 0;
}
