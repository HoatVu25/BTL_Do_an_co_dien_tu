# PROJECT CONTEXT — Hệ Thống Cửa Bảo Mật Đa Phương Thức (Đồ Án Cơ Điện Tử - Nhóm 13)

> Tài liệu tham chiếu kỹ thuật chuẩn cho toàn bộ quá trình phát triển Firmware ESP32-S3, giao diện Web App và tích hợp phần cứng trong workspace `DoAnCoDienTu`.

---

## 1. Tổng quan hệ thống
- **Tên đề tài:** Thiết kế mô hình hệ thống cửa bảo mật tích hợp sinh trắc học vân tay, thẻ từ RFID, Keypad 4x4, âm thanh thông báo & Web App giám sát IoT.
- **Nhóm thực hiện (Nhóm 13 — VNU-UET):**
  - **Vũ Hữu Hoạt:** Phần cứng, Sơ đồ nguyên lý & PCB KiCad 2 lớp (`Smart_key/`), Cơ khí & Vỏ hộp 3D.
  - **Nguyễn Tuấn Sơn:** Firmware ESP32-S3, Giao diện Web App & Báo cáo thuyết minh.
- **Chức năng cốt lõi:**
  1. **Xác thực 3 phương thức tại cửa:** Vân tay quang học (`AS608`), Thẻ từ RFID 13.56 MHz (`RC522`), Bàn phím ma trận 4x4 (`Keypad`).
  2. **Chế độ bảo mật đa lớp (1 lớp & 2FA):**
     - Mode 1: 1 lớp (Vân tay **hoặc** RFID **hoặc** PIN).
     - Mode 2: 2 lớp `Vân tay + PIN`.
     - Mode 3: 2 lớp `Thẻ RFID + PIN`.
     - Mode 4: 2 lớp `Vân tay + Thẻ RFID`.
     - Timeout phiên 2FA (mặc định 15 giây) + chống dò mật khẩu (tạm khóa 30 giây sau N lần nhập sai).
  3. **Phản hồi & Chấp hành:**
     - Màn hình **LCD 1602 I2C** hiển thị trạng thái, hướng dẫn thao tác & phản chiếu thời gian thực lên Web App.
     - **DFPlayer Mini (`DFR0299`) + Loa 2415 (8Ω 1W)** phát thông báo giọng nói tiếng Việt.
     - **Khóa chốt điện từ LY-03 12VDC** (cơ cấu chấp hành chính thay cho cánh cửa) điều khiển qua MOSFET `AO3400A` (`GPIO6`, mặc định giữ mở 3 giây, giới hạn an toàn cứng ≤ 10 giây tránh nóng cuộn dây).
  4. **Web App quản lý cục bộ nhúng trên ESP32-S3 (Wi-Fi STA + SoftAP fallback + mDNS):**
     - Giám sát trạng thái khóa 12V, hiển thị LCD ảo, điều khiển mở/khóa từ xa theo thời gian thực qua WebSocket (`/ws`).
     - Quản lý người dùng trực tiếp: đăng ký/xóa vân tay trên AS608, chế độ học/thêm/xóa thẻ RFID trên RC522, đổi mã PIN, chọn chế độ 1 lớp/2FA, điều chỉnh âm lượng/bật tắt loa DFPlayer.
     - Nhật ký lịch sử ra vào (lọc theo phương thức, xuất CSV, xóa log) lưu bền vững trong Flash (NVS/LittleFS).

---

## 2. Kiến trúc phần cứng & Pinout chuẩn (theo KiCad `Smart_key.kicad_pcb` / `Smart_key.kicad_sch`)

### 2.1. MCU & Khối nguồn
- **Vi điều khiển chính (`U2`):** `ESP32-S3-WROOM-1` (2.4 GHz Wi-Fi, BLE 5, Dual-core LX7).
- **Khối nguồn:**
  - `J4 (INPUT)`: Nguồn đầu vào **12V DC** (Adapter 12V hoặc Đế pin 3S 18650 — 11.1V–12.6V).
  - `PS1 (LM2596 HW-411)`: Hạ áp DC-DC Buck `12V → 5V` (max 3A), tụ lọc `C2 = 10µF` — cấp cho LCD 1602 (`J2`), DFPlayer Mini (`U3`) và đầu vào `U1`.
  - `U1 (AMS1117-3.3)`: Ổn áp tuyến tính `5V → 3.3V` (max 1A), tụ lọc `C1 = 22µF`, `C4 = 10µF`, `C3 = 0.1µF` — cấp cho `ESP32-S3-WROOM-1`, `RC522` (`J3`), `AS608` (`J5`).
