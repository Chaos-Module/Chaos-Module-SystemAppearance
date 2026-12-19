// SPDX-License-Identifier: Apache-2.0
#[path = "../src/pixels.rs"]
mod pixels;
use pixels::*;

fn fingerprint(frame: &Frame) -> u32 {
    frame.iter().flatten().fold(2166136261, |h, v| {
        (h ^ u32::from(*v)).wrapping_mul(16777619)
    })
}

#[test]
fn v3_precision_vectors_include_both_edges_and_retain_input_alpha() {
    // Measured with precision sampling, unit stride, and the same synthetic
    // input, outside the shipping toolchain. These include the final column.
    let original: Frame = std::array::from_fn(|i| {
        std::array::from_fn(|c| {
            let j = i * 4 + c;
            ((j * 31 + j / 7 + 11 * j / WIDTH) % 251) as u8
        })
    });
    let expected = match (WIDTH, HEIGHT, ATLAS_W, ATLAS_H) {
        (84, 120, 168, 240) => [0x90dc984d, 0x149b0aa4, 0x46a12448],
        // Independent scalar Q12 reference, including the partial bottom tile.
        (108, 129, 216, 257) => [0x3e316d8a, 0xbfdd26e6, 0x25350f2a],
        _ => panic!("unexpected scene dimensions"),
    };
    for (radius, expected) in [1, 12, 40].into_iter().zip(expected) {
        let mut frame = original;
        blur(&mut frame, radius);
        assert_eq!(fingerprint(&frame), expected);
        assert!(frame.iter().zip(&original).all(|(a, b)| a[3] == b[3]));
    }
}

#[test]
fn all_radii_preserve_flat_fields_and_static_uses_identical_math() {
    let mut uniform = [[255, 254, 1, 47]; AREA];
    for radius in 0..=40 {
        blur(&mut uniform, radius);
        assert!(uniform.iter().all(|&p| p == [255, 254, 1, 47]));
    }
    let mut source = [[0; 4]; AREA];
    source[0] = [255, 0, 0, 255];
    let mut static_image = source;
    let mut config = [1, 1, 12, 70, 100, 100, 100, 0, 0, 0, 0, 500];
    assert!(filter(&mut source, &config));
    config[0] = 2;
    assert!(filter(&mut static_image, &config));
    assert!(source == static_image && source[1][0] > 0);
}

#[test]
fn color_clamps_and_rounds_between_stages() {
    let mut frame = [[0, 0, 255, 0]; AREA];
    let mut cfg = [1, 1, 0, 100, 75, 0, 100, 0, 0, 0, 0, 500];
    assert!(filter(&mut frame, &cfg));
    assert_eq!(frame[0], [54, 54, 54, 191]);
    cfg[10] = 100;
    cfg[7] = 249;
    assert!(filter(&mut frame, &cfg));
    assert_eq!(frame[0], [0, 0, 249, 191]);
    cfg[2] = 41;
    let original = frame;
    assert!(!filter(&mut frame, &cfg) && original == frame);
}
