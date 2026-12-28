# Puzzle Solver GUI - Procon 2025

> 🏆 **Giải Nhất Procon Quốc Gia 2025** 
> 🏆 **Hạng 7 Naprock Procon Quốc Tế 2026**

Một ứng dụng GUI để giải bài toán Procon 2025 - tối ưu hóa số lượng cặp số liền kề trong ma trận bằng các phép xoay.

## Đề bài (Procon 2025)

### Mô tả bài toán

**Input**: Cho một bảng số **B** kích thước n×n (4 ≤ n ≤ 24) với:
- Mỗi ô chứa một số tự nhiên từ 0 đến n²/2-1
- Mỗi số xuất hiện đúng **2 lần** trong bảng
- Mỗi ô có tọa độ (x, y) với x là hàng từ trên xuống, y là cột từ trái sang phải

**Cặp đôi**: Hai ô có cùng giá trị và **kề nhau** (có cạnh chung) tạo thành một **cặp đôi**

**Phép biến đổi**: Có thể xoay một bảng con k×k (2 ≤ k ≤ n) **90° theo chiều kim đồng hồ**

**Mục tiêu**: Tìm dãy các phép xoay để tạo ra **số lượng cặp đôi lớn nhất** có thể

### Ví dụ

```
Bảng ban đầu:        Sau khi xoay 2×2:
6  3  4  0           6  7  4  0
1  5  3  5    →      1  5  3  5
2  7  0  6           2  0  3  6
1  2  7  4           1  2  7  4
```

Trong ví dụ trên, sau khi xoay bảng con 2×2 ở vị trí (1,1), số `7` tại (1,1) và (2,1) trở thành kề nhau tạo thành cặp đôi.

**Đề bài đầy đủ**: Xem file ảnh trong [docs/](docs/) folder (problem_page1.png - problem_page4.png)

## Chiến lược Giải (Solver Strategies)

Dự án này triển khai nhiều chiến thuật giải khác nhau, mỗi chiến thuật được tối ưu cho các kích thước bảng khác nhau:

### 1. Random Solvers (12down.exe → 24.exe)

**Ý tưởng chính**: Sử dụng **Beam Search** kết hợp **BFS (Breadth-First Search)**

- **Beam Search**: Tìm kiếm theo độ rộng với giới hạn số lượng trạng thái tốt nhất ở mỗi bước
  - Độ rộng beam tăng dần theo độ sâu: `BW = 35 * (10 + depth/10)`
  - Heuristic ưu tiên: số bước ít, khoảng cách L1 giữa 2 ô cùng giá trị nhỏ, và điểm adjacency cao
  - Song song hóa với OpenMP để tăng tốc độ tìm kiếm

- **BFS cho từng cặp**: Với mỗi cặp số cần ghép (target pair), dùng BFS để tìm dãy phép xoay ngắn nhất
  - Tìm kiếm trạng thái để đưa 2 ô có cùng giá trị về kề nhau
  - Sử dụng hash để tránh thăm lại trạng thái
  - Giới hạn thời gian: timeout 1000ms nếu không tìm được

- **Chiến thuật theo lớp**: 
  - Xử lý các cặp từ ngoài vào trong (outer → inner layers)
  - "Ban" (cấm) các vị trí đã được xác nhận để không phá vỡ các cặp đã ghép
  - Cell weight: ô góc có trọng số 5, ô cạnh có trọng số 3, ô trong có trọng số 1

- **Tối ưu hóa đặc biệt**:
  - **Center 12×12 rotation**: Với bảng lớn (≥14), thử xoay toàn bộ 12×12 ở giữa để tìm hướng tốt nhất
  - **Seal TL12**: Sau một số bước nhất định, cấm xoay toàn bộ bảng 12×12 từ (0,0)
  - **Manual force batches**: Ép xử lý theo thứ tự một số cặp nhất định

**Phân biệt các solver**:
- `12down.exe` - `24.exe`: Tối ưu cho các kích thước bảng từ 12×12 đến 24×24
- Mỗi solver điều chỉnh tham số beam width, time limit, và thứ tự xử lý cặp khác nhau

### 2. Manual Solvers (manual1.exe, manual2.exe)

**Ý tưởng**: Định nghĩa **thứ tự cặp cố định** (manual target pairs) thay vì để thuật toán tự chọn

- Xử lý các cặp theo thứ tự đã định sẵn (dựa trên phân tích thủ công)
- Vẫn sử dụng BFS để tìm đường đi cho từng cặp
- Phù hợp khi có hiểu biết về cấu trúc bài toán cụ thể

### 3. Emergency Solver (emergency.exe)

