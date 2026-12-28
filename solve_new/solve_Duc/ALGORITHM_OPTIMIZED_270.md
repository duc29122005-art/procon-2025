# Thuật Toán Optimized 270 - Giải Bài Toán Ghép Cặp Lưới 24x24

## 📋 Tổng Quan

File `solve24_optimized_270.cpp` triển khai một chiến lược giải tối ưu cho bài toán ghép cặp trên lưới 24x24, với mục tiêu:
- **Outer operations**: ~270 steps
- **Total pairs**: 288/288 (100%)
- **Batch linh hoạt**: Không cứng nhắc như solve24_350.cpp

---

## 🎯 Chiến Lược 3 Pha

### Pha 1: BFS Seeding (10 bước đầu)

```
┌─────────────────────────────────────────────────────────┐
│ Mục tiêu: Sinh càng nhiều local pairs càng tốt          │
│ Phương pháp: BFS tìm đường xoay ngắn nhất              │
│ Ràng buộc: Không cần batch hoàn chỉnh                  │
└─────────────────────────────────────────────────────────┘
```

**Pseudocode:**
```
FOR step = 1 TO 10:
    best_rotation = NULL
    best_pair_increase = 0
    
    FOR each possible rotation (x, y, n):
        IF rotation_creates_pairs(rotation) > best_pair_increase:
            best_pair_increase = rotation_creates_pairs(rotation)
            best_rotation = rotation
    
    APPLY best_rotation
    UPDATE entity_positions
```

### Pha 2: Pattern Recognition với Priority Heuristic

```
┌─────────────────────────────────────────────────────────┐
│         THỨ TỰ ƯU TIÊN (KHÔNG ĐẢO NGƯỢC)               │
├─────────────────────────────────────────────────────────┤
│ 1. Pattern 3×2/2×3  →  3 pairs (ưu tiên cao nhất)      │
│ 2. Pattern 2×2      →  2 pairs (ưu tiên trung bình)    │
│ 3. Pattern 1×2/2×1  →  1 pair  (ưu tiên thấp nhất)     │
└─────────────────────────────────────────────────────────┘
```

**Flowchart:**
```
                    ┌────────────────────┐
                    │  Bắt đầu vòng lặp  │
                    └─────────┬──────────┘
                              │
                    ┌─────────▼──────────┐
                    │ Tìm pattern 3×2/2×3│
                    └─────────┬──────────┘
                              │
                    ┌─────────▼──────────┐
              YES   │ Có pattern 3×2/2×3?│   NO
           ┌────────┴────────────────────┴────────┐
           │                                      │
  ┌────────▼────────┐                    ┌────────▼────────┐
  │ Xử lý pattern   │                    │ Tìm pattern 2×2 │
  │ 3×2/2×3         │                    └────────┬────────┘
  └────────┬────────┘                             │
           │                             ┌────────▼────────┐
           │                       YES   │ Có pattern 2×2? │  NO
           │                    ┌────────┴─────────────────┴────────┐
           │                    │                                   │
           │           ┌────────▼────────┐                 ┌────────▼────────┐
           │           │ Xử lý pattern   │                 │ Tìm pattern 1×2 │
           │           │ 2×2             │                 └────────┬────────┘
           │           └────────┬────────┘                          │
           │                    │                          ┌────────▼────────┐
           │                    │                    YES   │ Có pattern 1×2? │  NO
           │                    │                 ┌────────┴──────────────────┴────────┐
           │                    │                 │                                    │
           │                    │        ┌────────▼────────┐              ┌────────────▼────────────┐
           │                    │        │ Xử lý pattern   │              │ Fallback: Sinh pair     │
           │                    │        │ 1×2             │              │ cục bộ (BFS)            │
           │                    │        └────────┬────────┘              └────────────┬────────────┘
           │                    │                 │                                    │
           └────────────────────┴─────────────────┴────────────────────────────────────┘
                                                  │
                                         ┌────────▼────────┐
                                         │ Cập nhật batch  │
                                         │ & Đẩy ra viền   │
                                         └────────┬────────┘
                                                  │
                                         ┌────────▼────────┐
                                         │  Kiểm tra kết   │
                                         │  thúc?          │
                                         └─────────────────┘
```

### Pha 3: Fallback - Sinh Pair Cục Bộ

