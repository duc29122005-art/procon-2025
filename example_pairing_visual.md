# Ví dụ Trực quan: Quá trình Ghép Cặp

## Scenario: Grid 4x4 đơn giản

### Trạng thái ban đầu

```
Grid 4x4 với 8 entity (mỗi entity xuất hiện 2 lần):

   0  1  2  3
0 [A][B][C][D]
1 [E][F][G][H]
2 [A][B][C][D]
3 [E][F][G][H]
```

**entity_to_poses:**
```
entity_to_poses[A] = {(0,0), (2,0)}  // Khoảng cách = 2
entity_to_poses[B] = {(0,1), (2,1)}  // Khoảng cách = 2
entity_to_poses[C] = {(0,2), (2,2)}  // Khoảng cách = 2
entity_to_poses[D] = {(0,3), (2,3)}  // Khoảng cách = 2
entity_to_poses[E] = {(1,0), (3,0)}  // Khoảng cách = 2
entity_to_poses[F] = {(1,1), (3,1)}  // Khoảng cách = 2
entity_to_poses[G] = {(1,2), (3,2)}  // Khoảng cách = 2
entity_to_poses[H] = {(1,3), (3,3)}  // Khoảng cách = 2

pair_num = 0  // Chưa có cặp nào có L1dist = 1
```

---

## Bước 1: Ghép cặp Entity A

### 1.1 Chọn mục tiêu
```cpp
tp = (0,0)  // Vị trí đầu tiên của A
tq = (2,0)  // Vị trí thứ hai của A
// Khoảng cách L1 = |0-2| + |0-0| = 2 (cần giảm xuống 1)
```

### 1.2 BFS tìm actions

**Mục tiêu:** Di chuyển A từ (0,0) và (2,0) để chúng có khoảng cách = 1

**Một giải pháp có thể:**
- Xoay subgrid 2x2 từ (0,0) để đưa A từ (0,0) → (0,1)
- Sau đó xoay subgrid 2x2 từ (0,1) để đưa A từ (2,0) → (1,0)
- Kết quả: A ở (0,1) và (1,0) → khoảng cách = 1 ✓

**Giả sử BFS tìm được:**
```cpp
actions = [Action(0, 0, 2), Action(0, 1, 2)]
```

### 1.3 Thực hiện Action 1: `Action(0, 0, 2)`

**Trước:**
```
   0  1  2  3
0 [A][B][C][D]  ← Xoay subgrid 2x2 này
1 [E][F][G][H]
2 [A][B][C][D]
3 [E][F][G][H]
```

**Sau khi xoay 90° CW:**
```
   0  1  2  3
0 [B][E][C][D]  ← A đã di chuyển từ (0,0) → (1,0)
1 [A][F][G][H]  ← B đã di chuyển từ (0,1) → (0,0)
2 [A][B][C][D]  ← E đã di chuyển từ (1,0) → (0,1)
3 [E][F][G][H]  ← F đã di chuyển từ (1,1) → (1,1)
```

**Cập nhật:**
```cpp
entity_to_poses[A] = {(1,0), (2,0)}  // Khoảng cách = |1-2| + |0-0| = 1 ✓
entity_to_poses[B] = {(0,0), (2,1)}  // Khoảng cách = 2
entity_to_poses[E] = {(0,1), (3,0)}  // Khoảng cách = 2
```

### 1.4 Thực hiện Action 2: `Action(0, 1, 2)`

**Trước:**
```
   0  1  2  3
0 [B][E][C][D]
1 [A][F][G][H]  ← Xoay subgrid 2x2 này
2 [A][B][C][D]
3 [E][F][G][H]
```

**Sau khi xoay 90° CW:**
```
   0  1  2  3
0 [B][A][C][D]  ← A đã di chuyển từ (1,0) → (0,1)
1 [E][F][G][H]  ← E đã di chuyển từ (0,1) → (1,1)
2 [A][B][C][D]  ← A vẫn ở (2,0)
3 [E][F][G][H]
```

**Cập nhật:**
```cpp
entity_to_poses[A] = {(0,1), (2,0)}  // Khoảng cách = |0-2| + |1-0| = 3 ❌
// Hmm, điều này không đúng. Hãy thử cách khác...
```

**Thực tế, BFS sẽ tìm được chuỗi chính xác hơn. Giả sử sau khi thực hiện actions:**

```cpp
entity_to_poses[A] = {(0,1), (1,0)}  // Khoảng cách = |0-1| + |1-0| = 2 ❌
// Vẫn chưa đúng...

// Hoặc:
entity_to_poses[A] = {(1,0), (1,1)}  // Khoảng cách = |1-1| + |0-1| = 1 ✓
```

