# Thiết Kế Mô Hình 3D Hộp Điều Khiển Cửa Bảo Mật (Nhóm 13) — Bản v9.1

Bản **v9.1** hoàn thiện thiết kế vỏ in 3D (`148 × 216 × 75 mm`, in 2 lần trên bàn `220 × 220 mm` **KHÔNG CẦN SUPPORT**) với bố cục **3 hàng đối xứng**, **khắc chìm biểu tượng chạm thẻ RFID Mẫu 1** và **chuẩn hóa toàn bộ ốc vít về 2 cỡ phổ biến M2 & M3**:
- **Hàng 1 (Trên giữa — `0, +66`):** **RFID RC522 (HW-126) xoay ngang (`60 × 40 mm`)** kèm **biểu tượng chạm thẻ RFID khắc chìm sâu `0.40 mm`** (khung thẻ bo góc `42 × 26 mm` + 4 vòng sóng không tiếp xúc EMVCo) ngay mặt trước, hàng 8 chân SPI bên phải (`+X`) **song song 100%** với giắc `J3` trên PCB!
- **Hàng 2 (Giữa — `0, +8`):** **Màn hình LCD 16×2 I2C** (`TC1602A`, 4 trụ vít **M2** `75 × 31 mm`).
- **Hàng 3 (Dưới — đối xứng 3 cụm):** **Vân tay AS608 trái bàn phím (`-52, -52`, nhô `+17 mm`, nẹp chặn lưng xoay dọc 2×M3 khe cáp mở phải)** | **Bàn phím 4×4 (`0, -52`, 4 rãnh oval M2 + tán)** | **Loa Oval 2415 (`+52, -52`, lưới 14 lỗ + nẹp 2×M2)**.
- **Thân dưới (`Base`):** PCB KiCad thực tế `91.3 × 77.7 mm` (`Y = +14`, 4 trụ M3) + Khoang Khay Pin 3×18650 chân hàn (`82 × 63 mm` mở thoáng 2 đầu 46 mm tại `0, -69`, cách nẹp AS608 `+19.9 mm` theo chiều đứng `Z` và cách anten ESP32-S3 `> 115 mm`).

---

## 1. Danh sách file trong thư mục

| Tên file | Mô tả chi tiết | Kích thước phủ bì (mm) |
| :--- | :--- | :---: |
| `HopDieuKhien_ThanDuoi_Base.stl` | **Thân hộp dưới sâu `72 mm`** (lòng `142 × 210 × 69 mm`): 4 trụ ốc PCB chuẩn KiCad (`86.4×72.7 mm`, M3), khoang **Khay pin 3×18650** (`82×63 mm` mở 2 đầu 46 mm), 4 móc buộc dây rút, 4 trụ góc M3, 4 lỗ treo tường M4 và 4 cổng luồn dây (`J8 Lock`, `J4 INPUT`, `J1 UART0`, lưng `Ø18`). | `148.0 × 216.0 × 72.0` |
| `HopDieuKhien_NapTruoc_Cover.stl` | **Nắp mặt trước `3.0 mm`** (mặt ngoài phẳng `Z=3.0 mm` in úp không support): **khắc chìm biểu tượng thẻ & 4 sóng RFID sâu `0.40 mm`** + khung & 4 trụ **M2** cho RFID RC522 xoay ngang (`0,+66`), cửa sổ & 4 trụ **M2** LCD 16×2, ống lồng AS608 (`-52,-52`, nhô `+17 mm`, 2 trụ **M3** xoay dọc), cửa sổ & 4 rãnh oval **M2** bàn phím 4×4, lưới 14 lỗ & hốc Loa 2415 (`+52,-52`, 2 trụ **M2**). | `148.0 × 216.0 × 28.1` |
| `NepGiu_AS608_Bracket.stl` | **Tấm chặn lưng AS608 xoay dọc** có khe chữ U mở sang phải (`+X`) cho cáp 8-pin JST-ZH đi thẳng về `J5`, bắt **2 vít M3**. | `24.0 × 44.0 × 4.0` |
| `NepGiu_Loa2415_Bracket.stl` | **Thanh nẹp giữ Loa Oval 2415**, bắt **2 vít M2** ép sát loa vào lưới thoát âm 14 lỗ. | `29.8 × 9.0 × 3.8` |
| `HopDieuKhien_LapRap_Full.stl` | **Bản lắp ráp tổng thể 3D** gồm vỏ hộp + 2 nẹp + linh kiện mô phỏng (chỉ đối chiếu, không in). | `148.0 × 216.0 × 92.0` |
| `ThietKeHop_CuaBaoMat_Nhom13.scad` | Mã nguồn OpenSCAD tham số **v9.1**. | — |
| `viewer_3d.html` + `mo_trinh_xem_3d.bat` | Trình xem 3D tương tác: cắt lớp X/Y/Z, đo mm, mô phỏng 31 sợi dây nối thật + Live Watch. | — |

