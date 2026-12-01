# Thiết Kế Mô Hình 3D Hộp Điều Khiển Cửa Bảo Mật (Nhóm 13) — Bản v10.1 (Chuẩn Bàn In 17×17×17 cm)

Bản **v10.1** hoàn thiện & kiểm định kỹ toàn bộ dung sai lắp ghép thực tế trên kích thước nguyên khối **`166 × 166 × 77 mm`** (lọt gọn bàn in **`170 × 170 × 170 mm`** dư `4 mm` biên X/Y, **KHÔNG CẦN CẮT ĐÔI HỘP**, **KHÔNG CẦN SUPPORT**) với bố cục mặt trước **2 hàng ánh xạ 1-1 giắc PCB → 0 ĐIỂM CHỒNG CHÉO DÂY** và **vừa thoải mái dây Dupont 10 cm thật** (tính cả 2 đầu nhựa 14 mm):
- **Hàng 1 (Trên):**
  - **Trái (`-18.5, +48`):** **Màn hình LCD 16×2 I2C** (`TC1602A`, 4 trụ vít **M2** `75 × 31 mm`) nằm ngay phía trên `J2 LCD`, còn dư **`11.5 – 16.5 mm`** khoảng uốn đầu giắc Dupont I2C tới vách trái.
  - **Phải (`+50.5, +34`):** **RFID RC522 (HW-126) đặt dọc (`40 × 60 mm`)** kèm **biểu tượng thẻ dọc & 4 vòng sóng NFC khắc chìm sâu `0.40 mm`** (anten nằm trên `+Y`, hàng 8 chân SPI ở cạnh dưới `-Y` ngay sát `J3 RFID`).
- **Hàng 2 (Dưới):**
  - **Trái (`-33.5, -15.5`):** **Bàn phím 4×4** (4 rãnh oval **M2** + tán) nâng gọn sát dưới LCD (`10.8 mm`) để rút ngắn dây tới `J6 KEYBOARD` xuống **`60.6 mm`** (vừa dư **`+4.1 mm`** ngay cả với dây Dupont 10 cm thật!).
  - **Giữa-Phải (`+21.0, -28`):** **Vân tay AS608** nhô `+17 mm` nằm thẳng dưới `J5 AS608`, nẹp chặn lưng xoay dọc **2×M3** khe chữ U mở trái (`-X`) hướng thẳng về `J5`, cách đỉnh khay pin **`+21.9 mm`** (`+17.0 mm` tính cả đầu giắc JST-ZH).
  - **Phải (`+57.5, -28`):** **Loa Oval 2415** (lưới 14 lỗ + nẹp **2×M2**), khe thoát dây mở lên trên (`+Y`) hướng thẳng về `J7 Speaker`.
- **Thân dưới (`Base`):** PCB KiCad thực tế `91.3 × 77.7 mm` (`Y = +32.75`, 4 trụ M3 khớp `0.00 mm` theo `Smart_key.kicad_pcb`) + Khoang Khay Pin `3×18650` chân hàn (`82 × 63 mm` mở thoáng 2 đầu `46 mm` tại `0, -44.8`) + **2 hành lang đi dây hai bên hông rộng `34.4 mm` mỗi bên** + gờ ngàm nắp nới dung sai **`0.40 mm/cạnh`** cho mọi máy in FDM đóng êm không cần dũa.

---

## 1. Danh sách file trong thư mục