- **Mạch công suất kích khóa chốt 12V:**
  - `GPIO6 (Sig_Lock)` → `R1 (100Ω, SMD 2010)` → Gate `Q1 (AO3400A, N-MOSFET SOT-23 30V/5.7A)` (kéo xuống GND qua `R2 = 10kΩ`).
  - Drain `Q1` → `J8 Pin 2 (Lock-)` và Anode diode dập xung ngược `D1` (Cathode `D1` nối `12V+` chung với `J8 Pin 1`).
  - Logic: **Active HIGH** (`GPIO6 = 1` → mở khóa; `GPIO6 = 0` → đóng khóa).
- **Nạp Firmware & Debug:**
  - `J1 (UART0)`: Pin 1 = NC, Pin 2 = GND, Pin 3 = `TXD0 (GPIO43)`, Pin 4 = `RXD0 (GPIO44)`.
  - `BOOT1`: `GPIO0` (kéo lên 3.3V qua `R14 = 10kΩ`) nối GND.
  - `RESET1`: `EN` (kéo lên 3.3V qua `R13 = 10kΩ`, tụ `C8 = 1µF` nối GND) nối GND.

### 2.2. Bảng phân chân chi tiết (100% theo `Smart_key.kicad_pcb`)

| Khối ngoại vi | Header/IC PCB | Giao thức | Chân MCU (`ESP32-S3-WROOM-1`) | Chi tiết kết nối PCB |
| :--- | :--- | :--- | :--- | :--- |
| **Khóa chốt 12V** | `J8`, `Q1` (AO3400A) | GPIO Output | **`GPIO6`** (Pin 6) | `Sig_Lock` → `R1 (100Ω)` → Gate `Q1` (Active HIGH) |
| **DFPlayer Mini** | `U3` (`DFR0299`), `J7` | UART2 (9600 bps) | **`GPIO4`** (Pin 4, RX)<br>**`GPIO5`** (Pin 5, TX) | `U3.TX (Pin 3)` → net `TX_S` → `GPIO4`<br>`U3.RX (Pin 2)` → net `RX_S` → `GPIO5`<br>`U3.VCC = 5V`, `SPK1/SPK2` → `J7 (Loa 2415 8Ω 1W)` |
| **LCD 1602 I2C** | `J2` (1x4) | I2C0 (100 kHz, addr `0x27`) | **`GPIO8`** (Pin 12, SDA)<br>**`GPIO9`** (Pin 17, SCL) | `J2.1=GND`, `J2.2=5V`, `J2.3=SDA (GPIO8)`, `J2.4=SCL (GPIO9)` |
| **RFID RC522** | `J3` (1x8) | SPI2 (1 MHz) | **`GPIO10`** (Pin 18, CS/SDA)<br>**`GPIO11`** (Pin 19, MOSI)<br>**`GPIO12`** (Pin 20, SCK)<br>**`GPIO13`** (Pin 21, MISO)<br>**`GPIO14`** (Pin 22, RST) | `J3.1=3.3V`, `J3.2=RST (GPIO14)`, `J3.3=GND`, `J3.4=IRQ (NC)`, `J3.5=MISO (GPIO13)`, `J3.6=MOSI (GPIO11)`, `J3.7=SCK (GPIO12)`, `J3.8=CS (GPIO10)` |
| **Vân tay AS608** | `J5` (JST-ZH 1x8) | UART1 (57600 bps) | **`GPIO17`** (Pin 10, RX)<br>**`GPIO18`** (Pin 11, TX) | `J5.1=3.3V`, `J5.2=GPIO17` (AS608 TX), `J5.3=GPIO18` (AS608 RX), `J5.4=GND`, `J5.5..8=NC` |
| **Bàn phím 4x4** | `J6` (1x8) | GPIO Matrix | **Rows (J6.1–4):** `GPIO38, 39, 40, 41`<br>**Cols (J6.5–8):** `GPIO42, 47, 48, 16` | `J6.1=IO38`, `J6.2=IO39`, `J6.3=IO40`, `J6.4=IO41`, `J6.5=IO42`, `J6.6=IO47`, `J6.7=IO48`, `J6.8=IO16` *(IO35–37 để trống tránh xung đột Octal PSRAM)* |
| **UART0 Debug/Flash** | `J1` (1x4) | UART0 | `GPIO43` (TXD0), `GPIO44` (RXD0) | `J1.1=NC`, `J1.2=GND`, `J1.3=TXD0`, `J1.4=RXD0` |

