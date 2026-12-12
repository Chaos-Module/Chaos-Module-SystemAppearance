// SPDX-License-Identifier: Apache-2.0
// Original Chaos authors, reused by permission. WenHuaYiYang/Chaos-Module
// b2dcd6b9315552d5becce52a2181cc322f8f9a51 supervisor/src/desktop_scale.rs (affine curves)

//! The Cube computes all three curves together. No device objects cross this boundary.
const ROWS: usize = 7;
const COLS: usize = 3;
const STEP: f32 = 73.0;

/// x 表三列的默认截距（固件原值斜率 0）：列中心 54 / 168 / 282，列距 114。
const X_COL: [f32; 3] = [54.0, 168.0, 282.0];
/// 内缩档的外列位移。RW6 外列在缩放档往中间收 15px（432 屏），336 屏折算 ≈ 12px。
const X_INSET: f32 = 12.0;

/// RW6 七档 y 锚点（相对中间那一排）与排间距 44/88/105/105/88/39，**原样照搬不换算**。
/// 理由：两台机器的分子刻度是同一个（`缩放 = 分子*112/盒宽`，满档 256 就画成 112 像素），
/// 所以锚点之间的像素关系本身就带着同一套留白 —— RW6 的满档盒子与排距也重叠 7 像素，
/// 那是图标素材自带透明边的结果，不是我们引入的错。换算反而会把这套比例打散。
/// 外列与中列不同：中列的第二、五排各再往外 5 像素，那是那圈弧的竖向分量。
const RW6_Y_OUT: [f32; 7] = [-237.0, -193.0, -105.0, 0.0, 105.0, 193.0, 232.0];
const RW6_Y_MID: [f32; 7] = [-237.0, -198.0, -105.0, 0.0, 105.0, 198.0, 237.0];
/// 同一批锚点上的缩放分子（256 = 一倍）。满档 256.667 是 RW6 原值照抄，不是笔误。
/// 最外两档降到 0：图标滚到最外那一档就缩没，这与 RW6 一致。
const RW6_S_OUT: [f32; 7] = [0.0, 170.667, 256.667, 256.667, 256.667, 170.667, 0.0];
const RW6_S_MID: [f32; 7] = [0.0, 202.667, 256.667, 256.667, 256.667, 202.667, 0.0];

/// RW6 把中间那一排摆在自己的屏幕正中（原表 y 就是屏幕像素：七档 20/64/152/257/362/450/489
/// 落在 514 高的屏上，正中 257 那档写的就是 0+257）。10P 照同一口径：表里的 y 直接就是
/// 屏幕像素，屏幕正中 240 落回表里就是 240（实测不带模块时表给的 66/178/290/402 就画在
/// 66/178/290/402，两者相等）。
const Y_CENTER: f32 = 240.0;
/// 固件默认的等距档：斜率 112/73、截距 -46，中间排在表里 290。
const DEF_Y_A: f32 = 112.0 / 73.0;
const DEF_Y_B: f32 = -46.0;
const DEF_Y_MID: f32 = 290.0;
/// 固件默认的缩放分子恒 256（= 不缩放）。
const DEF_S_B: f32 = 256.0;

/// 当前在用的七档 y 锚点（表里口径）。
fn knots(pitch: bool, out: &mut [f32; 7], mid: &mut [f32; 7]) {
    if pitch {
        let mut i = 0;
        while i < ROWS {
            out[i] = RW6_Y_OUT[i] + Y_CENTER;
            mid[i] = RW6_Y_MID[i] + Y_CENTER;
            i += 1;
        }
    } else {
        let mut i = 0;
        while i < ROWS {
            out[i] = DEF_Y_MID + (i as i32 - 3) as f32 * 112.0;
            mid[i] = out[i];
            i += 1;
        }
    }
}

/// 第 q 段（L 从 q*STEP 到 (q+1)*STEP）的 {斜率, 截距}，端点是给定的锚点。
/// 最后一档没有右端点：沿用前一段的斜率（那一档本来就被夹在 L 的上限上）。
fn seg(ys: &[f32; 7], q: usize) -> (f32, f32) {
    let y0 = ys[q];
    let y1 = if q + 1 < ROWS {
        ys[q + 1]
    } else {
        y0 + (y0 - ys[q - 1])
    };
    let a = (y1 - y0) / STEP;
    (a, y0 - a * (q as f32 * STEP))
}

/// 外列在当前开关下的七档 x 锚点：缩放的四档（0/1/5/6）向中间收 X_INSET，
/// 中间三档回固件原值；中列压在中轴上不动。内缩开关关掉就整列回原值。
fn x_knots(inset: bool, col: usize, out: &mut [f32; 7]) {
    let base = X_COL[col];
    let inward = if col == 0 {
        base + X_INSET
    } else if col == COLS - 1 {
        base - X_INSET
    } else {
        base
    };
    let mut i = 0;
    while i < ROWS {
        let zoom_row = i <= 1 || i >= ROWS - 2;
        out[i] = if inset && zoom_row { inward } else { base };
        i += 1;
    }
}

/// 第 q 段的缩放分子：过 (ys[q], ss[q]) 与 (ys[q+1], ss[q+1]) 的直线。
/// 两点定线正是 RW6 那支护函数（`0x0072F21C`）的算法，这里按同一口径自己算。
fn s_seg(ys: &[f32; 7], ss: &[f32; 7], q: usize) -> (f32, f32) {
    let s0 = ss[q];
    if q + 1 >= ROWS {
        return (0.0, s0);
    }
    let dy = ys[q + 1] - ys[q];
    let a = if dy == 0.0 {
        0.0
    } else {
        (ss[q + 1] - s0) / dy
    };
    (a, s0 - a * ys[q])
}

pub type Curves = [[(f32, f32); 21]; 3];
pub fn curves(mask: u8) -> Curves {
    let mut y_out = [0.0f32; 7];
    let mut y_mid = [0.0f32; 7];
    knots(mask & 2 != 0, &mut y_out, &mut y_mid);
    let mut out = [[(0., 0.); 21]; 3];
    for i in 0..ROWS * COLS {
        let q = i / COLS;
        let col = i % COLS;
        let mut x = [0.; 7];
        x_knots(mask & 4 != 0, col, &mut x);
        let (y, scale) = if col == 1 {
            (&y_mid, &RW6_S_MID)
        } else {
            (&y_out, &RW6_S_OUT)
        };
        out[0][i] = seg(&x, q);
        out[1][i] = if mask & 2 != 0 {
            seg(y, q)
        } else {
            (DEF_Y_A, DEF_Y_B)
        };
        out[2][i] = if mask & 1 != 0 {
            s_seg(y, scale, q)
        } else {
            (0., DEF_S_B)
        };
    }
    out
}

#[no_mangle]
pub unsafe extern "C" fn appearance_curves(mask: u32, out: *mut f32) {
    if mask > 7 || out.is_null() {
        return;
    }
    let mut dst = out;
    for axis in &curves(mask as u8) {
        for &(slope, offset) in axis {
            dst.write(slope);
            dst.add(1).write(offset);
            dst = dst.add(2);
        }
    }
}