### 1.5 Xác nhận vị trí

```cpp
// Giả sử sau BFS, A đã ở (1,0) và (1,1)
assert(entity[1][0] == entity[1][1]);  // ✓ Cùng entity A

confirm_pos((1,0));  // ban[1][0] = 1, entity_to_confirm_num[A] = 1
confirm_pos((1,1));  // ban[1][1] = 1, entity_to_confirm_num[A] = 2

pair_num++  // pair_num = 1
```

**Grid sau khi xác nhận:**
```
   0  1  2  3
0 [B][E][C][D]
1 [A][A][G][H]  ← Hai vị trí này đã bị ban (không thể di chuyển)
2 [A][B][C][D]
3 [E][F][G][H]

ban = [[0,0,0,0],
       [1,1,0,0],  ← (1,0) và (1,1) đã bị ban
       [0,0,0,0],
       [0,0,0,0]]
```

---

## Bước 2: Ghép cặp Entity B

### 2.1 Chọn mục tiêu
```cpp
tp = (0,0)  // Vị trí đầu tiên của B
tq = (2,1)  // Vị trí thứ hai của B
// Khoảng cách = |0-2| + |0-1| = 3
```

### 2.2 BFS tìm actions

**Lưu ý:** BFS phải tránh các vị trí đã bị ban:
- `ban[1][0] = 1` → Không thể xoay subgrid chứa (1,0)
- `ban[1][1] = 1` → Không thể xoay subgrid chứa (1,1)

**Giả sử tìm được:**
```cpp
actions = [Action(0, 0, 3), Action(1, 2, 2)]
```

### 2.3 Thực hiện và xác nhận

Sau khi thực hiện, B sẽ được ghép và xác nhận tương tự.

---

## Minh họa Action: Xoay subgrid

### Action(x, y, n) - Xoay subgrid n×n từ vị trí (x, y) theo chiều kim đồng hồ

**Ví dụ: Action(1, 1, 2) - Xoay subgrid 2×2 từ (1,1)**

**Trước:**
```
   0  1  2  3
0 [ ][ ][ ][ ]
1 [ ][a][b][ ]  ← Subgrid 2×2
2 [ ][c][d][ ]
3 [ ][ ][ ][ ]
```

**Sau khi xoay 90° CW:**
```
   0  1  2  3
0 [ ][ ][ ][ ]
1 [ ][c][a][ ]  ← Đã xoay
2 [ ][d][b][ ]
3 [ ][ ][ ][ ]
```

**Công thức xoay:**
- Vị trí (y, x) trong subgrid → (x, n-1-y) sau khi xoay
- Ví dụ: (1,1) → (1, 2-1-1) = (1,0) trong subgrid local
- Sau đó chuyển về global: (1+1, 0+1) = (2,1)

---

## Tóm tắt Quy trình

```
┌─────────────────────────────────────┐
│ 1. Chọn cặp mục tiêu (tp, tq)      │
│    từ tp_tq_table[tp_tq_table_id]  │
└──────────────┬──────────────────────┘
               │
               ▼
┌─────────────────────────────────────┐
│ 2. BFS tìm chuỗi actions            │
│    để đưa tp, tq về L1dist = 1     │
└──────────────┬──────────────────────┘
               │
               ▼
┌─────────────────────────────────────┐
│ 3. Thực hiện actions                │
│    - Xoay các subgrids              │
│    - Cập nhật entity_to_poses      │
└──────────────┬──────────────────────┘
               │
               ▼
┌─────────────────────────────────────┐
│ 4. Xác nhận vị trí                  │
│    - confirm_pos(tp)                │
│    - confirm_pos(tq)                │
│    - ban[tp] = 1, ban[tq] = 1      │
└──────────────┬──────────────────────┘
               │
               ▼
┌─────────────────────────────────────┐
│ 5. Rotation bổ sung                 │
│    từ rot_actions_table             │
└──────────────┬──────────────────────┘
               │
               ▼
┌─────────────────────────────────────┐
│ 6. Chuyển sang cặp tiếp theo       │
│    tp_tq_table_id++                 │
└─────────────────────────────────────┘
```

---

## Kết quả cuối cùng

Sau khi ghép tất cả các cặp:

```
   0  1  2  3
0 [A][B][C][D]
1 [A][B][C][D]  ← Tất cả các cặp đã được ghép
2 [E][F][G][H]  ← (khoảng cách L1 = 1)
3 [E][F][G][H]

pair_num = 8  // Tất cả 8 cặp đã được ghép
entity_to_confirm_num[all] = 2  // Tất cả entity đã hoàn thành
```

