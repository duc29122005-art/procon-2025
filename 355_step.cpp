#include <algorithm>
#include <array>
#include <atomic>
#include <cassert>
#include <chrono>
#include <cctype>
#include <cstdlib>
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

inline bool env_flag_enabled(const char* key) {
  const char* v = std::getenv(key);
  return v && (v[0] == '1' || v[0] == 'T' || v[0] == 't' || v[0] == 'y' ||
               v[0] == 'Y');
}

// ---------------------------------------------------------------------------
// Ring / layer helper structs
// ---------------------------------------------------------------------------
enum class Band { Top = 0, Right = 1, Bottom = 2, Left = 3 };

struct LayerInfo {
  int offset{0};
  int side{0};
  int end() const { return offset + side; }
  bool valid() const { return side > 0; }
};

struct BlockTarget {
  LayerInfo layer;
  Band band{Band::Top};
  int start{0};   // start coordinate along the band (x for top/bottom, y for left/right)
  int k{1};       // block length
  int target_pairs{1};
};

inline bool pos_in_layer(const LayerInfo& layer, int x, int y) {
  return layer.offset <= x && x < layer.end() && layer.offset <= y &&
         y < layer.end();
}

inline bool block_fits(const BlockTarget& blk) {
  const int lim = blk.layer.end();
  return blk.layer.valid() && blk.k > 0 && blk.k <= blk.layer.side &&
         blk.start >= blk.layer.offset && blk.start + blk.k <= lim;
}

// Enumerate the vertical pairs that live inside a 2xk block on a band.
inline std::vector<std::pair<Pos, Pos>> enumerate_block_pairs(const BlockTarget& blk) {
  std::vector<std::pair<Pos, Pos>> pairs;
  if (!block_fits(blk)) return pairs;
  pairs.reserve(blk.k);
  const int o = blk.layer.offset;
  const int s = blk.layer.side;
  switch (blk.band) {
    case Band::Top: {
      int y0 = o, y1 = o + 1;
      for (int dx = 0; dx < blk.k; ++dx) {
        int x = blk.start + dx;
        pairs.emplace_back(Pos(y0, x), Pos(y1, x));
      }
      break;
    }
    case Band::Bottom: {
      int y0 = o + s - 2, y1 = o + s - 1;
      for (int dx = 0; dx < blk.k; ++dx) {
        int x = blk.start + dx;
        pairs.emplace_back(Pos(y0, x), Pos(y1, x));
      }
      break;
    }
    case Band::Left: {
      int x0 = o, x1 = o + 1;
      for (int dy = 0; dy < blk.k; ++dy) {
        int y = blk.start + dy;
        pairs.emplace_back(Pos(y, x0), Pos(y, x1));
      }
      break;
    }
    case Band::Right: {
      int x0 = o + s - 2, x1 = o + s - 1;
      for (int dy = 0; dy < blk.k; ++dy) {
        int y = blk.start + dy;
        pairs.emplace_back(Pos(y, x0), Pos(y, x1));
      }
      break;
    }
  }
  return pairs;
}

struct LayerScheduler {
  LayerInfo layer;
  Band band{Band::Top};
  int start{0};
  int k_idx{0};
  bool done{false};

  LayerScheduler() = default;
  explicit LayerScheduler(int N) { init(N); }

  void init(int N) {
    layer = {0, N};
    band = Band::Top;
    start = layer.offset;
    k_idx = 0;
    done = false;
  }

  // Order of block sizes to try inside a band.
  static constexpr std::array<int, 3> k_list{3, 2, 1};

  BlockTarget current_block() const {
    if (done || !layer.valid()) return {};
    BlockTarget blk;
    blk.layer = layer;
    blk.band = band;
    blk.k = k_list[k_idx];
    blk.target_pairs = std::max(1, blk.k - 1);  // aim to lock most of the block
    blk.start = start;
    return blk;
  }

  // Advance cursor inside current band. When exhausted, move to next k size,
  // then next band, then shrink layer.
  void advance() {
    if (done) return;
    start += k_list[k_idx];
    const int lim = layer.end();
    if (start + k_list[k_idx] > lim) {
      start = layer.offset;
      k_idx++;
      if (k_idx >= static_cast<int>(k_list.size())) {
        k_idx = 0;
        // rotate to next band
        band = static_cast<Band>((static_cast<int>(band) + 1) % 4);
        if (band == Band::Top) {  // finished full loop of 4 bands
          // shrink layer by 2 on each side
          layer.offset += 2;
          layer.side -= 4;
          if (layer.side <= 12) {
            done = true;
            return;
          }
          if (layer.side <= 0) {
            done = true;
            return;
          }
        }
      }
    }
    if (!layer.valid()) done = true;
  }
};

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

