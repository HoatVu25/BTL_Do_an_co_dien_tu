# HỆ THỐNG CỬA BẢO MẬT ĐA PHƯƠNG THỨC & GIÁM SÁT QUA WEB APP (IoT)

> **Môn học:** Đồ án Cơ Điện Tử — Trường Đại học Công nghệ (VNU - UET)  
> **Nhóm thực hiện:** Nhóm 13  
> **Thành viên:**
> - **Nguyễn Tuấn Sơn** — Phụ trách Firmware ESP32, Web App Dashboard & Triển khai Cloud
> - **Vũ Hữu Hoạt** — Phụ trách Thiết kế sơ đồ nguyên lý phần cứng, Bo mạch PCB 2 lớp & Cơ khí

---

## 📌 1. Giới Thiệu Đề Tài

Hệ thống khóa cửa thông minh được xây dựng nhằm nâng cao độ an toàn và tiện lợi cho người dùng gia đình hoặc văn phòng. Hệ thống kết hợp nhiều phương thức xác thực sinh trắc học và thẻ từ, đồng thời kết nối Wi-Fi để đồng bộ dữ liệu trạng thái và điều khiển từ xa qua giao diện Web.

### Các tính năng chính:
- **Xác thực đa phương thức:**
  - Cảm biến vân tay quang học AS608 (lưu trữ tới 300 mẫu, UART).
  - Đầu đọc thẻ từ RFID-RC522 (tần số 13.56 MHz, giao thức SPI).
  - Bàn phím ma trận 4x4 nhập mã PIN bảo mật có nắp che.
  - Màn hình LCD 16x2 I2C hiển thị thông báo và hướng dẫn thao tác.
- **Bảo mật 2 lớp (2-Factor Authentication - 2FA):**
  - Cơ chế an ninh nâng cao yêu cầu đồng thời Thẻ/Vân tay + Mã PIN.
  - Bộ đếm thời gian an toàn (Timeout 15 giây): Tự động hủy phiên nếu không hoàn thành bước 2.
  - Cơ chế chống dò mật khẩu (Brute-force): Khóa hệ thống tạm thời khi nhập sai quá 3 lần.
- **Điều khiển & Giám sát qua Web App:**
  - Giám sát trạng thái Đóng/Mở cửa thời gian thực.
  - Xem nhật ký ra vào (Access Logs) lưu vết thời gian và phương thức xác thực.
  - Nút bấm mở cửa từ xa qua Internet (triển khai trên Vercel Cloud).
- **Phần cứng bảo vệ an toàn:**
  - Mạch công suất điều khiển Relay kích hoạt chốt khóa từ 12V.
  - Sử dụng Diode dập xung ngược (Flyback Diode 1N4007) và Optocoupler bảo vệ vi điều khiển ESP32.

---

## 📂 2. Cấu Trúc Thư Mục Dự Án

```
├── data/                    # Giao diện Web App điều khiển (HTML, CSS, JS)
│   ├── index.html           # Trang Dashboard giám sát
│   ├── app.js               # Xử lý logic và API đồng bộ
│   └── style.css            # Giao diện tối giản hiện đại (Shadcn UI style)
├── mo_hinh_3d/              # Thiết kế CAD 3D vỏ hộp điều khiển trung tâm (.STL, .SCAD)
│   ├── HopDieuKhien_ThanDuoi_Base.stl
│   ├── HopDieuKhien_NapTruoc_Cover.stl
│   ├── HopDieuKhien_LapRap_Full.stl
│   ├── ThietKeHop_CuaBaoMat_Nhom13.scad
│   └── README_3D.md         # Thuyết minh chi tiết kích thước & dung sai lắp ghép
├── include/                 # Header files cấu hình chân GPIO và thư viện
├── src/                     # Mã nguồn Firmware vi điều khiển ESP32
│   └── main.cpp             # Logic điều khiển chính, state machine non-blocking
├── platformio.ini           # Cấu hình biên dịch PlatformIO cho ESP32 DevKit
├── vercel.json              # Cấu hình triển khai Web App lên Vercel Cloud
└── README.md                # Tài liệu tổng quan dự án
```

---

## 🖨️ 3. Thiết Kế Vỏ Hộp 3D & Cơ Khí (CAD / 3D Printing)

