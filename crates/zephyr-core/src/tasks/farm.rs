//! AutoFarmTask & PlantHarvestTask

use super::{AutomationTask, TaskStatus};
use crate::game::World;
use async_trait::async_trait;
use std::collections::HashSet;
use std::time::Duration;

pub struct AutoFarmTask {
    status: TaskStatus,
    target_seed: u16,
    auto_collect: bool,
    ignore_gems: bool,
    ignore_essences: bool,
    blacklist: HashSet<u16>,
}

impl AutoFarmTask {
    pub fn new(target_seed: u16, auto_collect: bool) -> Self {
        Self {
            status: TaskStatus::Idle,
            target_seed,
            auto_collect,
            ignore_gems: false,
            ignore_essences: false,
            blacklist: HashSet::new(),
        }
    }

    pub fn find_ready_tree(&self, world: &World) -> Option<(i32, i32)> {
        for y in 0..world.height as i32 {
            for x in 0..world.width as i32 {
                if let Some(tile) = world.get_tile(x as usize, y as usize) {
                    if tile.fg == self.target_seed {
                        // In GT, seed tile indicates planted tree; flags indicate fruit maturity
                        return Some((x, y));
                    }
                }
            }
        }
        None
    }
}

#[async_trait]
impl AutomationTask for AutoFarmTask {
    fn name(&self) -> &'static str {
        "AutoFarmTask"
    }

    fn status(&self) -> TaskStatus {
        self.status
    }

    async fn start(&mut self) {
        self.status = TaskStatus::Running;
    }

    async fn step(&mut self) {
        if self.status != TaskStatus::Running {
            return;
        }
        tokio::time::sleep(Duration::from_millis(150)).await;
    }

    async fn stop(&mut self) {
        self.status = TaskStatus::Idle;
    }
}