struct State;  // fwd
long long calc_weighted_score(const State& st);
std::vector<std::vector<Action>> generate_moves(const State& st,
                                                const BlockTarget& blk);
int count_new_pairs(const State& before, const State& after);
bool is_in_12x2_zone(const Pos& p, int N);
int calc_12x2_zone_bonus(const State& st);
int count_orientation_changes(const State& before, const State& after);
int get_pair_orientation(const State& st, const Pos& p, const Pos& q);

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
  bool use_block_scheduler;
  LayerScheduler scheduler;
  BlockTarget current_block;
  int current_block_pairs;
  bool scheduler_finished;

  State(const std::vector<std::vector<int>>& pgrid, bool enable_block_scheduler = false) {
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
    use_block_scheduler = enable_block_scheduler;
    scheduler_finished = false;
    if (use_block_scheduler) {
      scheduler.init(N);
      current_block = scheduler.current_block();
      current_block_pairs = count_pairs_in_block(current_block);
    } else {
      proceed_to_next_target();
    }
  }
  State(const Input& input = Input(), bool enable_block_scheduler = false)
      : State(input.grid_, enable_block_scheduler) {}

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
    if (use_block_scheduler) {
      return cand_block(num);
    }
    tp = tp_tq_table[tp_tq_table_id].first;
    tq = tp_tq_table[tp_tq_table_id].second;
    if (should_skip_current_pair()) return {{}};
    return bfs_actions(num);
  }

  // Block-oriented candidate generator: search short sequences that increase
  // pair count inside the current staging block.
  std::vector<std::vector<Action>> cand_block(int num) {
    std::vector<std::vector<Action>> out;
    if (scheduler_finished) {
      is_finished = true;
      return out;
    }
    if (!block_fits(current_block)) {
      scheduler_finished = true;
      is_finished = true;
      return out;
    }
    current_block_pairs = count_pairs_in_block(current_block);
    if (current_block_pairs >= current_block.target_pairs) {
      out.push_back({});  // allow immediate confirmation/advance
      return out;
    }

    auto moves = generate_moves(*this, current_block);
    if (moves.empty()) return out;

    struct Node {
      State st;
      std::vector<Action> seq;
      int pairs;
      long long gscore;
      int zone12x2;      // Bonus cho vung 12x2
      int new_pairs;     // Cap phu tao ra (side-effect)
      int orientation_changes;  // So cap thay doi huong (penalty)
    };

    // Luu trang thai truoc de tinh new_pairs va orientation_changes
    State base_state = *this;
    long long base_score = calc_weighted_score(base_state);

    auto eval_state = [&](const State& s, bool calc_ori = true) {
      const int p = s.count_pairs_in_block(s.current_block);
      long long sc = calc_weighted_score(s);
      // Tinh bonus cho vung 12x2
      int zone = calc_12x2_zone_bonus(s);
      // So cap phu tao ra (chi can score, khong can so luong)
      int new_p = static_cast<int>(sc - base_score);
      // So cap thay doi huong (dọc ↔ ngang)
      int ori_changes = calc_ori ? count_orientation_changes(base_state, s) : 0;
      return std::make_tuple(p, sc, zone, new_p, ori_changes);
    };

    std::vector<Node> layer;
    layer.reserve(moves.size());
    for (const auto& macro : moves) {
      State ns = *this;
      ns.advance_with_ban(macro);
      auto [p, sc, zone, new_p, ori_changes] = eval_state(ns);
      layer.push_back(Node{std::move(ns), macro, p, sc, zone, new_p, ori_changes});
    }

    auto cmp = [&](const Node& A, const Node& B) {
      //Uu tien theo thu tu:
      //1. So cap trong block (cao nhat)
      //2. Tong score + bonus 12x2 + side-effect pairs - orientation_penalty (nhe hon)
      //3. Dãy ngan hon
      // Giam penalty orientation xuong de tranh bo nhung duong di tot
      long long scoreA = A.gscore + A.zone12x2 * 2 + A.new_pairs * 5 - A.orientation_changes * 3;
      long long scoreB = B.gscore + B.zone12x2 * 2 + B.new_pairs * 5 - B.orientation_changes * 3;
      if (A.pairs != B.pairs) return A.pairs > B.pairs;
      if (scoreA != scoreB) return scoreA > scoreB;
      return A.seq.size() < B.seq.size();
    };
    std::sort(layer.begin(), layer.end(), cmp);

    // Optionally deepen search to depth 2 for top candidates.
    const int deepen = std::min<int>(4, (int)layer.size());
    std::vector<Node> depth2;
    for (int i = 0; i < deepen; ++i) {
      for (const auto& macro : moves) {
        State ns = layer[i].st;
        ns.advance_with_ban(macro);
        auto [p2, sc2, zone2, new_p2, ori2] = eval_state(ns, false);
        auto seq = layer[i].seq;
        seq.insert(seq.end(), macro.begin(), macro.end());
        depth2.push_back(Node{std::move(ns), std::move(seq), p2, sc2, zone2, new_p2, ori2});
      }
    }
    layer.insert(layer.end(), depth2.begin(), depth2.end());
    std::sort(layer.begin(), layer.end(), cmp);
    if ((int)layer.size() > num) layer.resize(num);
    for (auto& n : layer) out.push_back(std::move(n.seq));
    return out;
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

  void advance_with_ban(const std::vector<Action>& actions) {
    for (auto a : actions) advance_with_ban(a);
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

  int count_pairs_in_block(const BlockTarget& blk) const {
    if (!block_fits(blk)) return 0;
    int cnt = 0;
    for (auto [p, q] : enumerate_block_pairs(blk)) {
      if (entity[p.y][p.x] == entity[q.y][q.x]) cnt++;
    }
    return cnt;
  }

  std::vector<std::pair<Pos, Pos>> list_unconfirmed_edges(
      const BlockTarget& blk) const {
    std::vector<std::pair<Pos, Pos>> edges;
    if (!block_fits(blk)) return edges;
    for (auto [p, q] : enumerate_block_pairs(blk)) {
      const int e = entity[p.y][p.x];
      if (e == entity[q.y][q.x] && !(ban[p.y][p.x] || ban[q.y][q.x])) {
        edges.emplace_back(p, q);
      }
    }
    return edges;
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
    if (use_block_scheduler) {
      update_block(actions);
      return;
    }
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

  void update_block(const std::vector<Action>& actions) {
    if (is_finished) return;
    history.insert(history.end(), actions.begin(), actions.end());
    advance_with_ban(actions);
    current_block_pairs = count_pairs_in_block(current_block);
    if (current_block_pairs >= current_block.target_pairs) {
      for (auto [p, q] : enumerate_block_pairs(current_block)) {
        if (entity[p.y][p.x] == entity[q.y][q.x]) {
          if (!ban[p.y][p.x]) confirm_pos(p);
          if (!ban[q.y][q.x]) confirm_pos(q);
        }
      }
      scheduler.advance();
      current_block = scheduler.current_block();
      current_block_pairs = count_pairs_in_block(current_block);
      scheduler_finished = !block_fits(current_block) || !current_block.layer.valid();
    }
    if (scheduler_finished) {
      is_finished = true;
    }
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

// Đếm số cặp mới tạo ra sau khi áp dụng action (bonus cho side-effect pairs)
inline int count_new_pairs(const State& before, const State& after) {
  int diff = 0;
  // Đếm cặp đứng gần nhau (hình vuông/chữ nhật 2×k)
  for (int y = 0; y < before.N; y++) {
    for (int x = 0; x < before.N; x++) {
      // Cặp dọc
      if (y + 1 < before.N) {
        bool before_pair = before.entity[y][x] == before.entity[y + 1][x];
        bool after_pair = after.entity[y][x] == after.entity[y + 1][x];
        if (!before_pair && after_pair) diff++;
      }
      // Cặp ngang
      if (x + 1 < before.N) {
        bool before_pair = before.entity[y][x] == before.entity[y][x + 1];
        bool after_pair = after.entity[y][x] == after.entity[y][x + 1];
        if (!before_pair && after_pair) diff++;
      }
    }
  }
  return diff;
}

// Kiểm tra xem vị trí có nằm trong vùng 12×2 ưu tiên không (hàng 10-11, các cột)
inline bool is_in_12x2_zone(const Pos& p, int N) {
  // Vùng 12×2: hàng 10-11 (0-indexed), các cột từ 0 đến N-1
  return (p.y == 10 || p.y == 11);
}

// Tính bonus cho cặp nằm trong vùng 12×2
inline int calc_12x2_zone_bonus(const State& st) {
  int bonus = 0;
  for (int y = 0; y < st.N; y++) {
    for (int x = 0; x < st.N; x++) {
      if (!is_in_12x2_zone(Pos(y, x), st.N)) continue;
      // Cặp dọc trong vùng 12×2
      if (y + 1 < st.N && st.entity[y][x] == st.entity[y + 1][x]) {
        bonus += cell_weight[y][x] + cell_weight[y + 1][x];
      }
      // Cặp ngang trong vùng 12×2
      if (x + 1 < st.N && st.entity[y][x] == st.entity[y][x + 1]) {
        bonus += cell_weight[y][x] + cell_weight[y][x + 1];
      }
    }
  }
  return bonus;
}

// Lấy hướng của cặp: 0 = không phải cặp, 1 = dọc, 2 = ngang
inline int get_pair_orientation(const State& st, const Pos& p, const Pos& q) {
  if (p.y == -1 || q.y == -1) return 0;  // Không phải cặp
  // Kiểm tra dọc (L1dist = 1 và cùng cột)
  if (abs(p.y - q.y) == 1 && p.x == q.x) return 1;
  // Kiểm tra ngang (L1dist = 1 và cùng hàng)
  if (abs(p.x - q.x) == 1 && p.y == q.y) return 2;
  return 0;  // Không phải cặp (có thể là hình chữ nhật 2xk)
}

// Đếm số cặp thay đổi hướng (dọc ↔ ngang) sau khi xoay
// Penalty cao nếu cặp đang dọc thành ngang hoặc ngang thành dọc
inline int count_orientation_changes(const State& before, const State& after) {
  int changes = 0;
  // Duyệt tất cả các cặp trong state trước
  for (int e = 0; e < (int)before.entity_to_poses.size(); e++) {
    const auto& pq_before = before.entity_to_poses[e];
    const auto& pq_after = after.entity_to_poses[e];
    // Chỉ quan tâm các cặp đã được xác nhận (cả 2 vị trí đều valid)
    if (pq_before.first.y == -1 || pq_after.first.y == -1) continue;
    int ori_before = get_pair_orientation(before, pq_before.first, pq_before.second);
    int ori_after = get_pair_orientation(after, pq_after.first, pq_after.second);
    // Đếm nếu chuyển từ dọc (1) ↔ ngang (2)
    if (ori_before != 0 && ori_after != 0 && ori_before != ori_after) {
      changes++;
    }
  }
  return changes;
}

// Check whether an action touches banned cells.
inline bool action_hits_ban(const State& st, const Action& a) {
  auto [ax, ay, an] = a.decode();
  for (int y = ay; y < ay + an; ++y) {
    for (int x = ax; x < ax + an; ++x) {
      if (st.ban[y][x]) return true;
    }
  }
  return false;
}

// Build ring-shift primitives: rotate outer layer CW (or CCW) while almost
// preserving the inner square by compensating with an inverse rotate.
inline std::vector<Action> ring_shift_actions(const State& st, const LayerInfo& layer,
                                              int step, bool cw = true) {
  std::vector<Action> seq;
  if (!layer.valid() || layer.side < 3 || step <= 0) return seq;
  Action outer(layer.offset, layer.offset, layer.side);
  Action inner(layer.offset + 1, layer.offset + 1, layer.side - 2);
  if (action_hits_ban(st, outer) || action_hits_ban(st, inner)) return seq;

  for (int i = 0; i < step; ++i) {
    if (cw) {  // outer CW, inner CCW (CW^3)
      seq.push_back(outer);
      seq.push_back(inner);
      seq.push_back(inner);
      seq.push_back(inner);
    } else {  // outer CCW (CW^3), inner CW
      seq.push_back(outer);
      seq.push_back(outer);
      seq.push_back(outer);
      seq.push_back(inner);
    }
  }
  return seq;
}

// Local mixing moves near a staging band (currently top/bottom/left/right).
inline std::vector<Action> generate_local_moves(const State& st,
                                                const BlockTarget& blk) {
  std::vector<Action> acts;
  if (!block_fits(blk)) return acts;
  const int o = blk.layer.offset;
  const int S = blk.layer.side;
  auto try_add = [&](int x, int y, int n) {
    if (x < 0 || y < 0 || x + n > st.N || y + n > st.N) return;
    Action a(x, y, n);
    if (!action_hits_ban(st, a)) acts.push_back(a);
  };

  switch (blk.band) {
    case Band::Top: {
      int y = o;
      for (int x = o; x + 2 <= o + S; ++x) try_add(x, y, 2);
      for (int x = o - 1; x + 3 <= o + S + 1; ++x) try_add(x, y, 3);
      for (int x = o - 2; x + 4 <= o + S + 2; ++x) try_add(x, y, 4);
      break;
    }
    case Band::Bottom: {
      int y = o + S - 2;
      for (int x = o; x + 2 <= o + S; ++x) try_add(x, y, 2);
      for (int x = o - 1; x + 3 <= o + S + 1; ++x) try_add(x, y - 1, 3);
      for (int x = o - 2; x + 4 <= o + S + 2; ++x) try_add(x, y - 2, 4);
      break;
    }
    case Band::Left: {
      int x = o;
      for (int y = o; y + 2 <= o + S; ++y) try_add(x, y, 2);
      for (int y = o - 1; y + 3 <= o + S + 1; ++y) try_add(x, y, 3);
      for (int y = o - 2; y + 4 <= o + S + 2; ++y) try_add(x, y, 4);
      break;
    }
    case Band::Right: {
      int x = o + S - 2;
      for (int y = o; y + 2 <= o + S; ++y) try_add(x, y, 2);
      for (int y = o - 1; y + 3 <= o + S + 1; ++y) try_add(x - 1, y, 3);
      for (int y = o - 2; y + 4 <= o + S + 2; ++y) try_add(x - 2, y, 4);
      break;
    }
  }
  return acts;
}

inline std::vector<std::vector<Action>> generate_moves(const State& st,
                                                       const BlockTarget& blk) {
  std::vector<std::vector<Action>> actions;
  if (!block_fits(blk)) return actions;
  // Ring shifts (one or two steps each direction) as macro moves.
  auto rs1 = ring_shift_actions(st, blk.layer, 1, true);
  if (!rs1.empty()) actions.push_back(rs1);
  auto rs2 = ring_shift_actions(st, blk.layer, 2, true);
  if (!rs2.empty()) actions.push_back(rs2);
  auto rs_ccw = ring_shift_actions(st, blk.layer, 1, false);
  if (!rs_ccw.empty()) actions.push_back(rs_ccw);

  // Local staging moves (single-action macros).
  auto locals = generate_local_moves(st, blk);
  for (auto a : locals) actions.push_back({a});

  // Deduplicate by sequence content.
  std::sort(actions.begin(), actions.end());
  actions.erase(std::unique(actions.begin(), actions.end()), actions.end());
  return actions;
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
    int orientation_changes;  // So cap da thay doi huong (cho block_scheduler)
  };

  // Heuristic: uu tien it buoc, tp/tq gan, va score adjacency cao.
  // Co them: bonus cho vung 12x2, side-effect pairs, va penalty cho orientation changes
  auto priority = [&](const Node& n) {
    if (n.state.use_block_scheduler) {
      // Strongly prioritize blocks with higher pair count, then shorter seq.
      // Them bonus cho vung 12x2 va penalty orientation changes
      int zone12x2_bonus = calc_12x2_zone_bonus(n.state);
      double zone_bonus = zone12x2_bonus * 0.1;
      // Penalty cho orientation changes (giam xuong de khong qua aggressive)
      double ori_penalty = n.orientation_changes * 0.2;
      double pseudo = n.turn - 2000.0 * (double)n.state.current_block_pairs - zone_bonus + ori_penalty;
      return std::make_tuple(pseudo, (double)n.turn,
                             (double)n.state.current_block.start,
                             (double)n.state.current_block.k);
    } else {
      constexpr double SCORE_BONUS = 0.04;  // Tuned value
      constexpr double ZONE12x2_BONUS = 0.05;  // Bonus cho vung 12x2
      const double gap = n.state.tp.L1dist(n.state.tq);
      // Tinh bonus cho vung 12x2
      int zone12x2 = calc_12x2_zone_bonus(n.state);
      double pseudo_turn = n.turn - SCORE_BONUS * (double)n.score -
                           (double)(0.6 * n.state.pair_num) -
                           ZONE12x2_BONUS * (double)zone12x2;
      return std::make_tuple(pseudo_turn, gap, (double)n.turn,
                             (double)n.state.tp_tq_table_id);
    }
  };
  auto better = [&](const Node& a, const Node& b) {
    auto pa = priority(a);
    auto pb = priority(b);
    return pa < pb;
  };

  Vec<Node> beam;
  beam.push_back({0, init_state, calc_weighted_score(init_state), 0});
  State best_state = init_state;
  bool timed_out = false;

  // Kiem tra da ghep xong chua: tat ca cac cap da duoc ghép (adjacent)
  auto is_solved = [&](const State& s) -> bool {
    // Kiem tra tat ca cac cap cung so co nam canh nhau hay khong
    // Neu pair_num == tong so cap can thiet thi da ghep xong
    const int max_pairs = s.N * s.N / 2;  // Tong so cap can co
    // So sanh voi so cap thuc te da co tren ban co
    // Kiem tra tung cap: neu 2 vi tri cung entity nam canh nhau
    int actual_pairs = 0;
    for (int y = 0; y < s.N; y++) {
      for (int x = 0; x < s.N; x++) {
        // Kiem tra cap doc (2 o cung cot, lien ke)
        if (y + 1 < s.N && s.entity[y][x] == s.entity[y + 1][x]) {
          // Chi dem mot lan cho moi cap
          if (s.entity[y][x] <= s.entity[y + 1][x]) actual_pairs++;
        }
        // Kiem tra cap ngang (2 o cung hang, lien ke)
        if (x + 1 < s.N && s.entity[y][x] == s.entity[y][x + 1]) {
          // Chi dem mot lan cho moi cap
          if (s.entity[y][x] <= s.entity[y][x + 1]) actual_pairs++;
        }
      }
    }
    // Neu so cap thuc te bang tong so cap can co thi da ghep xong
    return actual_pairs >= max_pairs;
  };

  double prev_throughput = -1.0;

  for (int depth = 0;; depth++) {
    // Chay den khi ghep xong (tat ca cap duoc confirm) hoac het time limit
    // KHONG kiem tra is_solved o day vi co the dung som qua
    // Chi kiem tra time limit
    // if (time_limit > 0 && total.now() > time_limit) {
    //   timed_out = true;
    //   break;
    // }

    // Chi break khi state.is_finished = true (da xu ly xong)
    if (!beam.empty() && beam[0].state.is_finished) {
      break;
    }

    const int BW = 150 * (10 + depth / 10);  // Tang beam width de tim nhieu duong hon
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
        auto cands = node.state.cand(40);
        for (auto& seq : cands) {
          State ns = node.state;
          ns.update(seq);
          int nt = node.turn + (int)seq.size();
          long long sc = calc_weighted_score(ns);
          // Tinh orientation changes tu parent node
          int ori_changes = count_orientation_changes(node.state, ns);
          local.push_back({nt, std::move(ns), sc, ori_changes});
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

    // Cap nhat best_state neu co trang thai tot hon
    if (!next.empty()) {
      auto it = std::min_element(
          next.begin(), next.end(),
          [&](const Node& A, const Node& B) { return better(A, B); });
      if (calc_weighted_score(it->state) > calc_weighted_score(best_state)) {
        best_state = it->state;
      }
    }

    beam.swap(next);

    // Break neu state da hoan thanh (is_finished = true)
    if (!beam.empty() && beam[0].state.is_finished) {
      // Cap nhat best_state lan cuoi
      auto it = std::min_element(
          beam.begin(), beam.end(),
          [&](const Node& A, const Node& B) { return better(A, B); });
      best_state = it->state;
      break;
    }

    // Chay den khi ghep xong hoac het time limit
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

Vec<Action> solve(const Input& input, int tl = 800000) {
  BigSolver::init(input.N_, tl);
  build_action_table_ori2();
  const bool ring_mode = env_flag_enabled("RING_SOLVER");
  State state(input, ring_mode);
  int manual_total = manual_force_limit;
  int batch3_last = -1;
  int batch4_last = -1;
  if (!ring_mode) {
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
  }
  auto beam_result = beam_search(state);
  State best_state = beam_result.best_state;
  Vec<Action> answer = best_state.history;

  if (!ring_mode && N == 24) {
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
