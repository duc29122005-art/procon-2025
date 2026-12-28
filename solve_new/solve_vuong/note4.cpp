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
#include <iterator>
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

#ifndef CAND_FILTER_DEBUG
#define CAND_FILTER_DEBUG 0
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

inline bool cand_diag_enabled() { return env_flag_enabled("CAND_DIAG"); }

inline bool beam_skip_fallback_enabled() {
  const char* v = std::getenv("BEAM_SKIP_FALLBACK");
  if (!v) return true;  // default ON to avoid dead-beam stalls.
  return (v[0] == '1' || v[0] == 'T' || v[0] == 't' || v[0] == 'y' ||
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

  bool is_adjacent_tp_tq() const { return tp.L1dist(tq) == 1; }

  std::vector<std::pair<Pos, Pos>> split_partners() const {
    std::vector<std::pair<Pos, Pos>> out;
    if (!is_adjacent_tp_tq()) return out;
    if (tp.y == tq.y) {
      for (int dy : {-1, +1}) {
        Pos tp2(tp.y + dy, tp.x);
        Pos tq2(tq.y + dy, tq.x);
        if (0 <= tp2.y && tp2.y < N && 0 <= tq2.y && tq2.y < N) {
          out.emplace_back(tp2, tq2);
        }
      }
    } else if (tp.x == tq.x) {
      for (int dx : {-1, +1}) {
        Pos tp2(tp.y, tp.x + dx);
        Pos tq2(tq.y, tq.x + dx);
        if (0 <= tp2.x && tp2.x < N && 0 <= tq2.x && tq2.x < N) {
          out.emplace_back(tp2, tq2);
        }
      }
    }
    return out;
  }

  static bool is_split_pattern(int a, int b, int c, int d) {
    const bool col_pattern = (a == c && b == d && a != b);
    const bool row_pattern = (a == b && c == d && a != c);
    return col_pattern || row_pattern;
  }

  static bool has_split_pattern_now(const State& st) {
    if (!st.is_adjacent_tp_tq()) return false;
    const int a = st.entity[st.tp.y][st.tp.x];
    const int b = st.entity[st.tq.y][st.tq.x];
    for (auto [tp2, tq2] : st.split_partners()) {
      if (st.ban[tp2.y][tp2.x] || st.ban[tq2.y][tq2.x]) continue;
      const int c = st.entity[tp2.y][tp2.x];
      const int d = st.entity[tq2.y][tq2.x];
      if (is_split_pattern(a, b, c, d)) return true;
    }
    return false;
  }

  static bool will_confirm_after(const State& st, const std::vector<Action>& seq) {
    State sim = st;
    sim.advance(seq);  // advance only entity/poses/hash; does not touch ban
    const bool normal = (sim.entity[sim.tp.y][sim.tp.x] ==
                         sim.entity[sim.tq.y][sim.tq.x]);
    const bool split = has_split_pattern_now(sim);
    return normal || split;
  }

  static inline int id_of(const Pos& p, int board_size) {
    return p.y * board_size + p.x;
  }

  static inline Pos pos_of(int id, int board_size) {
    return Pos(id / board_size, id % board_size);
  }

  static inline uint64_t pack4(int a, int b, int c, int d) {
    return (uint64_t)a | ((uint64_t)b << 10) | ((uint64_t)c << 20) |
           ((uint64_t)d << 30);
  }

  static inline void unpack4(uint64_t key, int& a, int& b, int& c, int& d) {
    a = (int)(key & 1023ULL);
    b = (int)((key >> 10) & 1023ULL);
    c = (int)((key >> 20) & 1023ULL);
    d = (int)((key >> 30) & 1023ULL);
  }

  std::vector<Action> build_local_actions_for_split(const Pos& tp2,
                                                     const Pos& tq2) {
    int minx = std::min({tp.x, tq.x, tp2.x, tq2.x});
    int maxx = std::max({tp.x, tq.x, tp2.x, tq2.x});
    int miny = std::min({tp.y, tq.y, tp2.y, tq2.y});
    int maxy = std::max({tp.y, tq.y, tp2.y, tq2.y});

    const int margin = 2;
    minx = std::max(0, minx - margin);
    miny = std::max(0, miny - margin);
    maxx = std::min(N - 1, maxx + margin);
    maxy = std::min(N - 1, maxy + margin);

    std::vector<int> sizes = {2, 3, 4, 5, 6};
    if (N >= 8) sizes.push_back(8);
    if (N >= 10) sizes.push_back(10);
    if (N >= 12) sizes.push_back(12);
    if (N >= 16) sizes.push_back(16);
    if (N >= 20) sizes.push_back(20);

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

    std::vector<Action> acts;
    acts.reserve(512);

    for (int n : sizes) {
      if (n >= N) continue;
      int x0 = std::max(0, maxx - n + 1);
      int y0 = std::max(0, maxy - n + 1);
      int x1 = std::min(N - n, minx);
      int y1 = std::min(N - n, miny);

      x0 = std::max(0, x0 - margin);
      y0 = std::max(0, y0 - margin);
      x1 = std::min(N - n, x1 + margin);
      y1 = std::min(N - n, y1 + margin);
      if (x0 > x1 || y0 > y1) continue;

      for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
          if (forbid_tl12 && x == 0 && y == 0 && n == 12) continue;
          Action a(x, y, n);
          if (has_ban(a)) continue;
          acts.push_back(a);
        }
      }
    }

    std::sort(acts.begin(), acts.end());
    acts.erase(std::unique(acts.begin(), acts.end()), acts.end());
    return acts;
  }

  std::vector<std::vector<Action>> bfs_actions_split_variant(int num,
                                                              const Pos& tp2,
                                                              const Pos& tq2) {
    Timer tm;
    tm.start();
    std::vector<std::vector<Action>> out;
    if (num <= 0) return out;
    if (ban[tp2.y][tp2.x] || ban[tq2.y][tq2.x]) return out;
    int expanded_states = 0;

    const int a0 = id_of(tp, N);
    const int b0 = id_of(tq, N);
    const int c0 = id_of(tp2, N);
    const int d0 = id_of(tq2, N);

    auto is_goal = [&](int a, int b, int c, int d) {
      const int va = entity[pos_of(a, N).y][pos_of(a, N).x];
      const int vb = entity[pos_of(b, N).y][pos_of(b, N).x];
      const int vc = entity[pos_of(c, N).y][pos_of(c, N).x];
      const int vd = entity[pos_of(d, N).y][pos_of(d, N).x];
      return is_split_pattern(va, vb, vc, vd);
    };

    if (is_goal(a0, b0, c0, d0)) {
      out.emplace_back();
      if ((int)out.size() >= num) return out;
    }

    auto actions = build_local_actions_for_split(tp2, tq2);
    if (actions.empty()) return out;

    struct Pred {
      uint64_t prev;
      Action act;
    };

    std::unordered_map<uint64_t, Pred> pre;
    pre.reserve(200000);

    std::queue<uint64_t> q;
    uint64_t start = pack4(a0, b0, c0, d0);
    pre.emplace(start, Pred{start, Action()});
    q.push(start);

    while (!q.empty()) {
      if (tm.now() > 250) break;
      uint64_t cur = q.front();
      q.pop();
      expanded_states++;

      int a, b, c, d;
      unpack4(cur, a, b, c, d);
      Pos pa = pos_of(a, N);
      Pos pb = pos_of(b, N);
      Pos pc = pos_of(c, N);
      Pos pd = pos_of(d, N);

      for (const auto& act : actions) {
        Pos na = pa.get_pos_after_ccw(act);
        Pos nb = pb.get_pos_after_ccw(act);
        Pos nc = pc.get_pos_after_ccw(act);
        Pos nd = pd.get_pos_after_ccw(act);

        uint64_t nxt =
            pack4(id_of(na, N), id_of(nb, N), id_of(nc, N), id_of(nd, N));
        if (pre.find(nxt) != pre.end()) continue;

        pre.emplace(nxt, Pred{cur, act});
        q.push(nxt);

        int aa, bb, cc, dd;
        unpack4(nxt, aa, bb, cc, dd);
        if (is_goal(aa, bb, cc, dd)) {
          std::vector<Action> seq;
          uint64_t key = nxt;
          while (key != start) {
            auto it = pre.find(key);
            seq.push_back(it->second.act);
            key = it->second.prev;
          }
          out.push_back(std::move(seq));
          if ((int)out.size() >= num) return out;
        }
      }
    }
    if (cand_diag_enabled() && out.empty()) {
      std::cerr << "[bfs-split-empty]"
                << " tp_tq_id=" << tp_tq_table_id
                << " tp=(" << tp.y << "," << tp.x << ")"
                << " tq=(" << tq.y << "," << tq.x << ")"
                << " tp2=(" << tp2.y << "," << tp2.x << ")"
                << " tq2=(" << tq2.y << "," << tq2.x << ")"
                << " actions=" << actions.size()
                << " expanded=" << expanded_states
                << " ms=" << tm.now() << "\n";
    }
    return out;
  }

  std::vector<std::vector<Action>> bfs_actions_split(int num) {
    std::vector<std::vector<Action>> out;
    if (num <= 0) return out;
    if (is_finished || should_skip_current_pair()) return out;
    if (!is_adjacent_tp_tq()) return out;
    if (entity[tp.y][tp.x] == entity[tq.y][tq.x]) return out;

    for (auto [tp2, tq2] : split_partners()) {
      auto got = bfs_actions_split_variant(num - (int)out.size(), tp2, tq2);
      out.insert(out.end(), got.begin(), got.end());
      if ((int)out.size() >= num) break;
    }
    return out;
  }

  // ===== helper: get twin position of the entity at cell p =====
  Pos other_pos_of_entity_at(const Pos& p) const {
    int e = entity[p.y][p.x];
    auto pr = entity_to_poses[e];
    if (pr.first == p) return pr.second;
    return pr.first;
  }

  // ===== helper: build local actions around arbitrary focus positions =====
  std::vector<Action> build_local_actions_for_focus(
      const std::vector<Pos>& focus,
      int margin = 2,
      bool anchor_tight = false) {
    if (focus.empty()) return {};

    int minx = N, miny = N, maxx = -1, maxy = -1;
    for (const auto& p : focus) {
      minx = std::min(minx, p.x);
      maxx = std::max(maxx, p.x);
      miny = std::min(miny, p.y);
      maxy = std::max(maxy, p.y);
    }

    minx = std::max(0, minx - margin);
    miny = std::max(0, miny - margin);
    maxx = std::min(N - 1, maxx + margin);
    maxy = std::min(N - 1, maxy + margin);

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

    std::vector<int> sizes;
    if (anchor_tight) {
      sizes = {2, 3, 4, 5, 6};
      if (N >= 8) sizes.push_back(8);
      if (N >= 10) sizes.push_back(10);
      if (N >= 12) sizes.push_back(12);
    } else {
      sizes = {2, 3, 4, 5, 6};
      if (N >= 8) sizes.push_back(8);
      if (N >= 10) sizes.push_back(10);
      if (N >= 12) sizes.push_back(12);
      if (N >= 16) sizes.push_back(16);
      if (N >= 20) sizes.push_back(20);
    }

    std::vector<Action> acts;
    acts.reserve(512);

    for (int n : sizes) {
      if (n >= N) continue;

      int x0 = std::max(0, maxx - n + 1);
      int y0 = std::max(0, maxy - n + 1);
      int x1 = std::min(N - n, minx);
      int y1 = std::min(N - n, miny);
      if (x0 > x1 || y0 > y1) continue;

      for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
          if (forbid_tl12 && x == 0 && y == 0 && n == 12) continue;
          Action a(x, y, n);
          if (has_ban(a)) continue;
          acts.push_back(a);
        }
      }
    }

    std::sort(acts.begin(), acts.end());
    acts.erase(std::unique(acts.begin(), acts.end()), acts.end());
    return acts;
  }

  // ===== double-pair BFS variant (one anchor direction) =====
  std::vector<std::vector<Action>> bfs_actions_doublepair_variant(
      int num,
      bool anchor_on_tq,
      const Pos& tp2,
      const Pos& tq2) {
    Timer tm;
    tm.start();
    std::vector<std::vector<Action>> out;
    if (num <= 0) return out;

    if (ban[tp.y][tp.x] || ban[tq.y][tq.x] ||
        ban[tp2.y][tp2.x] || ban[tq2.y][tq2.x])
      return out;

    const int e_tp = entity[tp.y][tp.x];
    const int e_tq = entity[tq.y][tq.x];
    if (e_tp == e_tq) return out;

    // Find twins (other occurrence of each entity)
    Pos tp1 = other_pos_of_entity_at(tp);
    Pos tq1 = other_pos_of_entity_at(tq);

    if (ban[tp1.y][tp1.x] || ban[tq1.y][tq1.x]) return out;

    // Build action list focused by anchor
    std::vector<Pos> focus;
    focus.reserve(6);
    if (anchor_on_tq) {
      focus = {tq, tq1, tp, tq2, tp2};
    } else {
      focus = {tp, tp1, tq, tp2, tq2};
    }
    auto actions = build_local_actions_for_focus(
        focus, /*margin=*/2, /*anchor_tight=*/true);

    if (actions.empty()) return out;

    // Current positions of entity e_tp's two occurrences
    auto get_two_pos_ids = [&](int e) {
      auto pr = entity_to_poses[e];
      int a = id_of(pr.first, N);
      int b = id_of(pr.second, N);
      if (a > b) std::swap(a, b);
      return std::pair<int, int>(a, b);
    };

    auto [tpA0, tpB0] = get_two_pos_ids(e_tp);
    auto [tqA0, tqB0] = get_two_pos_ids(e_tq);

    // Target sets: {tp, tp2} for e_tp and {tq, tq2} for e_tq
    int t1 = id_of(tp, N), t2 = id_of(tp2, N);
    if (t1 > t2) std::swap(t1, t2);
    int u1 = id_of(tq, N), u2 = id_of(tq2, N);
    if (u1 > u2) std::swap(u1, u2);

    auto is_goal = [&](int a1, int a2, int b1, int b2) {
      return (a1 == t1 && a2 == t2 && b1 == u1 && b2 == u2);
    };

    // Already at goal?
    if (is_goal(tpA0, tpB0, tqA0, tqB0)) {
      out.emplace_back();
      if ((int)out.size() >= num) return out;
    }

    struct Pred {
      uint64_t prev;
      Action act;
    };

    std::unordered_map<uint64_t, Pred> pre;
    pre.reserve(200000);

    uint64_t start = pack4(tpA0, tpB0, tqA0, tqB0);
    pre.emplace(start, Pred{start, Action()});
    std::queue<uint64_t> q;
    q.push(start);

    while (!q.empty()) {
      if (tm.now() > 250) break;
      uint64_t cur = q.front();
      q.pop();

      int a1, a2, b1, b2;
      unpack4(cur, a1, a2, b1, b2);

      Pos pa1 = pos_of(a1, N), pa2 = pos_of(a2, N);
      Pos pb1 = pos_of(b1, N), pb2 = pos_of(b2, N);

      for (const auto& act : actions) {
        Pos na1 = pa1.get_pos_after_ccw(act);
        Pos na2 = pa2.get_pos_after_ccw(act);
        Pos nb1 = pb1.get_pos_after_ccw(act);
        Pos nb2 = pb2.get_pos_after_ccw(act);

        int ia1 = id_of(na1, N), ia2 = id_of(na2, N);
        int ib1 = id_of(nb1, N), ib2 = id_of(nb2, N);
        if (ia1 > ia2) std::swap(ia1, ia2);
        if (ib1 > ib2) std::swap(ib1, ib2);

        uint64_t nxt = pack4(ia1, ia2, ib1, ib2);
        if (pre.find(nxt) != pre.end()) continue;

        pre.emplace(nxt, Pred{cur, act});
        q.push(nxt);

        if (is_goal(ia1, ia2, ib1, ib2)) {
          std::vector<Action> seq;
          uint64_t key = nxt;
          while (key != start) {
            auto it = pre.find(key);
            seq.push_back(it->second.act);
            key = it->second.prev;
          }
          out.push_back(std::move(seq));
          if ((int)out.size() >= num) return out;
        }
      }
    }

    if (cand_diag_enabled() && out.empty()) {
      std::cerr << "[bfs-dpair-empty]"
                << " tp_tq_id=" << tp_tq_table_id
                << " anchor=" << (anchor_on_tq ? "tq" : "tp")
                << " tp=(" << tp.y << "," << tp.x << ")"
                << " tq=(" << tq.y << "," << tq.x << ")"
                << " tp2=(" << tp2.y << "," << tp2.x << ")"
                << " tq2=(" << tq2.y << "," << tq2.x << ")"
                << " tp1=(" << tp1.y << "," << tp1.x << ")"
                << " tq1=(" << tq1.y << "," << tq1.x << ")"
                << " actions=" << actions.size()
                << " ms=" << tm.now() << "\n";
    }
    return out;
  }

  // ===== double-pair BFS wrapper (both anchor directions) =====
  std::vector<std::vector<Action>> bfs_actions_doublepair(int num) {
    std::vector<std::vector<Action>> out;
    if (num <= 0) return out;
    if (is_finished || should_skip_current_pair()) return out;
    if (!is_adjacent_tp_tq()) return out;
    if (entity[tp.y][tp.x] == entity[tq.y][tq.x]) return out;

    auto partners = split_partners();
    if (partners.empty()) return out;

    constexpr int PER_DIR_CAP = 20;

    for (auto [tp2, tq2] : partners) {
      if ((int)out.size() >= num) break;

      // direction 1: anchor on tq
      {
        int want = std::min(PER_DIR_CAP, num - (int)out.size());
        auto got = bfs_actions_doublepair_variant(
            want, /*anchor_on_tq=*/true, tp2, tq2);
        out.insert(out.end(), got.begin(), got.end());
        if ((int)out.size() >= num) break;
      }

      // direction 2: anchor on tp
      {
        int want = std::min(PER_DIR_CAP, num - (int)out.size());
        auto got = bfs_actions_doublepair_variant(
            want, /*anchor_on_tq=*/false, tp2, tq2);
        out.insert(out.end(), got.begin(), got.end());
      }
    }
    return out;
  }

  // thread_local BFS
  std::vector<std::vector<Action>> bfs_actions(int num) {
    Timer tm;
    tm.start();
    const bool ban_scan_all_n = env_flag_enabled("BFS_BAN_CONTINUE");

    auto check_same = [&](Pos a, Pos b) -> bool {
      const int va = entity[a.y][a.x];
      const int vb = entity[b.y][b.x];

      // 1) Normal: same entity
      if (va == vb) return true;

      // 2) Split: need adjacency to form a 2x2 with the "partner" row/col
      if (a.L1dist(b) != 1) return false;

      // Temporarily treat (a,b) as (tp,tq) to reuse split_partners()
      Pos old_tp = tp, old_tq = tq;
      tp = a; tq = b;

      bool ok = false;
      for (auto [a2, b2] : split_partners()) {
        // (optional) respect ban the same way as split detector
        if (ban[a2.y][a2.x] || ban[b2.y][b2.x]) continue;

        const int vc = entity[a2.y][a2.x];
        const int vd = entity[b2.y][b2.x];

        // This matches both:
        //  4 4 / 5 5  (col_pattern)
        //  4 5 / 4 5  (row_pattern)
        if (State::is_split_pattern(va, vb, vc, vd)) {
          ok = true;
          break;
        }
      }

      tp = old_tp; tq = old_tq;
      return ok;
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
    int rejected_forbid_tl12 = 0;
    int rejected_has_ban = 0;
    int rejected_no_move = 0;
    int expanded_states = 0;

    if (check_same(tp, tq)) {
      out.emplace_back();
      if ((int)out.size() >= num) return out;
    }

    while (!q.empty()) {
      if (tm.now() > 2000 && !out.empty()) return out;
      auto [p, r] = q.front();
      q.pop();
      expanded_states++;
      for (int x = 0; x < N; x++) {
        for (int y = 0; y < N; y++) {
          for (int n = 2; n < N; n++) {
            if (x + n > N || y + n > N) break;
            Action a(x, y, n);
            if (forbid_tl12 && x == 0 && y == 0 && n == 12) {
              rejected_forbid_tl12++;
              continue;
            }
            if (has_ban(a)) {
              rejected_has_ban++;
              if (ban_scan_all_n)
                continue;
              else
                break;
            }
            Pos np = p.get_pos_after_ccw(a);
            Pos nr = r.get_pos_after_ccw(a);
            if (np == p && nr == r) {
              rejected_no_move++;
              continue;
            }
            auto& cell = tl_pre_action[np.y][np.x][nr.y][nr.x];
            if (cell.first < func_cnt) {
              cell.first = func_cnt;
              cell.second = a;
              q.emplace(np, nr);
              if (check_same(np, nr)) {
                std::vector<Action> seq;
                Pos wp = np, wq = nr;
                while (!(wp == tp && wq == tq)) {
                  Action back = tl_pre_action[wp.y][wp.x][wq.y][wq.x].second;
                  seq.push_back(back);
                  wp = wp.get_pos_after_cw(back);
                  wq = wq.get_pos_after_cw(back);
                }
                out.push_back(seq);
                if ((int)out.size() >= num) return out;
              }
            }
          }
        }
      }
    }
    if (cand_diag_enabled() && out.empty()) {
      std::cerr << "[bfs-normal-empty]"
                << " tp_tq_id=" << tp_tq_table_id
                << " tp=(" << tp.y << "," << tp.x << ")"
                << " tq=(" << tq.y << "," << tq.x << ")"
                << " expanded=" << expanded_states
                << " rej_ban=" << rejected_has_ban
                << " rej_tl12=" << rejected_forbid_tl12
                << " rej_nomove=" << rejected_no_move
                << " ms=" << tm.now() << "\n";
    }
    return out;
  }

  std::vector<std::vector<Action>> cand(int num) {
    if (is_finished) return {};
    if (num <= 0) return {};
    if (use_block_scheduler) {
      return cand_block(num);
    }
    tp = tp_tq_table[tp_tq_table_id].first;
    tq = tp_tq_table[tp_tq_table_id].second;
    if (should_skip_current_pair()) {
      if (cand_diag_enabled()) {
        const bool same_now = (entity[tp.y][tp.x] == entity[tq.y][tq.x]);
        std::cerr << "[cand-skip]"
                  << " tp_tq_table_id=" << tp_tq_table_id
                  << "/" << tp_tq_table.size()
                  << " tp=(" << tp.y << "," << tp.x << ")"
                  << " tq=(" << tq.y << "," << tq.x << ")"
                  << " ban_tp=" << ban[tp.y][tp.x]
                  << " ban_tq=" << ban[tq.y][tq.x]
                  << " same=" << same_now
                  << " adjacent=" << is_adjacent_tp_tq()
                  << " pair_num=" << pair_num << "\n";
      }
      return {{}};
    }
    const int want_split = std::min(num, std::max(1, num / 4));
    auto split = bfs_actions_split(want_split);
    const int want_dpair = std::min(num, std::max(1, num / 4));
    auto dpair = bfs_actions_doublepair(want_dpair);
    auto normal = bfs_actions(std::max(0, num - (int)split.size() - (int)dpair.size()));

    struct CandSrcStat {
      int input = 0;
      int accepted = 0;
      int rejected_duplicate = 0;
      int rejected_not_confirm = 0;
    };
    CandSrcStat stat_split;
    CandSrcStat stat_normal;
    CandSrcStat stat_split_fallback;
    CandSrcStat stat_normal_fallback;
    CandSrcStat stat_doublepair;

    auto stat_ref = [&](const char* src_name) -> CandSrcStat& {
      if (src_name[0] == 's') {
        if (src_name[5] == '\0') return stat_split;  // "split"
        return stat_split_fallback;                  // "split_fallback"
      }
      if (src_name[0] == 'n') {
        if (src_name[6] == '\0') return stat_normal;  // "normal"
        return stat_normal_fallback;                  // "normal_fallback"
      }
      if (src_name[0] == 'd') return stat_doublepair;  // "dpair"
      return stat_normal_fallback;
    };

    std::vector<std::vector<Action>> out;
    out.reserve(num);
    auto append_unique = [&](const std::vector<std::vector<Action>>& src,
                             const char* src_name) {
      auto& stat = stat_ref(src_name);
      stat.input += (int)src.size();
      for (const auto& seq : src) {
        if ((int)out.size() >= num) return;
        if (std::find(out.begin(), out.end(), seq) != out.end()) {
          stat.rejected_duplicate++;
          continue;
        }
        if (!will_confirm_after(*this, seq)) {
          stat.rejected_not_confirm++;
#if CAND_FILTER_DEBUG
          std::cerr << "[cand-filter] src=" << src_name
                    << " tp_id=" << id_of(tp, N)
                    << " tq_id=" << id_of(tq, N)
                    << " tp=(" << tp.y << "," << tp.x << ")"
                    << " tq=(" << tq.y << "," << tq.x << ")"
                    << " reason=not normal, not split"
                    << " seq_len=" << seq.size() << "\n";
#endif
          continue;
        }
        out.push_back(seq);
        stat.accepted++;
      }
    };

    append_unique(split, "split");
    append_unique(dpair, "dpair");
    append_unique(normal, "normal");
    if ((int)out.size() < num) {
      auto more_split = bfs_actions_split(num - (int)out.size());
      append_unique(more_split, "split_fallback");
    }
    if ((int)out.size() < num) {
      auto more_normal = bfs_actions(num - (int)out.size());
      append_unique(more_normal, "normal_fallback");
    }
    if ((int)out.size() < num) {
      int want_dp2 = std::min(40, num - (int)out.size());
      auto more_dp = bfs_actions_doublepair(want_dp2);
      append_unique(more_dp, "dpair");
    }
    if (out.empty()) {
      const std::vector<Action> empty_seq;
      if (will_confirm_after(*this, empty_seq)) {
        out.push_back(empty_seq);
      } else {
#if CAND_FILTER_DEBUG
        std::cerr << "[cand-filter] fallback-empty-rejected"
                  << " tp_id=" << id_of(tp, N)
                  << " tq_id=" << id_of(tq, N)
                  << " tp=(" << tp.y << "," << tp.x << ")"
                  << " tq=(" << tq.y << "," << tq.x << ")"
                  << " reason=not normal, not split\n";
#endif
      }
    }

    if (cand_diag_enabled()) {
      const bool same_now = (entity[tp.y][tp.x] == entity[tq.y][tq.x]);
      const bool is_adj = is_adjacent_tp_tq();
      if (out.empty()) {
        std::cerr << "[cand-empty]"
                  << " tp_tq_table_id=" << tp_tq_table_id
                  << "/" << tp_tq_table.size()
                  << " tp=(" << tp.y << "," << tp.x << ")"
                  << " tq=(" << tq.y << "," << tq.x << ")"
                  << " ban_tp=" << ban[tp.y][tp.x]
                  << " ban_tq=" << ban[tq.y][tq.x]
                  << " same=" << same_now
                  << " adjacent=" << is_adj
                  << " pair_num=" << pair_num
                  << " split_in=" << stat_split.input
                  << " split_ok=" << stat_split.accepted
                  << " split_dup=" << stat_split.rejected_duplicate
                  << " split_rej=" << stat_split.rejected_not_confirm
                  << " normal_in=" << stat_normal.input
                  << " normal_ok=" << stat_normal.accepted
                  << " normal_dup=" << stat_normal.rejected_duplicate
                  << " normal_rej=" << stat_normal.rejected_not_confirm
                  << " split_fb_in=" << stat_split_fallback.input
                  << " split_fb_ok=" << stat_split_fallback.accepted
                  << " split_fb_dup=" << stat_split_fallback.rejected_duplicate
                  << " split_fb_rej="
                  << stat_split_fallback.rejected_not_confirm
                  << " normal_fb_in=" << stat_normal_fallback.input
                  << " normal_fb_ok=" << stat_normal_fallback.accepted
                  << " normal_fb_dup=" << stat_normal_fallback.rejected_duplicate
                  << " normal_fb_rej="
                  << stat_normal_fallback.rejected_not_confirm
                  << " dpair_in=" << stat_doublepair.input
                  << " dpair_ok=" << stat_doublepair.accepted
                  << " dpair_dup=" << stat_doublepair.rejected_duplicate
                  << " dpair_rej=" << stat_doublepair.rejected_not_confirm
                  << "\n";
      }
    }
    return out;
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
    };

    auto eval_state = [&](const State& s) {
      const int p = s.count_pairs_in_block(s.current_block);
      long long sc = calc_weighted_score(s);
      return std::make_pair(p, sc);
    };

    std::vector<Node> layer;
    layer.reserve(moves.size());
    for (const auto& macro : moves) {
      State ns = *this;
      ns.advance_with_ban(macro);
      auto [p, sc] = eval_state(ns);
      layer.push_back(Node{std::move(ns), macro, p, sc});
    }

    auto cmp = [&](const Node& A, const Node& B) {
      // Prioritize block pairs strongly, then global score, then shorter seq.
      if (A.pairs != B.pairs) return A.pairs > B.pairs;
      if (A.gscore != B.gscore) return A.gscore > B.gscore;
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
        auto [p2, sc2] = eval_state(ns);
        auto seq = layer[i].seq;
        seq.insert(seq.end(), macro.begin(), macro.end());
        depth2.push_back(Node{std::move(ns), std::move(seq), p2, sc2});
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

  bool try_confirm_split_now() {
    if (!is_adjacent_tp_tq()) return false;
    for (auto [tp2, tq2] : split_partners()) {
      if (ban[tp2.y][tp2.x] || ban[tq2.y][tq2.x]) continue;
      int a = entity[tp.y][tp.x];
      int b = entity[tq.y][tq.x];
      int c = entity[tp2.y][tp2.x];
      int d = entity[tq2.y][tq2.x];
      if (is_split_pattern(a, b, c, d)) {
        if (!ban[tp.y][tp.x]) confirm_pos(tp);
        if (!ban[tq.y][tq.x]) confirm_pos(tq);
        if (!ban[tp2.y][tp2.x]) confirm_pos(tp2);
        if (!ban[tq2.y][tq2.x]) confirm_pos(tq2);
        return true;
      }
    }
    return false;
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

  // Emergency progress path: mark current tp/tq as fixed and continue.
  void force_skip_current_pair() {
    if (is_finished || use_block_scheduler) return;
    if (tp_tq_table_id >= (int)tp_tq_table.size()) {
      is_finished = true;
      return;
    }
    if (seal_tl12_after >= 0 && tp_tq_table_id >= seal_tl12_after)
      sealed_tl12 = true;
    tp = tp_tq_table[tp_tq_table_id].first;
    tq = tp_tq_table[tp_tq_table_id].second;
    if (!ban[tp.y][tp.x]) confirm_pos(tp);
    if (!ban[tq.y][tq.x]) confirm_pos(tq);
    for (auto action : rot_actions_table[tp_tq_table_id]) {
      auto [ax, ay, an] = action.decode();
      if (sealed_tl12 && ax == 0 && ay == 0 && an == 12) continue;
      advance_with_ban(action);
      history.push_back(action);
    }
    tp_tq_table_id++;
    proceed_to_next_target();
  }

  // =========================================================================
  // Pattern Detection for Priority Bonus
  // =========================================================================
  
  // Count 2x2 patterns (2 adjacent pairs forming a 2x2 block)
  int count_2x2_patterns() const {
    int count = 0;
    for (int y = 0; y < N - 1; y++) {
      for (int x = 0; x < N - 1; x++) {
        if (ban[y][x] || ban[y][x+1] || ban[y+1][x] || ban[y+1][x+1]) continue;
        int e00 = entity[y][x], e01 = entity[y][x+1];
        int e10 = entity[y+1][x], e11 = entity[y+1][x+1];
        // 2 vertical pairs
        if (e00 == e10 && e01 == e11 && e00 != e01) count++;
        // 2 horizontal pairs
        else if (e00 == e01 && e10 == e11 && e00 != e10) count++;
      }
    }
    return count;
  }

  // Count 3x2 patterns (3 adjacent pairs forming a 3x2 or 2x3 block)
  int count_3x2_patterns() const {
    int count = 0;
    // 3x2 horizontal (3 cols, 2 rows) - 3 vertical pairs
    for (int y = 0; y < N - 1; y++) {
      for (int x = 0; x < N - 2; x++) {
        if (ban[y][x] || ban[y][x+1] || ban[y][x+2] ||
            ban[y+1][x] || ban[y+1][x+1] || ban[y+1][x+2]) continue;
        if (entity[y][x] == entity[y+1][x] &&
            entity[y][x+1] == entity[y+1][x+1] &&
            entity[y][x+2] == entity[y+1][x+2]) {
          count++;
        }
      }
    }
    // 2x3 vertical (2 cols, 3 rows) - 3 horizontal pairs
    for (int y = 0; y < N - 2; y++) {
      for (int x = 0; x < N - 1; x++) {
        if (ban[y][x] || ban[y][x+1] ||
            ban[y+1][x] || ban[y+1][x+1] ||
            ban[y+2][x] || ban[y+2][x+1]) continue;
        if (entity[y][x] == entity[y][x+1] &&
            entity[y+1][x] == entity[y+1][x+1] &&
            entity[y+2][x] == entity[y+2][x+1]) {
          count++;
        }
      }
    }
    return count;
  }

  // Combined pattern bonus for beam search
  int calc_pattern_bonus() const {
    return count_3x2_patterns() * 30 + count_2x2_patterns() * 15;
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
      bool ok = try_confirm_split_now();
      if (!ok && entity[tp.y][tp.x] == entity[tq.y][tq.x]) {
        if (!ban[tp.y][tp.x]) confirm_pos(tp);
        if (!ban[tq.y][tq.x]) confirm_pos(tq);
        ok = true;
      }
      assert(ok && "Neither normal pair nor split-pair condition satisfied");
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
    int pattern_bonus;  // Bonus for 2x2/3x2 patterns
  };
  // Heuristic: uu tien it buoc, tp/tq gan, va score adjacency cao.
  auto priority = [&](const Node& n) {
    if (n.state.use_block_scheduler) {
      // Strongly prioritize blocks with higher pair count, then shorter seq.
      double pseudo = n.turn - 2000.0 * (double)n.state.current_block_pairs;
      return std::make_tuple(pseudo, (double)n.turn,
                             (double)n.state.current_block.start,
                             (double)n.state.current_block.k);
    } else {
      constexpr double SCORE_BONUS = 0.025;  // Original value
      constexpr double PATTERN_BONUS = 0.02; // Bonus for patterns
      const double gap = n.state.tp.L1dist(n.state.tq);
      double pseudo_turn = n.turn - SCORE_BONUS * (double)n.score -
                           (double)(0.5 * n.state.pair_num) -
                           PATTERN_BONUS * (double)n.pattern_bonus;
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
  beam.push_back({0, init_state, calc_weighted_score(init_state), init_state.calc_pattern_bonus()});
  State best_state = init_state;
  bool timed_out = false;

  double prev_throughput = -1.0;

  for (int depth = 0;; depth++) {
    if (time_limit > 0 && total.now() > time_limit) {
      timed_out = true;
      break;
    }
    const int BW = 45 * (10 + depth / 10);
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
    std::atomic<int> skip_fallback_calls{0};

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
      local.reserve(2048);
#pragma omp for schedule(dynamic, 1)
      for (int i = 0; i < (int)beam.size(); i++) {
        auto node = beam[i];
        if (node.state.is_finished) continue;
        cand_calls.fetch_add(1, std::memory_order_relaxed);
        auto cands = node.state.cand(40);
        if (cands.empty() && beam_skip_fallback_enabled() &&
            !node.state.use_block_scheduler) {
          State ns = node.state;
          ns.force_skip_current_pair();
          long long sc = calc_weighted_score(ns);
          int pb = ns.calc_pattern_bonus();
          local.push_back({node.turn, std::move(ns), sc, pb});
          skip_fallback_calls.fetch_add(1, std::memory_order_relaxed);
          continue;
        }
        for (auto& seq : cands) {
          State ns = node.state;
          ns.update(seq);
          int nt = node.turn + (int)seq.size();
          long long sc = calc_weighted_score(ns);
          int pb = ns.calc_pattern_bonus();
          local.push_back({nt, std::move(ns), sc, pb});
        }
      }
#pragma omp critical
      next.insert(next.end(), std::make_move_iterator(local.begin()),
                  std::make_move_iterator(local.end()));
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
              << " skip_fb=" << skip_fallback_calls.load()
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
          // No path found: emergency skip to keep progressing.
          state.force_skip_current_pair();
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
  std::cout << "[BEAM_END] finished=" << best_state.is_finished
            << " tp_tq_table_id=" << best_state.tp_tq_table_id
            << "/" << tp_tq_table.size()
            << " history=" << answer.size() << "\n";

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

  int tl_ms = 800000;
  if (const char* v = std::getenv("SOLVER_TL_MS")) {
    int parsed = std::atoi(v);
    if (parsed > 0) tl_ms = parsed;
  }
  auto actions = BigSolver::solve(input, tl_ms);
  size_t outer_ops = actions.size();

  std::ofstream ofs(file_name_out);
  if (!ofs.is_open()) {
    std::cerr << "Failed to open output file: " << file_name_out << std::endl;
    return 1;
  }
  write_actions_json(actions, input.N_, ofs);

  std::cout << "Solved " << input.N_ << "x" << input.N_ << " with "
            << outer_ops << " operations";
  std::cout << ". Output -> " << file_name_out << std::endl;
  return 0;
}
