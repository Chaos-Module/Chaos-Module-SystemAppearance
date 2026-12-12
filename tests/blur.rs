// SPDX-License-Identifier: Apache-2.0
#![allow(dead_code)]
#[path = "../src/pixels.rs"]
mod pixels;
use pixels::*;
#[test]
fn moving_window_matches_naive_filter_at_every_pixel() {
    for r in [1usize, 3, 7, 10] {
        let mut fast: Vec<u8> = (0..PIXEL_BYTES)
            .map(|i| ((i * 31 + i / 7 + 11 * i / WIDTH) % 251) as u8)
            .collect();
        let mut reference = fast.clone();
        let mut job = BlurJob::new();
        let mut scratch = [0; SCRATCH_BYTES];
        while !job.is_done() {
            assert!(job.step(&mut fast, &mut scratch, 11, r as isize).is_ok());
        }
        for phase in 0..4 {
            let old = reference.clone();
            for j in 0..PIXEL_BYTES {
                let stride = if phase % 2 == 0 { 3 } else { 3 * WIDTH };
                let span = if phase % 2 == 0 { WIDTH } else { HEIGHT };
                let pos = (j / stride) % span;
                let sum: u32 = (0..=2 * r)
                    .map(|k| {
                        let sample = (pos + k).saturating_sub(r).min(span - 1);
                        old[j - pos * stride + sample * stride] as u32
                    })
                    .sum();
                reference[j] = (sum / (r * 2 + 1) as u32) as u8;
            }
        }
        assert!(fast == reference);
    }
}
