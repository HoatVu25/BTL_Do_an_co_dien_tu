# Tài liệu Thông số Kỹ thuật — Các Linh kiện & Phụ kiện trong `Linh kiện.docx`

Tổng hợp thông số kỹ thuật các linh kiện bổ sung (không có datasheet IC rời) dựa trên danh mục mua hàng trong `Linh kiện.docx` và sơ đồ mạch `Smart_key.kicad_sch`:

---

## 1. Loa 2415 8Ω 1W (2P1.25 — kết nối `J7 Speaker`)
- **Kích thước:** 24 × 15 mm (oval mini speaker kèm buồng cộng hưởng)
- **Trở kháng:** 8 Ω (±15%)
- **Công suất định mức:** 1 W (tối đa 1.5 W)
- **Đầu nối:** Connector 2 pin bước chân 1.25 mm (Molex PicoBlade `53047-0210`)
- **Kết nối mạch:** Nối trực tiếp vào chân `SPK1` (Pin 6) và `SPK2` (Pin 8) của **DFPlayer Mini (`U3`, bộ khuếch đại 3W tích hợp)** — không cần mạch khuếch đại ngoài.

---

## 2. Đế pin 18650 3 Cell chân hàn (3S — cấp nguồn `J4 INPUT`)
- **Cấu hình:** 3 cell Li-ion 18650 mắc nối tiếp (3S1P)
- **Dải điện áp đầu ra:**
  - Sạc đầy (4.2 V × 3): **12.6 V DC**
  - Danh định (3.7 V × 3): **11.1 V DC**
  - Ngưỡng cắt bảo vệ (3.0 V × 3): **9.0 V DC**
- **Khuyến nghị kỹ thuật:** Nên sử dụng kèm mạch bảo vệ sạc/xả **BMS 3S 10A–20A** để tránh xả kiệt pin và đảm bảo dòng đỉnh khi kích chốt khóa điện từ 12V (~0.5A–1.2A).
- **Kết nối mạch:** Cấp vào `J4 (INPUT)` (`12V+`, `GND`) → cấp trực tiếp cho khóa chốt 12V (`J8`) và đầu vào mạch hạ áp Buck `PS1 (LM2596 HW-411)` hạ xuống `5V`.

---

## 3. Điện trở dán SMD 2010 — 100 Ω (`101`) 0.5W 5% (`R1`)
- **Mã vỏ (Package):** SMD 2010 (5025 Metric, kích thước 5.0 × 2.5 mm)
- **Giá trị:** 100 Ω (mã in `101`), sai số ±5%
- **Công suất chịu đựng:** 0.5 W
- **Vai trò trên mạch (`R1`):** Điện trở hạn dòng cực Gate giữa `ESP32-S3 GPIO6 (Sig_Lock)` và cực Gate của MOSFET `Q1 (AO3400A)` giúp giảm xung dòng nạp tụ ký sinh Gate và hạn chế nhiễu đóng cắt. Kết hợp với `R2 (10 kΩ)` kéo Gate xuống GND đảm bảo khóa chốt luôn đóng an toàn khi ESP32-S3 đang khởi động / reset.

---

## 4. Khóa chốt điện từ LY-03 12VDC (Solenoid Lock — `J8 Lock`)
- **Model:** **LY-03 12VDC** (cơ cấu chốt điện từ thay cho cánh cửa mô hình)
- **Loại hoạt động:** Fail-Secure (thường đóng — không cấp điện lò xo đẩy chốt thò ra khóa; cấp 12V cuộn dây hút chốt thụt vào mở khóa).
- **Điện áp định mức:** 12 V DC (hoạt động ổn định 10.5V–12.6V).
- **Dòng tiêu thụ:** ~0.6A – 0.8A (công suất ~7.5W – 10W).
- **Giới hạn thời gian cấp điện liên tục (Quan trọng):** Khuyến nghị kích mở **1 – 5 giây** (tối đa **≤ 10 giây** liên tục) để tránh làm nóng/cháy cuộn dây solenoid. Firmware ESP32-S3 đã tích hợp **giới hạn cứng tối đa 10 giây** và mặc định **3 giây** tự động nhả chốt.
- **Kích thước tham khảo:** ~54 × 42 × 28 mm, hành trình chốt ~10 mm, jack nối 2 dây Đỏ (`12V+`) / Đen (`Drain Q1`).
- **Mạch bảo vệ trên PCB:**
  - Đóng cắt phía âm (Low-side switch) qua **AO3400A** ($V_{DS}=30\text{V}, I_D=5.7\text{A}, R_{DS(on)} < 26.5\text{ m}\Omega$ tại $V_{GS}=2.5\text{V}$ — điều khiển trực tiếp từ mức logic 3.3V của `ESP32-S3 GPIO6`).
  - Diode dập xung ngược `D1` (`1N4007` / `SS14` / `M7`) mắc song song ngược chiều cuộn dây LY-03 để triệt tiêu điện áp cảm ứng ngược (Flyback EMF) khi ngắt khóa.

---

## 5. Bàn phím cứng ma trận 4×4 có nắp đậy (`J6 KEYBOARD`)
- **Cấu trúc:** 16 phím (`0–9`, `A–D`, `*`, `#`) tổ chức theo ma trận 4 Hàng × 4 Cột, không cần điện trở ngoài (sử dụng `GPIO_PULLUP_ENABLE` nội bộ của ESP32-S3 trên 4 chân Cột).
- **Header PCB (`J6`, PinHeader 1×8 bước 2.54 mm):**
  - Pin 1–4: `GPIO38`, `GPIO39`, `GPIO40`, `GPIO41` (mặc định firmware: Rows `R1–R4`)
  - Pin 5–8: `GPIO42`, `GPIO47`, `GPIO48`, `GPIO16` (mặc định firmware: Cols `C1–C4`)
  - *(Chú ý: `GPIO35–37` được cố ý để trống trên PCB để tránh xung đột với bus Octal PSRAM trên các phiên bản `ESP32-S3-WROOM-1-N8R8/N16R8`).*

---

## 6. Danh mục toàn bộ Datasheet PDF trong thư mục `Document/`
| File PDF | Linh kiện / Module |
| :--- | :--- |
| `esp32-s3-wroom-1_wroom-1u_datasheet_en.pdf` | Vi điều khiển trung tâm ESP32-S3-WROOM-1 |
| `LM2596S-DC-DC.pdf` | Module hạ áp Buck DC-DC 12V → 5V (3A) |
| `AMS1117.PDF` | IC ổn áp tuyến tính 5V → 3.3V (1A) |
| `DFPlayer Mini Manual.pdf` | Module phát âm thanh MP3 từ thẻ MicroSD (DFR0299) |
| `AO3400A_MOSFET.pdf` | MOSFET công suất N-Channel SOT-23 30V 5.7A |
| `MFRC522_RFID.pdf` | IC đọc thẻ từ RFID 13.56 MHz (SPI) |
| `PCF8574_I2C_LCD_Driver.pdf` | IC mở rộng I/O I2C điều khiển LCD 1602 |
| `LCD1602A_Datasheet.pdf` | Màn hình LCD ký tự 16×2 (5V) |
| `AS608_Fingerprint_Datasheet.pdf` | Cảm biến vân tay quang học AS608 (UART 57600 bps) |
| `1N4001_1N4007_Diode.pdf` | Diode chỉnh lưu / dập xung ngược 1N4007 |