> **Lưu ý phần cứng khi lắp ráp & test:**
> 1. **Keypad 4x4 (`J6`):** Mặc định firmware ánh xạ `R1..R4 = J6.1..4 (38, 39, 40, 41)` và `C1..C4 = J6.5..8 (42, 47, 48, 16)`. Nếu bàn phím thực tế đảo chiều dây, chỉ cần sửa 2 mảng `KEYPAD_ROW_PINS` / `KEYPAD_COL_PINS` trong `main/board_pins.h`.
> 2. **LCD 1602 I2C (5V):** Mạch cấp 5V cho `J2`. Kiểm tra module I2C PCF8574 nếu có điện trở kéo lên 5V thì nên chuyển sang kéo lên 3.3V hoặc lắp bộ chuyển mức logic để bảo vệ `GPIO8`/`GPIO9`.
> 3. **Cảm biến cửa vật lý:** PCB hiện không có công tắc từ; trạng thái hiển thị trên Web phản ánh trạng thái điều khiển chốt khóa (`GPIO6`). Các chân còn trống có thể mở rộng sau: `GPIO1, 2, 3, 7, 15, 21, 45, 46`.

---

## 3. Kiến trúc Firmware & Giao tiếp Web

- **Framework:** **ESP-IDF v5.3.1** (`CODE/smart_key/`, target `esp32s3`, flash cấu hình tương thích 4MB/8MB/16MB, bảng phân vùng `partitions.csv` tùy chỉnh).
- **Cấu trúc Firmware (`CODE/smart_key/`):**
  - `components/lcd1602`: Driver LCD 1602 I2C (`driver/i2c_master.h`).
  - `components/keypad4x4`: Quét bàn phím ma trận 4x4 với debounce ổn định.
  - `components/rc522`: Driver SPI MFRC522 (đọc UID 4/7 byte, chống đọc lặp liên tục).
  - `components/as608`: Driver UART1 AS608 đầy đủ: `identify`, `enroll` (2 bước, có callback tiến độ), `delete`, `empty`, `get_template_count`.
  - `components/dfplayer`: Driver UART2 DFPlayer Mini đầy đủ: `init` (chờ boot + chọn SD + đặt âm lượng), `play_track`, `set_volume`, `stop`.
  - `main/board_pins.h`: Khai báo tập trung toàn bộ chân GPIO khớp 100% `Smart_key.kicad_pcb`.
  - `main/storage.c`: Lưu trữ cấu hình (PIN, securityMode, dualTimeout, unlockDuration, maxWrongAttempts, âm lượng, bật/tắt âm thanh, Wi-Fi STA credentials), danh sách thẻ RFID, danh sách vân tay và nhật ký ra vào (NVS JSON / ring buffer).
  - `main/web_server.c`: Wi-Fi STA + SoftAP fallback (`SmartDoor_Nhom13`), mDNS (`smartdoor.local`), SNTP (GMT+7), HTTP Server (`esp_http_server`) phục vụ Web App nén/nhúng trực tiếp từ `web/` + **WebSocket `/ws`** đồng bộ 2 chiều thời gian thực.
  - `main/smart_key.c`: Máy trạng thái (State Machine) không chặn xử lý 3 phương thức xác thực, chế độ 1 lớp & 2FA (4 mode), khóa tạm 30s, điều khiển khóa `GPIO6` (auto-relock), âm thanh DFPlayer, học thẻ RFID và đăng ký vân tay từ Web.
