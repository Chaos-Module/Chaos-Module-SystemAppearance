// SPDX-License-Identifier: Apache-2.0
//! Recently foregrounded apps and the reversible handoff to the vertical grid.
use crate::honeycomb_layout::{Frame, Point, Route, HEIGHT as H, MAX_ICONS, WIDTH as W};
use crate::vertical_honeycomb::VerticalHoneycomb;

const FULL: i32 = 256;
const R: i32 = W * 34 / 100;
const KEY: i32 = W * 26 / 100;
const NONE: u8 = u8::MAX;
const HIDDEN: Frame = Frame {
    x: 0,
    y: 0,
    diameter: 1,
    visible: false,
};
const SLOTS: [(i32, i32); 6] = [
    (0, 0),
    (0, -100),
    (87, -50),
    (87, 50),
    (-87, 50),
    (-87, -50),
];

pub(crate) struct DynamicHoneycomb {
    ids: [u16; MAX_ICONS],
    recent: [u16; 6],
    slots: [u8; MAX_ICONS],
    count: usize,
    grid: VerticalHoneycomb,
    entry: i32,
    progress: i32,
    target: i32,
    start: i32,
    travel: Point,
    pressed: bool,
    switching: bool,
    clickable: bool,
    key: bool,
    route: Route,
}
impl DynamicHoneycomb {
    pub(crate) const fn new() -> Self {
        Self {
            ids: [0; MAX_ICONS],
            recent: [0; 6],
            slots: [NONE; MAX_ICONS],
            count: 0,
            grid: VerticalHoneycomb::new(),
            entry: FULL,
            progress: 0,
            target: 0,
            start: 0,
            travel: Point { x: 0, y: 0 },
            pressed: false,
            switching: false,
            clickable: false,
            key: false,
            route: Route::Cloud,
        }
    }
    pub(crate) fn identity(&mut self, i: usize, id: u16, count: usize) {
        if i >= count || count > MAX_ICONS {
            return;
        }
        self.ids[i] = id;
        if i + 1 == count {
            self.count = count;
            self.grid.resize(count);
            self.assign();
        }
    }
    fn assign(&mut self) {
        self.slots.fill(NONE);
        let ids = &self.ids[..self.count];
        let mut slot = 0;
        for &id in &self.recent {
            if id == 0 {
                break;
            }
            if let Some(i) = ids.iter().position(|&v| v == id) {
                self.slots[i] = slot;
                slot += 1;
            }
        }
        // Until six apps have been used, fill holes in native launcher order.
        for i in 0..self.count {
            if slot == 6 {
                break;
            }
            if self.slots[i] == NONE && (ids[i] == 0 || !ids[..i].contains(&ids[i])) {
                self.slots[i] = slot;
                slot += 1;
            }
        }
    }
    pub(crate) fn foreground(&mut self, id: u16) -> bool {
        if matches!(id, 0 | 16 | 0xffff) || !self.ids[..self.count].contains(&id) {
            return false;
        }
        let n = self.recent.iter().position(|&v| v == id).unwrap_or(5);
        self.recent[..=n].rotate_right(1);
        self.recent[0] = id;
        self.assign();
        self.home();
        true
    }
    fn home(&mut self) {
        self.progress = 0;
        self.target = 0;
        self.cancel();
        self.grid = VerticalHoneycomb::new();
        self.grid.resize(self.count);
    }
    pub(crate) fn present(&mut self, top: i32) -> Frame {
        let depth = top.clamp(0, H);
        if depth == H && self.progress != 0 {
            self.home();
        }
        self.entry = FULL - depth * FULL / H;
        let t = self.progress;
        if t >= 160 {
            return HIDDEN;
        }
        let grow = if t < 96 {
            FULL + t / 2
        } else {
            304 * (160 - t) / 64
        };
        let d = KEY * grow / FULL * (self.entry * 2 - FULL).clamp(0, FULL) / FULL;
        Frame {
            x: W / 2,
            y: H / 2 + R,
            diameter: d.max(1),
            visible: d >= 18,
        }
    }
    pub(crate) fn frame(&self, index: usize) -> Frame {
        if index >= self.count {
            return HIDDEN;
        }
        let t = self.progress;
        if t >= 112 {
            let mut f = self.grid.frame(index);
            if t == FULL || !f.visible {
                return f;
            }
            // Expand the all-apps grid from the fixed key without duplicating
            // a native app or changing its event target during the handoff.
            let k = (t - 112) * FULL / (FULL - 112);
            f.x = W / 2 + (f.x - W / 2) * k / FULL;
            f.y = H / 2 + R + (f.y - H / 2 - R) * k / FULL;
            f.diameter = (f.diameter * k / FULL).max(1);
            f.visible = f.diameter >= 4;
            return f;
        }
        let Some(&(dx, dy)) = SLOTS.get(self.slots[index] as usize) else {
            return HIDDEN;
        };
        // Parent motion already translates the entire launcher. Stagger the
        // orbital contraction by row, tied to that real movement, not a timer.
        let enter = (self.entry * 3 / 2 - (dy + 100) / 2).clamp(0, FULL);
        let spread = R + R * (FULL - enter) / (2 * FULL);
        let d = if self.slots[index] == 0 {
            W * 30 / 100
        } else {
            KEY
        };
        let size = d * enter / FULL * (112 - t) / 112;
        Frame {
            x: W / 2 + dx * spread / 100,
            y: H / 2 + dy * spread / 100 - t * H / 256,
            diameter: size.max(1),
            visible: size >= 4,
        }
    }
    pub(crate) fn press_at(&mut self, p: Point) {
        self.travel = Point::default();
        self.route = Route::Cloud;
        self.pressed = true;
        self.start = self.progress;
        self.switching = self.progress != self.target;
        self.clickable = !self.switching && self.entry == FULL;
        self.key = self.clickable
            && self.progress == 0
            && (p.x - W / 2).abs() <= KEY / 2
            && (p.y - H / 2 - R).abs() <= KEY / 2
            && (p.x - W / 2).pow(2) + (p.y - H / 2 - R).pow(2) <= (KEY / 2).pow(2);
        if self.progress == FULL && !self.switching {
            self.grid.press_at(p);
        }
    }
    pub(crate) fn drag(&mut self, d: Point, count: usize) -> bool {
        if !self.pressed || self.route != Route::Cloud {
            return false;
        }
        self.travel.x = (self.travel.x + d.x.clamp(-W, W)).clamp(-W, W);
        self.travel.y = (self.travel.y + d.y.clamp(-H, H)).clamp(-H, H);
        let Point { x, y } = self.travel;
        if x.abs() + y.abs() >= 10 {
            self.clickable = false;
            self.key = false;
        }
        if !self.switching {
            if self.start == FULL {
                let changed = self.grid.drag(d, count);
                if self.grid.route() != Route::Vertical {
                    return changed;
                }
                self.grid.cancel();
            } else {
                if y.abs() < 10 || y.abs() <= x.abs() {
                    return false;
                }
                if y > 0 {
                    if y >= 24 {
                        self.route = Route::Vertical;
                    }
                    return false;
                }
            }
            self.switching = true;
        }
        let old = self.progress;
        self.progress = (self.start - y * FULL / (H / 2)).clamp(0, FULL);
        old != self.progress
    }
    pub(crate) fn release(&mut self) {
        if !self.pressed {
            return;
        }
        self.pressed = false;
        if self.switching {
            self.target = if self.progress >= FULL / 2 { FULL } else { 0 };
            self.switching = false;
        } else if self.key {
            self.target = FULL;
            self.clickable = false;
        } else if self.progress == FULL {
            self.grid.release();
        }
        self.key = false;
    }
    pub(crate) fn cancel(&mut self) -> bool {
        let changed = self.grid.cancel() || self.progress != self.target;
        self.progress = self.target;
        self.pressed = false;
        self.key = false;
        self.clickable = false;
        self.switching = false;
        self.route = Route::Cloud;
        changed
    }
    pub(crate) fn tick(&mut self, count: usize) -> bool {
        if !self.pressed && self.progress != self.target {
            let delta = self.target - self.progress;
            let step = (delta.abs() / 4).clamp(4, 20).min(delta.abs());
            self.progress += delta.signum() * step;
            return true;
        }
        self.progress == FULL && !self.switching && self.grid.tick(count)
    }
    pub(crate) fn moving(&self) -> bool {
        self.pressed || self.progress != self.target || self.grid.moving()
    }
    pub(crate) fn can_click(&self) -> bool {
        self.clickable
            && !self.key
            && !self.switching
            && (self.progress == 0 || self.grid.can_click())
    }
    pub(crate) fn route(&self) -> Route {
        self.route
    }
}
#[cfg(test)]
mod tests {
    use super::*;
    const CENTER: Point = Point { x: W / 2, y: H / 2 };
    fn fixture(n: usize) -> DynamicHoneycomb {
        let mut m = DynamicHoneycomb::new();
        for i in 0..n {
            m.identity(i, 100 + i as u16, n);
        }
        m
    }
    fn settle(m: &mut DynamicHoneycomb) {
        m.release();
        for _ in 0..30 {
            m.tick(m.count);
        }
        assert!(!m.moving());
    }
    #[test]
    fn active_ids_reorder_without_losing_native_identity() {
        let mut m = fixture(39);
        assert!(!m.foreground(16) && !m.foreground(200));
        for id in [111, 122, 111] {
            assert!(m.foreground(id));
        }
        assert_eq!((m.slots[11], m.slots[22], m.slots[0]), (0, 1, 2));
        for (i, id) in [101, 111, 103, 104].into_iter().enumerate() {
            m.identity(i, id, 4);
        }
        assert_eq!(m.slots[..4], [1, 0, 2, 3]);
        assert!(!m.frame(11).visible);
    }
    #[test]
    fn recent_and_key_are_separate_and_fit() {
        for n in [0, 1, 5, 6, 7, 8, 39, 128] {
            let mut m = fixture(n);
            let key = m.present(0);
            let mut frames = vec![key];
            for f in (0..n).map(|i| m.frame(i)).filter(|f| f.visible) {
                assert!(f.x.min(W - f.x) >= f.diameter / 2 && f.y.min(H - f.y) >= f.diameter / 2);
                for other in &frames {
                    assert!(
                        4 * ((f.x - other.x).pow(2) + (f.y - other.y).pow(2))
                            > (f.diameter + other.diameter).pow(2)
                    );
                }
                frames.push(f);
            }
            assert_eq!(frames.len(), 1 + n.min(6));
            assert!(!m.present(H).visible && !m.frame(0).visible);
            m.present(H / 2);
            let mid = m.frame(0);
            m.tick(n);
            assert_eq!(m.frame(0), mid);
            assert_eq!(m.present(0), key);
        }
    }
    #[test]
    fn tap_and_swipe_share_one_grid_and_downward_pulls_exit_one_level() {
        let mut a = fixture(39);
        let mut b = fixture(39);
        let key = a.present(0);
        a.press_at(Point { x: key.x, y: key.y });
        assert!(!a.can_click());
        settle(&mut a);
        b.press_at(CENTER);
        b.drag(Point { x: 0, y: -H / 2 }, 39);
        settle(&mut b);
        assert_eq!(a.progress, FULL);
        assert!(!a.present(0).visible);
        for i in 0..39 {
            assert_eq!(a.frame(i), b.frame(i));
            assert_eq!(a.frame(i), a.grid.frame(i));
        }
        a.press_at(CENTER);
        a.drag(Point { x: 0, y: H }, 39);
        assert_eq!(a.route(), Route::Cloud);
        settle(&mut a);
        assert_eq!(a.present(0), key);
        a.press_at(CENTER);
        a.drag(Point { x: 0, y: 36 }, 39);
        assert_eq!(a.route(), Route::Vertical);
    }
    #[test]
    fn hold_reverse_cancel_and_interrupt_never_launch() {
        let mut m = fixture(39);
        let first = m.frame(0);
        m.press_at(CENTER);
        m.drag(Point { x: 0, y: -60 }, 39);
        let half = m.frame(0);
        assert_ne!(half, first);
        for _ in 0..10 {
            assert!(!m.tick(39));
            assert_eq!(m.frame(0), half);
        }
        m.drag(Point { x: 0, y: 60 }, 39);
        settle(&mut m);
        assert_eq!(m.frame(0), first);
        assert!(!m.can_click());
        m.press_at(CENTER);
        m.drag(Point { x: 0, y: -170 }, 39);
        m.release();
        m.tick(39);
        m.press_at(CENTER);
        assert!(!m.can_click());
        m.cancel();
        assert!(!m.moving());
        m.present(H);
        assert!(m.present(0).visible);
        assert_eq!(m.frame(0), first);
    }
}
