# Hướng dẫn cài đặt Tên miền miễn phí (Vercel) + Lưu trữ Cloud (Firebase Realtime Database)

Hệ thống SmartDoor S3 hỗ trợ **song song 2 chế độ hoạt động thật**:
- **Chế độ nội bộ (LAN / SoftAP):** Truy cập `http://192.168.4.1` (hoặc IP Wi-Fi của ESP32) → đồng bộ trực tiếp qua WebSocket `/ws`, không cần Internet.
- **Chế độ Cloud (Tên miền Vercel qua 4G/5G):** Truy cập `https://<ten-du-an>.vercel.app` từ bất kỳ đâu → đồng bộ 2 chiều và lưu toàn bộ lịch sử ra/vào dài hạn trên **Firebase Realtime Database** (miễn phí 1 GB).

---

## Bước 1: Tạo Firebase Realtime Database (Miễn phí — 2 phút)
1. Truy cập [https://console.firebase.google.com](https://console.firebase.google.com) và đăng nhập tài khoản Google.
2. Nhấn **Add project (Thêm dự án)** → đặt tên (ví dụ `smartdoor-nhom13`) → tắt Google Analytics cho nhanh → **Create project**.
3. Ở menu bên trái, chọn **Build → Realtime Database → Create Database**.
4. Chọn khu vực gần Việt Nam nhất: **Singapore (`asia-southeast1`)**.
5. Chọn **Start in test mode** (để ESP32 và Web kết nối trực tiếp trong quá trình làm đồ án) → nhấn **Enable**.
   *(Lưu ý: Khi cần gia hạn Rules sau 30 ngày hoặc bảo mật hơn, vào tab **Rules** đặt thời hạn mới hoặc thêm Database Secret tại **Project Settings → Service accounts → Database secrets**).*
6. Copy **URL Database** hiển thị phía trên cùng, dạng:
   ```text
   https://smartdoor-nhom13-default-rtdb.asia-southeast1.firebasedatabase.app
   ```

---

## Bước 2: Gắn URL Firebase vào Web App & Deploy miễn phí lên Vercel (1 phút)
1. Mở file [web/firebase-config.js](web/firebase-config.js) trong repo GitHub (hoặc chỉnh trực tiếp trên GitHub web) và dán URL vừa copy:
   ```javascript
   window.SMARTDOOR_FIREBASE_URL = "https://smartdoor-nhom13-default-rtdb.asia-southeast1.firebasedatabase.app";
   window.SMARTDOOR_FIREBASE_AUTH = "";
   ```
   *(Nếu có dùng Database Secret thì dán vào `SMARTDOOR_FIREBASE_AUTH`, còn dùng Test Rules thì để trống `""`).*
2. Truy cập [https://vercel.com](https://vercel.com) → đăng nhập bằng tài khoản **GitHub (`HoatVu25`)**.
3. Nhấn **Add New → Project** → chọn repo **`BTL_Do_an_co_dien_tu`** → nhấn **Deploy** (file `vercel.json` đã cấu hình sẵn route `/`, `/style.css`, `/app.js`, `/firebase-config.js`).
4. Sau ~20 giây, Vercel cấp ngay tên miền HTTPS miễn phí dạng:
   ```text
   https://btl-do-an-co-dien-tu.vercel.app
   ```
   *(Bạn có thể đổi tên project trong Vercel Settings → Domains thành `smartdoor-nhom13.vercel.app`, hoặc gắn tên miền `.me` miễn phí 1 năm từ GitHub Student Developer Pack).*

---

## Bước 3: Kết nối ESP32-S3 với Wi-Fi & Firebase (không cần nạp lại code!)
1. Nạp firmware `CODE/smart_key` lên ESP32-S3.
2. Dùng điện thoại/máy tính bắt Wi-Fi **`SmartDoor_Nhom13`** (mật khẩu `12345678`) và mở **`http://192.168.4.1`**.
3. Vào tab **Cấu hình**:
   - Mục **Đồng bộ Cloud (Firebase)**: dán URL Firebase ở Bước 1 → nhấn **Lưu & Kết nối Cloud**.
   - Mục **Kết nối Wi-Fi**: nhập tên & mật khẩu Wi-Fi nhà/phòng lab có Internet → nhấn **Lưu Wi-Fi & Kết nối lại**.
4. Xong! ESP32-S3 sẽ tự kết nối Wi-Fi, đồng bộ giờ Việt Nam (GMT+7), đẩy trạng thái + danh sách vân tay/thẻ RFID + toàn bộ lịch sử ra vào lên Firebase Realtime Database và nhận lệnh mở khóa LY-03 từ tên miền Vercel của bạn qua 4G/5G theo thời gian thực!
