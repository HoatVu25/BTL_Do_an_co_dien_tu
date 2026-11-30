# Thiết Kế Mô Hình 3D Hộp Điều Khiển Cửa Bảo Mật (Nhóm 13) - Bản v5.0

Thư mục này chứa toàn bộ bản vẽ CAD 3D (`.STL`, `.SCAD`) đã được kiểm tra lại toàn diện theo đúng kích thước linh kiện thực tế và không gian đấu nối dây từ mạch PCB lên các module mặt trước.

---

## 1. Danh sách các file trong thư mục

| Tên file | Mô tả chi tiết |
| :--- | :--- |
| `HopDieuKhien_ThanDuoi_Base.stl` | **Thân hộp dưới** (`136 × 216 × 55 mm`, lòng trong `130 × 210 × 52 mm`, thành dày `3 mm`): tích hợp 4 trụ vít M3 + 4 gờ chữ L ôm bo PCB `100 × 100 mm`, 4 trụ bắt nắp M3 ở 4 góc, 4 lỗ vít treo tường M4 và 3 cổng luồn dây (cạnh dưới, mặt lưng `Ø18 mm` và vách hông phải `Ø8 mm` sang khóa chốt 12V). |
| `HopDieuKhien_NapTruoc_Cover.stl` | **Nắp mặt trước mỏng `3.0 mm`** (`136 × 216 × 3.0 mm`) tiết kiệm tối đa nhựa in 3D, tích hợp **gờ ngàm định vị 4 cạnh** lọt vào thân hộp `2.5 mm`, khung kẹp chữ U cho **AS608 nằm dọc**, hốc định vị **RFID RC522**, cửa sổ **LCD 16x2** kèm 4 trụ M3 cao `5.5 mm`, và cửa sổ **Bàn phím 4×4** lắp từ mặt trong giấu kín đuôi PCB xanh 8 chân. |
| `HopDieuKhien_LapRap_Full.stl` | Bản 3D lắp ráp tổng thể nguyên cụm (vỏ hộp + toàn bộ linh kiện + module I2C + đuôi PCB 8 chân của bàn phím 4×4) để kiểm tra không gian đi dây. |
| `ThietKeHop_CuaBaoMat_Nhom13.scad` | Mã nguồn CAD tham số OpenSCAD (v5.0). |

---

## 2. Kết quả Recheck Kích Thước, Mối Nối Lắp Ghép & Không Gian Đấu Nối Dây (v5.0)

1. **Cảm biến vân tay quang học AS608 (`20.5 × 55.0 × 21.0 mm`, dây 6 pin ở đuôi):**
   - Lắp **nằm dọc áp mặt trong nắp** tại `(-32, +68)` mm $\rightarrow$ chỉ chiếm `21 mm` chiều sâu $Z$.
   - Khoét cửa sổ mặt kính **`16.0 × 19.0 mm`** tại `(-32, +53)` mm (đầu vát hướng xuống dưới cho ngón tay đặt tự nhiên).
   - Mặt trong nắp có **khung kẹp chữ U (`21.2 × 55.5 mm`, sâu `10 mm`)**, chừa hở hoàn toàn đầu trên (`Y = +95.5 mm`) cho bó dây 6 pin JST đi ra uốn xuống bo PCB.
2. **Bàn phím cứng ma trận 4×4 (16 phím, khung đen `65 × 64 mm` + đuôi PCB xanh 8 chân dài `8.5 mm`):**
   - Lắp kiểu **áp từ mặt trong nắp ra ngoài (Rear-mount)** tại `(0, -50)` mm: khoét cửa sổ mặt trước **`60.2 × 59.2 mm`** vừa khít khối nổi 16 phím, **che kín 100% đuôi PCB xanh 8 chân** bên trong hộp!
   - 4 lỗ vít góc M2.5/M3 tâm **`59.5 × 58.5 mm`**.
   - Phía dưới đuôi PCB xanh (`Y = -90.5 mm`) còn dư hẳn **`14.5 mm`** tới thành đáy hộp để hàn/cắm giắc 8 dây nối về PCB trung tâm.
3. **Màn hình LCD 16×2 I2C (Bo `80 × 36 mm`, Bezel `71.3 × 26.3 mm` cao `8.5 mm`, module I2C mặt sau dày `11 mm`):**
   - Đặt chính giữa tại `(0, +14)` mm, cửa sổ đục hở **`72.0 × 27.0 mm`**.
   - 4 trụ vít M3 mặt trong nắp (tâm **`75.0 × 31.0 mm`**, cao **`5.5 mm`**) giúp phần khung bezel cao `8.5 mm` nhô vừa bằng phẳng với mặt nắp dày `3.0 mm`.
   - Hai bên cạnh bo LCD còn dư **`25.0 mm`** mỗi bên — dư sức cắm 4 đầu dây Dupont cái vào chân I2C PCF8574 mà không bị gập/cấn thành hộp.
4. **Mối nối lắp ghép Nắp ↔ Thân hộp & Khoang đấu nối dây từ PCB `100 × 100 mm`:**
   - Nắp có **gờ ngàm định vị 4 cạnh** lọt vào lòng thân hộp `2.5 mm` + **4 vít góc M3** vặn vào 4 trụ góc tại `(±60.5, ±100.5)` mm.
   - Mạch PCB `100 × 100 mm` đặt ở đáy tại `(0, -36)` mm (còn dư **`15 mm`** mỗi bên hông để gom dây).
   - **Khoang trống chiều sâu $Z$:** Thân dưới sâu `55 mm` (lòng `52 mm`). Sau khi trừ trụ đỡ + PCB + ESP32/Relay (`~23 mm`) và phần thò xuống của linh kiện trên nắp (`10–21 mm`), vẫn còn **`10–20 mm` khoảng không tự do ở giữa hộp** để đấu nối toàn bộ dây bus (Keypad 8 dây, LCD 4 dây, RC522 7 dây, AS608 6 dây) mà đóng nắp vẫn nhẹ nhàng không cấn.
