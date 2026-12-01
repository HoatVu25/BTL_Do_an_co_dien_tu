// ============================================================================
// ĐỀ TÀI: HỆ THỐNG CỬA BẢO MẬT TÍCH HỢP VÂN TAY AS608, RFID RC522, KEYPAD 4x4,
//         LCD 16x2 I2C, DFPLAYER MINI + LOA OVAL 2415 & KHAY PIN 3x18650
// NHÓM 13: Vũ Hữu Hoạt - Nguyễn Tuấn Sơn
// BẢN v9.1 - VÂN TAY AS608 TRÁI BÀN PHÍM, RFID XOAY NGANG KHẮC BIỂU TƯỢNG SÓNG & CHUẨN ỐC M2/M3
// Đơn vị: mm
// ============================================================================
// CÁC NÂNG CẤP CHÍNH Ở BẢN v9.1 (kế thừa toàn bộ v9.0):
// - KHẮC CHÌM BIỂU TƯỢNG RFID MẪU 1 (khung thẻ bo góc 42×26 mm + 4 vòng sóng
//   không tiếp xúc EMVCo) sâu 0.40 mm (đúng 2 lớp 0.20 mm) ngay giữa hàng trên
//   (0, +66) -> mặt ngoài vẫn phẳng in úp KHÔNG SUPPORT, còn 1.4 mm thịt nhựa đặc!
// - ĐỔI TOÀN BỘ 14 VỊ TRÍ ỐC NHỎ SANG CHUẨN ỐC M2 PHỔ BIẾN (r_pilot=0.90 mm /
//   Ø1.80 mm tự taro nhựa cho RFID RC522, LCD 16×2, Loa 2415; rãnh oval Ø2.24 mm
//   + hốc đầu Ø4.50 mm cho Keypad 4×4; lỗ xuyên Ø2.30 mm trên nẹp Loa 2415).
//   Toàn bộ hộp giờ chỉ dùng đúng 2 cỡ ốc: 10 con M3 + 14 con M2 (4 tán M2)!
// - Mặt trước 3 hàng đối xứng tuyệt đối (148 x 216 x 72 mm):
//   + Hàng 1 (Trên giữa): RFID RC522 HW-126 XOAY NGANG (60 x 40 mm tại 0, +66),
//     hàng 8 chân SPI hướng sang PHẢI (+X) chạy dọc theo Y SONG SONG hoàn toàn với
//     giắc J3 trên PCB (+34.85, +14.3) -> cắm thẳng bẹ Dupont 8P KHÔNG xoắn/lệch!
//   + Hàng 2 (Giữa): LCD 16x2 I2C (0, +8).
//   + Hàng 3 (Dưới): AS608 nhô +17mm (-52, -52) | Keypad 4x4 (0, -52) | Loa Oval 2415 (+52, -52).
// - Xoay dọc 90° cặp trụ vít M3 (±16.8 mm theo trục Y) & tấm chặn lưng AS608 (24 x 44 mm,
//   khe chữ U mở sang phải +X hướng về J5) -> bề ngang ống lồng chỉ 26.1 mm, lọt gọn
//   trong khe 33.9 mm bên trái bàn phím, cách đỉnh khay pin +19.9 mm theo chiều Z!
// - Dây AS608 (J5) rút ngắn từ 10.0 cm -> 7.3 cm (toàn bộ 7 bó dây trong hộp <= 7.3 cm!).
// ============================================================================
// CÁC NÂNG CẤP CHÍNH Ở BẢN v7.0:
// 1. CẢM BIẾN VÂN TAY AS608 XOAY HƯỚNG THẲNG MẶT TRƯỚC (+Z):
//    - Thân 45.1 x 20.3 x 21.0 mm cắm vuông góc từ mặt trong nắp xuyên ra ngoài:
//      đầu lăng kính quang học vát (~35°) NHÔ HẲN RA MẶT TRƯỚC 17.0 mm (mặt kính
//      hướng ra trước & hơi chếch lên đúng tư thế đặt ngón tay tự nhiên!).
//    - Mặt trong nắp có ống lồng 4 vách sâu 25.0 mm (lọt lòng 21.1 x 21.8 mm)
//      tích hợp 2 ngàm đàn hồi ăn khớp 2 rãnh hông AS608 (chống tuột ra trước)
//      + 2 trụ vít M3 bắt nẹp chặn lưng NepGiu_AS608_Bracket có khe thoát cáp
//      8 pin JST-ZH ở giữa (chống tụt vào trong khi ấn ngón tay mạnh!).
//    - Khoảng trống phía sau AS608 tới đáy hộp còn dư ~40 mm (đủ cho cả bản
//      AS608 dài 56 mm + bán kính uốn bó dây 8 pin 20 cm!).
// 2. KHÔNG GIAN ĐI DÂY BUS 10-20 CM THOẢI MÁI (148 x 216 x 72 mm):
//    - Nâng lòng sâu thân hộp lên 69.0 mm (phủ bì base_d=72 + nắp 3 = 75 mm)
//      và rộng phủ bì 148 mm (vẫn in gọn 100% trên bàn in chuẩn 220x220 mm!):
//      + Phía trên giắc Dupont đứng trên PCB (cao tới Z=36.1 mm) tới đáy bàn
//        phím & giắc cắm còn dư 16~30 mm (không gập/gãy chân Dupont!).
//      + Phía trên Khay Pin 3x18650 (Z=23 mm) tới giắc Dupont thẳng RC522 còn
//        dư ~20 mm!
//      + Hành lang giữa PCB & Pin (142 x 44 mm) + 2 rãnh dây hông trái/phải
//        (rộng 25.3 mm mỗi bên) tạo > 650 cm³ không gian cuộn gọn toàn bộ 6 bó
//        dây bus dài 10-20 cm, kèm 4 móc luồn dây rút (zip-tie) đúc liền thân!
// 3. GIỮ NGUYÊN 100% CHUẨN CƠ KHÍ & LỖ VÍT TỪ BẢN v6.0:
//    - PCB KiCad thực tế 91.3 x 77.7 mm (4 trụ M3 chuẩn 86.4 x 72.7 mm).
//    - Khay Pin 3x18650 (75 x 60 x 20 mm) trong ngăn riêng phía trên PCB.
//    - Loa Oval 2415 (24 x 15 x 4.5 mm) + lưới 14 lỗ Ø2.0 mm + nẹp M2.5 riêng.
//    - Đủ 4 lỗ vít cho RC522 HW-126 (bất đối xứng), LCD 16x2 (75x31) & Keypad 4x4 (60x59).
// ============================================================================