Vỏ hộp điều khiển (Bản v5.0) được thiết kế tham số bằng OpenSCAD và xuất file lưới 3D `.STL` chuẩn in 3D, đã kiểm tra thực tế kích thước linh kiện, mối nối lắp ghép và không gian đấu nối dây:
- **Kích thước bao phủ:** $136.0 \times 216.0 \times 58.0\text{ mm}$ (Thân dưới sâu $55\text{ mm}$ + Nắp trên mỏng $3.0\text{ mm}$ tiết kiệm nhựa in 3D, có gờ ngàm định vị 4 cạnh + 4 trụ ốc góc M3).
- **Bố cục lắp ráp & đi dây tối ưu:**
  - **Hàng 1 (Trên cùng):** Cảm biến vân tay quang học **AS608** ($20.5 \times 55.0 \times 21.0\text{ mm}$) lắp **nằm dọc áp mặt trong nắp** kèm khung kẹp chữ U chừa hở đuôi dây 6 pin JST, và Module **RFID-RC522** ($40 \times 60\text{ mm}$, vách RF $1.5\text{ mm}$, chừa hở hàng chân SPI hướng xuống PCB).
  - **Hàng 2 (Ở giữa):** Màn hình **LCD 16×2 I2C** đục hở cửa sổ $72.0 \times 27.0\text{ mm}$, **4 trụ vít M3** tâm $75.0 \times 31.0\text{ mm}$ cao $5.5\text{ mm}$ để khung bezel $8.5\text{ mm}$ nhô vừa phẳng mặt nắp, dư $25\text{ mm}$ bên trái cắm 4 dây Dupont I2C.
  - **Hàng 3 (Dưới cùng):** Bàn phím cứng ma trận **4×4** ($65 \times 64\text{ mm}$ + đuôi PCB xanh 8 chân dài $8.5\text{ mm}$) lắp áp từ **mặt trong ép ra** qua cửa sổ $60.2 \times 59.2\text{ mm}$, che kín hoàn toàn đuôi mạch xanh bên trong và dư $14.5\text{ mm}$ phía dưới cắm dây bus.
  - **Đáy hộp:** Mạch in trung tâm **PCB $100 \times 100\text{ mm}$** (4 trụ M3 tâm $92 \times 92\text{ mm}$ + 4 gờ L góc), dư $15\text{ mm}$ hai bên hông và khoang trống giữa hộp $10 \sim 24\text{ mm}$ để đấu nối toàn bộ dây từ PCB lên nắp mà không cấn khi đóng nắp.
- Chi tiết xem tại: [`mo_hinh_3d/README_3D.md`](mo_hinh_3d/README_3D.md)

---

## 🛠️ 4. Sơ Đồ Kết Nối Phần Cứng (ESP32 30-Pin)

| Linh kiện / Module | Giao thức / Loại tín hiệu | Chân ESP32 tương ứng | Ghi chú |
| :--- | :--- | :--- | :--- |
| **Vân tay AS608** | UART (HardwareSerial) | TX ➔ GPIO 16, RX ➔ GPIO 17 | Tốc độ Baud 57600 |
| **RFID RC522** | SPI Bus | SCK: 18, MISO: 19, MOSI: 23, SDA: 5, RST: 22 | Nguồn cấp 3.3V chuẩn |
| **Màn hình LCD 16x2** | I2C | SDA: GPIO 21, SCL: GPIO 22 | Địa chỉ I2C `0x27` qua module PCF8574 |
| **Relay Khóa 12V** | Digital Output | Signal: GPIO 4 | Kèm Diode 1N4007 dập xung ngược |
| **Bàn phím 4x4** | Matrix Scanning | GPIO 13, 12, 14, 27, 26, 25, 33, 32 | Quét ma trận hàng - cột |

---

## 🚀 5. Hướng Dẫn Nạp Code & Chạy Thử Nghiệm

### Nạp Firmware cho ESP32:
1. Cài đặt tiện ích mở rộng [PlatformIO IDE](https://platformio.org/) trên VS Code.
2. Mở thư mục gốc của dự án.
3. Kết nối ESP32 qua cáp Micro-USB và nhấn nút **Upload** (`Ctrl + Alt + U`).

---

## 🌐 6. Web App Trực Tuyến

Giao diện Web App điều khiển và mô phỏng đã được triển khai tại:  
👉 **[https://smartdoor-nhom13-data.vercel.app](https://smartdoor-nhom13-data.vercel.app)**
