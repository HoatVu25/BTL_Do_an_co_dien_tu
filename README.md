# HỆ THỐNG KHÓA BẢO MẬT ĐA PHƯƠNG THỨC ESP32-S3 & WEB APP IoT (SmartDoor S3)

> **Môn học:** Đồ án Cơ Điện Tử — Trường Đại học Công nghệ (VNU - UET)  
> **Nhóm thực hiện:** Nhóm 13  
> **Thành viên:**
> - **Vũ Hữu Hoạt** — Thiết kế sơ đồ nguyên lý, Bo mạch PCB KiCad 2 lớp & Vỏ hộp 3D
> - **Nguyễn Tuấn Sơn** — Firmware ESP32-S3 (ESP-IDF), Giao diện Web App & Báo cáo
>
> **Web App (Vercel):** https://smartdoor-s3-nhom13.vercel.app/

---

## 1. Giới thiệu hệ thống

Hệ thống khóa thông minh điều khiển **khóa chốt điện từ LY-03 12VDC** sử dụng vi điều khiển **ESP32-S3-WROOM-1**, tích hợp **3 phương thức xác thực tại cửa** (vân tay, thẻ RFID, mã PIN), phản hồi màn hình **LCD 1602**, giọng nói tiếng Việt qua **DFPlayer Mini**, **cấp cấu hình Wi-Fi qua Bluetooth Low Energy (BLE / Web Bluetooth)** và đồng bộ giám sát, điều khiển từ xa qua **Firebase Realtime Database + Web App trên Vercel**.

### Tính năng chính
- **3 phương thức xác thực tại thiết bị:**
  - Cảm biến vân tay quang học **AS608** (UART1, 57600 bps — tối đa 32 người dùng, đăng ký 2 bước tại cửa hoặc từ xa qua Web App).
  - Đầu đọc thẻ từ **RFID RC522** 13.56 MHz (SPI2 — tối đa 20 thẻ, thêm/xóa tại cửa hoặc quét học thẻ từ Web App).
  - Bàn phím cứng ma trận **4×4** nhập mã PIN (4–8 chữ số, mặc định `1234`), quản trị tại chỗ (`A/B/C/D`) và 3 tổ hợp nhấn giữ 3 giây (`#`, `*`, `0`).
- **Bảo mật đa lớp (1 lớp & 2FA) + Chống dò mật khẩu:**
  - 4 chế độ linh hoạt: `1 Lớp (Vân tay / RFID / PIN)`, `2FA: Vân tay + PIN`, `2FA: RFID + PIN`, `2FA: Vân tay + RFID` (timeout 2FA tùy chỉnh `5–60s`, mặc định `15s`).
  - Tự động tạm khóa toàn bộ bàn phím **30 giây** khi nhập sai liên tiếp quá số lần cho phép (mặc định `5` lần, cấu hình `3–10` lần).
- **Điều khiển khóa chốt LY-03 12VDC & Phản hồi tại chỗ:**
  - Kích đóng cắt qua MOSFET **AO3400A** (`GPIO6`) kèm diode dập xung ngược `D1`; giới hạn cứng thời gian giữ mở **≤ 10 giây** (mặc định `3` giây) bảo vệ cuộn dây.
  - Màn hình **LCD 1602 I2C** hiển thị trạng thái và đồng bộ LCD ảo lên Web App.
  - **DFPlayer Mini (`DFR0299`) + Loa 2415 8Ω 1W** phát giọng nói tiếng Việt (`0001.mp3`–`0022.mp3`, tùy chỉnh âm lượng `0–30` và bật/tắt từ Web).
- **Cấp Wi-Fi qua BLE (NimBLE + Web Bluetooth — thay thế SoftAP cũ):**
  - Mặc định BLE **tắt** khi khởi động để bảo mật và tiết kiệm tài nguyên.
  - Nhấn giữ phím **`#` trong 3 giây** để bật quảng bá BLE **`SmartDoor-S3`** (tự tắt sau **2 phút**, hoặc **8 giây** sau khi kết nối Wi-Fi thành công).
  - Luồng cấu hình **2 bước** ngay trên giao diện Vercel (yêu cầu mã PIN mở cửa để xác thực; sai 5 lần khóa BLE 30 giây).