$fn = 48;

// Chế độ xem khi mở trong OpenSCAD GUI: "assembled", "explode", "print"
mode = "explode";
// Tham số CLI xuất riêng từng STL: "mode", "base", "cover", "bracket_as608", "bracket_speaker", "full"
part = "mode";
explode_dist = 46;

// --- 1. KÍCH THƯỚC TỔNG THỂ HỘP (In vừa bàn 220x220mm theo 2 lần in, dư khoang dây 20cm!) ---
box_w    = 148.0;     // Rộng phủ bì 148 mm (Lòng trong 142 mm -> dư 25.3 mm mỗi bên PCB đi dây!)
box_h    = 216.0;     // Cao phủ bì 216 mm (Lòng trong 210 mm -> vừa bàn in 220 mm)
base_d   = 72.0;      // Sâu thân dưới 72 mm (Lòng 69 mm -> dư >16..40 mm cho dây bus 10-20 cm & AS608!)
lid_d    = 3.0;       // Nắp mặt trước dày 3.0 mm (mặt trước phẳng tuyệt đối Z=3 để in úp không support)
wall     = 3.0;       // Thành hộp dày 3.0 mm
corner_r = 7.5;       // Bo góc phủ bì

// --- 2. MẠCH PCB TRUNG TÂM THỰC TẾ (Smart_key.kicad_pcb: 91.3 x 77.7 mm) ---
pcb_w         = 91.3;   // Rộng thật từ Edge.Cuts (86.7..178.0)
pcb_h         = 77.7;   // Cao thật từ Edge.Cuts (73.6..151.3)
pcb_x_off     = 0.0;
pcb_y_off     = 14.0;   // Đặt nửa giữa-trên (Y: -24.85..+52.85) -> 0 vắt chéo dây, mọi dây 3..10 cm!
pcb_hole_xl   = -43.15; // Tọa độ X lỗ trái (so với tâm PCB)
pcb_hole_xr   = 43.25;  // Tọa độ X lỗ phải (pitch ngang chính xác 86.40 mm)
pcb_hole_dy   = 72.70;  // Pitch dọc chính xác 72.70 mm (±36.35 mm)
standoff_h    = 5.0;    // Chiều cao trụ đỡ PCB

// --- 3. KHOANG ĐẶT KHAY PIN 3x18650 CHÂN HÀN Ở ĐÁY DƯỚI (75 x 60 x 20 mm) ---
bat_x         = 0.0;    // Cân đối chính giữa đáy dưới (còn dư 27.8 mm hành lang dây MỖI BÊN!)
bat_y         = -69.0;  // Chiếm Y: -102.7 .. -35.3 mm (ngay dưới J4 INPUT 4.3 cm, cách anten ESP32 >115 mm!)
bat_inner_w   = 82.0;   // Lọt lòng 82 mm (khay 75 mm + 3.5 mm mỗi đầu cho chân đồng & mối hàn 3S!)
bat_inner_h   = 63.0;   // Lọt lòng 63 mm (khay 60 mm + 3 mm dung sai FDM)
bat_wall_h    = 14.0;   // Chiều cao thành ôm khay pin (pin cao 20 mm -> dễ móc lấy pin)
bat_wall_t    = 2.2;    // Bề dày thành ngăn pin

// --- 4. HÀNG 1 (TRÊN GIỮA): RFID RC522 HW-126 XOAY NGANG (60 x 40 mm) ---
// Header 8 chân SPI nằm dọc cạnh PHẢI (+X = +27 mm), song song hoàn toàn với giắc J3 trên PCB!
rc_x          = 0.0;    // Chính giữa hàng trên, đối xứng thẳng hàng với LCD (0,+8) & Keypad (0,-52)
rc_y          = 66.0;   // Chiếm X: -30..+30 mm, Y: +46..+86 mm (cách LCD +20mm, trên hẳn mép PCB!)
rc_pcb_w      = 61.4;   // Rộng lọt lòng khung định vị ngang (60.0 + 1.4 mm bù sai số lô mạch)
rc_pcb_h      = 41.4;   // Cao lọt lòng khung định vị ngang (40.0 + 1.4 mm)
rc_boss_h     = 1.8;    // Trụ vít M2.5 ngắn giữ RC522 sát nắp (tổng cách mặt ngoài ~4.5 mm)
// 4 lỗ vít bất đối xứng hiệu chuẩn từ ảnh thật bo HW-126 xoay ngang +90° CCW (header bên phải +X):
rc_ant_dx     = -23.1;  // X phía đầu anten (-X): -23.1 mm
rc_ant_dy     = 27.7;   // 2 lỗ phía anten cách nhau dọc Y: ±13.85 mm
rc_ic_dx      = 14.8;   // X phía IC/header (+X): +14.8 mm
rc_ic_dy      = 35.8;   // 2 lỗ phía IC/header cách nhau dọc Y: ±17.90 mm

// --- 4.2. CẢM BIẾN VÂN TAY AS608 (HÀNG 3 BÊN TRÁI BÀN PHÍM, ĐỐI XỨNG LOA 2415!) ---
// Thân 45.1 x 20.3 x 21.0 mm cắm vuông góc hướng mặt quét ra đằng trước (+Z nhô +17 mm)!
// Cặp trụ vít M3 & tấm chặn lưng xoay dọc 90° (trên/dưới ±Y) -> gọn ngang chỉ 26.1 mm!
as_x          = -52.0;  // Đối xứng hoàn hảo với Loa Oval 2415 (+52, -52) qua tâm Bàn phím (0, -52)
as_y          = -52.0;  // Ngang hàng tâm Bàn phím 4x4 & Loa Oval 2415
as_cut_w      = 21.3;   // Rộng lỗ xuyên & ống lồng (20.3 + 1.0 mm bù co ngót FDM -> trượt êm!)
as_cut_h      = 22.0;   // Cao lỗ xuyên & ống lồng (21.0 + 1.0 mm)
as_body_len   = 45.1;   // Tổng chiều dài thân AS608 (bản NshopVN; đổi 56.0 nếu dùng bản DY50 dài)
as_protrude   = 17.0;   // Phần đầu lăng kính vát NHÔ RA MẶT TRƯỚC NẮP (quét cực tiện, không cấn viền!)
as_sleeve_d   = as_body_len - as_protrude - lid_d; // Sâu ống lồng mặt trong nắp = 25.1 mm (đúng sát lưng PCB AS608!)
as_post_dy    = 33.6;   // Khoảng cách tâm 2 trụ vít M3 dọc trục Y bắt nẹp chặn lưng AS608 (±16.8 mm)