| Tên file | Mô tả chi tiết | Kích thước phủ bì (mm) |
| :--- | :--- | :---: |
| `HopDieuKhien_ThanDuoi_Base.stl` | **Thân hộp dưới sâu `74 mm`** (lòng `160 × 160 × 71 mm`): 4 trụ ốc PCB chuẩn KiCad (`86.4×72.7 mm`, M3), khoang **Khay pin 3×18650** (`82×63 mm` mở 2 đầu `46 mm`), 4 móc buộc dây rút dọc 2 hành lang rộng `34.4 mm`, 4 trụ góc M3, 4 lỗ treo tường M4 và 4 cổng luồn dây (`J8 Lock`, `DC 12V`, `J1 UART0`, lưng `Ø18`). | `166.0 × 166.0 × 74.0` |
| `HopDieuKhien_NapTruoc_Cover.stl` | **Nắp mặt trước `3.0 mm`** (mặt ngoài phẳng `Z=3.0 mm` in úp không support, gờ ngàm hở `0.40 mm/cạnh`): cửa sổ & 4 trụ **M2** LCD 16×2 (`-18.5,+48`), **khắc chìm biểu tượng thẻ dọc & 4 sóng RFID sâu `0.40 mm`** + khung & 4 trụ **M2** RFID RC522 dọc (`+50.5,+34`), cửa sổ & 4 rãnh oval **M2** bàn phím 4×4 (`-33.5,-15.5`), ống lồng AS608 (`+21,-28`, nhô `+17 mm`, 2 trụ **M3**), lưới 14 lỗ & hốc Loa 2415 (`+57.5,-28`, khe dây mở lên trên `+Y`, 2 trụ **M2**). | `166.0 × 166.0 × 28.1` |
| `NepGiu_AS608_Bracket.stl` | **Tấm chặn lưng AS608 xoay dọc** có khe chữ U rộng `15 mm` mở sang trái (`-X`) hướng thẳng về `J5` cho cáp 8-pin JST-ZH, bắt **2 vít M3** *(đối xứng trên/dưới, có thể xoay 180° nếu muốn mở phải)*. | `24.0 × 44.0 × 4.0` |
| `NepGiu_Loa2415_Bracket.stl` | **Thanh nẹp giữ Loa Oval 2415**, bắt **2 vít M2** ép sát loa vào lưới thoát âm 14 lỗ. | `29.8 × 9.0 × 3.8` |
| `HopDieuKhien_LapRap_Full.stl` | **Bản lắp ráp tổng thể 3D** gồm vỏ hộp + 2 nẹp + linh kiện mô phỏng (chỉ đối chiếu, không in). | `166.0 × 166.0 × 94.0` |
| `ThietKeHop_CuaBaoMat_Nhom13.scad` | Mã nguồn OpenSCAD tham số **v10.1**. | — |
| `viewer_3d.html` + `mo_trinh_xem_3d.bat` | Trình xem 3D tương tác (khổ bàn in mặc định `170×170 mm`): Đặc/X-Ray/Lưới/Cạnh, tách lớp, cắt X/Y/Z, đo mm, mô phỏng 7 bó dây bus **10 cm / 15 cm** + Live Watch. | — |

---

## 2. Kiểm định dây nối thực tế (Dây Dupont 10 cm thật = 72 mm dây mềm + 2×14 mm đầu nhựa)

| Bó dây | Điểm nối PCB → Nắp/Pin | Số dây | Khoảng cách thực giữa 2 đầu giắc | Độ dư so với dây 10 cm |
| :--- | :--- | :---: | :---: | :---: |
| **`J2 → LCD`** | `(-26.95, +67.5)` → `(-63.5, +48)` | 4 | `55.5 mm` (`62.1 mm` kèm độ cong) | **Dư `+9.9 mm`** *(còn `11.5–16.5 mm` tới vách trái)* |
| **`J3 → RFID`** | `(+34.85, +33)` → `(+50.5, +7)` | 7 | `44.1 mm` (`49.4 mm` kèm độ cong) | **Dư `+22.6 mm`** *(không cấn giắc `J3`)* |
| **`J4 → Pin 3S`** | `(-35.95, -1.5)` → `(-38, -44.8)` | 2 | `43.4 mm` (`48.6 mm` kèm độ cong) | Dây nguồn 22AWG cắt tùy ý |
| **`J5 → AS608`** | `(+13.4, -1.3)` → `(+21, -30)` | 6 | `40.1 mm` (`44.9 mm` kèm độ cong) | Dư lớn *(cáp JST-ZH theo cảm biến dài 15–20 cm)* |
| **`J6 → Keypad`** | `(-15.46, -2.3)` → `(-33.5, -51.75)` | 8 | `60.6 mm` (`67.9 mm` kèm độ cong) | **Dư `+4.1 mm`** *(nếu mở nắp cắm thoải mái hơn có thể dùng dây 15 cm)* |
| **`J7 → Loa`** | `(+33.8, -1.5)` → `(+57.5, -15.5)` | 2 | `61.1 mm` (`68.4 mm` kèm độ cong) | **Dư `+21.6 mm`** *(dây loa sẵn ~10 cm)* |
| **`J8 → Khóa 12V`** | `(-40.25, +58.8)` → Hông trái `Ø8.5` | 2 | Ra thẳng ngoài vách trái | 0 vắt chéo |