- **Giám sát & Điều khiển từ xa qua Internet (Firebase RTDB + Vercel):**
  - Máy tính/điện thoại và ESP32-S3 **không cần cùng mạng Wi-Fi** (hoạt động qua 4G/5G từ bất kỳ đâu, miễn cả hai có Internet).
  - Đồng bộ thời gian Việt Nam (`GMT+7`) qua SNTP, lưu nhật ký ra/vào trên Firebase, lưu cấu hình & dữ liệu người dùng bền vững trong **NVS Flash**.
  - Giao diện hỗ trợ **Dark / Light Mode**, responsive điện thoại & máy tính.

---

## 2. Chức năng bàn phím ma trận 4×4

Chi tiết đầy đủ kèm sơ đồ vector TikZ và mô phỏng LCD 1602 xem tại [`Document/ChucNang_BanPhim_4x4.pdf`](Document/ChucNang_BanPhim_4x4.pdf).

### Nhấn ngắn (bấm – thả)
| Phím | Trạng thái áp dụng | Chức năng |
| :---: | :--- | :--- |
| **`0`–`9`** | Màn hình chờ / Xác thực / Đổi PIN | Nhập chữ số mã PIN (tối đa 8 ký tự; đổi PIN hợp lệ **4–8 chữ số**). |
| **`#`** | Khởi động (`IDLE_STATE`, khi lỗi ngoại vi) | Bỏ qua kiểm tra phần cứng để vào chế độ hoạt động. |
| **`#`** | Màn hình chờ / Xác thực / Đổi PIN (đã nhập ≥ 1 số) | Xác nhận (*Enter*) kiểm tra hoặc lưu mã PIN mới. |
| **`*`** | Đang nhập PIN | Xóa 1 ký tự (*Backspace*); nếu ô trống ở màn hình xác thực/đổi PIN thì **hủy** và về màn hình chờ. |
| **`*`** | Thêm/xóa RFID, thêm vân tay | **Hủy thao tác** và quay về màn hình chờ. |
| **`A`** | Màn hình chờ | **Đổi mã PIN** (cần xác thực PIN hiện tại trước). |
| **`B`** | Màn hình chờ | **Thêm thẻ RFID** (cần xác thực PIN trước). |
| **`C`** | Màn hình chờ | **Xóa thẻ RFID** (cần xác thực PIN trước). |
| **`D`** | Màn hình chờ | **Đăng ký vân tay** AS608 (cần xác thực PIN trước). |

### Nhấn giữ 3 giây (ở màn hình chờ, chưa gõ PIN, không bị tạm khóa)
| Phím | Thời gian | Chức năng | Hiển thị LCD 1602 |
| :---: | :---: | :--- | :--- |
| **`#`** | **3 giây** | Bật BLE cấp Wi-Fi (`SmartDoor-S3`, tự tắt sau 2 phút / 8s sau khi Wi-Fi OK) | `BLE PAIRING ON` / `SmartDoor-S3` |
| **`*`** | **3 giây** | Kiểm tra trạng thái & tên Wi-Fi (không hiện IP, tự thoát sau 4 giây) | `WIFI: CONNECTED` (hoặc `OFFLINE` / `NO SSID`) + `<Tên Wi-Fi>` |
| **`0`** | **3 giây** | Khởi động lại mềm ESP32 (`esp_restart()`, giữ nguyên dữ liệu NVS) | `RESETTING ESP...` / `PLEASE WAIT` |

---

## 3. Cấu trúc thư mục dự án