// --- 5. HÀNG 2 (GIỮA): MÀN HÌNH LCD 16x2 I2C (TC1602A: 80 x 36 mm) ---
lcd_x         = 0.0;
lcd_y         = 8.0;    // Bo 80x36 mm chiếm Y: -10 .. +26 mm
lcd_cut_w     = 72.2;   // Cửa sổ hở bezel kim loại (71.3 + 0.9 mm)
lcd_cut_h     = 27.6;   // Cửa sổ hở bezel kim loại (26.8 + 0.8 mm theo datasheet TC1602A)
lcd_hole_dx   = 75.0;   // Tâm 4 lỗ vít M2.5 ngang
lcd_hole_dy   = 31.0;   // Tâm 4 lỗ vít M2.5 dọc
lcd_boss_h    = 6.0;    // Trụ vít mặt trong cao 6.0 mm (bezel 8.9 - nắp 3.0 ≈ 5.9 mm)

// --- 6. HÀNG 3 (DƯỚI): BÀN PHÍM 4x4 (GIỮA) & LOA OVAL 2415 (PHẢI) ---
// 6.1. Bàn phím cứng ma trận 4x4 (khung 65x64mm + đuôi PCB xanh 8.5mm)
kp_x          = 0.0;
kp_y          = -52.0;  // Khung đen Y: -84..-20 mm; đuôi PCB xanh tới Y = -92.5 mm
kp_cut_w      = 57.5;   // Cửa sổ bo góc để lộ 16 phím, giữ 2.49 mm thịt nhựa quanh 4 lỗ vít!
kp_cut_h      = 56.5;
kp_cut_r      = 5.0;    // Bo góc cửa sổ phím
kp_hole_dx    = 60.0;   // Pitch ngang 4 lỗ vít M2.5 góc mặt bích (±30.0 mm)
kp_hole_dy    = 59.0;   // Pitch dọc 4 lỗ vít M2.5 góc mặt bích (±29.5 mm)

// 6.2. Loa Oval 2415 8Ω 1W (24 x 15 x 4.5 mm, xoay dọc bên phải bàn phím)
spk_x         = 52.0;   // Rộng hộp 148 -> dịch sang +52 mm thoáng rộng
spk_y         = -52.0;
spk_w         = 16.0;   // Rộng lọt lòng hốc oval (15.0 + 1.0 mm bù co ngót FDM + viền mút)
spk_l         = 25.0;   // Dài lọt lòng hốc oval (24.0 + 1.0 mm)
spk_d         = 5.0;    // Sâu hốc ôm thân loa 4.5 mm
spk_post_dx   = 22.8;   // Khoảng cách tâm 2 trụ vít M2.5 kẹp loa (±11.4 mm)

// ============================================================================
// MODULE TIỆN ÍCH
// ============================================================================
module rounded_box(w, h, d, r) {
    hull() {
        for (ix = [-1, 1], iy = [-1, 1]) {
            translate([ix*(w/2 - r), iy*(h/2 - r), 0])
                cylinder(r=r, h=d);
        }
    }
}

module stadium(w, l, h) {
    r = w / 2;
    dy = max(0.01, (l - w) / 2);
    hull() {
        translate([0, -dy, 0]) cylinder(r=r, h=h);
        translate([0,  dy, 0]) cylinder(r=r, h=h);
    }
}

module standoff(h_post, r_outer=4.2, r_inner=1.45, blind_floor=0) {
    difference() {
        cylinder(r=r_outer, h=h_post);
        translate([0, 0, blind_floor - 0.1])
            cylinder(r=r_inner, h=h_post - blind_floor + 0.2);
    }
}

module cable_tie_anchor() {
    // Móc cầu nhỏ trên sàn hộp để luồn dây rút (zip-tie 3-4mm) gom bó dây bus 10-20cm gọn gàng
    difference() {
        translate([0, 0, 3.0]) cube([10.0, 5.0, 6.0], center=true);
        translate([0, 0, 2.0]) cube([5.5, 8.0, 3.2], center=true);
    }
}

module rfid_contactless_icon_2d() {
    // MẪU 1: Khung thẻ từ bo góc (42 x 26 mm, nét 1.5 mm) + Biểu tượng 4 vòng sóng không tiếp xúc (EMVCo/NFC)
    // Toàn bộ nét dày 1.45-1.50 mm -> in FDM đầu phun 0.4 mm sắc nét, khắc chìm 0.40 mm (2 lớp) KHÔNG CẦN SUPPORT!
    difference() {
        offset(r=4.0) square([42.0 - 8.0, 26.0 - 8.0], center=true);
        offset(r=2.5) square([39.0 - 5.0, 23.0 - 5.0], center=true);
    }
    // Chấm gốc sóng + 4 vòng sóng đồng tâm mở góc ±44° cân đối chính giữa khung thẻ
    x0 = -6.2;
    translate([x0, 0]) {
        circle(r=1.25);
        for (ri = [3.2, 6.2, 9.2, 12.2]) {
            intersection() {
                difference() {
                    circle(r = ri + 1.45);
                    circle(r = ri);
                }
                // Quạt góc ±44° sang phải (+X)
                polygon([
                    [0, 0],
                    [20.0,  20.0 * tan(44)],
                    [20.0, -20.0 * tan(44)]
                ]);
            }
        }
    }
}

