# HỆ THỐNG KHÓA BẢO MẬT ĐA PHƯƠNG THỨC ESP32-S3 & WEB APP QUẢN LÝ (IoT)

> **Môn học:** Đồ án Cơ Điện Tử — Trường Đại học Công nghệ (VNU - UET)  
> **Nhóm thực hiện:** Nhóm 13  
> **Thành viên:**
> - **Vũ Hữu Hoạt** — Thiết kế sơ đồ nguyên lý, Bo mạch PCB KiCad 2 lớp & Vỏ hộp 3D
> - **Nguyễn Tuấn Sơn** — Firmware ESP32-S3 (ESP-IDF), Giao diện Web App & Báo cáo

---

## 1. Giới thiệu hệ thống

Hệ thống khóa thông minh điều khiển **khóa chốt điện từ LY-03 12VDC** sử dụng vi điều khiển **ESP32-S3-WROOM-1**, tích hợp 3 phương thức xác thực tại chỗ kết hợp phản hồi màn hình LCD, thông báo giọng nói tiếng Việt và quản lý trực tiếp qua Web App nhúng trên ESP32-S3.

### Tính năng chính
- **3 phương thức xác thực tại thiết bị:**
  - Cảm biến vân tay quang học **AS608** (UART1, 57600 bps — quét chạm tự động, đăng ký 2 bước & xóa mẫu từ Web).
  - Đầu đọc thẻ từ **RFID RC522** 13.56 MHz (SPI2 — hỗ trợ chế độ học thẻ mới trực tiếp từ Web).
  - Bàn phím cứng ma trận **4×4** nhập mã PIN (`*` xóa, `#` xác nhận, `C` khóa ngay).
- **Bảo mật đa lớp (1 lớp & 2FA) + Chống dò mật khẩu:**
  - 4 chế độ linh hoạt: `1 Lớp`, `2FA: Vân tay + PIN`, `2FA: RFID + PIN`, `2FA: Vân tay + RFID` (timeout 2FA tùy chỉnh 5–60s).
  - Tự động tạm khóa an ninh 30 giây khi nhập sai quá số lần quy định.
- **Điều khiển khóa chốt LY-03 12VDC & Phản hồi tại chỗ:**
  - Kích đóng cắt qua MOSFET **AO3400A** (`GPIO6`) kèm diode dập xung ngược `D1`; giới hạn cứng thời gian giữ mở **≤ 10 giây** (mặc định 3 giây) để bảo vệ cuộn dây LY-03.
  - Màn hình **LCD 1602 I2C** hiển thị trạng thái và phản chiếu thời gian thực lên Web App.
  - **DFPlayer Mini (`DFR0299`) + Loa 2415 8Ω 1W** phát 8 thông báo giọng nói tiếng Việt (tùy chỉnh âm lượng `0–30` và bật/tắt từ Web).
- **Web App nhúng trực tiếp trên ESP32-S3 (Wi-Fi STA + SoftAP + WebSocket `/ws`):**
  - Giao diện hiện đại hỗ trợ **Dark / Light Mode**, responsive điện thoại & máy tính.
  - Tự động kết nối Wi-Fi router (đồng bộ giờ Việt Nam GMT+7 qua SNTP), tự phát Wi-Fi dự phòng **`SmartDoor_Nhom13`** (`12345678`, IP `192.168.4.1`) khi chưa có mạng.
  - Lưu trữ bền vững cấu hình, danh sách vân tay, thẻ RFID và nhật ký lịch sử ra vào trong **NVS Flash**.

---

## 2. Cấu trúc thư mục dự án

```text
├── CODE/smart_key/          # Firmware ESP32-S3 (ESP-IDF v5.3.1)
│   ├── components/          # Driver thuần C: as608, dfplayer, keypad4x4, lcd1602, rc522
│   ├── main/                # board_pins.h, app_state.h, storage.c, web_server.c, smart_key.c
│   ├── partitions.csv       # Phân vùng Flash 4MB (NVS + App 2.5MB)
│   └── sdkconfig.defaults   # Cấu hình mặc định ESP32-S3 & WebSocket
├── web/                     # Web App bản chính (nhúng trực tiếp vào Firmware ESP32-S3)
│   ├── index.html
│   ├── style.css
│   └── app.js
├── audio_dfplayer/          # 8 file giọng nói tiếng Việt MP3 cho thẻ nhớ DFPlayer Mini
│   ├── mp3/0001.mp3..0008.mp3
│   └── README.md
├── Smart_key/               # Thiết kế phần cứng KiCad 10 (Schematic, PCB 2 lớp, Gerber)
├── mo_hinh_3d/              # Mô hình vỏ hộp in 3D (.STL, .SCAD, bản v10.1 — 166×166×77 mm, bàn in 17×17)
├── Document/                # Bộ Datasheet đầy đủ cho toàn bộ linh kiện trên PCB
├── PROJECT_CONTEXT.md       # Tài liệu tổng hợp kiến trúc & bảng phân chân chuẩn
└── README.md
```

---

## 3. Sơ đồ phân chân phần cứng (`ESP32-S3-WROOM-1` — theo `Smart_key.kicad_pcb`)

| Module / Ngoại vi | Header PCB | Giao thức | Chân ESP32-S3 | Nguồn |
| :--- | :---: | :--- | :--- | :---: |
| **Khóa chốt LY-03 12VDC** | `J8` / `Q1` (AO3400A) | GPIO Output (Active HIGH) | `GPIO6` | 12V |
| **DFPlayer Mini + Loa 8Ω** | `U3` (`DFR0299`) / `J7` | UART2 (9600 bps) | `RX=GPIO4`, `TX=GPIO5` | 5V |
| **LCD 1602 I2C** | `J2` | I2C0 (addr `0x27`) | `SDA=GPIO8`, `SCL=GPIO9` | 5V |
| **RFID RC522** | `J3` | SPI2 (1 MHz) | `CS=10, MOSI=11, SCK=12, MISO=13, RST=14` | 3.3V |
| **Vân tay AS608** | `J5` | UART1 (57600 bps) | `RX=GPIO17`, `TX=GPIO18` | 3.3V |
| **Keypad ma trận 4×4** | `J6` | Matrix GPIO | `Rows: 38, 39, 40, 41` • `Cols: 42, 47, 48, 16` | 3.3V |
| **Nạp code & Debug** | `J1` | UART0 | `TXD0=GPIO43`, `RXD0=GPIO44` | Ngoài |

---

## 4. Hướng dẫn biên dịch, nạp Firmware & cài âm thanh

### 4.1. Biên dịch và nạp ESP32-S3 (ESP-IDF v5.3.1)
```powershell
cd CODE/smart_key
idf.py set-target esp32s3
idf.py build
idf.py -p COMx flash monitor
```
*(Web App trong thư mục `web/` được tự động nhúng vào binary khi build, chỉ cần nạp 1 lần).*

### 4.2. Chuẩn bị thẻ nhớ cho DFPlayer Mini
1. Format thẻ nhớ MicroSD theo chuẩn **FAT32**.
2. Copy nguyên thư mục `audio_dfplayer/mp3/` (`0001.mp3` → `0008.mp3`) vào thư mục gốc của thẻ nhớ và cắm vào module `U3`.

### 4.3. Truy cập Web App quản lý
- Lần đầu khởi động: kết nối Wi-Fi **`SmartDoor_Nhom13`** (mật khẩu `12345678`) và mở trình duyệt tại **`http://192.168.4.1`**.
- Có thể vào tab **Cấu hình → Kết nối Wi-Fi** để kết nối thiết bị vào Wi-Fi nội bộ nhà/phòng lab.
