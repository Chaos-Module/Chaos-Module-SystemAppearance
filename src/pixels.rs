// SPDX-License-Identifier: Apache-2.0
// Original Chaos authors. Reused by permission from WenHuaYiYang/Chaos-Module
// at b2dcd6b9315552d5becce52a2181cc322f8f9a51, supervisor/src/background_pixels.rs (BlurJob with adjustable radius).
//! 通透背景的独立像素处理，不借用或保存系统快照缓冲。

pub const SOURCE_WIDTH: usize = 336;
pub const SOURCE_HEIGHT: usize = 480;
pub const WIDTH: usize = SOURCE_WIDTH / 4;
pub const HEIGHT: usize = SOURCE_HEIGHT / 4;
pub const CHANNELS: usize = 3;
pub const PIXEL_BYTES: usize = WIDTH * HEIGHT * CHANNELS;
pub const FULL_BYTES: usize = SOURCE_WIDTH * SOURCE_HEIGHT * CHANNELS;
pub const SCRATCH_BYTES: usize = HEIGHT * CHANNELS;
pub const MAX_BATCH_LINES: usize = 16;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum PixelError {
    Dimensions,
    Stride,
    Source,
    Destination,
    Scratch,
}

/// 分批模糊只记录进度，不保存系统快照或像素指针。
pub struct BlurJob {
    phase: u8,
    line: usize,
}

impl BlurJob {
    pub const fn new() -> Self {
        Self { phase: 0, line: 0 }
    }

    pub fn is_done(&self) -> bool {
        self.phase == 4
    }

    /// 每次最多处理固定数量的行或列，交给已有 UI 调度消费。
    /// 失败不改变像素或进度；零预算不推进，完成后可重复调用。
    pub fn step(
        &mut self,
        destination: &mut [u8],
        scratch: &mut [u8],
        budget: usize,
        radius:isize,
    ) -> Result<usize, PixelError> {
        if destination.len() < PIXEL_BYTES {
            return Err(PixelError::Destination);
        }
        if scratch.len() < SCRATCH_BYTES {
            return Err(PixelError::Scratch);
        }
        let radius=radius.clamp(1,10);
        let mut processed = 0;
        while processed < budget.min(MAX_BATCH_LINES) && !self.is_done() {
            if self.phase & 1 == 0 {
                let y = self.line;
                for x in 0..WIDTH {
                    for channel in 0..CHANNELS {
                        scratch[x * CHANNELS + channel] =
                            destination[(y * WIDTH + x) * CHANNELS + channel];
                    }
                }
                for x in 0..WIDTH {
                    for channel in 0..CHANNELS {
                        let mut sum = 0u32;
                        for offset in -radius..=radius {
                            let at = (x as isize + offset).clamp(0, WIDTH as isize - 1) as usize;
                            sum += scratch[at * CHANNELS + channel] as u32;
                        }
                        destination[(y * WIDTH + x) * CHANNELS + channel] = (sum / (2*radius as u32+1)) as u8;
                    }
                }
            } else {
                let x = self.line;
                for y in 0..HEIGHT {
                    for channel in 0..CHANNELS {
                        scratch[y * CHANNELS + channel] =
                            destination[(y * WIDTH + x) * CHANNELS + channel];
                    }
                }
                for y in 0..HEIGHT {
                    for channel in 0..CHANNELS {
                        let mut sum = 0u32;
                        for offset in -radius..=radius {
                            let at = (y as isize + offset).clamp(0, HEIGHT as isize - 1) as usize;
                            sum += scratch[at * CHANNELS + channel] as u32;
                        }
                        destination[(y * WIDTH + x) * CHANNELS + channel] = (sum / (2*radius as u32+1)) as u8;
                    }
                }
            }
            processed += 1;
            self.line += 1;
            let end = if self.phase & 1 == 0 { HEIGHT } else { WIDTH };
            if self.line == end {
                self.line = 0;
                self.phase += 1;
            }
        }
        Ok(processed)
    }
}