Khi không tìm thấy pattern ưu tiên:
1. Kích hoạt BFS tìm kiếm pair cục bộ
2. Chỉ thao tác trên ô tự do (không phá batch đã hoàn thành)
3. Mục tiêu: Tạo tiềm năng cho pattern lớn hơn

---

## 📐 Pattern Detection

### Pattern 3×2/2×3 (3 pairs)

**Tất cả các dạng hợp lệ** (miễn tổng = 3 pairs trong vùng 2×3 hoặc 3×2):

```
Dạng 1: 3 vertical pairs     Dạng 2: 3 horizontal pairs
┌───┬───┬───┐                ┌───┬───┐
│ A │ B │ C │                │ A │ A │
├───┼───┼───┤                ├───┼───┤
│ A │ B │ C │                │ B │ B │
└───┴───┴───┘                ├───┼───┤
                             │ C │ C │
                             └───┴───┘

Dạng 3: 2 horizontal + 1 vertical    Dạng 4: 2 vertical + 1 horizontal
┌───┬───┬───┐                        ┌───┬───┐
│ A │ A │ C │                        │ A │ C │
├───┼───┼───┤                        ├───┼───┤
│ B │ B │ C │                        │ A │ C │
└───┴───┴───┘                        ├───┼───┤
                                     │ B │ B │
AA horizontal                        └───┴───┘
BB horizontal                        AA vertical
CC vertical                          CC vertical
                                     BB horizontal

Dạng 5: Mixed khác
┌───┬───┬───┐
│ A │ B │ B │
├───┼───┼───┤
│ A │ C │ C │
└───┴───┴───┘
AA vertical, BB horizontal, CC horizontal
```

**Quy tắc nhận diện**: Đếm tổng số pairs trong vùng 2×3 hoặc 3×2 = 3 pairs

### Pattern 2×2 (2 pairs)
```
Dạng 1 (2 vertical):        Dạng 2 (2 horizontal):
┌───┬───┐                   ┌───┬───┐
│ A │ B │                   │ A │ A │
├───┼───┤                   ├───┼───┤
│ A │ B │                   │ B │ B │
└───┴───┘                   └───┴───┘
```

### Pattern 1×2/2×1 (1 pair)
```
Dạng ngang:    Dạng dọc:
┌───┬───┐      ┌───┐
│ A │ A │      │ A │
└───┴───┘      ├───┤
               │ A │
               └───┘
```

---

## 🔒 Hard Constraints

### Bảo Toàn Batch Đã Hoàn Thành

```cpp
// Kiểm tra trước khi xoay
bool can_apply_rotation(Action action, const State& state) {
    auto [ax, ay, an] = action.decode();
    
    // Kiểm tra không phá batch đã ban
    for (int y = ay; y < ay + an; y++) {
        for (int x = ax; x < ax + an; x++) {
            if (state.ban[y][x]) {
                return false;  // KHÔNG được xoay qua ô đã khóa
            }
        }
    }
    return true;
}
```

### Xử Lý Xung Đột

```
Quy tắc:
┌────────────────────────────────────────────────────────────┐
│ ✓ Được phép phá pair đơn lẻ                                │
│ ✗ KHÔNG được phá batch đã hoàn thành                       │
│ ✓ Ưu tiên hoàn thành batch có priority cao hơn             │
└────────────────────────────────────────────────────────────┘
```

---

## 🔄 Batch Formation Strategy

### Layer-based Processing

```
Layer 12 (Outermost):  Xử lý 8 batch
Layer 10:              Xử lý 8 batch  
Layer 8:               Xử lý 8 batch
Layer 6:               Xử lý 8 batch
Center 12x12:          Xử lý riêng bằng N12Solver
```

### Flexible Batch

Khác biệt với solve24_350.cpp:
- **solve24_350.cpp**: Batch chỉ gồm pairs cùng hướng → Cứng nhắc
- **solve24_optimized_270.cpp**: Batch có thể chứa cả pairs ngang và dọc → Linh hoạt

```
Ví dụ batch linh hoạt (ĐÚNG):
┌───┬───┐  ┌───┐  ┌───┐
│ A │ A │  │ B │  │ C │
└───┴───┘  ├───┤  ├───┤
           │ B │  │ C │
Horizontal └───┘  └───┘
           Vertical Vertical

⚠️ LƯU Ý: Mỗi pair phải rõ ràng là NGANG hoặc DỌC
          KHÔNG có pair "mixed" (chéo, L-shape, v.v.)
```