- **Giao diện Web App (`web/` — đồng thời được nhúng vào firmware ESP32-S3):**
  - Thiết kế theo hệ thống `ui-ux-pro-max` + `ui-styling` (Dark/Light mode toggle, Glassmorphism chuẩn Operations Dashboard, Plus Jakarta Sans + JetBrains Mono, tương phản WCAG AA, responsive 375px–1440px, điều hướng bàn phím rõ focus).
  - Hỗ trợ song song **chế độ kết nối thật với ESP32-S3 qua WebSocket `/ws`** và **chế độ Mô phỏng (Demo/Sandbox)** khi mở trực tiếp trên trình duyệt/Vercel.

---

## 4. Bảng mã âm thanh DFPlayer Mini (`audio_dfplayer/mp3/`)
Chép toàn bộ thư mục `mp3/` vào thư mục gốc của thẻ nhớ MicroSD (định dạng FAT32):

| Track | Tên file trên thẻ SD | Nội dung giọng nói tiếng Việt | Sự kiện kích hoạt |
| :---: | :--- | :--- | :--- |
| `0001` | `mp3/0001.mp3` | *"Xác thực thành công, xin mời vào."* | Mở khóa thành công (1 lớp / 2FA / Web) |
| `0002` | `mp3/0002.mp3` | *"Xác thực không hợp lệ, vui lòng thử lại."* | Sai PIN / Thẻ lạ / Vân tay sai |
| `0003` | `mp3/0003.mp3` | *"Cảnh báo! Nhập sai quá nhiều lần, hệ thống tạm khóa 30 giây."* | Kích hoạt khóa tạm thời (Brute-force lockout) |
| `0004` | `mp3/0004.mp3` | *"Cửa đã được khóa an toàn."* | Tự động khóa chốt hoặc khóa cưỡng bức |
| `0005` | `mp3/0005.mp3` | *"Xác thực lớp một thành công, vui lòng hoàn tất bước hai."* | Qua bước 1 của chế độ bảo mật 2 lớp (2FA) |
| `0006` | `mp3/0006.mp3` | *"Hết thời gian xác thực hai lớp, phiên đã bị hủy."* | Hết timeout 2FA (15 giây) |
| `0007` | `mp3/0007.mp3` | *"Hệ thống cửa bảo mật đã sẵn sàng."* | Hoàn tất khởi động hệ thống |
| `0008` | `mp3/0008.mp3` | *"Đăng ký dữ liệu thành công."* | Đăng ký vân tay mới / Học thẻ RFID mới thành công |

---

## 5. Tài liệu kỹ thuật (`Document/`)
Bao gồm đầy đủ datasheet cho mọi IC/linh kiện chính trên PCB và `Linh kiện.docx`:
- `esp32-s3-wroom-1_wroom-1u_datasheet_en.pdf` (ESP32-S3-WROOM-1)
- `LM2596S-DC-DC.pdf` (Mạch hạ áp Buck 12V → 5V)
- `AMS1117.PDF` (IC ổn áp 5V → 3.3V)
- `DFPlayer Mini Manual.pdf` (Module phát âm thanh MP3 DFR0299)
- `AO3400A_MOSFET.pdf` (MOSFET N-Channel SOT-23 30V 5.7A kích khóa 12V)
- `MFRC522_RFID.pdf` (IC đọc thẻ RFID 13.56 MHz)
- `PCF8574_I2C_LCD_Driver.pdf` (IC mở rộng I2C cho LCD 1602)
- `LCD1602A_Datasheet.pdf` (Màn hình ký tự 16x2 5V)
- `1N4001_1N4007_Diode.pdf` (Diode dập xung ngược khóa chốt 12V)
- `AS608_Fingerprint_Reference.md` / PDF (Tài liệu thông số & tập lệnh UART cảm biến vân tay AS608 + phụ kiện pin 18650, loa 2415 8Ω 1W, điện trở dán 2010)
