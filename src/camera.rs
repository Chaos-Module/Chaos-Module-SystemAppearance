// SPDX-License-Identifier: Apache-2.0
// Original Chaos authors, reused by permission. WenHuaYiYang/Chaos-Module
// b2dcd6b9315552d5becce52a2181cc322f8f9a51 supervisor/src/honeycomb.rs (input and edit return)

use crate::honeycomb_layout::{Camera, Frame, Point, ReturnAnimation, Route, MAX_ICONS};

use crate::dynamic_honeycomb::DynamicHoneycomb;
use crate::vertical_honeycomb::VerticalHoneycomb;

#[repr(C)]
pub struct Cell {
    x: i32,
    y: i32,
    diameter: i32,
    visible: u32,
}
struct State {
    camera: Camera,
    vertical: VerticalHoneycomb,
    dynamic: DynamicHoneycomb,
    context: bool,
    animation: ReturnAnimation,
}
static mut STATE: State = State {
    camera: Camera::new(),
    vertical: VerticalHoneycomb::new(),
    dynamic: DynamicHoneycomb::new(),
    context: false,
    animation: ReturnAnimation::new(),
};

// The host serializes these calls on its UI owner. The model cannot call
// back into the host or retain a pointer to a platform object.
#[no_mangle]
pub unsafe extern "C" fn appearance_camera(
    op: u32,
    n: u32,
    x: i32,
    y: i32,
    data: *mut Cell,
) -> u32 {
    dispatch(Mode::Cloud, op, n, x, y, data)
}

#[no_mangle]
pub unsafe extern "C" fn appearance_vertical_camera(
    op: u32,
    n: u32,
    x: i32,
    y: i32,
    data: *mut Cell,
) -> u32 {
    dispatch(Mode::Vertical, op, n, x, y, data)
}

#[no_mangle]
pub unsafe extern "C" fn appearance_dynamic_camera(
    op: u32,
    n: u32,
    x: i32,
    y: i32,
    data: *mut Cell,
) -> u32 {
    dispatch(Mode::Dynamic, op, n, x, y, data)
}
#[derive(Clone, Copy, PartialEq, Eq)]
enum Mode {
    Cloud,
    Vertical,
    Dynamic,
}

// The mutually exclusive layouts share the native editor's one frame buffer.
unsafe fn dispatch(mode: Mode, op: u32, n: u32, x: i32, y: i32, data: *mut Cell) -> u32 {
    let state = &mut *core::ptr::addr_of_mut!(STATE);
    // Older hosts have no identity or auxiliary-key callbacks. Always leave
    // the full app list accessible there.
    if op == 0 {
        state.context = mode == Mode::Dynamic && x >= 1;
    }
    let dynamic = mode == Mode::Dynamic && state.context;
    let vertical = mode != Mode::Cloud && !dynamic;
    let recent = &mut state.dynamic;
    let cloud = &mut state.camera;
    let strip = &mut state.vertical;
    let r = &mut state.animation;
    let i = n as usize;
    let point = Point { x, y };
    macro_rules! camera {
        ($method:ident($($arg:expr),*)) => {
            if dynamic { recent.$method($($arg),*) } else if vertical { strip.$method($($arg),*) } else { cloud.$method($($arg),*) }
        };
    }
    match op {
        0 => {
            if dynamic {
                *recent = DynamicHoneycomb::new();
            } else if vertical {
                *strip = VerticalHoneycomb::new();
            } else {
                *cloud = Camera::new();
            }
            r.cancel();
            return if dynamic {
                3
            } else if vertical {
                2
            } else {
                1
            };
        }
        1 => camera!(press_at(point)),
        2 if i <= MAX_ICONS => return camera!(drag(point, i)) as u32,
        3 => camera!(release()),
        4 if dynamic => return 1 + recent.cancel() as u32,
        4 if vertical => return 1 + strip.cancel() as u32,
        4 => cloud.cancel(),
        5 => return camera!(can_click()) as u32,
        6 if i <= MAX_ICONS => return camera!(tick(i)) as u32,
        7 => return camera!(moving()) as u32,
        8 => {
            return match camera!(route()) {
                Route::Cloud => 0,
                Route::Horizontal => 1,
                Route::Vertical => 2,
            }
        }
        9 if i < MAX_ICONS && !data.is_null() => {
            if vertical {
                if x == 0 {
                    strip.ensure_count();
                } else if x > i as i32 && x <= MAX_ICONS as i32 {
                    strip.resize(x as usize);
                } else {
                    return 0;
                }
            }
            let f = r.frame(i, camera!(frame(i)));
            data.write(Cell {
                x: f.x,
                y: f.y,
                diameter: f.diameter,
                visible: f.visible as u32,
            });
        }
        10 if i < MAX_ICONS && !data.is_null() => {
            let f = &*data;
            r.set_start(
                i,
                Frame {
                    x: f.x,
                    y: f.y,
                    diameter: f.diameter,
                    visible: f.visible != 0,
                },
            );
        }
        11 if x > 0 && x as usize <= MAX_ICONS => r.begin(n, x as usize),
        12 => r.cancel(),
        13 => return r.active() as u32,
        14 => return r.tick(n) as u32,
        15 if dynamic
            && (0..=65535).contains(&x)
            && y > 0
            && y <= MAX_ICONS as i32
            && i < y as usize =>
        {
            recent.identity(i, x as u16, y as usize)
        }
        16 if dynamic && n <= 65535 => return recent.foreground(n as u16) as u32,
        17 if dynamic && i <= MAX_ICONS && !data.is_null() => {
            let f = recent.present(x);
            data.write(Cell {
                x: f.x,
                y: f.y,
                diameter: f.diameter,
                visible: f.visible as u32,
            });
        }
        _ => return 0,
    }
    1
}
