//! AutoClearWorldTask — Row-by-row (y, x) tile clearing matching Zephyr

use super::{AutomationTask, TaskStatus};
use crate::game::World;
use crate::net::{PacketPacer, TankPacket};
use async_trait::async_trait;
use std::collections::HashSet;
use std::time::Duration;

pub struct AutoClearWorldTask {
    status: TaskStatus,
    break_bg: bool,
    skip_tiles: HashSet<(i32, i32)>,
    current_target: Option<(i32, i32)>,
    hits_done: u8,
}

impl AutoClearWorldTask {
    pub fn new(break_bg: bool) -> Self {
        Self {
            status: TaskStatus::Idle,
            break_bg,
            skip_tiles: HashSet::new(),
            current_target: None,
            hits_done: 0,
        }
    }

    pub fn is_unbreakable(&self, fg: u16) -> bool {
        // Bedrock (8), Main Door (6), White Door, Locks
        matches!(fg, 6 | 8 | 242 | 4802 | 9640 | 11550 | 11580)
    }

    /// Zephyr sequential scanning: top to bottom, left to right (y, x)
    pub fn find_next_tile(&self, world: &World) -> Option<(i32, i32)> {
        for y in 0..world.height as i32 {
            for x in 0..world.width as i32 {
                if self.skip_tiles.contains(&(x, y)) {
                    continue;
                }
                if let Some(tile) = world.get_tile(x as usize, y as usize) {
                    if tile.fg != 0 && !self.is_unbreakable(tile.fg) {
                        return Some((x, y));
                    }
                    if self.break_bg && tile.fg == 0 && tile.bg != 0 && tile.bg != 684 {
                        return Some((x, y));
                    }
                }
            }
        }
        None
    }
}

#[async_trait]
impl AutomationTask for AutoClearWorldTask {
    fn name(&self) -> &'static str {
        "AutoClearWorldTask"
    }

    fn status(&self) -> TaskStatus {
        self.status
    }

    async fn start(&mut self) {
        self.status = TaskStatus::Running;
        self.skip_tiles.clear();
        self.current_target = None;
        self.hits_done = 0;
    }

    async fn step(&mut self) {
        if self.status != TaskStatus::Running {
            return;
        }
        // In real execution, sends punch packet via pacer and advances tile
        tokio::time::sleep(Duration::from_millis(150)).await;
    }

    async fn stop(&mut self) {
        self.status = TaskStatus::Idle;
    }
}
