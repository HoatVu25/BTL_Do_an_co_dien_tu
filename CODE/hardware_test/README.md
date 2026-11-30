# Bộ Test Phần Cứng Độc Lập (`CODE/hardware_test`)

Thư mục này là một dự án ESP-IDF **tách biệt hoàn toàn** với firmware chính (`CODE/smart_key`), giúp bạn kiểm tra riêng lẻ từng linh kiện trên mạch PCB `Smart_key.kicad_pcb` (ESP32-S3-WROOM-1) trước khi nạp chương trình tích hợp đầy đủ.

## Cấu trúc 6 bài test độc lập
| Phím chọn | File mã nguồn | Linh kiện kiểm tra | Mục tiêu xác nhận |
| :---: | :--- | :--- | :--- |
| **`0`** | `main.c` | Quét nhanh toàn bộ PCB | In bảng `PASS/FAIL` cho LCD, RC522, AS608 |
| **`1`** | `test_lock.c` | Khóa chốt LY-03 12VDC (`GPIO6`) | Kích thử 2s và test 3 chu kỳ kiểm tra MOSFET AO3400A, diode D1 & nguồn 12V |
| **`2`** | `test_lcd.c` | Màn hình LCD 1602 I2C (`IO8/IO9`) | Tự quét địa chỉ I2C (`0x27` / `0x3F`), in chữ, đếm giây, bật/tắt đèn nền |
| **`3`** | `test_keypad.c` | Bàn phím ma trận 4×4 (`J6`) | Bấm từng phím in ra **ký tự + đúng cặp chân GPIO hàng/cột** để kiểm tra chiều cáp |
| **`4`** | `test_rc522.c` | Đầu đọc RFID RC522 (`IO10..14`) | Kiểm tra `VersionReg (0x91/0x92)` và đọc mã UID thẻ S50 / móc khóa |
| **`5`** | `test_as608.c` | Cảm biến vân tay AS608 (`IO17/18`) | Bắt tay UART1, in dung lượng thật (162/300 mẫu), test đăng ký ID #1 & quét nhận diện |
| **`6`** | `test_dfplayer.c` | DFPlayer Mini + Loa 8Ω (`IO4/5`) | Kiểm tra số file trên thẻ SD, phát thử từng track `1..8`, chỉnh âm lượng `+`/`-` |

## Cách biên dịch & nạp test (chỉ cần nạp 1 lần, test được cả 6 linh kiện)
1. Cắm mạch nạp USB-UART vào `J1 (UART0)` và cấp nguồn 12V vào `J4`.
2. Giữ nút `BOOT1`, nhấn thả `RESET1` rồi chạy trong terminal ESP-IDF:
   ```powershell
   cd CODE\hardware_test
   idf.py -p COMx flash monitor
   ```
3. Sau khi mở Serial Monitor, gõ phím số `0` đến `6` để vào bài test mong muốn; gõ `q` để quay lại menu chính.
4. *(Tùy chọn)* Nếu muốn mạch tự chạy thẳng 1 bài test mà không cần gõ phím trên Serial Monitor, đổi `#define AUTO_TEST_MODE 0` trong `main/test_common.h` sang số `1..6` tương ứng rồi build/flash lại.