// ============================================================================
// CHI TIẾT 1: THÂN HỘP DƯỚI (BASE ENCLOSURE - 148 x 216 x 72 mm)
// ============================================================================
module base_enclosure() {
    difference() {
        rounded_box(box_w, box_h, base_d, corner_r);

        // Khoét rỗng lòng hộp (142 x 210 x 69 mm -> dư >650 cm³ đi dây bus 10-20cm!)
        translate([0, 0, wall])
            rounded_box(box_w - 2*wall, box_h - 2*wall, base_d, corner_r - wall);

        // 4 lỗ bắt vít treo tường / gắn cửa ở mặt đáy (M4 vát chìm, NGOÀI PCB & PIN!)
        for (ix = [-1, 1], iy = [-1, 1]) {
            translate([ix*56.0, iy*95.0, -0.5]) {
                cylinder(r=2.2, h=wall + 1);
                translate([0, 0, 1.4]) cylinder(r1=2.2, r2=4.2, h=2.1);
            }
        }

        // 2 lỗ dẫn hướng vít M3 ở đáy khoang pin (tùy chọn bắt cố định khay 3x18650)
        for (ix = [-1, 1]) {
            translate([bat_x + ix*20.0, bat_y, -0.5])
                cylinder(r=1.6, h=wall + 1);
        }

        // Lỗ luồn dây âm mặt lưng (Ø18 mm) nằm gọn vùng trống phía trên PCB (giữa AS608 & RC522)
        translate([0, 74.0, -0.5])
            cylinder(r=9.0, h=wall + 1);

        // Cổng luồn dây KHÓA CHỐT 12V ở VÁCH HÔNG TRÁI (Ø8.5 mm - thẳng J8 Lock trên PCB!)
        translate([-box_w/2 + wall/2, pcb_y_off + 25.45, 22.0])
            rotate([0, 90, 0]) cylinder(r=4.25, h=wall*3, center=true);

        // Cổng nguồn DC 12V phụ ở CẠNH HÔNG TRÁI-GIỮA gần J4 INPUT (Ø9.0 mm) & ĐÁY DƯỚI TRÁI (Ø9.0 mm)
        translate([-56.0, -box_h/2 + wall/2, 20.0])
            rotate([90, 0, 0]) cylinder(r=4.5, h=wall*3, center=true);

        // Cổng phụ / cáp nạp UART0 hoặc dây khóa hông PHẢI (Ø8.5 mm - thẳng J1 UART0)
        translate([box_w/2 - wall/2, pcb_y_off - 17.93, 20.0])
            rotate([0, 90, 0]) cylinder(r=4.25, h=wall*3, center=true);
    }

    // 4 Trụ bắt vít nắp hộp M3 ở 4 góc (±66.5, ±100.5)
    for (ix = [-1, 1], iy = [-1, 1]) {
        translate([ix*(box_w/2 - 7.5), iy*(box_h/2 - 7.5), wall])
            standoff(base_d - wall - 0.2, r_outer=4.6, r_inner=1.45);
    }

    // --- KHU VỰC 1 (NỬA DƯỚI): 4 TRỤ VÍT & GỜ ĐỊNH VỊ PCB THỰC TẾ 91.3 x 77.7 mm ---
    for (hx = [pcb_hole_xl, pcb_hole_xr], iy = [-1, 1]) {
        translate([pcb_x_off + hx, pcb_y_off + iy*(pcb_hole_dy/2), wall])
            standoff(standoff_h, r_outer=3.5, r_inner=1.45);
    }
    // 4 Gờ định vị cạnh ôm nhẹ bo PCB 91.3 x 77.7 mm (nới +1.2 mm mỗi trục cho lắp dễ)
    for (ix = [-1, 1]) {
        translate([pcb_x_off + ix*(pcb_w/2 + 1.6), pcb_y_off, wall + standoff_h/2 + 1.0])
            cube([2.0, 14.0, standoff_h + 2.0], center=true);
    }
    for (iy = [-1, 1]) {
        translate([pcb_x_off - 28.0, pcb_y_off + iy*(pcb_h/2 + 1.6), wall + standoff_h/2 + 1.0])
            cube([12.0, 2.0, standoff_h + 2.0], center=true);
    }

    // --- KHU VỰC 2 (PHÍA TRÊN PCB): KHOANG CHỨA KHAY PIN 3x18650 CHÂN HÀN (82 x 63 mm) ---
    // Mở thoáng hoàn toàn 46 mm ở giữa 2 đầu ngắn -> KHÔNG BAO GIỜ cấn chân đồng & mối hàn 3S!
    translate([bat_x, bat_y, wall]) {
        bw = bat_inner_w;
        bh = bat_inner_h;
        bt = bat_wall_t;
        difference() {
            union() {
                translate([0,  bh/2 + bt/2, bat_wall_h/2]) cube([bw + 2*bt, bt, bat_wall_h], center=true);
                translate([0, -bh/2 - bt/2, bat_wall_h/2]) cube([bw + 2*bt, bt, bat_wall_h], center=true);
                translate([-bw/2 - bt/2, 0, bat_wall_h/2]) cube([bt, bh, bat_wall_h], center=true);
                translate([ bw/2 + bt/2, 0, bat_wall_h/2]) cube([bt, bh, bat_wall_h], center=true);
            }
            // Rãnh ngón tay ở giữa vách trên & dưới để dễ móc lấy khay pin
            translate([0,  bh/2 + bt/2, bat_wall_h]) cube([28.0, bt*3, 14.0], center=true);
            translate([0, -bh/2 - bt/2, bat_wall_h]) cube([28.0, bt*3, 14.0], center=true);
            // MỞ THOÁNG 46 mm trên CẢ 2 VÁCH ĐẦU NGẮN (chỉ giữ 2 vai góc 8.5 mm định vị!) -> dư chỗ cho toàn bộ 6 mối hàn 3S & dây ra!
            translate([-bw/2 - bt/2, 0, bat_wall_h/2 + 1.0]) cube([bt*3, 46.0, bat_wall_h + 4.0], center=true);
            translate([ bw/2 + bt/2, 0, bat_wall_h/2 + 1.0]) cube([bt*3, 46.0, bat_wall_h + 4.0], center=true);
            // 2 cặp khe luồn dây rút (zip-tie) trên vách trên/dưới
            for (ix = [-1, 1]) {
                translate([ix*24.0,  bh/2 + bt/2, 4.5]) cube([5.5, bt*3, 3.0], center=true);
                translate([ix*24.0, -bh/2 - bt/2, 4.5]) cube([5.5, bt*3, 3.0], center=true);
            }
        }
    }