---

## 📊 Beam Search với Pattern-Aware Priority

### Priority Function

```cpp
double priority(const Node& n) {
    const double SCORE_BONUS = 0.05;
    const double PAIR_BONUS = 0.8;
    const double PROGRESS_BONUS = 2.8;
    const double POTENTIAL_BONUS = 0.015;
    const double PATTERN_BONUS = 0.1;
    
    double progress = n.state.tp_tq_table_id / tp_tq_table.size();
    
    double pseudo_turn = n.turn 
                         - SCORE_BONUS * n.score 
                         - PAIR_BONUS * n.state.pair_num
                         - PROGRESS_BONUS * progress * 100
                         - POTENTIAL_BONUS * n.potential
                         - PATTERN_BONUS * n.pattern_bonus;
    
    return pseudo_turn;  // Thấp hơn = tốt hơn
}
```

### Pattern Bonus Calculation

```cpp
int calc_pattern_bonus(const State& st) {
    int bonus = 0;
    
    // 3×2 patterns rất quý giá
    auto p3x2 = detect_3x2_patterns(st);
    bonus += p3x2.size() * 30;
    
    // 2×2 patterns cũng quý
    auto p2x2 = detect_2x2_patterns(st);
    bonus += p2x2.size() * 15;
    
    return bonus;
}
```

---

## 🚀 Adaptive Beam Width

```cpp
int calculate_beam_width(int depth, int remaining_targets) {
    int base_width = 60;
    int depth_factor = 18 + depth / 5;
    
    int adaptive;
    if (remaining_targets > 60) adaptive = 15;
    else if (remaining_targets > 30) adaptive = 10;
    else adaptive = 6;
    
    return base_width * (depth_factor + adaptive);
}
```

---

## 📈 Kỳ Vọng Hiệu Suất

| Metric | solve24_350.cpp | solve24_optimized_270.cpp |
|--------|-----------------|---------------------------|
| Outer ops | ~350 | ~270 (target) |
| Pattern utilization | Low | High |
| Batch flexibility | Rigid | Flexible |
| Beam width | Fixed | Adaptive |
| Priority function | Basic | Pattern-aware |

---

## 🔧 Compile & Run

```bash
# Compile với OpenMP
g++ -O3 -fopenmp -std=c++20 -o solve24_optimized_270 solve24_optimized_270.cpp

# Run
./solve24_optimized_270 input.json output_270.json
```

---

## 📝 Tóm Tắt Logic Giải Thuật

```
solve_batch_optimized():
    state = initialize_from_input()
    
    // Pha 1: Seeding
    FOR i = 1 TO 10:
        apply_best_local_pair_rotation(state)
    
    // Pha 2 & 3: Main loop với priority heuristic
    WHILE NOT state.is_finished:
        // Tìm pattern theo thứ tự ưu tiên
        patterns_3x2 = detect_3x2_patterns(state)
        IF patterns_3x2 NOT EMPTY:
            process_best_3x2_pattern(state, patterns_3x2)
            CONTINUE
        
        patterns_2x2 = detect_2x2_patterns(state)
        IF patterns_2x2 NOT EMPTY:
            process_best_2x2_pattern(state, patterns_2x2)
            CONTINUE
        
        patterns_1x2 = detect_1x2_patterns(state)
        IF patterns_1x2 NOT EMPTY:
            process_best_1x2_pattern(state, patterns_1x2)
            CONTINUE
        
        // Fallback: BFS tìm pair cục bộ
        actions = bfs_find_local_pair(state)
        IF actions VALID:
            apply_actions(state, actions)
        
        // Đẩy batch ra viền nếu đủ điều kiện
        IF batch_complete(state):
            rotate_batch_to_edge(state)
            confirm_batch_cells(state)
    
    RETURN state.history
```

---

## ⚠️ Lưu Ý Quan Trọng

1. **Không đảo ngược thứ tự ưu tiên**: 3×2 > 2×2 > 1×2
2. **Luôn check lại pattern** sau mỗi bước xử lý
3. **Không phá batch đã hoàn thành** trong bất kỳ trường hợp nào
4. **Batch linh hoạt** nhưng vẫn tuân thủ thứ tự đẩy ra viền