---

## 2. Danh sách ốc vít cần chuẩn bị (Chỉ dùng đúng 2 cỡ M2 & M3)

| Hạng mục | Số lượng | Cỡ ốc & loại đầu vít | Lưu ý lắp ráp |
| :--- | :---: | :--- | :--- |
| **Đóng nắp hộp (4 góc)** | **4 con** | **`M3 × 10~12 mm`** đầu côn (vát chìm) | Lọt phẳng vào 4 lỗ vát chìm mặt trước nắp. |
| **Mạch PCB chính** | **4 con** | **`M3 × 6 mm`** đầu dù | Không dùng dài hơn `6 mm` để tránh chạm đáy hộp. |
| **Nẹp chặn lưng AS608** | **2 con** | **`M3 × 10~12 mm`** đầu dù | Bắt vào 2 trụ dọc ống lồng chống tụt cảm biến. |
| **Module RFID RC522** | **4 con** | **`M2 × 4~5 mm`** đầu dù (+ 2 long đen M2) | **Lưu ý ngắn `4–5 mm`** (không dùng `≥ 6 mm` kẻo thủng mặt trước!). Lót 2 long đen M2 ở 2 lỗ to `Ø3.1 mm` phía anten. |
| **Màn hình LCD 16×2** | **4 con** | **`M2 × 6~8 mm`** đầu dù | Lỗ mù sâu `7.3 mm` + PCB `1.6 mm`. |
| **Bàn phím cứng 4×4** | **4 bộ** | **`M2 × 10~12 mm`** đầu dù (`≤ Ø4.4 mm`) **+ 4 đai ốc M2** | Bắt xuyên từ mặt trước + lót 4 long đen M2 dưới tán sau nếu lỗ phím to `Ø3 mm`. |
| **Nẹp giữ Loa Oval 2415** | **2 con** | **`M2 × 8 mm`** đầu dù | Xuyên nẹp `3 mm` + ăn vào trụ nắp `5 mm`. |
| *Treo cửa / Khay pin (tùy chọn)* | *4 M4 + 4~6 dây rút* | *`4 × Vít M4 đầu côn` + dây rút nhựa 3 mm* | *Gắn hộp lên cửa và buộc gọn dây vào 4 móc cầu + giữ khay pin.* |

---

## 3. Hướng dẫn in 3D (Vừa bàn in `220 × 220 mm`, KHÔNG CẦN SUPPORT)

- **Thông số in khuyến nghị:** PLA/PETG, layer **`0.20 mm`**, `3 walls`, `Infill 20%`, **Support: OFF**.
- **Lần in 1 (`Thân dưới + 2 Nẹp`):** Xếp `Base` + `NepGiu_AS608_Bracket` + `NepGiu_Loa2415_Bracket` cạnh nhau (`~178 × 216 mm`).
- **Lần in 2 (`Nắp mặt trước`):** **Lật úp 180°** `Cover` cho mặt trước (`Z = +3.0 mm`) áp phẳng xuống bàn in `Z = 0` → biểu tượng RFID khắc chìm `0.40 mm` (2 lớp), ống lồng AS608, lưới loa 14 lỗ và mọi trụ vít in sắc nét không cần support.