    // --- KHU VỰC 3: 4 MÓC BUỘC DÂY RÚT (ZIP-TIE ANCHORS) GOM BÓ DÂY DỌC 2 RÃNH HÔNG ---
    // Đặt dọc 2 hành lang dây hông trái/phải rộng 25..28 mm (hoàn toàn ngoài PCB & ngoài Pin!)
    translate([-58.0,  14.0, wall]) rotate([0, 0, 90]) cable_tie_anchor(); // Hông trái-trên (dây LCD J2 + Khóa J8 + AS608)
    translate([ 58.0,  14.0, wall]) rotate([0, 0, 90]) cable_tie_anchor(); // Hông phải-trên (dây RFID J3 + UART0 J1)
    translate([-58.0, -58.0, wall]) rotate([0, 0, 90]) cable_tie_anchor(); // Hông trái-dưới (dây Pin J4 + Keypad J6)
    translate([ 58.0, -58.0, wall]) rotate([0, 0, 90]) cable_tie_anchor(); // Hông phải-dưới (dây Loa J7)
}

// ============================================================================
// CHI TIẾT 2: NẮP MẶT TRƯỚC (FRONT COVER - 148 x 216 x 3.0 mm)
// ============================================================================
module front_cover() {
    difference() {
        union() {
            // Tấm nắp phẳng mỏng 3.0 mm (mặt ngoài phẳng Z=3.0 -> lật úp in không support!)
            rounded_box(box_w, box_h, lid_d, corner_r);

            // Gờ ngàm định vị 4 cạnh (Interlocking lip) lọt vào lòng hộp 2.5 mm, khoét tránh 4 trụ góc
            translate([0, 0, -2.5])
                difference() {
                    rounded_box(box_w - 2*wall - 0.6, box_h - 2*wall - 0.6, 2.5, corner_r - wall);
                    translate([0, 0, -0.5])
                        rounded_box(box_w - 2*wall - 4.2, box_h - 2*wall - 4.2, 3.5, corner_r - wall - 1.5);
                    for (ix = [-1, 1], iy = [-1, 1]) {
                        translate([ix*(box_w/2 - 7.5), iy*(box_h/2 - 7.5), -0.5])
                            cylinder(r=5.1, h=3.5);
                    }
                }

            // --- CÁC TRỤ VÍT & ỐNG LỒNG MẶT TRONG NẮP (Z <= 0) ---
            // A. 4 Trụ vít M2.5 cho LCD 16x2 (tâm 75 x 31 mm, cao 6.0 mm, r=2.7 tránh bezel)
            for (ix = [-1, 1], iy = [-1, 1]) {
                translate([lcd_x + ix*(lcd_hole_dx/2), lcd_y + iy*(lcd_hole_dy/2), -lcd_boss_h])
                    cylinder(r=2.7, h=lcd_boss_h + 0.2);
            }

            // B. 4 Trụ vít M2.5 ĐÚNG TỌA ĐỘ BẤT ĐỐI XỨNG cho RFID RC522 XOAY NGANG (header bên phải +X) + gờ 3 cạnh mở phải
            for (iy = [-1, 1]) {
                translate([rc_x + rc_ant_dx, rc_y + iy*(rc_ant_dy/2), -rc_boss_h])
                    cylinder(r=3.2, h=rc_boss_h + 0.2);
                translate([rc_x + rc_ic_dx, rc_y + iy*(rc_ic_dy/2), -rc_boss_h])
                    cylinder(r=3.2, h=rc_boss_h + 0.2);
            }
            t_rc = 1.8;
            // Gờ trái (-X), gờ trên (+Y), gờ dưới (-Y) -> MỞ HẲN CẠNH PHẢI (+X) cho hàng 8 chân SPI thẳng!
            translate([rc_x - rc_pcb_w/2 - t_rc/2, rc_y, -2.0])
                cube([t_rc, rc_pcb_h + 2*t_rc, 4.0], center=true);
            translate([rc_x, rc_y + rc_pcb_h/2 + t_rc/2, -2.0])
                cube([rc_pcb_w, t_rc, 4.0], center=true);
            translate([rc_x, rc_y - rc_pcb_h/2 - t_rc/2, -2.0])
                cube([rc_pcb_w, t_rc, 4.0], center=true);

            // C. ỐNG LỒNG 4 VÁCH ĐỊNH VỊ AS608 CẮM VUÔNG GÓC HƯỚNG MẶT QUÉT RA TRƯỚC (+Z) TẠI BÊN TRÁI BÀN PHÍM!
            t_as = 2.4;
            translate([as_x, as_y, -as_sleeve_d]) {
                difference() {
                    // Khối ống lồng ngoài bao quanh thân AS608 sâu 25.1 mm
                    translate([0, 0, as_sleeve_d/2 + 0.1])
                        cube([as_cut_w + 2*t_as, as_cut_h + 2*t_as, as_sleeve_d + 0.2], center=true);
                    // Khoét rỗng lòng lọt 21.3 x 22.0 mm
                    translate([0, 0, as_sleeve_d/2])
                        cube([as_cut_w, as_cut_h, as_sleeve_d + 2.0], center=true);
                    // 2 khe giảm ứng suất cắt cạnh 2 ngàm đàn hồi 2 bên sườn ống lồng
                    for (ix = [-1, 1], iy = [-1, 1]) {
                        translate([ix*(as_cut_w/2 + t_as/2), iy*4.2, as_sleeve_d - 9.0])
                            cube([t_as*3, 1.2, 14.0], center=true);
                    }
                }
                // 2 gờ khóa nhỏ (in vát 45° không cần support!) gài vào 2 rãnh hông AS608 (tại Z_local = -3..-9)
                for (ix = [-1, 1]) {
                    translate([ix*(as_cut_w/2 - 0.35), 0, as_sleeve_d - 6.0])
                        hull() {
                            cube([1.1, 5.6, 4.5], center=true);
                            translate([ix*0.55, 0, 0]) cube([0.4, 5.6, 7.5], center=true);
                        }
                }
            }
            // 2 Trụ vít M3 xoay dọc trên/dưới (±Y = ±16.8 mm, cao 25.1 mm) để bắt nẹp chặn lưng AS608 gọn ngang!
            for (iy = [-1, 1]) {
                translate([as_x, as_y + iy*(as_post_dy/2), -as_sleeve_d])
                    cylinder(r=3.8, h=as_sleeve_d + 0.2);
                // Gân tăng cứng nối trụ M3 liền khối với vách trên/dưới ống lồng AS608
                translate([as_x, as_y + iy*(as_cut_h/2 + t_as + 2.0), -as_sleeve_d/2])
                    cube([4.0, 4.2, as_sleeve_d], center=true);
            }

            // D. Khung định vị 3 cạnh cho Bàn phím 4x4 (nới 66.4 x 65.4 mm lọt mọi lô phím!)
            t_kp = 1.8;
            translate([kp_x - 33.2 - t_kp/2, kp_y, -2.0])
                cube([t_kp, 65.4, 4.0], center=true);
            translate([kp_x + 33.2 + t_kp/2, kp_y, -2.0])
                cube([t_kp, 65.4, 4.0], center=true);
            translate([kp_x, kp_y + 32.7 + t_kp/2, -2.0])
                cube([66.4 + 2*t_kp, t_kp, 4.0], center=true);

            // E. Hốc kẹp hình OVAL & 2 trụ vít M2.5 cho Loa Oval 2415 (X = +52, Y = -52)
            translate([spk_x, spk_y, -spk_d]) {
                difference() {
                    stadium(spk_w + 3.6, spk_l + 3.6, spk_d + 0.2);
                    translate([0, 0, -0.5]) stadium(spk_w, spk_l, spk_d + 1.2);
                    // Khe thoát tai dây 7.5 mm ở cạnh dưới loa hướng thẳng xuống J7 Speaker
                    translate([0, -spk_l/2 - 1.5, 0]) cube([7.5, 5.5, spk_d*3], center=true);
                }
            }
            for (ix = [-1, 1]) {
                translate([spk_x + ix*(spk_post_dx/2), spk_y, -(spk_d + 0.5)])
                    cylinder(r=3.0, h=spk_d + 0.7);
            }
        }

        // === CÁC LỖ KHOÉT XUYÊN & LỖ REN MÙ TRÊN NẮP MẶT TRƯỚC ===

        // 1. LỖ XUYÊN THẲNG CHO ĐẦU LĂNG KÍNH AS608 NHÔ RA MẶT TRƯỚC (+Z 17 mm!)
        // (Mở thoát miệng +0.2mm ở Z=-0.2..+5.0 tránh mặt đồng phẳng với lòng ống lồng & giữ nguyên 2 gờ khóa!)
        translate([as_x, as_y, 2.4])
            cube([as_cut_w + 0.2, as_cut_h + 0.2, 5.2], center=true);
        // 2 lỗ ren mù M3 trên 2 trụ dọc (±Y) chặn lưng AS608 (từ Z=-25.1 sâu lên Z=+1.2, không thủng mặt trước!)
        for (iy = [-1, 1]) {
            translate([as_x, as_y + iy*(as_post_dy/2), -as_sleeve_d - 0.5])
                cylinder(r=1.45, h=as_sleeve_d + 1.7);
        }

        // 2. LỖ REN MÙ M2 (Ø1.80 mm tự taro nhựa) CHO 4 TRỤ RFID RC522 XOAY NGANG + VÙNG MỎNG RF 1.8 mm + KHẮC CHÌM MẪU 1!
        for (iy = [-1, 1]) {
            translate([rc_x + rc_ant_dx, rc_y + iy*(rc_ant_dy/2), -rc_boss_h - 0.5])
                cylinder(r=0.90, h=rc_boss_h + 2.0);
            translate([rc_x + rc_ic_dx, rc_y + iy*(rc_ic_dy/2), -rc_boss_h - 0.5])
                cylinder(r=0.90, h=rc_boss_h + 2.0);
        }
        translate([rc_x - 4.0, rc_y, -0.5])
            cube([28.0, 26.0, 3.4], center=true);
        // Khắc chìm biểu tượng thẻ & 4 vòng sóng RFID sâu đúng 0.40 mm (Z = 2.60..3.60) -> còn 1.40 mm nhựa đặc phía dưới!
        translate([rc_x, rc_y, lid_d - 0.40])
            linear_extrude(height = 1.0)
                rfid_contactless_icon_2d();

        // 3. CỬA SỔ ĐỤC HỞ MÀN HÌNH LCD 16x2 (72.2 x 27.6 mm) + 4 LỖ REN MÙ M2 (Ø1.80 mm)
        translate([lcd_x, lcd_y, 0.0])
            cube([lcd_cut_w, lcd_cut_h, 30.0], center=true);
        for (ix = [-1, 1], iy = [-1, 1]) {
            translate([lcd_x + ix*(lcd_hole_dx/2), lcd_y + iy*(lcd_hole_dy/2), -lcd_boss_h - 0.5])
                cylinder(r=0.90, h=lcd_boss_h + 1.8);
        }

        // 4. CỬA SỔ BO GÓC BÀN PHÍM 4x4 (57.5 x 56.5 mm, R=5mm) + 4 RÃNH OVAL VÍT M2 (±0.65 mm!)
        // Dùng hốc bậc đáy phẳng (counterbore Ø4.5 mm, sâu 1.2 mm) + rãnh xuyên Ø2.24 mm -> bắt 4 bộ ốc + tán M2 cực khít!
        translate([kp_x, kp_y, -5.0])
            rounded_box(kp_cut_w, kp_cut_h, 15.0, kp_cut_r);
        for (ix = [-1, 1], iy = [-1, 1]) {
            hull() {
                for (ds = [-0.65, 0.65]) {
                    translate([kp_x + ix*(kp_hole_dx/2 + ds), kp_y + iy*(kp_hole_dy/2 + ds), -5.0])
                        cylinder(r=1.12, h=15.0);
                }
            }
            hull() {
                for (ds = [-0.65, 0.65]) {
                    translate([kp_x + ix*(kp_hole_dx/2 + ds), kp_y + iy*(kp_hole_dy/2 + ds), lid_d - 1.2])
                        cylinder(r=2.25, h=4.0);
                }
            }
        }

        // 5. LƯỚI THOÁT ÂM OVAL CHO LOA 2415 (14 lỗ Ø2.0 mm in phẳng không support!) + 2 LỖ REN MÙ M2
        translate([spk_x, spk_y, -2.0]) {
            for (gy = [-8.0, -4.0, 0.0, 4.0, 8.0]) {
                cols = (abs(gy) == 8.0) ? [-2.2, 2.2]
                     : (abs(gy) == 4.0) ? [-4.0, 0.0, 4.0]
                     :                    [-4.2, -1.4, 1.4, 4.2];
                for (gx = cols) {
                    translate([gx, gy, 0]) cylinder(r=1.0, h=8.0);
                }
            }
        }
        for (ix = [-1, 1]) {
            translate([spk_x + ix*(spk_post_dx/2), spk_y, -(spk_d + 1.0)])
                cylinder(r=0.90, h=spk_d + 2.5);
        }

        // 6. 4 LỖ VÍT M3 Ở 4 GÓC NẮP HỘP (có vát chìm đầu vít)
        for (ix = [-1, 1], iy = [-1, 1]) {
            translate([ix*(box_w/2 - 7.5), iy*(box_h/2 - 7.5), -5.0]) {
                cylinder(r=1.7, h=15.0);
                translate([0, 0, 5.0 + lid_d - 1.5])
                    cylinder(r1=1.7, r2=3.3, h=1.8);
            }
        }
    }
}

