# Authorization Token Fix - Postman vs GUI

## Vấn đề
Postman lấy được dữ liệu từ API nhưng GUI app lại gặp lỗi **HTTP 401 (Unauthorized)**.

## Nguyên nhân
Postman gửi token **không có "Bearer"** prefix, nhưng GUI app gửi `Authorization: Bearer {token}`.

### Postman Header
```
Authorization: eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9...
```

### GUI App (Cũ)
```
Authorization: Bearer eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9...
```

## Giải pháp
App bây giờ **tự động thử cả 2 cách**:

1. **Nếu token không chứa "Bearer" hoặc "Token"**:
   - Thử: `Authorization: Bearer {token}`
   - Thử: `Authorization: {token}` (raw)

2. **Nếu token đã chứa "Bearer" hoặc "Token"**:
   - Dùng nguyên: `Authorization: {token}`

## Cách sử dụng

### Lấy Token từ Postman
1. Mở Postman, gửi request GET `/question`
2. Xem tab **Headers** → copy giá trị **Authorization**
3. Có 2 dạng:
   - `Bearer eyJhbGc...` → dán vào app (app sẽ nhận diện "Bearer")
   - `eyJhbGc...` → dán vào app (app sẽ thêm "Bearer")

### Dán vào GUI App
1. Mở Puzzle Solver GUI
2. Paste token vào ô **Authorization Token** (ẩn ký tự)
3. Nhập **Match ID** (ví dụ: 2)
4. Bấm **Get Questions**
5. App sẽ tự động thử cả 2 cách gửi token

## Chi tiết Cải tiến

### GET Request (Lấy Questions)
```python
# Nếu token = "eyJhbGc..."
headers_1 = {"Authorization": "Bearer eyJhbGc..."}  # Thử trước
headers_2 = {"Authorization": "eyJhbGc..."}         # Thử sau

# Nếu token = "Bearer eyJhbGc..."
headers_1 = {"Authorization": "Bearer eyJhbGc..."}  # Dùng nguyên
```

### POST Request (Submit Answer)
Tương tự, thử cả 2 cách + thử nhiều URL/payload format.

## Kiểm tra
Xem tab **Log** trong app:
- ✓ Nếu thấy "Found X questions" → thành công
- ✗ Nếu thấy "HTTP 401" → token sai hoặc API yêu cầu format khác

## Nếu vẫn không được
1. **Copy đúng token từ Postman**:
   - Mở Postman → Headers tab
   - Copy toàn bộ giá trị (kể cả "Bearer" nếu có)
   
2. **Kiểm tra URL API**:
   - GET: `https://procon25-api.haiuet.me/question`
   - POST: `https://procon25-api.haiuet.me/answer`

3. **Kiểm tra Match ID**:
   - Phải là số nguyên (ví dụ: 1, 2, 15, 18, 20, 21, 22)
   - Xem log để biết có câu hỏi nào không

4. **Nếu Postman được nhưng app không**:
   - Mở Postman → Console (Ctrl+Alt+C)
   - Xem request headers chính xác
   - Gửi lại request, copy token từ Headers tab
   - Paste vào app

## Lưu ý
- Token có thể hết hạn → cần lấy token mới từ Postman
- Nếu token chứa ký tự đặc biệt → app sẽ xử lý tự động
- Ô Authorization Token là **password field** (ẩn ký tự) để bảo mật