**Ý tưởng**: Solver dự phòng với chiến thuật an toàn hơn, ít tham lam hơn

- Sử dụng khi các solver chính gặp khó khăn
- Có thể có time limit lớn hơn hoặc beam width nhỏ hơn để đảm bảo tìm được lời giải

### Scoring & Evaluation

Mỗi trạng thái được đánh giá bằng **weighted score**:
```
score = Σ (cell_weight[y][x] + cell_weight[neighbor_y][neighbor_x])
```
với mỗi cặp ô kề nhau có cùng giá trị.

### Technical Implementation

- **Ngôn ngữ**: C++17/20 với OpenMP cho song song hóa
- **Tối ưu hóa**: Sử dụng hash table, thread-local storage, atomic operations
- **Thời gian**: Time limit điều chỉnh được (thường 30-60 giây)
- **JSON I/O**: Parser tự viết cho đầu vào/đầu ra JSON

## Thành tích

🏆 **Giải Nhất Procon Quốc Gia 2025**

Lời giải này đã đạt **Giải Nhất** tại cuộc thi Procon (Programming Contest) Quốc Gia Việt Nam 2025 - một trong những cuộc thi lập trình danh giá nhất dành cho sinh viên.

**Highlights**:
- Thuật toán Beam Search + BFS tối ưu hóa cho bài toán xoay ma trận
- Song song hóa với OpenMP để tăng tốc độ tìm kiếm
- Các chiến lược đặc biệt cho từng kích thước bảng (12×12 đến 24×24)
- Hệ thống scoring thông minh với weighted cells

## Tính năng

### 1. **API Configuration**
- **GET API**: Lấy đề bài từ API bằng ID
  - URL có thể tùy chỉnh trong label
  - Tham số: `?id={puzzle_id}`
  
- **POST API**: Nộp đáp án lên API
  - URL có thể tùy chỉnh trong label
  - Gửi: `{"id": puzzle_id, "answer": answer_content}`

### 2. **Puzzle Control**
- **Puzzle ID**: Nhập ID của bài toán
- **Get Puzzle**: Lấy bài toán từ API (lưu vào `input.json`)
- **Load from File**: Tải bài toán từ `input.json`
- **Strategy Selection**: Chọn chiến thuật giải bài
  - 12down.exe
  - 14.exe
  - 16.exe
  - 18.exe
  - 20.exe
  - 22.exe
  - 24.exe
  - emergency.exe
  - manual1.exe
  - manual2.exe
- **Solve**: Chạy chiến thuật được chọn
- **Submit**: Nộp đáp án lên API

### 3. **Puzzle Grid Display**
- Hiển thị bảng n×n với các số
- **Màu xanh lá cây (Green)**: Ô có ít nhất một hàng xóm cùng giá trị
- **Màu đỏ (Red)**: Ô không có hàng xóm nào cùng giá trị
- Kiểm tra 4 hàng xóm: trên, dưới, trái, phải

### 4. **Status Log**
- Hiển thị các bước thực hiện
- Thông báo lỗi và thành công

## Cài đặt

### Python Dependencies
```bash
pip install -r requirements.txt
```

### Building Solvers

#### Linux/Ubuntu

**Yêu cầu:**
- GCC-12 hoặc mới hơn (hỗ trợ C++20)
- OpenMP library

**Cài đặt dependencies:**
```bash
# Cài đặt GCC-12 và OpenMP
sudo apt-get update
sudo apt-get install -y g++-12 libomp-dev
```

**Biên dịch tất cả solvers:**
```bash
# Sử dụng script tự động
chmod +x compile_gcc12.sh
./compile_gcc12.sh
```

**Biên dịch thủ công từng solver:**
```bash
# Compilation flags
CXXFLAGS="-O2 -std=c++20 -DNDEBUG -fopenmp"

# Compile solvers
g++-12 $CXXFLAGS "src/solve/Random/12 down/solve12.cpp" -o "bin/solvers/12down.exe"
g++-12 $CXXFLAGS "src/solve/Random/14/solve14.cpp" -o "bin/solvers/14.exe"
g++-12 $CXXFLAGS "src/solve/Random/16/solve16.cpp" -o "bin/solvers/16.exe"
g++-12 $CXXFLAGS "src/solve/Random/18/solve18.cpp" -o "bin/solvers/18.exe"
g++-12 $CXXFLAGS "src/solve/Random/20/solve20.cpp" -o "bin/solvers/20.exe"
g++-12 $CXXFLAGS "src/solve/Random/22/solve22.cpp" -o "bin/solvers/22.exe"
g++-12 $CXXFLAGS "src/solve/Random/24/solve24.cpp" -o "bin/solvers/24.exe"

# Compile manual solvers
g++-12 $CXXFLAGS "src/solve/Manual/all 1/manual.cpp" -o "bin/manual1.exe"

# Compile checker
g++-12 $CXXFLAGS "src/checker.cpp" -o "bin/checker.exe"
```