---

## 3. Danh sách ốc vít cần chuẩn bị (Chỉ dùng đúng 2 cỡ M2 & M3)

| Hạng mục | Số lượng | Cỡ ốc & loại đầu vít | Lưu ý lắp ráp |
| :--- | :---: | :--- | :--- |
| **Đóng nắp hộp (4 góc)** | **4 con** | **`M3 × 10~12 mm`** đầu côn (vát chìm) | Lọt phẳng vào 4 lỗ vát chìm mặt trước nắp. |
| **Mạch PCB chính** | **4 con** | **`M3 × 6 mm`** đầu dù **(+ 4 long đen M3)** | Không dùng dài hơn `6 mm`; **nên lót 4 long đen M3** vì 4 lỗ khoan trên PCB KiCad là `Ø4.0 mm`. |
| **Nẹp chặn lưng AS608** | **2 con** | **`M3 × 10~12 mm`** đầu dù | Bắt vào 2 trụ dọc ống lồng chống tụt cảm biến. |
| **Module RFID RC522** | **4 con** | **`M2 × 4~5 mm`** đầu dù (+ 2 long đen M2) | **Lưu ý ngắn `4–5 mm`** (không dùng `≥ 6 mm` kẻo thủng mặt trước!). Lót 2 long đen M2 ở 2 lỗ to `Ø3.1 mm` phía anten. |
| **Màn hình LCD 16×2** | **4 con** | **`M2 × 6~8 mm`** đầu dù | Lỗ mù sâu `7.3 mm` + PCB `1.6 mm`. |
| **Bàn phím cứng 4×4** | **4 bộ** | **`M2 × 10~12 mm`** đầu dù (`≤ Ø4.4 mm`) **+ 4 đai ốc M2** | Bắt xuyên từ mặt trước + lót 4 long đen M2 dưới tán sau nếu lỗ phím to `Ø3 mm`. |
| **Nẹp giữ Loa Oval 2415** | **2 con** | **`M2 × 8 mm`** đầu dù | Xuyên nẹp `3 mm` + ăn vào trụ nắp `5 mm`. |
| *Treo cửa / Khay pin (tùy chọn)* | *4 M4 + 4~6 dây rút* | *`4 × Vít M4 đầu côn` + dây rút nhựa 3 mm* | *Gắn hộp lên cửa và buộc gọn dây vào 4 móc cầu + giữ khay pin.* |

---

## 4. Hướng dẫn in 3D trên máy khổ tối đa `170 × 170 × 170 mm` (KHÔNG CẦN SUPPORT)

- **Thông số in khuyến nghị:** PLA/PETG, layer **`0.20 mm`**, `3 walls`, `Infill 20%`, **Support: OFF** *(tắt Skirt rộng hoặc đặt Skirt distance `1.5 mm` để lọt gọn trong `170 × 170 mm`)*.
- **Lần in 1 (`Thân hộp dưới`):** In `HopDieuKhien_ThanDuoi_Base.stl` đặt ngửa (`166 × 166 × 74 mm`).
- **Lần in 2 (`Nắp mặt trước`):** **Lật úp 180°** `HopDieuKhien_NapTruoc_Cover.stl` cho mặt trước (`Z = +3.0 mm`) áp phẳng xuống bàn in `Z = 0` (`166 × 166 × 28.1 mm`) → biểu tượng RFID khắc chìm `0.40 mm` (2 lớp), ống lồng AS608, lưới loa 14 lỗ và mọi trụ vít in sắc nét không cần support.
- **Lần in 3 (`2 Nẹp giữ`):** Xếp `NepGiu_AS608_Bracket.stl` + `NepGiu_Loa2415_Bracket.stl` in phẳng cạnh nhau (chỉ tốn `~15–20 phút`).
