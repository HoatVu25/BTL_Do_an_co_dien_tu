// ============================================================================
// ĐỀ TÀI: HỆ THỐNG CỬA BẢO MẬT TÍCH HỢP VÂN TAY AS608, RFID RC522, KEYPAD 4x4, LCD 16x2
// NHÓM 13: Nguyễn Tuấn Sơn - Vũ Hữu Hoạt
// BẢN v5.0 - RECHECK TOÀN DIỆN THEO ẢNH LINH KIỆN THỰC TẾ & KHÔNG GIAN ĐẤU NỐI DÂY
// Đơn vị: mm
// ============================================================================
// CÁC ĐIỂM ĐÃ RECHECK & CHUẨN HÓA THEO LINH KIỆN THỰC TẾ:
// 1. Cảm biến vân tay AS608 (Thân dài 55mm x rộng 20.5mm x dày 21mm, dây 6 pin ở đuôi):
//    - Lắp NẰM DỌC áp mặt trong nắp (chỉ chiếm 21mm chiều sâu Z thay vì 55mm!).
//    - Cửa sổ kính vát đặt ở đầu dưới để ngón tay đặt tự nhiên từ dưới lên.
//    - Khung kẹp chữ U ôm 3 mặt thân AS608, chừa hở đuôi trên cho bó dây 6 pin JST.
// 2. Bàn phím cứng ma trận 4x4 (16 phím, khung 65x64mm + đuôi PCB xanh 8 chân dài 8.5mm):
//    - Lắp từ MẶT TRONG ép ra ngoài (Rear-mount): cửa sổ mặt trước 60.2 x 59.2 mm lộ 16 phím,
//      giấu kín 100% phần đuôi PCB xanh 8 chân bên trong hộp, dư 14.5mm phía dưới cắm dây bus!
// 3. Màn hình LCD 16x2 I2C (PCB 80x36mm, bezel 71.3x26.3mm cao 8.5mm, 4 lỗ M3 tâm 75x31mm):
//    - 4 trụ vít M3 mặt trong nắp cao 5.5mm -> bezel 8.5mm nhô vừa bằng mặt nắp 3.0mm!
//    - Dư 25mm khoảng trống bên trái bo LCD để cắm 4 dây Dupont vào chân I2C PCF8574.
// 4. Mối nối lắp ghép & Không gian đấu nối dây từ PCB 100x100mm:
//    - Hộp 136 x 216 x 58 mm (Thân dưới sâu 55mm + Nắp mỏng 3.0mm tiết kiệm nhựa in).
//    - Gờ ngàm định vị 4 cạnh (Interlocking lip) + 4 trụ ốc góc M3.
//    - Khoang đi dây giữa hộp rộng 14~20mm (giữa ESP32/Relay trên PCB và linh kiện trên nắp).
// ============================================================================

$fn = 48;

mode = "explode"; // "assembled", "explode", "print"
explode_dist = 40;

// --- 1. KÍCH THƯỚC TỔNG THỂ HỘP ---
box_w    = 136.0;     // Rộng phủ bì 136 mm (Lòng trong 130 mm -> dư 25mm mỗi bên LCD, 15mm mỗi bên PCB)
box_h    = 216.0;     // Cao phủ bì 216 mm (Lòng trong 210 mm)
base_d   = 55.0;      // Sâu thân dưới 55 mm (Lòng 52mm: PCB+ESP32 23mm + Khoang dây 10mm + AS608/LCD 19-21mm)
lid_d    = 3.0;       // Nắp mặt trước mỏng 3.0 mm (tiết kiệm nhựa in 3D tối đa)
wall     = 3.0;       // Thành hộp dày 3.0 mm
corner_r = 7.5;       // Bo góc