// ============================================================================
// CHI TIẾT 3: TẤM CHẶN LƯNG AS608 XOAY DỌC CÓ KHE THOÁT CÁP MỞ PHẢI (24 x 44 x 4 mm)
// Bắt 2 vít M3 theo trục Y (±16.8 mm) vào đỉnh ống lồng (Z = -25.1 mm) -> chống tụt khi nhấn vân tay!
// ============================================================================
module as608_clamp_bracket() {
    difference() {
        rounded_box(24.0, 44.0, 4.0, 3.5);
        // 2 lỗ xuyên vít M3 dọc trục Y cách tâm 33.6 mm (±16.8 mm)
        for (iy = [-1, 1]) {
            translate([0, iy*(as_post_dy/2), -1.0])
                cylinder(r=1.7, h=6.0);
        }
        // Khe chữ U mở rộng sang PHẢI (+X: X = -7.8..+14.0, Y = -7.5..+7.5)
        // Tránh thoáng hoàn toàn giắc trắng 8-pin JST-ZH rộng 12.4 mm (±6.2 mm) trên lưng AS608 thật!
        // Còn gân trái dày 4.2 mm (X=-12..-7.8) + 2 vai trên/dưới (Y=±7.5..±22) tỳ chặt lưng PCB AS608!
        translate([3.1, 0.0, 2.0])
            cube([21.8, 15.0, 12.0], center=true);
    }
}

