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
int manual_force_limit = -1;  // indices below this are forced to process
int batch4_start_idx = -1;     // start index of manual batch4 (24x24 only)
int batch4_end_idx = -1;       // end index (exclusive) of manual batch4
//---------------------------------------
template <typename T>
using Vec = std::vector<T>;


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
  manual_force_limit = -1;
  batch4_start_idx = -1;
  batch4_end_idx = -1;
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

struct HistoryNode {
  std::shared_ptr<HistoryNode> parent;
  Vec<Action> segment;
};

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
  std::shared_ptr<HistoryNode> history_head;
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

  void history_new_segment() {
    auto node = std::make_shared<HistoryNode>();
    node->parent = history_head;
    history_head = node;
  }

  void history_push(const Action& a) {
    if (!history_head) history_head = std::make_shared<HistoryNode>();
    history_head->segment.push_back(a);
  }

  Vec<Action> get_history() const {
    Vec<Action> result;
    Vec<const HistoryNode*> chain;
    for (auto p = history_head.get(); p; p = p->parent.get()) {
      chain.push_back(p);
    }
    for (int i = (int)chain.size() - 1; i >= 0; i--) {
      result.insert(result.end(), chain[i]->segment.begin(), chain[i]->segment.end());
    }
    return result;
  }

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

  void proceed_to_next_target() {
    while (tp_tq_table_id < (int)tp_tq_table.size()) {
      tp = tp_tq_table[tp_tq_table_id].first;
      tq = tp_tq_table[tp_tq_table_id].second;
      if (should_skip_current_pair()) {
        for (auto action : rot_actions_table[tp_tq_table_id]) {
          advance_with_ban(action);
          history_push(action);
        }
        tp_tq_table_id++;
        continue;
      }
      return;
    }
    if (tp_tq_table_id >= (int)tp_tq_table.size()) is_finished = true;
  }

  void update(std::vector<Action> actions) {
    if (is_finished) return;
    if (use_block_scheduler) {
      update_block(actions);
      return;
    }
    history_new_segment();
    if (!should_skip_current_pair()) {
      for (auto& a : actions) history_push(a);
      advance(actions);
      assert(entity[tp.y][tp.x] == entity[tq.y][tq.x]);
      confirm_pos(tp);
      confirm_pos(tq);
    }
    for (auto action : rot_actions_table[tp_tq_table_id]) {
      advance_with_ban(action);
      history_push(action);
    }
    tp_tq_table_id++;
    proceed_to_next_target();
  }

  void update_block(const std::vector<Action>& actions) {
    if (is_finished) return;
    history_new_segment();
    for (auto& a : actions) history_push(a);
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
      constexpr double SCORE_BONUS = 0.04;  // Tuned value
      const double gap = n.state.tp.L1dist(n.state.tq);
      double pseudo_turn = n.turn - SCORE_BONUS * (double)n.score -
                           (double)(0.6 * n.state.pair_num);  // Best pair bonus found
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
  beam.push_back({0, init_state, calc_weighted_score(init_state)});
  State best_state = init_state;
  bool timed_out = false;

  double prev_throughput = -1.0;

  for (int depth = 0;; depth++) {
    if (time_limit > 0 && total.now() > time_limit) {
      timed_out = true;
      break;
    }
    const int BW = 35 * (10 + depth / 10);  // Increased from 45 for better exploration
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

void build_action_table_ori2() {
  tp_tq_table.clear();
  rot_actions_table.clear();

  if (N == 24) {
    manual_force_limit = -1;

    //-------------------------------------phase 1 - 24---------------------------------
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
    //-------------------------------------phase 2 - 20---------------------------------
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
    //--------------------------phase 3 - 16---------------------------------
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
            state.history_push(action);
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
            state.history_push(action);
          }
        }
        state.tp_tq_table_id = manual_force_limit;
        state.proceed_to_next_target();
      }
    }
  }
  auto beam_result = beam_search(state);
  State best_state = beam_result.best_state;
  Vec<Action> answer = best_state.get_history();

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
  return answer;
}

}  // namespace BigSolver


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

  auto actions = BigSolver::solve(input);

  std::ofstream ofs(file_name_out);
  if (!ofs.is_open()) {
    std::cerr << "Failed to open output file: " << file_name_out << std::endl;
    return 1;
  }
  write_actions_json(actions, input.N_, ofs);

  std::cout << "Solved " << input.N_ << "x" << input.N_ << " with "
            << actions.size() << " operations. Output -> " << file_name_out << std::endl;
  return 0;
}