// --- 2. MẠCH PCB TRUNG TÂM (100 x 100 mm) ---
pcb_w       = 100.0;
pcb_h       = 100.0;
pcb_y_off   = -36.0;  // Chiếm Y từ -86 đến +14 mm (cách xa AS608 ở Y >= +40.5 mm)
pcb_hole_dx = 92.0;   // Tâm 4 lỗ vít M3 (cách mép PCB 4mm)
pcb_hole_dy = 92.0;
standoff_h  = 5.0;

// --- 3. HÀNG 1 (TRÊN CÙNG): AS608 NẰM DỌC & RFID RC522 ---
// 3.1. Cảm biến vân tay AS608 (Thân 20.5 x 55.0 x 21.0 mm)
as_x        = -32.0;
as_body_y   = 68.0;   // Thân chiếm Y từ +40.5 đến +95.5 mm
as_body_w   = 21.2;   // Rộng hốc kẹp thân (20.5 + 0.7mm dung sai)
as_body_l   = 55.5;   // Dài hốc kẹp thân
as_glass_y  = 53.0;   // Vị trí cửa sổ kính quang học ở phần đầu dưới
as_cut_w    = 16.0;   // Lỗ khoét mặt kính (15.3 + 0.7mm)
as_cut_h    = 19.0;   // Lỗ khoét mặt kính (18.2 + 0.8mm)

// 3.2. Module RFID RC522 (40 x 60 mm)
rc_x        = 28.0;
rc_y        = 68.0;   // Chiếm X: +8..+48, Y: +38..+98 mm
rc_cut_w    = 40.6;
rc_cut_h    = 60.6;

// --- 4. HÀNG 2 (GIỮA): MÀN HÌNH LCD 16x2 I2C ---
lcd_x       = 0.0;
lcd_y       = 14.0;   // Bo 80x36mm chiếm Y: -4..+32 mm
lcd_cut_w   = 72.0;   // Cửa sổ đục hở khung kim loại bezel (71.3 x 26.3 mm)
lcd_cut_h   = 27.0;
lcd_hole_dx = 75.0;   // Tâm 4 lỗ vít M3 ngang
lcd_hole_dy = 31.0;   // Tâm 4 lỗ vít M3 dọc
lcd_boss_h  = 5.5;    // Trụ vít mặt trong cao 5.5mm (Bezel 8.5mm - Nắp 3.0mm = 5.5mm -> phẳng đẹp!)

// --- 5. HÀNG 3 (DƯỚI): BÀN PHÍM MA TRẬN 4x4 (65 x 64 mm + ĐUÔI PCB XANH 8.5 mm) ---
kp_x        = 0.0;
kp_y        = -50.0;  // Khung đen chiếm Y: -82..-18 mm; Đuôi PCB xanh tới Y = -90.5 mm (còn dư 14.5mm cắm dây!)
kp_cut_w    = 60.2;   // Lỗ đục hở khối nổi 16 phím (lắp từ mặt trong ra -> che kín đuôi PCB xanh!)
kp_cut_h    = 59.2;
kp_hole_dx  = 59.5;   // Tâm 4 lỗ vít góc mặt bích 65x64mm
kp_hole_dy  = 58.5;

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

module standoff(h_post, r_outer=4.5, r_inner=1.45) {
    difference() {
        cylinder(r=r_outer, h=h_post);
        translate([0, 0, -0.1])
            cylinder(r=r_inner, h=h_post + 0.2);
    }
}

