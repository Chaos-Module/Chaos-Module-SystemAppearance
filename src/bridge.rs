// SPDX-License-Identifier: Apache-2.0
#![no_std]
#![allow(dead_code)]
#[panic_handler]
fn panic(_: &core::panic::PanicInfo) -> ! {
    loop {
        core::hint::spin_loop()
    }
}

mod camera;
mod desktop_scale;
mod honeycomb_layout;
mod params;
mod pixels;
use pixels::*;

#[no_mangle]
pub unsafe extern "C" fn appearance_import(data: *const u8, n: u32, out: *mut [u16; 10]) -> i32 {
    if n > 47 || data.is_null() || out.is_null() {
        return -22;
    }
    let Some(cfg) = params::decode(core::slice::from_raw_parts(data, n as usize)) else {
        return -22;
    };
    out.write([0, 1, 7, 8, 9, 10, 11, 12, 13, 20].map(|i| cfg[i] as u16));
    0
}
// Compact in-place into BGR and expand in reverse after the old two-pass job.
#[no_mangle]
pub unsafe extern "C" fn appearance_filter(
    data: *mut u8,
    w: u32,
    h: u32,
    options: *const [u16; 12],
    button: u32,
) -> i32 {
    let atlas = button != 0 && (w, h) == (168, 240);
    if !atlas && (w, h) != (84, 120) || data.is_null() || options.is_null() {
        return -22;
    }
    let &[_, _, strength, brightness, opacity, saturation, contrast, red, green, blue, tint, _] =
        &*options;
    let count = (w * h) as usize;
    let buffer = core::slice::from_raw_parts_mut(data, count * 4);
    if !atlas {
        for i in 0..WIDTH * HEIGHT {
            buffer.copy_within(i * 4..i * 4 + 3, i * 3);
        }
        if strength != 0 {
            let mut scratch = [0u8; SCRATCH_BYTES];
            let mut job = BlurJob::new();
            while !job.is_done() {
                if job
                    .step(
                        buffer,
                        &mut scratch,
                        MAX_BATCH_LINES,
                        (strength as isize + 3) / 4,
                    )
                    .is_err()
                {
                    return -22;
                }
            }
        }
    }
    // The host interpolates the button material between calls. Apply colour
    // and opacity only once, after interpolation, to keep rounded edges clean.
    for i in (0..count).rev() {
        if !atlas && button != 0 {
            buffer.copy_within(3 * i..3 * i + 3, 4 * i);
            buffer[4 * i + 3] = 255;
            continue;
        }
        let k = if atlas { 4 * i } else { 3 * i };
        let rgb = [buffer[k], buffer[k + 1], buffer[k + 2]].map(i32::from);
        let gray = (rgb[0] * 29 + rgb[1] * 150 + rgb[2] * 77 + 128) >> 8;
        for (channel, color) in [blue, green, red].into_iter().enumerate() {
            let v = gray + (rgb[channel] - gray) * saturation as i32 / 100;
            let v = 128 + (v - 128) * contrast as i32 / 100;
            let v = ((v * brightness as i32 + 50) / 100).clamp(0, 255);
            buffer[4 * i + channel] =
                ((v * (100 - tint as i32) + color as i32 * tint as i32 + 50) / 100) as u8;
        }
        buffer[4 * i + 3] = ((opacity as u32 * 255 + 50) / 100) as u8;
    }
    0
}

#[no_mangle]
pub unsafe extern "C" fn appearance_import_glass(
    data: *const u8,
    n: u32,
    out: *mut [u16; 11],
) -> i32 {
    if n > 47 || data.is_null() || out.is_null() {
        return -22;
    }
    let Some(cfg) = params::decode(core::slice::from_raw_parts(data, n as usize)) else {
        return -22;
    };
    out.write([6, 2, 3, 4, 14, 15, 16, 17, 18, 19, 5].map(|i| cfg[i] as u16));
    0
}