```text
├── CODE/
│   ├── smart_key/                 # Firmware ESP32-S3 (ESP-IDF v5.3.1, kiến trúc module)
│   │   ├── components/
│   │   │   ├── as608/             # Driver cảm biến vân tay AS608 (UART1)
│   │   │   ├── ble_prov/          # NimBLE GATT server cấp SSID/password Wi-Fi qua BLE
│   │   │   ├── cloud_firebase/    # Wi-Fi STA, SNTP (GMT+7) & đồng bộ Firebase RTDB
│   │   │   ├── control_system/    # Máy trạng thái (FSM), NVS Flash, 2FA, lockout, khóa 12V
│   │   │   ├── dfplayer/          # Driver âm thanh DFPlayer Mini (UART2)
│   │   │   ├── keypad4x4/         # Quét bàn phím 4×4 (nhấn ngắn + giữ 3s #, *, 0)
│   │   │   ├── lcd1602/           # Driver LCD 1602 I2C (PCF8574)
│   │   │   └── rc522/             # Driver RFID RC522 13.56 MHz (SPI2)
│   │   ├── audio_voices/          # File giọng nói tiếng Việt bổ sung (0009.mp3..0022.mp3)
│   │   ├── main/smart_key.c       # Điểm vào app_main()
│   │   ├── partitions.csv         # Phân vùng Flash 4MB (NVS + App 2.5MB)
│   │   └── sdkconfig.defaults     # Cấu hình ESP32-S3, TLS cert bundle & NimBLE
│   └── hardware_test/             # Firmware kiểm thử từng module phần cứng độc lập
├── web/                           # Web App triển khai trên Vercel (Firebase + Web Bluetooth)
│   ├── index.html
│   ├── style.css
│   ├── app.js
│   ├── firebase-config.js
│   └── vercel.json
├── audio_dfplayer/                # 8 file giọng nói cơ bản (mp3/0001.mp3..0008.mp3)
├── Smart_key/                     # Thiết kế phần cứng KiCad (Schematic, PCB 2 lớp, Gerber)
├── mo_hinh_3d/                    # Mô hình vỏ hộp in 3D (.STL, .SCAD)
├── Document/                      # Datasheet linh kiện & ChucNang_BanPhim_4x4.pdf (.tex)
├── vercel.json                    # Cấu hình rewrite route tại thư mục gốc cho Vercel
├── FIREBASE_VERCEL_GUIDE.md       # Hướng dẫn cấu hình Firebase & Vercel
├── PROJECT_CONTEXT.md             # Tài liệu tổng hợp bối cảnh dự án
└── README.md
```

*(Ghi chú: phiên bản firmware cũ dùng SoftAP `SmartDoor_Nhom13` + WebSocket cục bộ vẫn được lưu trong lịch sử git tại commit `c5d09ca`.)*

---

## 4. Sơ đồ phân chân phần cứng (`ESP32-S3-WROOM-1`)

| Module / Ngoại vi | Header PCB | Giao thức | Chân ESP32-S3 | Nguồn |
| :--- | :---: | :--- | :--- | :---: |
| **Khóa chốt LY-03 12VDC** | `J8` / `Q1` (AO3400A) | GPIO Output (Active HIGH) | `GPIO6` | 12V |
| **DFPlayer Mini + Loa 8Ω** | `U3` (`DFR0299`) / `J7` | UART2 (9600 bps) | `RX=GPIO4`, `TX=GPIO5` | 5V |
| **LCD 1602 I2C** | `J2` | I2C0 (addr `0x27`) | `SDA=GPIO8`, `SCL=GPIO9` | 5V |
| **RFID RC522** | `J3` | SPI2 (1 MHz) | `CS=10, MOSI=11, SCK=12, MISO=13, RST=14` | 3.3V |
| **Vân tay AS608** | `J5` | UART1 (57600 bps) | `RX=GPIO17`, `TX=GPIO18` | 3.3V |
| **Keypad ma trận 4×4** | `J6` | Matrix GPIO | `Rows: 41, 40, 39, 38` • `Cols: 16, 48, 47, 42` | 3.3V |
| **Nạp code & Debug** | `J1` | UART0 | `TXD0=GPIO43`, `RXD0=GPIO44` | Ngoài |