// ============================================================================
// CHI TIẾT 1: THÂN HỘP DƯỚI (BASE ENCLOSURE - 136 x 216 x 55 mm)
// ============================================================================
module base_enclosure() {
    difference() {
        rounded_box(box_w, box_h, base_d, corner_r);

        // Khoét rỗng lòng hộp (130 x 210 x 52 mm)
        translate([0, 0, wall])
            rounded_box(box_w - 2*wall, box_h - 2*wall, base_d, corner_r - wall);

        // 4 lỗ bắt vít treo tường / gắn cửa ở mặt đáy (M4)
        for (ix = [-1, 1], iy = [-1, 1]) {
            translate([ix*48, iy*92, -0.5]) {
                cylinder(r=2.2, h=wall + 1);
                translate([0, 0, 1.5]) cylinder(r1=2.2, r2=4.2, h=2.0);
            }
        }

        // Lỗ luồn dây âm mặt lưng (Ø18mm)
        translate([0, 68, -0.5])
            cylinder(r=9.0, h=wall + 1);

        // Cổng Jack DC 12V (trái) và dây khóa chốt 12V (phải) ở cạnh dưới
        translate([-24, -box_h/2 + wall/2, 16])
            rotate([90, 0, 0]) cylinder(r=4.2, h=wall*3, center=true);
        translate([24, -box_h/2 + wall/2, 16])
            rotate([90, 0, 0]) cylinder(r=3.5, h=wall*3, center=true);

        // Lỗ luồn dây hông bên phải (Ø8mm) chạy thẳng sang Khóa chốt 12V
        translate([box_w/2 - wall/2, -36, 16])
            rotate([0, 90, 0]) cylinder(r=4.0, h=wall*3, center=true);
    }

    // 4 Trụ bắt vít nắp hộp M3 ở 4 góc (±60.5, ±100.5)
    for (ix = [-1, 1], iy = [-1, 1]) {
        translate([ix*(box_w/2 - 7.5), iy*(box_h/2 - 7.5), wall])
            standoff(base_d - wall - 0.2, r_outer=4.8, r_inner=1.45);
    }

    // 4 Trụ đỡ mạch PCB 100x100mm (Tâm 92x92mm, cao 5mm)
    for (ix = [-1, 1], iy = [-1, 1]) {
        translate([ix*(pcb_hole_dx/2), pcb_y_off + iy*(pcb_hole_dy/2), wall])
            standoff(standoff_h, r_outer=4.2, r_inner=1.45);
    }

    // 4 Gờ chữ L định vị 4 góc bo PCB 100x100mm
    for (ix = [-1, 1], iy = [-1, 1]) {
        translate([ix*(pcb_w/2 + 1.2), pcb_y_off + iy*(pcb_h/2 + 1.2), wall + standoff_h/2 + 1.0])
            cube([2.2, 2.2, standoff_h + 2.0], center=true);
    }
}

// ============================================================================
// CHI TIẾT 2: NẮP MẶT TRƯỚC (FRONT COVER - 136 x 216 x 3.0 mm)
// ============================================================================
module front_cover() {
    difference() {
        union() {
            // Tấm nắp mỏng 3.0 mm
            rounded_box(box_w, box_h, lid_d, corner_r);
            // Gờ ngàm định vị (Interlocking lip) lọt vào lòng hộp 2.5mm
            translate([0, 0, -2.5])
                difference() {
                    rounded_box(box_w - 2*wall - 0.6, box_h - 2*wall - 0.6, 2.5, corner_r - wall);
                    translate([0, 0, -0.5])
                        rounded_box(box_w - 2*wall - 4.2, box_h - 2*wall - 4.2, 3.5, corner_r - wall - 1.5);
                }
        }

        // 1. CỬA SỔ KÍNH CẢM BIẾN VÂN TAY AS608 (16.0 x 19.0 mm)
        translate([as_x, as_glass_y, -5])
            cube([as_cut_w, as_cut_h, 15.0], center=true);

        // 2. HỐC ÂM MẶT TRONG CHO RFID RC522 (chừa vách RF 1.5mm)
        translate([rc_x, rc_y, -0.5])
            cube([rc_cut_w, rc_cut_h, 4.0], center=true);

        // 3. CỬA SỔ ĐỤC HỞ MÀN HÌNH LCD 16x2 (72.0 x 27.0 mm)
        translate([lcd_x, lcd_y, -5])
            cube([lcd_cut_w, lcd_cut_h, 15.0], center=true);
        // 4 lỗ vít M3 bắt LCD (tâm 75 x 31 mm)
        for (ix = [-1, 1], iy = [-1, 1]) {
            translate([lcd_x + ix*(lcd_hole_dx/2), lcd_y + iy*(lcd_hole_dy/2), -8])
                cylinder(r=1.6, h=18);
        }

        // 4. CỬA SỔ BÀN PHÍM 4x4 (Lắp từ mặt trong ép ra -> giấu kín đuôi PCB xanh!)
        translate([kp_x, kp_y, -5])
            cube([kp_cut_w, kp_cut_h, 15.0], center=true);
        // 4 lỗ vít M2.5/M3 cố định 4 góc bàn phím 4x4 (tâm 59.5 x 58.5 mm)
        for (ix = [-1, 1], iy = [-1, 1]) {
            translate([kp_x + ix*(kp_hole_dx/2), kp_y + iy*(kp_hole_dy/2), -8])
                cylinder(r=1.5, h=18);
        }

        // 5. 4 LỖ VÍT M3 Ở 4 GÓC NẮP HỘP (có vát chìm đầu vít)
        for (ix = [-1, 1], iy = [-1, 1]) {
            translate([ix*(box_w/2 - 7.5), iy*(box_h/2 - 7.5), -5]) {
                cylinder(r=1.7, h=15);
                translate([0, 0, 5 + lid_d - 1.5])
                    cylinder(r1=1.7, r2=3.2, h=1.8);
            }
        }
    }

