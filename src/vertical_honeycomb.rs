// SPDX-License-Identifier: Apache-2.0
//! Vertical all-apps view. Coordinates are local to the native launcher.
use crate::honeycomb_layout::{Frame, Point, Route, HEIGHT, MAX_ICONS, WIDTH};

const PITCH: i32 = WIDTH * 26 / 100;
const STEP: i32 = (PITCH * 960 + 500) / 1000;
const INSET: i32 = PITCH * 2 / 3;
const LIMIT: i32 = WIDTH * 13 / 100;
const UNIT: i32 = 256;
// Fraction of the released displacement at each 16 ms animation tick.
const RETURN: [i32; 16] = [
    242, 211, 172, 131, 93, 60, 34, 14, 0, -8, -11, -10, -7, -4, -2, 0,
];

fn row(index: usize) -> (i32, usize, usize) {
    let pair = index / 7;
    let second = index % 7 >= 3;
    (
        2 * pair as i32 + second as i32,
        7 * pair + if second { 3 } else { 0 },
        if second { 4 } else { 3 },
    )
}

pub(crate) struct VerticalHoneycomb {
    count: usize,
    top: i32,
    end: i32,
    last_gap: i32,
    scroll: i32, // Q8 pixels, positive towards the end of the list
    velocity: i32,
    idle_ticks: u8,
    shift: i32,
    start_shift: i32,
    returning: usize,
    travel: Point,
    pressed: bool,
    dragged: bool,
    clickable: bool,
    can_exit: bool,
    route: Route,
}

impl VerticalHoneycomb {
    pub(crate) const fn new() -> Self {
        Self {
            count: 0,
            top: 0,
            end: 0,
            last_gap: 0,
            scroll: 0,
            velocity: 0,
            idle_ticks: 0,
            shift: 0,
            start_shift: 0,
            returning: RETURN.len(),
            travel: Point { x: 0, y: 0 },
            pressed: false,
            dragged: false,
            clickable: false,
            can_exit: false,
            route: Route::Cloud,
        }
    }

    // A legacy host first supplies the count on drag or tick. Until then
    // assume full rows, without guessing a short list from the queried index.
    pub(crate) fn ensure_count(&mut self) {
        if self.count == 0 {
            self.resize(MAX_ICONS);
        }
    }

    pub(crate) fn resize(&mut self, count: usize) {
        let count = count.min(MAX_ICONS);
        if count == self.count {
            return;
        }
        self.count = count;
        let (last, first, capacity) = row(count.saturating_sub(1));
        // If centering the tail puts two rows directly above one another,
        // use a full pitch there so their largest circles cannot intersect.
        self.last_gap = if last > 0 && (capacity - (count - first)) % 2 == 1 {
            PITCH - STEP
        } else {
            0
        };
        let span = last * STEP + self.last_gap;
        self.top = INSET.max((HEIGHT - span) / 2);
        self.end = (span + 2 * INSET - HEIGHT).max(0) * UNIT;
        self.scroll = self.scroll.min(self.end);
        self.velocity = 0;
    }

    pub(crate) fn frame(&self, index: usize) -> Frame {
        let (line, first, capacity) = row(index);
        let columns = self.count.saturating_sub(first).min(capacity);
        let gap = if first + columns == self.count {
            self.last_gap
        } else {
            0
        };
        let y = self.top + line * STEP + gap - self.scroll / UNIT;
        let edge = y.min(HEIGHT - y);
        if index >= self.count || edge < 0 {
            return Frame {
                x: WIDTH / 2,
                y,
                diameter: 1,
                visible: false,
            };
        }
        let dx = (2 * (index - first) as i32 + 1 - columns as i32) * PITCH / 2 + self.shift;
        // Maintain nearly full-size outer columns. Compress spacing only
        // past the central pair, then roll off faster beyond the bezel.
        let outside = (dx.abs() - PITCH / 2).max(0);
        let x = WIDTH / 2 + dx - dx.signum() * (outside * outside / (18 * PITCH));
        let side = (dx * dx) / (19 * PITCH);
        let rim = (PITCH * 4 / 5 - edge).max(0);
        let diameter = (PITCH * 97 / 100 - side - rim * rim * 3 / (2 * PITCH)).max(PITCH / 8);
        Frame {
            x,
            y,
            diameter,
            visible: true,
        }
    }