---

## 5. Giao thức cấp Wi-Fi qua BLE

- **Tên thiết bị:** `SmartDoor-S3`
- **Service UUID:** `5d1c0001-8f6a-4b7e-9c3a-5e11d00d0001`
- **RX Characteristic (Write):** `5d1c0002-8f6a-4b7e-9c3a-5e11d00d0001`  
  Gửi JSON cắt mảnh ≤ 20 byte, kết thúc bằng `\n`:
  ```json
  {"ssid":"TenWiFi2.4GHz","pass":"MatKhauWiFi","pin":"1234"}
  ```
- **Status Characteristic (Read / Notify):** `5d1c0003-8f6a-4b7e-9c3a-5e11d00d0001`  
  Mã phản hồi: `READY`, `SAVED`, `OK:<ip>`, `FAIL:<reason>`, `ERR:PIN`, `ERR:FMT`, `ERR:LOCK`.

---

## 6. Hướng dẫn biên dịch, nạp Firmware & cài đặt

### 6.1. Biên dịch và nạp ESP32-S3 (ESP-IDF v5.3.1)
```powershell
cd CODE/smart_key
idf.py set-target esp32s3
idf.py build
idf.py -p COMx flash monitor
```
*(Mặc định `DEFAULT_WIFI_SSID` và `DEFAULT_WIFI_PASS` trong `components/control_system/control_system.c` được để trống vì lý do bảo mật; nạp xong cấp Wi-Fi trực tiếp qua BLE ở mục 6.3).*

### 6.2. Chuẩn bị thẻ nhớ MicroSD cho DFPlayer Mini
1. Format thẻ nhớ MicroSD theo chuẩn **FAT32**.
2. Tạo thư mục `/mp3/` ở thư mục gốc thẻ nhớ và chép toàn bộ file âm thanh:
   - `0001.mp3` → `0008.mp3` từ `audio_dfplayer/mp3/`
   - `0009.mp3` → `0022.mp3` từ `CODE/smart_key/audio_voices/`

### 6.3. Kết nối Wi-Fi cho ESP32-S3 qua BLE & sử dụng Web App
1. Mở **Chrome** hoặc **Edge** (máy tính/Android, hỗ trợ **Web Bluetooth** trên HTTPS) tại:  
   **https://smartdoor-s3-nhom13.vercel.app/**
2. Trên bàn phím của khóa, **nhấn giữ phím `#` trong 3 giây** cho đến khi LCD hiện `BLE PAIRING ON / SmartDoor-S3`.
3. Trên Web App, vào tab **Cấu hình → Kết nối Wi-Fi qua Bluetooth**:
   - **Bước 1:** Bấm **Quét BLE** và chọn **`SmartDoor-S3`** trong hộp thoại Bluetooth. *(Mặc định chỉ lọc thiết bị SmartDoor; tích chọn "Hiện tất cả thiết bị BLE ở gần" nếu cần).*
   - **Bước 2:** Nhập **SSID** (Wi-Fi 2.4 GHz), **Mật khẩu Wi-Fi** và **mã PIN mở cửa** → bấm **Gửi Wi-Fi tới thiết bị**.
4. Khi kết nối thành công, web báo IP thiết bị và BLE tự tắt sau 8 giây. Có thể **nhấn giữ `*` 3 giây** trên bàn phím bất kỳ lúc nào để kiểm tra trạng thái & tên Wi-Fi trên LCD.

> **Lưu ý khi dùng Windows:** Nếu từng ghép đôi (*Paired*) `SmartDoor-S3` trước đó và gặp lỗi `GATT Server is disconnected`, hãy vào **Windows Settings → Bluetooth & devices** xóa (`Remove device`) bản ghi cũ rồi giữ `#` 3 giây và quét lại.
