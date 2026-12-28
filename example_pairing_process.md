# Ví dụ Quá trình Ghép Cặp (Pairing Process)

## Grid ban đầu (6x6)

Giả sử ta có grid 6x6 với các entity được đánh số từ 0 đến 17 (mỗi entity xuất hiện 2 lần):

```
Trạng thái ban đầu:
  0  1  2  3  4  5
0[0][1][2][3][4][5]
1[6][7][8][9][10][11]
2[12][13][14][15][16][17]
3[0][1][2][3][4][5]
4[6][7][8][9][10][11]
5[12][13][14][15][16][17]
```

### Khởi tạo State

```cpp
entity_to_poses[0] = {(0,0), (3,0)}  // Entity 0 ở (0,0) và (3,0)
entity_to_poses[1] = {(0,1), (3,1)}  // Entity 1 ở (0,1) và (3,1)
entity_to_poses[2] = {(0,2), (3,2)}  // Entity 2 ở (0,2) và (3,2)
...
entity_to_poses[17] = {(2,5), (5,5)} // Entity 17 ở (2,5) và (5,5)

ban = [[0,0,0,0,0,0],
       [0,0,0,0,0,0],
       [0,0,0,0,0,0],
       [0,0,0,0,0,0],
       [0,0,0,0,0,0],
       [0,0,0,0,0,0]]

pair_num = 0  // Chưa có cặp nào có L1dist = 1
tp_tq_table_id = 0
```

---

## Ví dụ: Ghép cặp Entity 0

### Bước 1: Chọn cặp mục tiêu

Giả sử `tp_tq_table[0] = {(0,0), (3,0)}` - cần ghép hai vị trí của entity 0.

```cpp
tp = (0, 0)  // Vị trí đầu tiên của entity 0
tq = (3, 0)  // Vị trí thứ hai của entity 0

// Kiểm tra: entity[0][0] = 0, entity[3][0] = 0 ✓ (cùng entity)
// Nhưng khoảng cách L1 = |0-3| + |0-0| = 3 ≠ 1 (chưa ghép được)
```

### Bước 2: BFS tìm chuỗi actions

BFS sẽ tìm cách di chuyển `tp` và `tq` để chúng có khoảng cách L1 = 1.

**Trạng thái hiện tại:**
```
tp = (0,0) với entity = 0
tq = (3,0) với entity = 0
Khoảng cách = 3 (cần giảm xuống 1)
```

**Một số actions có thể thử:**
- `Action(0, 0, 3)`: Xoay subgrid 3x3 từ (0,0)
- `Action(0, 1, 3)`: Xoay subgrid 3x3 từ (0,1)
- `Action(0, 2, 3)`: Xoay subgrid 3x3 từ (0,2)
- ...

**Giả sử BFS tìm được chuỗi:**
```cpp
actions = [Action(0, 0, 3), Action(0, 1, 2)]
```

### Bước 3: Thực hiện actions

#### Action 1: `Action(0, 0, 3)` - Xoay subgrid 3x3 từ (0,0) theo chiều kim đồng hồ

**Trước khi xoay:**
```
  0  1  2  3  4  5
0[0][1][2][3][4][5]  ← subgrid 3x3 này
1[6][7][8][9][10][11]
2[12][13][14][15][16][17]
3[0][1][2][3][4][5]
4[6][7][8][9][10][11]
5[12][13][14][15][16][17]
```

**Sau khi xoay:**
```
  0  1  2  3  4  5
0[2][8][14][3][4][5]  ← đã xoay
1[1][7][13][9][10][11]
2[0][6][12][15][16][17]
3[0][1][2][3][4][5]
4[6][7][8][9][10][11]
5[12][13][14][15][16][17]
```

**Cập nhật entity_to_poses:**
```cpp
// Entity 0 đã di chuyển từ (0,0) → (2,0)
entity_to_poses[0] = {(2,0), (3,0)}  // tp = (2,0), tq = (3,0)
// Khoảng cách mới = |2-3| + |0-0| = 1 ✓ (đã ghép được!)
```

