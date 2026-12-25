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
#[cfg(not(feature = "display-432x514"))]
mod desktop_scale;
#[cfg(feature = "display-432x514")]
mod wide_scale;
mod honeycomb_layout;
mod vertical_honeycomb;
mod dynamic_honeycomb;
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
#[no_mangle]
pub unsafe extern "C" fn appearance_filter(
    data: *mut u8,
    w: u32,
    h: u32,
    options: *const [u16; 12],
) -> i32 {
    if w as usize != WIDTH
        || h as usize != HEIGHT
        || data.is_null()
        || options.is_null()
        || !options.is_aligned()
    {
        return -22;
    }
    let settings = options.read();
    if filter(&mut *data.cast::<Frame>(), &settings) {
        0
    } else {
        -22
    }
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

/// Split scene SDK. The host interpolates before the button color transform,
/// so high contrast and clipped tints do not shift the boundary between colors.
#[no_mangle]
pub unsafe extern "C" fn appearance_buttons(
    data: *mut u8,
    w: u32,
    h: u32,
    options: *const [u16; 12],
) -> i32 {
    if data.is_null() || options.is_null() || !options.is_aligned() {
        return -22;
    }
    let settings = options.read();
    if !valid(&settings) {
        return -22;
    }
    match (w as usize, h as usize) {
        (WIDTH, HEIGHT) => blur(&mut *data.cast::<Frame>(), u32::from(settings[2])),
        (ATLAS_W, ATLAS_H) => color(
            core::slice::from_raw_parts_mut(data.cast::<[u8; 4]>(), ATLAS_W * ATLAS_H),
            &settings,
        ),
        _ => return -22,
    }
    0
}