// ============================================================================
// CHI TIẾT 4: THANH NẸP GIỮ LOA OVAL 2415 (Z = 0..3.8 mm, 2 lỗ vít M2 in phẳng không support)
// ============================================================================
module speaker_clamp_bracket() {
    difference() {
        union() {
            rounded_box(29.8, 9.0, 3.0, 2.5);
            translate([0, 0, 3.4])
                cube([12.0, 7.0, 0.8], center=true);
        }
        for (ix = [-1, 1]) {
            translate([ix*(spk_post_dx/2), 0, -1.0])
                cylinder(r=1.15, h=6.0);
        }
    }
}

// ============================================================================
// MÔ PHỎNG LINH KIỆN THỰC TẾ (v7.0) ĐỂ KIỂM TRA VA CHẠM & KHÔNG GIAN DÂY
// ============================================================================
module as608_forward_model() {
    // AS608 thật (45.1 x 20.3 x 21.0 mm) cắm VUÔNG GÓC hướng mặt quét ra đằng trước (+Z)!
    // Gốc (0,0,0) = tâm mặt trong nắp (Z_local=0). Đầu mũi lăng kính nhô tới Z_local = +20.0 (nhô 17mm ngoài nắp!)
    // Mặt kính quang học vát nghiêng ~35° hướng ra trước (+Z) & hơi chếch lên (+Y)!
    z_rear = -as_sleeve_d; // -25.1 mm
    z_front = lid_d + as_protrude; // +20.0 mm
    difference() {
        union() {
            // Thân chính từ lưng PCB (z_rear) ra tới chân đầu lăng kính (Z = +3.0)
            translate([0, 0, (z_rear + lid_d)/2])
                cube([20.3, 21.0, lid_d - z_rear], center=true);
            // Đầu lăng kính quang học vát nhô hẳn ra ngoài mặt trước nắp (Z = +3.0 .. +20.0 mm!)
            hull() {
                // Đế nối tại mặt ngoài nắp (Z = +3.0)
                translate([0, 0, lid_d + 0.5])
                    cube([20.3, 21.0, 1.0], center=true);
                // Cạnh dưới đầu lăng kính nhô ra xa nhất (Z = +20.0, Y = -10.5..-4.5)
                translate([0, -7.5, z_front - 0.5])
                    cube([20.3, 6.0, 1.0], center=true);
                // Cạnh trên đầu lăng kính vát thoải (tạo mặt nghiêng ~35° hướng ra trước & hơi lên trên!)
                translate([0, 9.0, lid_d + 5.5])
                    cube([20.3, 3.0, 1.0], center=true);
            }
        }
        // 2 rãnh ngàm molded 2 bên sườn thân AS608 (khớp 2 gờ khóa trong ống lồng nắp!)
        for (ix = [-1, 1]) {
            translate([ix*9.6, 0, -6.0])
                cube([3.2, 16.0, 8.8], center=true);
        }
    }
}

module components_preview() {
    z_pcb = wall + standoff_h;

    // 1. MẠCH PCB CHÍNH 91.3 x 77.7 mm (đúng Edge.Cuts có khuyết anten + linh kiện thật)
    translate([pcb_x_off, pcb_y_off, z_pcb]) {
        color([0.12, 0.48, 0.22])
        difference() {
            translate([0, 0, 0.8]) cube([pcb_w, pcb_h, 1.6], center=true);
            translate([5.15, pcb_h/2 - 3.1, 0.8]) cube([18.6, 6.4, 3.0], center=true);
        }
        // ESP32-S3-WROOM-1
        color([0.65, 0.68, 0.72]) translate([5.15, 22.0, 3.3]) cube([18.0, 18.0, 3.4], center=true);
        color([0.15, 0.15, 0.18]) translate([5.15, 34.5, 2.6]) cube([18.0, 7.0, 2.0], center=true);
        // LM2596 HW-411 (43 x 21 x 17 mm)
        color([0.10, 0.30, 0.72]) translate([-21.25, -15.35, 10.1]) cube([43.0, 21.0, 17.0], center=true);
        // DFPlayer Mini (20.5 x 20.5 x 14 mm)
        color([0.15, 0.17, 0.20]) translate([-32.75, 8.15, 8.6]) cube([20.5, 20.5, 14.0], center=true);
        // Đầu cắm J1..J8
        color([0.92, 0.92, 0.90]) {
            translate([-35.95, -34.85, 4.5]) cube([5.0, 4.0, 5.5], center=true);
            translate([33.80, -33.62, 4.5])  cube([5.0, 4.0, 5.5], center=true);
            translate([-40.25, 25.45, 4.5])  cube([4.0, 5.0, 5.5], center=true);
            translate([13.4, -34.05, 4.5])   cube([14.0, 4.5, 5.5], center=true);
        }
        color([0.12, 0.12, 0.14]) {
            translate([-15.5, -35.05, 6.0])  cube([20.5, 2.6, 8.5], center=true);
            translate([34.85, 0.3, 6.0])     cube([2.6, 20.5, 8.5], center=true);
            translate([-27.0, 34.75, 6.0])   cube([10.5, 2.6, 8.5], center=true);
            translate([34.65, -21.7, 6.0])   cube([2.6, 10.5, 8.5], center=true);
        }
    }

