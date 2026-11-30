# Hướng dẫn nạp âm thanh tiếng Việt cho DFPlayer Mini (`DFR0299`)

Thư mục `mp3/` bên cạnh chứa **8 file âm thanh giọng nói tiếng Việt chuẩn** đã được tạo sẵn khớp 100% với mã track trong Firmware ESP32-S3 (`CODE/smart_key`).

## Cách chép vào thẻ nhớ MicroSD
1. Dùng thẻ nhớ MicroSD (≤ 32 GB) và **Format định dạng FAT32** trên máy tính.
2. Copy **nguyên thư mục `mp3/`** (chứa `0001.mp3` → `0008.mp3`) vào **thư mục gốc** của thẻ nhớ:
   ```text
   <Thẻ nhớ MicroSD (FAT32)>
   └── mp3/
       ├── 0001.mp3  (Xác thực thành công. Xin mời vào.)
       ├── 0002.mp3  (Xác thực không hợp lệ. Vui lòng thử lại.)
       ├── 0003.mp3  (Cảnh báo! Nhập sai quá nhiều lần. Hệ thống tạm khóa ba mươi giây.)
       ├── 0004.mp3  (Cửa đã được khóa an toàn.)
       ├── 0005.mp3  (Xác thực lớp một thành công. Vui lòng hoàn tất bước hai.)
       ├── 0006.mp3  (Hết thời gian xác thực hai lớp. Phiên đã bị hủy.)
       ├── 0007.mp3  (Hệ thống cửa bảo mật thông minh đã sẵn sàng.)
       └── 0008.mp3  (Đăng ký dữ liệu mới thành công.)
   ```
3. Rút thẻ an toàn (Eject) và cắm vào khe thẻ nhớ trên module **DFPlayer Mini (`U3`)**.

## Lưu ý phần cứng & âm lượng
- **Cấp nguồn:** `U3` lấy nguồn `5V` từ mạch hạ áp LM2596 (`PS1`); loa 2415 8Ω 1W cắm vào `J7 (Speaker)` nối `SPK1/SPK2`.
- **Giao tiếp UART2:** `U3.TX` → `GPIO4 (ESP32 RX)`, `U3.RX` → `GPIO5 (ESP32 TX)`, tốc độ `9600 bps`.
- **Chỉnh âm lượng & Tắt tiếng:** Có thể điều chỉnh trực tiếp (mức `0–30`) hoặc Bật/Tắt loa trên tab **Cấu hình hệ thống** của Web App. Firmware gửi lệnh chọn bài chuẩn thư mục `mp3/` (`CMD 0x12`, khớp với `0001.mp3..0008.mp3`).
