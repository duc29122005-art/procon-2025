#include <bits/stdc++.h>
using namespace std;

struct Move { int y, x, k; };

// ---------- Utilities ----------
static string readAll(istream& in) {
    string all, line; 
    while (getline(in, line)) { all += line; all.push_back('\n'); }
    return all;
}

// ---------- Parse entities (đúng khóa "entities") ----------
static vector<vector<int>> parseMatrix(const string& s, size_t& pos_after) {
    vector<vector<int>> mat; vector<int> row;
    long long num = 0; int sign = 1; bool hasNum = false;
    bool inRow = false; int depth = 0;

    auto flushNum = [&]() {
        if (hasNum) { row.push_back((int)(sign * num)); hasNum = false; num = 0; sign = 1; }
    };

    // Tìm đúng "entities"
    size_t pos_key = s.find("\"entities\"");
    if (pos_key == string::npos) { pos_after = 0; return {}; }

    // Tìm dấu '[' mở của mảng entities
    size_t lb = s.find('[', pos_key);
    if (lb == string::npos) { pos_after = 0; return {}; }

    // Dò đến dấu ']' khớp của mảng entities
    depth = 0;
    size_t rb = string::npos;
    for (size_t i = lb; i < s.size(); ++i) {
        char c = s[i];
        if (c == '[') {
            depth++;
            if (depth == 2) { row.clear(); inRow = true; }
        } else if (c == ']') {
            flushNum();
            if (depth == 2 && inRow) { mat.push_back(row); inRow = false; }
            depth--;
            if (depth == 0) { rb = i; break; }
        } else if (depth >= 2) {
            if (c == '-') { sign = -1; num = 0; hasNum = true; }
            else if (isdigit((unsigned char)c)) {
                if (!hasNum) { hasNum = true; sign = 1; num = 0; }
                num = num * 10 + (c - '0');
            } else if (c == ',' || isspace((unsigned char)c)) {
                flushNum();
            }
        }
    }
    pos_after = (rb == string::npos ? 0 : rb + 1);
    return mat;
}

// ---------- Parse ops (mọi thứ tự key x/y/n) chỉ trong mảng "ops":[...] ----------
static vector<Move> parseOpsJSON(const string& s, size_t /*from_ignored*/) {
    vector<Move> ops;
    size_t pos_ops = s.find("\"ops\"");
    if (pos_ops == string::npos) return ops;

    size_t lb = s.find('[', pos_ops);
    if (lb == string::npos) return ops;

    int depth = 0; size_t rb = string::npos;
    for (size_t i = lb; i < s.size(); ++i) {
        if (s[i] == '[') depth++;
        else if (s[i] == ']') {
            depth--;
            if (depth == 0) { rb = i; break; }
        }
    }
    if (rb == string::npos) return ops;

    string arr = s.substr(lb, rb - lb + 1);
    static const regex obj_rgx(R"(\{[^{}]*\})");
    static const regex x_rgx(R"("x"\s*:\s*(-?\d+))");
    static const regex y_rgx(R"("y"\s*:\s*(-?\d+))");
    static const regex n_rgx(R"("n"\s*:\s*(\d+))");

    for (auto it = sregex_iterator(arr.begin(), arr.end(), obj_rgx);
         it != sregex_iterator(); ++it) {
        string obj = (*it).str();
        int x = INT_MAX, y = INT_MAX, k = INT_MAX; smatch m;
        if (regex_search(obj, m, x_rgx)) x = stoi(m[1]);
        if (regex_search(obj, m, y_rgx)) y = stoi(m[1]);
        if (regex_search(obj, m, n_rgx)) k = stoi(m[1]);
        if (x != INT_MAX && y != INT_MAX && k != INT_MAX) ops.push_back({y, x, k});
    }
    return ops;
}

// ---------- Rotate / Score ----------
static void rotateCW(vector<vector<int>>& a, int y, int x, int k) {
    vector<vector<int>> t(k, vector<int>(k));
    for (int i = 0; i < k; ++i) for (int j = 0; j < k; ++j)
        t[j][k - 1 - i] = a[y + i][x + j];
    for (int i = 0; i < k; ++i) for (int j = 0; j < k; ++j)
        a[y + i][x + j] = t[i][j];
}

static long long score(const vector<vector<int>>& a) {
    int n = (int)a.size(); long long sc = 0;
    for (int i = 0; i < n; ++i)
        for (int j = 1; j < n; ++j) sc += (a[i][j] == a[i][j - 1]);
    for (int i = 1; i < n; ++i)
        for (int j = 0; j < n; ++j) sc += (a[i][j] == a[i - 1][j]);
    return sc;
}

int main() {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);

    string payload = readAll(cin);
    if (payload.empty()) return 0;

    size_t pos_after = 0;
    auto a = parseMatrix(payload, pos_after);
    if (a.empty()) { cout << "Invalid matrix input\n"; return 0; }

    auto ops = parseOpsJSON(payload, pos_after);

    // Apply + thống kê
    int n = (int)a.size();
    long long applied = 0, skipped_invalid = 0, skipped_oob = 0;

    for (const auto& mv : ops) {
        bool ok = true;
        if (mv.y < 0 || mv.x < 0 || mv.k <= 0) { skipped_invalid++; ok = false; }
        if (ok && (mv.y + mv.k > n || mv.x + mv.k > n)) { skipped_oob++; ok = false; }
        if (!ok) continue;
        rotateCW(a, mv.y, mv.x, mv.k);
        applied++;
    }

    // Output ma trận + điểm + thống kê
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < n; ++j) {
            if (j) cout << ' ';
            cout << a[i][j];
        }
        cout << '\n';
    }
    cout << "Score: " << score(a) << '\n';
    cout << "Rotations: " << applied << " / " << ops.size() << '\n';
    cout << "SkippedInvalid: " << skipped_invalid << ", SkippedOOB: " << skipped_oob << '\n';
    return 0;
}