    pub(crate) fn press_at(&mut self, point: Point) {
        self.clickable = !self.moving() && point.y.min(HEIGHT.saturating_sub(point.y)) >= PITCH / 3;
        self.can_exit = self.scroll == 0 && !self.moving();
        self.pressed = true;
        self.dragged = false;
        self.velocity = 0;
        self.start_shift = self.shift;
        self.returning = RETURN.len();
        self.travel = Point::default();
        self.route = Route::Cloud;
    }

    pub(crate) fn drag(&mut self, delta: Point, count: usize) -> bool {
        if !self.pressed || self.route != Route::Cloud {
            return false;
        }
        self.resize(count);
        let d = Point {
            x: delta.x.clamp(-WIDTH, WIDTH),
            y: delta.y.clamp(-HEIGHT, HEIGHT),
        };
        self.travel.x = (self.travel.x + d.x).clamp(-2 * WIDTH, 2 * WIDTH);
        self.travel.y = (self.travel.y + d.y).clamp(-HEIGHT, HEIGHT);
        if !self.dragged && self.travel.x.abs() + self.travel.y.abs() < 10 {
            return false;
        }
        let dy = if self.dragged { d.y } else { self.travel.y };
        self.idle_ticks = 0;
        self.dragged = true;
        self.clickable = false;
        let old = (self.shift, self.scroll / UNIT);
        let dx = self.travel.x;
        if self.can_exit && self.travel.y >= 24 && self.travel.y > dx.abs() {
            self.route = Route::Vertical;
            self.shift = 0;
            self.velocity = 0;
        } else {
            let room = LIMIT - dx.signum() * self.start_shift;
            self.shift = self.start_shift + dx * room / (room + dx.abs());
            self.scroll = (self.scroll - dy * UNIT).clamp(0, self.end);
            self.can_exit &= self.scroll == 0 && dx.abs() < 24;
            self.velocity = if dy == 0 || self.scroll == 0 || self.scroll == self.end {
                0
            } else {
                (self.velocity - 2 * dy.clamp(-48, 48) * UNIT) / 3
            };
        }
        old != (self.shift, self.scroll / UNIT)
    }

    pub(crate) fn release(&mut self) {
        self.pressed = false;
        self.start_shift = self.shift;
        if self.shift != 0 {
            self.returning = 0;
        }
    }

    pub(crate) fn cancel(&mut self) -> bool {
        let changed = self.shift != 0;
        self.shift = 0;
        self.returning = RETURN.len();
        self.velocity = 0;
        self.pressed = false;
        self.clickable = false;
        self.route = Route::Cloud;
        changed
    }

    pub(crate) fn tick(&mut self, count: usize) -> bool {
        let old = (self.shift, self.scroll / UNIT, self.count);
        self.resize(count);
        if self.pressed {
            // Some input drivers emit no zero vectors while a finger rests.
            self.idle_ticks = self.idle_ticks.saturating_add(1);
            if self.idle_ticks >= 3 {
                self.velocity = 0;
            }
        } else {
            if let Some(&weight) = RETURN.get(self.returning) {
                self.shift = self.start_shift * weight / UNIT;
                self.returning += 1;
            }
            self.scroll = (self.scroll + self.velocity).clamp(0, self.end);
            self.velocity =
                if self.scroll == 0 || self.scroll == self.end || self.velocity.abs() < UNIT / 4 {
                    0
                } else {
                    self.velocity * 7 / 8
                };
        }
        old != (self.shift, self.scroll / UNIT, self.count)
    }