**Lưu ý:**
- Nếu gặp lỗi với GCC-11, cần cài GCC-12 vì GCC-11 có bug với C++20
- File `.exe` trên Linux vẫn có extension `.exe` để tương thích với GUI code
- OpenMP (`-fopenmp`) cần thiết để tận dụng đa luồng

#### Windows

**Yêu cầu:**
- MinGW-w64 hoặc MSYS2 với GCC hỗ trợ C++20
- OpenMP library (thường đi kèm với GCC)

**Cài đặt MinGW-w64/MSYS2:**
- Tải MSYS2 từ: https://www.msys2.org/
- Cài đặt GCC: `pacman -S mingw-w64-x86_64-gcc`

**Biên dịch từng solver:**
```bash
# Compilation flags cho Windows
CXXFLAGS="-std=c++20 -O2 -Wall -Wextra -D_WIN32_WINNT=0x0A00 -DWINVER=0x0A00 -fopenmp"
LDFLAGS="-lws2_32 -lcrypt32"

# Compile solvers (ví dụ với 12down)
g++ $CXXFLAGS "src/solve/Random/12 down/solve12.cpp" -o "bin/solvers/12down.exe" $LDFLAGS

# Tương tự cho các solver khác
g++ $CXXFLAGS "src/solve/Random/14/solve14.cpp" -o "bin/solvers/14.exe" $LDFLAGS
g++ $CXXFLAGS "src/solve/Random/16/solve16.cpp" -o "bin/solvers/16.exe" $LDFLAGS
g++ $CXXFLAGS "src/solve/Random/18/solve18.cpp" -o "bin/solvers/18.exe" $LDFLAGS
g++ $CXXFLAGS "src/solve/Random/20/solve20.cpp" -o "bin/solvers/20.exe" $LDFLAGS
g++ $CXXFLAGS "src/solve/Random/22/solve22.cpp" -o "bin/solvers/22.exe" $LDFLAGS
g++ $CXXFLAGS "src/solve/Random/24/solve24.cpp" -o "bin/solvers/24.exe" $LDFLAGS

# Compile manual solvers
g++ $CXXFLAGS "src/solve/Manual/all 1/manual.cpp" -o "bin/manual1.exe" $LDFLAGS

# Compile checker
g++ $CXXFLAGS "src/checker.cpp" -o "bin/checker.exe" $LDFLAGS
```

**Lưu ý:**
- `-D_WIN32_WINNT=0x0A00 -DWINVER=0x0A00`: Định nghĩa Windows 10 API
- `-lws2_32 -lcrypt32`: Link với Windows Socket và Crypto libraries
- `-fopenmp`: Bật hỗ trợ OpenMP cho đa luồng

## Cách sử dụng

### 1. Chạy ứng dụng
**Option 1: Sử dụng batch script (khuyến nghị)**
```bash  
run_gui.bat
```

**Option 2: Chạy trực tiếp**
```bash
python src\gui_app.py
```

### 2. Lấy bài toán
- Nhập Puzzle ID
- Nhập GET API URL (nếu khác mặc định)
- Click "Get Puzzle" hoặc "Load from File"

### 3. Giải bài toán
- Chọn Strategy từ dropdown
- Click "Solve"
- Ứng dụng sẽ:
  - Lưu bài toán vào `input.txt`
  - Chạy file exe tương ứng
  - Lưu kết quả vào `output.json`

### 4. Nộp đáp án
- Click "Submit"
- Ứng dụng sẽ gửi đáp án lên API

## Cấu trúc file

### input.json
```json
{
    "startsAt": 1763069877,
    "problem": {
        "field": {
            "size": 24,
            "entities": [
                [175, 182, 258, ...],
                ...
            ]
        }
    }
}
```

### output.json
```json
{
    "answer": "solution_string"
}
```

### input.txt (cho exe files)
```
24
175 182 258 204 268 ...
128 68 217 246 69 ...
...
```

### output.txt (từ exe files)
```
solution_string
```

## Ghi chú

- Các file exe nằm trong thư mục `bin/` (solvers trong `bin/solvers/`)
- Ứng dụng tự động tìm đúng đường dẫn executables
- Data files được lưu trong thư mục `data/`
- Mỗi chiến thuật có thể có thời gian giải khác nhau
- Hàng xóm được xác định là các ô liền kề (trên, dưới, trái, phải)










