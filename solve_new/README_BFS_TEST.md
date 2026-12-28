# BFS Rotation Finder - Test Program

## 📝 Mô tả

File `test_bfs_rotation.cpp` là chương trình demo thuật toán **BFS (Breadth-First Search)** để tìm dãy phép xoay tối ưu nhằm ghép 2 số có cùng giá trị lại với nhau.

## 🚀 Cách sử dụng

### 1. Compile

```bash
g++ -std=c++17 -O2 test_bfs_rotation.cpp -o test_bfs_rotation
```

### 2. Chạy

```bash
# Sử dụng file mặc định problem/problem_24x24.json
./test_bfs_rotation

# Hoặc chỉ định file khác
./test_bfs_rotation path/to/your/problem.json
```

## 🧠 Thuật toán

### BFS trong không gian trạng thái

**State**: `(py, px, qy, qx)` - vị trí của 2 số cần ghép

**Action**: `(x, y, size)` - xoay hình vuông size×size tại góc (x, y)

**Goal**: Manhattan distance = 1 (2 số kề nhau)

### Công thức xoay 90° CW

Khi xoay hình vuông n×n:
```
(rel_x, rel_y) → (rel_y, n-1-rel_x)
```

### Tối ưu hóa

1. **Pruning**: Loại bỏ các nhánh làm khoảng cách tăng quá nhiều
2. **Visited tracking**: Tránh lặp lại trạng thái đã thăm
3. **Depth limit**: Giới hạn độ sâu tìm kiếm (mặc định: 8 bước)

## 📊 Kết quả demo

Chương trình sẽ:
1. Đọc bảng 24×24 từ file JSON
2. Chọn một cặp số để test (ví dụ: số đầu tiên trong bảng)
3. Chạy BFS tìm đường đi
4. Hiển thị từng bước xoay
5. Xuất kết quả dưới dạng JSON

### Ví dụ output

```
=== BFS ROTATION FINDER TEST ===
Board size: 24x24

Test case: Pairing value 11
Position 1: (0, 0)
Position 2: (21, 0)
Initial Manhattan distance: 21

✅ Found solution with 1 rotations!

Step 1: Rotate 21x21 at (1, 0)
Current distance: 1

🎉 SUCCESS! Values are now adjacent!

=== JSON Output ===
{
  "ops": [
    {"x": 0, "y": 1, "n": 21}
  ]
}
```

## 🔧 Tùy chỉnh

### Thay đổi độ sâu tối đa

Trong file `test_bfs_rotation.cpp`, dòng 183:
```cpp
auto path = find_path_bfs(n, 
                          positions[0].first, positions[0].second,
                          positions[1].first, positions[1].second,
                          8);  // ← Thay đổi số này
```

### Test với cặp số khác

Sửa dòng 156:
```cpp
int test_value = grid[0][0];  // ← Thay đổi vị trí hoặc giá trị
```

## 📚 Code structure

```cpp
rotate_point()           // Tính vị trí sau khi xoay
find_path_bfs()          // BFS tìm đường đi
apply_rotation()         // Thực thi phép xoay trên bảng
find_value_positions()   // Tìm vị trí của giá trị
print_board()            // Hiển thị bảng
```

## ⚠️ Lưu ý

- Thuật toán này tìm **đường đi ngắn nhất** bằng BFS thuần túy
- Với bảng lớn (24×24), không gian trạng thái rất rộng
- Có thể cần tăng `max_depth` nếu cặp số quá xa nhau
- Thời gian chạy phụ thuộc vào khoảng cách ban đầu

## 💡 Mở rộng

Để cải thiện hiệu suất:
1. Dùng **A*** thay vì BFS (thêm heuristic)
2. Thêm **bidirectional search** (tìm từ 2 đầu)
3. **Parallel BFS** với OpenMP
4. Kết hợp với **beam search** như trong solve24.cpp

## 📖 Tài liệu tham khảo

- Code gốc: `src/solve/Random/24/solve24.cpp`
- Hàm `bfs_actions()` (dòng 392-489)
- Hàm `get_pos_after_cw()` trong struct Pos