    // 2. KHAY PIN 3x18650 (75 x 60 x 20 mm) PHÍA TRÊN PCB
    translate([bat_x, bat_y, wall]) {
        color([0.14, 0.15, 0.17])
        translate([0, 0, 10.0]) cube([75.0, 60.0, 20.0], center=true);
        color([0.12, 0.55, 0.78])
        for (iy = [-19.0, 0.0, 19.0]) {
            translate([0, iy, 11.0]) rotate([0, 90, 0]) cylinder(r=9.0, h=65.0, center=true);
        }
    }

    // 3. CẢM BIẾN VÂN TAY AS608 XOAY HƯỚNG THẲNG MẶT TRƯỚC (+Z NHÔ 17 MM!)
    color([0.15, 0.16, 0.19])
    translate([as_x, as_y, base_d])
        as608_forward_model();

    // 4. RFID RC522 XOAY NGANG (HW-126: 60 x 40 x 1.6 mm, hàng 8 chân SPI bên phải +X song song J3!)
    color([0.08, 0.32, 0.68])
    translate([rc_x, rc_y, base_d - rc_boss_h - 0.8])
        cube([60.0, 40.0, 1.6], center=true);
    color([0.12, 0.12, 0.14])
    translate([rc_x + 27.0, rc_y, base_d - rc_boss_h - 1.6 - 4.25])
        cube([2.6, 20.5, 8.5], center=true);

    // 5. MÀN HÌNH LCD 16x2 I2C (80 x 36 mm + Bezel 71.3x26.8x8.9 + I2C sau)
    color([0.10, 0.42, 0.18])
    translate([lcd_x, lcd_y, base_d - lcd_boss_h - 0.8])
        cube([80.0, 36.0, 1.6], center=true);
    color([0.22, 0.25, 0.30])
    translate([lcd_x, lcd_y, base_d - lcd_boss_h + 4.45])
        cube([71.3, 26.8, 8.9], center=true);
    color([0.10, 0.10, 0.12])
    translate([lcd_x - 10.0, lcd_y, base_d - lcd_boss_h - 7.1])
        cube([42.0, 19.0, 11.0], center=true);

    // 6. BÀN PHÍM CỨNG 4x4 (65 x 64 x 6 mm + đuôi PCB xanh 8.5 mm)
    color([0.18, 0.18, 0.22])
    translate([kp_x, kp_y, base_d - 3.0])
        cube([65.0, 64.0, 6.0], center=true);
    color([0.12, 0.55, 0.25])
    translate([kp_x, kp_y - 32.0 - 4.25, base_d - 5.0])
        cube([55.0, 8.5, 1.6], center=true);

    // 7. LOA OVAL 2415 8Ω 1W (24 x 15 x 4.5 mm)
    color([0.12, 0.12, 0.14])
    translate([spk_x, spk_y, base_d - 4.5])
        stadium(15.0, 24.0, 4.5);
}

// ============================================================================
// ĐIỀU PHỐI XUẤT TỪNG CHI TIẾT STL HOẶC CHẾ ĐỘ XEM LẮP RÁP
// ============================================================================
if (part == "base") {
    base_enclosure();
} else if (part == "cover") {
    front_cover();
} else if (part == "bracket_as608") {
    as608_clamp_bracket();
} else if (part == "bracket_speaker") {
    speaker_clamp_bracket();
} else if (part == "full") {
    base_enclosure();
    components_preview();
    translate([as_x, as_y, base_d - as_sleeve_d - 4.0]) as608_clamp_bracket();
    translate([spk_x, spk_y, base_d - spk_d - 0.5 - 3.0]) speaker_clamp_bracket();
    translate([0, 0, base_d]) front_cover();
} else {
    if (mode == "assembled") {
        color([0.22, 0.25, 0.30]) base_enclosure();
        components_preview();
        color([0.95, 0.62, 0.08]) translate([as_x, as_y, base_d - as_sleeve_d - 4.0]) as608_clamp_bracket();
        color([0.08, 0.72, 0.65]) translate([spk_x, spk_y, base_d - spk_d - 0.5 - 3.0]) speaker_clamp_bracket();
        color([0.92, 0.94, 0.96]) translate([0, 0, base_d]) front_cover();
    } else if (mode == "explode") {
        color([0.22, 0.25, 0.30]) base_enclosure();
        translate([0, 0, explode_dist * 0.5]) components_preview();
        color([0.95, 0.62, 0.08]) translate([as_x, as_y, base_d - as_sleeve_d - 4.0 + explode_dist * 0.9]) as608_clamp_bracket();
        color([0.08, 0.72, 0.65]) translate([spk_x, spk_y, base_d - spk_d - 0.5 - 3.0 + explode_dist * 0.9]) speaker_clamp_bracket();
        color([0.92, 0.94, 0.96]) translate([0, 0, base_d + explode_dist * 1.6]) front_cover();
    } else if (mode == "print") {
        translate([-box_w/2 - 10, 0, 0]) base_enclosure();
        translate([box_w/2 + 10, 0, lid_d]) rotate([0, 180, 0]) front_cover();
        translate([-30, -box_h/2 - 18, 0]) rotate([0, 0, 90]) as608_clamp_bracket();
        translate([ 30, -box_h/2 - 16, 0]) speaker_clamp_bracket();
    }
}