    // 4 Trụ bắt vít M3 cho LCD 16x2 ở mặt trong nắp (cao 5.5mm để bezel 8.5mm vừa phẳng mặt nắp 3mm!)
    for (ix = [-1, 1], iy = [-1, 1]) {
        translate([lcd_x + ix*(lcd_hole_dx/2), lcd_y + iy*(lcd_hole_dy/2), -lcd_boss_h])
            standoff(lcd_boss_h, r_outer=3.6, r_inner=1.45);
    }

    // Khung kẹp chữ U ôm thân AS608 nằm dọc (21.2 x 55.5 mm, sâu 10mm, chừa hở đuôi trên cho bó dây 6 pin!)
    t_as = 2.0;
    translate([as_x - as_body_w/2 - t_as/2, as_body_y, -5.0])
        cube([t_as, as_body_l, 10.0], center=true);
    translate([as_x + as_body_w/2 + t_as/2, as_body_y, -5.0])
        cube([t_as, as_body_l, 10.0], center=true);
    // Vách chặn đầu dưới (vạch 0cm)
    translate([as_x, as_body_y - as_body_l/2 - t_as/2, -5.0])
        cube([as_body_w + 2*t_as, t_as, 10.0], center=true);

    // 2 Trụ vít M3 tự taro hai bên sườn AS608 (tâm cách nhau 32mm, cao 18mm) để bắt thanh nẹp ép chặt AS608
    for (ix = [-1, 1]) {
        translate([as_x + ix*16.0, as_body_y, -18.0])
            standoff(18.0, r_outer=3.8, r_inner=1.4);
    }

    // Gờ định vị 3 cạnh cho RFID RC522 (chừa hở cạnh dưới cho 8 chân SPI đi xuống PCB)
    t_rc = 1.8;
    translate([rc_x - rc_cut_w/2 - t_rc/2, rc_y, -1.5])
        cube([t_rc, rc_cut_h, 3.0], center=true);
    translate([rc_x + rc_cut_w/2 + t_rc/2, rc_y, -1.5])
        cube([t_rc, rc_cut_h, 3.0], center=true);
    translate([rc_x, rc_y + rc_cut_h/2 + t_rc/2, -1.5])
        cube([rc_cut_w + 2*t_rc, t_rc, 3.0], center=true);
}