    pub(crate) fn moving(&self) -> bool {
        self.pressed || self.velocity != 0 || self.returning < RETURN.len()
    }
    pub(crate) fn can_click(&self) -> bool {
        self.clickable
    }
    pub(crate) fn route(&self) -> Route {
        self.route
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    const CENTER: Point = Point {
        x: WIDTH / 2,
        y: HEIGHT / 2,
    };

    #[test]
    fn centered_tail_and_no_intersections_at_any_list_length() {
        let mut c = VerticalHoneycomb::new();
        assert!(!c.frame(0).visible);
        for n in 1..=MAX_ICONS {
            c.resize(n);
            assert!(!c.frame(n).visible);
            for scroll in [0, c.end / 2, c.end] {
                c.scroll = scroll;
                for shift in [-LIMIT, -10, 0, 10, LIMIT] {
                    c.shift = shift;
                    let frames: Vec<_> = (0..n).map(|i| c.frame(i)).filter(|f| f.visible).collect();
                    assert!(!frames.is_empty());
                    for (i, a) in frames.iter().enumerate() {
                        for b in &frames[..i] {
                            let dist = (a.x - b.x).pow(2) + (a.y - b.y).pow(2);
                            assert!(
                                4 * dist >= (a.diameter + b.diameter).pow(2),
                                "{n} {shift}: {a:?}, {b:?}"
                            );
                        }
                    }
                }
            }
            c.shift = 0;
            let (_, first, _) = row(n - 1);
            let last = c.frame(n - 1);
            assert!(last.visible && last.diameter >= PITCH / 2);
            assert_eq!(c.frame(first).x + last.x, WIDTH);
            c.scroll = 0;
        }
    }

    #[test]
    fn alternating_rows_shrink_toward_edges_and_all_icons_can_be_reached() {
        let mut c = VerticalHoneycomb::new();
        c.resize(MAX_ICONS);
        let y = c.frame(0).y;
        for (i, line) in [0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 3, 3, 3, 3]
            .iter()
            .enumerate()
        {
            assert_eq!(c.frame(i).y, y + line * STEP);
        }
        assert_eq!(c.frame(1).x, WIDTH / 2);
        assert!(c.frame(3).diameter < c.frame(4).diameter);
        assert!(c.frame(3).diameter >= WIDTH * 21 / 100);
        assert!(c.frame(3).x >= c.frame(3).diameter / 2);
        assert!(c.frame(8).diameter >= WIDTH * 24 / 100);
        assert!(c.frame(1).diameter < c.frame(8).diameter);
        let mut reached = [false; MAX_ICONS];
        c.press_at(CENTER);
        loop {
            for (i, seen) in reached.iter_mut().enumerate() {
                let f = c.frame(i);
                *seen |=
                    f.visible && f.diameter >= PITCH / 2 && f.y >= INSET && f.y <= HEIGHT - INSET;
            }
            if !c.drag(Point { x: 0, y: -STEP / 2 }, MAX_ICONS) {
                break;
            }
        }
        assert!(reached.into_iter().all(|seen| seen));
        c.resize(1);
        assert_eq!((c.frame(0).x, c.frame(0).y), (CENTER.x, CENTER.y));
    }

    #[test]
    fn lateral_return_does_not_reset_scroll_or_swallow_next_drag() {
        let mut c = VerticalHoneycomb::new();
        c.resize(65);
        c.press_at(CENTER);
        assert!(c.can_click());
        c.drag(Point { x: 130, y: -89 }, 65);
        for _ in 0..3 {
            assert!(!c.tick(65));
        }
        let held = c.frame(8);
        assert!(held.x > CENTER.x && held.x < CENTER.x + LIMIT);
        assert!(!c.tick(65) && !c.can_click());
        c.release();
        assert!(c.moving() && c.tick(65));
        let caught = c.frame(8);
        c.press_at(CENTER);
        assert!(!c.can_click() && !c.tick(65));
        assert_eq!(c.frame(8), caught);
        c.drag(Point { x: -130, y: 0 }, 65);
        assert!(c.frame(8).x < CENTER.x);
        c.release();
        for _ in 0..16 {
            c.tick(65);
        }
        assert!(!c.moving() && !c.can_click());
        let centered = c.frame(8);
        assert_eq!((centered.x, centered.y), (CENTER.x, held.y));
        assert!(centered.diameter >= held.diameter);
        c.press_at(CENTER);
        c.drag(Point { x: 50, y: -10 }, 65);
        assert!(c.cancel() && !c.moving() && !c.can_click());
        assert_eq!(c.frame(8).x, CENTER.x);
    }

    #[test]
    fn inertia_stops_and_only_a_fresh_pull_at_the_top_hands_off() {
        let mut c = VerticalHoneycomb::new();
        c.resize(65);
        c.press_at(Point { x: WIDTH / 2, y: 5 });
        assert!(!c.can_click());
        c.drag(Point { x: 0, y: -40 }, 65);
        c.release();
        assert!(c.tick(65) && c.scroll > 40 * UNIT);
        c.press_at(CENTER);
        assert!(!c.can_click());
        c.drag(Point { x: 0, y: HEIGHT }, 65);
        assert_eq!(c.route(), Route::Cloud);
        c.release();
        c.press_at(CENTER);
        c.drag(Point { x: 1, y: 28 }, 65);
        assert_eq!(c.route(), Route::Vertical);
        assert!(!c.can_click());
        c.cancel();
        c.press_at(CENTER);
        c.drag(Point { x: 25, y: -24 }, 65);
        c.release();
        for _ in 0..60 {
            c.tick(65);
        }
        assert!(!c.moving() && c.scroll > 24 * UNIT && c.shift == 0);
    }
}
