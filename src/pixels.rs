// SPDX-License-Identifier: Apache-2.0
//! P67 V3 filter characteristics, measured on the old 84×120 precision path.
//! A single scan iterator handles all four directions. BGRA stays in place.
// V3 uses one sample per 4x4 screen pixels. A partial bottom tile is
// edge-extended only by the producer. The button atlas stays exactly 1:2.
pub const DISPLAY: (usize, usize) = if cfg!(feature = "display-432x514") {
    (432, 514)
} else {
    (336, 480)
};
pub const WIDTH: usize = DISPLAY.0.div_ceil(4);
pub const HEIGHT: usize = DISPLAY.1.div_ceil(4);
pub const ATLAS_W: usize = DISPLAY.0 / 2;
pub const ATLAS_H: usize = DISPLAY.1 / 2;
pub const AREA: usize = WIDTH * HEIGHT;
pub type Frame = [[u8; 4]; AREA];

fn sweep(pixels: &mut Frame, indices: impl Iterator<Item = usize> + Clone, radius: u32) {
    // Each sweep starts at its own edge. Keep the fractional part in the
    // feedback, including where the previous traversal truncated a pixel.
    let samples = (radius / 2).max(1);
    let mut acc = [0u32; 3];
    for i in indices.clone().take(samples as usize) {
        for (sum, byte) in acc.iter_mut().zip(pixels[i]) {
            *sum += u32::from(byte);
        }
    }
    for value in &mut acc {
        *value = (*value << 12) / samples;
    }
    let retain = (radius << 12) / (radius + 4);
    for i in indices {
        for (state, value) in acc.iter_mut().zip(&mut pixels[i]) {
            // At radius 40, 255 * 4096 * retain fits u32.
            *state = (*state * retain >> 12) + u32::from(*value) * (4096 - retain);
            *value = (*state >> 12) as u8;
        }
    }
}

pub fn blur(frame: &mut Frame, radius: u32) {
    if radius == 0 || radius > 40 {
        return;
    }
    // Column order matters for integer precision. The reverse pass consumes
    // the pixels written by the forward pass, including its warm-up samples.
    for x in 0..WIDTH {
        let column = (x..AREA).step_by(WIDTH);
        sweep(frame, column.clone(), radius);
        sweep(frame, column.rev(), radius);
    }
    for start in (0..AREA).step_by(WIDTH) {
        let row = start..start + WIDTH;
        // V3 leaves the rightmost vertical result intact as the return
        // boundary. Including it twice changes pixels near the right edge.
        sweep(frame, row.clone().take(WIDTH - 1), radius);
        sweep(frame, row.rev(), radius);
    }
}

fn percent(value: i32) -> i32 {
    ((value + 50) / 100).clamp(0, 255)
}

pub fn filter(pixels: &mut Frame, options: &[u16; 12]) -> bool {
    if !valid(options) {
        return false;
    }
    blur(pixels, u32::from(options[2]));
    color(pixels, options);
    true
}

pub fn valid(options: &[u16; 12]) -> bool {
    let [_, _, radius, light, alpha, sat, contrast, r, g, b, tint, _] = options.map(i32::from);
    if radius > 40
        || light > 200
        || alpha > 100
        || sat > 200
        || contrast > 200
        || r.max(g).max(b) > 255
        || tint > 100
    {
        return false;
    }
    true
}

pub fn color(pixels: &mut [[u8; 4]], options: &[u16; 12]) {
    let [_, _, _, light, alpha, sat, contrast, r, g, b, tint, _] = options.map(i32::from);
    // Prepare once per changed frame. Rounding/clamping between stages is
    // observable in dark areas and on strongly saturated watch faces.
    let mut tone = [[0u8; 256]; 3];
    for value in 0..256 {
        let level = percent((value - 128) * contrast + 12800);
        let bright = percent(level * light);
        for (lut, target) in tone.iter_mut().zip([b, g, r]) {
            lut[value as usize] = percent(bright * (100 - tint) + target * tint) as u8;
        }
    }
    for px in pixels {
        let [blue, green, red, _] = px.map(i32::from);
        let neutral = (54 * red + 183 * green + 19 * blue + 128) >> 8;
        for (v, table) in px.iter_mut().zip(&tone) {
            let index = percent(100 * neutral + sat * (i32::from(*v) - neutral));
            *v = table[index as usize];
        }
        px[3] = percent(255 * alpha) as u8;
    }
}