#### Action 2: `Action(0, 1, 2)` - Xoay subgrid 2x2 từ (0,1)

**Trước khi xoay:**
```
  0  1  2  3  4  5
0[2][8][14][3][4][5]
1[1][7][13][9][10][11]  ← subgrid 2x2 này
2[0][6][12][15][16][17]
...
```

**Sau khi xoay:**
```
  0  1  2  3  4  5
0[2][7][14][3][4][5]
1[1][8][13][9][10][11]
2[0][6][12][15][16][17]
...
```

**Cập nhật:**
```cpp
// Entity 0 vẫn ở (2,0) và (3,0)
entity_to_poses[0] = {(2,0), (3,0)}  // Khoảng cách = 1 ✓
```

### Bước 4: Xác nhận vị trí

```cpp
// Sau khi thực hiện actions, kiểm tra:
assert(entity[2][0] == entity[3][0]);  // ✓ Cùng entity 0

// Xác nhận hai vị trí:
confirm_pos((2,0));  // ban[2][0] = 1, entity_to_confirm_num[0] = 1
confirm_pos((3,0));  // ban[3][0] = 1, entity_to_confirm_num[0] = 2

// Cập nhật pair_num:
pair_num++  // pair_num = 1 (đã ghép 1 cặp)
```

**Trạng thái sau khi xác nhận:**
```cpp
ban = [[0,0,0,0,0,0],
       [0,0,0,0,0,0],
       [1,0,0,0,0,0],  ← (2,0) đã bị ban
       [1,0,0,0,0,0],  ← (3,0) đã bị ban
       [0,0,0,0,0,0],
       [0,0,0,0,0,0]]

entity_to_confirm_num[0] = 2  // Entity 0 đã hoàn thành
```

### Bước 5: Rotation bổ sung

Sau khi ghép cặp, có thể có rotation bổ sung từ `rot_actions_table`:

```cpp
// Giả sử rot_actions_table[0] = [Action(0, 0, 4)]
// Thực hiện rotation này để chuẩn bị cho cặp tiếp theo
advance_with_ban(Action(0, 0, 4));
```

### Bước 6: Chuyển sang cặp tiếp theo

```cpp
tp_tq_table_id++  // Chuyển sang cặp tiếp theo
proceed_to_next_target();  // Cập nhật tp, tq cho cặp mới
```

---

## Ví dụ tiếp theo: Ghép cặp Entity 1

### Bước 1: Chọn cặp mục tiêu

```cpp
tp = (0,1)  // Vị trí đầu tiên của entity 1
tq = (3,1)  // Vị trí thứ hai của entity 1
// Khoảng cách = |0-3| + |1-1| = 3
```

### Bước 2: BFS tìm actions

**Lưu ý:** Khi BFS tìm actions, nó sẽ tránh các vị trí đã bị ban:
- `ban[2][0] = 1` → Không thể xoay subgrid chứa (2,0)
- `ban[3][0] = 1` → Không thể xoay subgrid chứa (3,0)

**Giả sử tìm được:**
```cpp
actions = [Action(1, 0, 3), Action(1, 1, 2)]
```

### Bước 3: Thực hiện và xác nhận

Sau khi thực hiện, entity 1 sẽ được ghép và xác nhận tương tự.

---

## Tổng kết

1. **Chọn cặp:** Lấy `tp` và `tq` từ `tp_tq_table`
2. **Tìm đường:** BFS tìm chuỗi actions để đưa `tp` và `tq` về khoảng cách L1 = 1
3. **Thực hiện:** Xoay các subgrids theo chuỗi actions
4. **Xác nhận:** Đánh dấu `ban` và tăng `entity_to_confirm_num`
5. **Rotation bổ sung:** Thực hiện rotation từ `rot_actions_table` (nếu có)
6. **Chuyển tiếp:** Sang cặp tiếp theo

**Mục tiêu:** Ghép tất cả các cặp entity để hoàn thành puzzle!