// ============================================================================
// CHI TIẾT 3: THANH NẸP ÉP CHẶT CẢM BIẾN VÂN TAY AS608 (KHÔNG CẦN KEO)
// ============================================================================
module as608_clamp_bracket() {
    // Thanh nẹp rộng 42mm x 14mm x dày 4mm, 2 lỗ vít M3 cách tâm 32mm
    // Có gờ ép bậc 3mm ở giữa tỳ lên lưng thân AS608 (dày 21mm, trụ cao 18mm)
    difference() {
        union() {
            cube([42.0, 14.0, 4.0], center=true);
            // 2 tai kê xuống tỳ lên đỉnh trụ vít cao 18mm
            for (ix = [-1, 1]) {
                translate([ix*16.0, 0, 1.5])
                    cylinder(r=5.0, h=3.0, center=true);
            }
        }
        for (ix = [-1, 1]) {
            translate([ix*16.0, 0, 0])
                cylinder(r=1.7, h=12.0, center=true);
        }
    }
}

// ============================================================================
// MÔ PHỎNG LINH KIỆN THỰC TẾ ĐỂ KIỂM TRA LẮP RÁP
// ============================================================================
module components_preview() {
    // 1. Mạch PCB trung tâm 100x100mm + ESP32 + Relay
    color([0.1, 0.5, 0.22])
    translate([0, pcb_y_off, wall + standoff_h + 0.8])
        cube([pcb_w, pcb_h, 1.6], center=true);
    color([0.15, 0.18, 0.22])
    translate([0, pcb_y_off, wall + standoff_h + 8.5])
        cube([28, 52, 13], center=true);

    // 2. Cảm biến AS608 nằm dọc (20.5 x 55.0 x 21.0 mm) áp sát mặt trong nắp!
    color([0.12, 0.12, 0.12])
    translate([as_x, as_body_y, base_d - 10.5])
        cube([20.5, 55.0, 21.0], center=true);
    color([0.2, 0.75, 0.95])
    translate([as_x, as_glass_y, base_d + 2.5])
        cube([15.3, 18.2, 1.5], center=true);

    // 3. RFID RC522 (40 x 60 mm)
    color([0.05, 0.35, 0.68])
    translate([rc_x, rc_y, base_d + 0.5])
        cube([40.0, 60.0, 1.6], center=true);

    // 4. Màn hình LCD 16x2 + Module I2C mặt sau
    color([0.1, 0.4, 0.18])
    translate([lcd_x, lcd_y, base_d - lcd_boss_h - 0.8])
        cube([80.0, 36.0, 1.6], center=true);
    color([0.65, 0.68, 0.72])
    translate([lcd_x, lcd_y, base_d - lcd_boss_h + 4.25])
        cube([71.3, 26.3, 8.5], center=true);
    // Module I2C PCF8574 mặt sau LCD (42 x 19 x 11 mm)
    color([0.1, 0.1, 0.12])
    translate([lcd_x - 10, lcd_y, base_d - lcd_boss_h - 7.0])
        cube([42.0, 19.0, 11.0], center=true);

    // 5. Bàn phím 4x4 (65x64mm + đuôi PCB xanh 8.5mm ẩn trong nắp!)
    color([0.18, 0.18, 0.22])
    translate([kp_x, kp_y, base_d - 3.0])
        cube([65.0, 64.0, 6.0], center=true);
    // Đuôi PCB xanh 8 chân ở cạnh dưới
    color([0.12, 0.55, 0.25])
    translate([kp_x, kp_y - 32.0 - 4.25, base_d - 5.0])
        cube([55.0, 8.5, 1.6], center=true);
}

if (mode == "assembled") {
    color([0.22, 0.25, 0.30]) base_enclosure();
    components_preview();
    color([0.92, 0.94, 0.96]) translate([0, 0, base_d]) front_cover();
} else if (mode == "explode") {
    color([0.22, 0.25, 0.30]) base_enclosure();
    translate([0, 0, explode_dist * 0.55]) components_preview();
    color([0.92, 0.94, 0.96]) translate([0, 0, base_d + explode_dist * 1.4]) front_cover();
} else if (mode == "print") {
    translate([-box_w/2 - 10, 0, 0]) base_enclosure();
    translate([box_w/2 + 10, 0, lid_d]) rotate([0, 180, 0]) front_cover();
}
