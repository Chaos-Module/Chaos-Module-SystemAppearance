// SPDX-License-Identifier: Apache-2.0
//! Four-column watch geometry. Seven row anchors are spaced 73 scroll units
//! apart. The native scale plane is indexed by the rendered Y coordinate.
const OUTER: [f32; 7] = [20., 64., 152., 257., 362., 450., 489.];
const INNER: [f32; 7] = [20., 59., 152., 257., 362., 455., 494.];
const STRAIGHT: [f32; 7] = [-58., 47., 152., 257., 362., 467., 572.];
const CENTER: [f32; 4] = [56., 163., 270., 376.];
const INSET: [f32; 4] = [71., 166., 267., 362.];

fn line(x: f32, y: f32, next_x: f32, next_y: f32) -> (f32, f32) {
    let slope = (next_y - y) / (next_x - x);
    (slope, y - x * slope)
}

pub fn curves(mask: u8) -> [[(f32, f32); 28]; 3] {
    let mut planes = [[(0., 0.); 28]; 3];
    for col in 0..4 {
        let outer = matches!(col, 0 | 3);
        let ys = if mask & 2 == 0 {
            STRAIGHT
        } else if outer {
            OUTER
        } else {
            INNER
        };
        let edge = if outer { 170.667 } else { 202.667 };
        let zoom = [0., edge, 256.667, 256.667, 256.667, edge, 0.];
        let x = |i| {
            if mask & 4 != 0 && !(2..=4).contains(&i) {
                INSET[col]
            } else {
                CENTER[col]
            }
        };
        for row in 0..7 {
            let a = row.min(5);
            let b = a + 1;
            let slot = row * 4 + col;
            planes[0][slot] = line(a as f32 * 73., x(a), b as f32 * 73., x(b));
            planes[1][slot] = line(a as f32 * 73., ys[a], b as f32 * 73., ys[b]);
            planes[2][slot] = if mask & 1 != 0 {
                line(ys[a], zoom[a], ys[b], zoom[b])
            } else {
                (0., 256.)
            };
        }
    }
    planes
}

#[cfg_attr(not(test), no_mangle)]
pub unsafe extern "C" fn appearance_curves(mask: u32, out: *mut f32) {
    if mask > 7 || out.is_null() {
        return;
    }
    let mut dst = out;
    for axis in curves(mask as u8) {
        for (slope, offset) in axis {
            dst.write(slope);
            dst.add(1).write(offset);
            dst = dst.add(2);
        }
    }
}
