// SPDX-License-Identifier: Apache-2.0
// Original Chaos authors, reused by permission. WenHuaYiYang/Chaos-Module
// b2dcd6b9315552d5becce52a2181cc322f8f9a51 supervisor/src/honeycomb.rs (input and edit return)

use crate::honeycomb_layout::{Camera, Frame, Point, ReturnAnimation, Route, MAX_ICONS};

#[repr(C)]
pub struct Cell {
    x: i32,
    y: i32,
    diameter: i32,
    visible: u32,
}
struct State {
    camera: Camera,
    animation: ReturnAnimation,
}
static mut STATE: State = State {
    camera: Camera::new(),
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
    let state = &mut *core::ptr::addr_of_mut!(STATE);
    let c = &mut state.camera;
    let r = &mut state.animation;
    let i = n as usize;
    let point = Point { x, y };
    match op {
        0 => {
            *c = Camera::new();
            r.cancel();
        }
        1 => c.press_at(point),
        2 if i <= MAX_ICONS => return c.drag(point, i) as u32,
        3 => c.release(),
        4 => c.cancel(),
        5 => return c.can_click() as u32,
        6 if i <= MAX_ICONS => return c.tick(i) as u32,
        7 => return c.moving() as u32,
        8 => {
            return match c.route() {
                Route::Cloud => 0,
                Route::Horizontal => 1,
                Route::Vertical => 2,
            }
        }
        9 if i < MAX_ICONS && !data.is_null() => {
            let f = r.frame(i, c.frame(i));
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
        _ => return 0,
    }
    1
}
