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
  if (H > 24 || W > 24 || (H * W) % 2 == 1) {
    return;
  }
  int N = min(H, W);

  int loop_cap = fast_mode ? 80 : 120;

  auto decide_beam = [&](bool fast, int n) {
    int bw = fast ? 5000 : 8000;
    if (n <= 8)
      bw = fast ? 20000 : 32766;
    else if (n <= 12)
      bw = fast ? 14000 : 20000;
    else if (n <= 16)
      bw = fast ? 20000 : 20000;
    else if (n <= 20)
      bw = fast ? 7000 : 10000;
    return bw;
  };
  int beamW = decide_beam(fast_mode, N);  // default for the largest tier (<=24)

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

  int bad_ps[25][25] = {};
  for (int x = 0; x < W; x++) {
    for (int y = 0; y < H; y++) {
      bool good = false;
      if (x > 0 && begin[x][y] == begin[x - 1][y]) good = true;
      if (x + 1 < W && begin[x][y] == begin[x + 1][y]) good = true;
      if (y > 0 && begin[x][y] == begin[x][y - 1]) good = true;
      if (y + 1 < H && begin[x][y] == begin[x][y + 1]) good = true;
      int bad = good ? 0 : 1;
      bad_ps[x + 1][y + 1] =
          bad_ps[x][y + 1] + bad_ps[x + 1][y] - bad_ps[x][y] + bad;
    }
  }
  auto touches_bad = [&](int x, int y, int r) -> bool {
    int val = bad_ps[x + r][y + r] - bad_ps[x][y + r] - bad_ps[x + r][y] +
              bad_ps[x][y];
    return val > 0;
  };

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
  int score_gap = goalScore - firstScore;
  bool near_mode = score_gap <= std::max(300, goalScore / 8);
  if (near_mode) {
    fast_mode = true;  // favor faster preset widths/loop cap
    beamW = decide_beam(fast_mode, N);
    if (N >= 20)
      beamW = 10000;
    else if (N >= 16)
      beamW = 12000;
    else if (N >= 12)
      beamW = 12000;
    else
      beamW = 8000;
    loop_cap = std::min(loop_cap, 50);
  }
  int total_bad = bad_ps[W][H];
  int r_upper = near_mode ? std::min(N - 1, (total_bad <= 12 ? 6 : 8)) : N - 1;
  int loop = 0;
  const int beamLvUp_N12[4] = { 7600,8000,8200,998244353 };
  const int beamWidth_N12[4] = { 15000, 20000, 32766, -1 };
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
        beamW = near_mode ? std::max(beamW, beamWidth_N12_use[beamLv])
                          : beamWidth_N12_use[beamLv];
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
      for (int r = r_upper; r >= 2; r--) {
        for (int x = 0; x + r <= W; x++) {
          for (int y = 0; y + r <= H; y++) {
            if (near_mode && !touches_bad(x, y, r)) continue;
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
  if (N > 24) {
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
                                         int offset, bool fast_mode = true) {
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

  // Default to the faster mode because the outer solve usually pre-processes
  // the center block. Callers can disable it for standalone 12x12 solves.
  solveN12(center, 12, fast_mode);

  result.reserve(opss.size());
  for (int code : opss) {
    int x = (code >> 16) + offset;
    int y = ((code >> 8) & 0xFF) + offset;
    int n = code & 0xFF;
    result.emplace_back(x, y, n);
  }
  return result;
}

std::vector<Action> solve_full12_grid(const std::vector<std::vector<int>>& grid,
                                      bool fast_mode = false) {
  return solve_center12_block(grid, /*offset=*/0, fast_mode);
}

std::vector<Action> solve_grid_upto24(const std::vector<std::vector<int>>& grid,
                                      bool fast_mode = false) {
  std::vector<Action> result;
  int N = static_cast<int>(grid.size());
  if (N <= 0 || N > 24) return result;
  for (const auto& row : grid) {
    if (static_cast<int>(row.size()) != N) return {};
  }

  int buf[24][24] = {};
  for (int y = 0; y < N; ++y)
    for (int x = 0; x < N; ++x)
      buf[x][y] = grid[y][x];

  solveN12(buf, N, fast_mode);

  result.reserve(opss.size());
  for (int code : opss) {
    int x = (code >> 16);
    int y = ((code >> 8) & 0xFF);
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
  if (input.N_ <= 0 || input.N_ > 24) {
    std::cerr << "This binary solves boards up to 24x24. Got " << input.N_
              << "." << std::endl;
    return 1;
  }

  std::vector<Action> actions = N12Solver::solve_grid_upto24(
      input.grid_, /*fast_mode=*/false);

  std::ofstream ofs(file_name_out);
  if (!ofs.is_open()) {
    std::cerr << "Failed to open output file: " << file_name_out << std::endl;
    return 1;
  }
  write_actions_json(actions, input.N_, ofs);

  std::cout << "Solved " << input.N_ << "x" << input.N_ << " with "
            << actions.size() << " operations. Output -> " << file_name_out
            << std::endl;
  return 0;
}
