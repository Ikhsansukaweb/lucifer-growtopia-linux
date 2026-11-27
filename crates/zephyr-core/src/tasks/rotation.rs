//! FarmRotationTask & WorldRotationTask — multi-world cycling engine

use super::{AutomationTask, TaskStatus};
use async_trait::async_trait;
use std::time::{Duration, Instant};

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum RotationPhase {
    Farm,
    HomePnB,
    SeedStorage,
    Resting,
}

pub struct WorldRotationTask {
    status: TaskStatus,
    worlds: Vec<String>,
    current_world_idx: usize,
    home_world: String,
    seed_storage_world: String,
    phase: RotationPhase,
    farm_duration: Duration,
    phase_start: Instant,
    gem_limit: u32,
    current_gems: u32,
}

impl WorldRotationTask {
    pub fn new(worlds: Vec<String>, home_world: String, seed_storage: String) -> Self {
        Self {
            status: TaskStatus::Idle,
            worlds,
            current_world_idx: 0,
            home_world,
            seed_storage_world: seed_storage,
            phase: RotationPhase::Farm,
            farm_duration: Duration::from_secs(120),
            phase_start: Instant::now(),
            gem_limit: 0,
            current_gems: 0,
        }
    }

    pub fn current_world(&self) -> Option<&String> {
        match self.phase {
            RotationPhase::Farm => self.worlds.get(self.current_world_idx),
            RotationPhase::HomePnB => Some(&self.home_world),
            RotationPhase::SeedStorage => Some(&self.seed_storage_world),
            RotationPhase::Resting => None,
        }
    }

    pub fn advance_phase(&mut self) {
        self.phase = match self.phase {
            RotationPhase::Farm => {
                if !self.home_world.is_empty() {
                    RotationPhase::HomePnB
                } else if !self.seed_storage_world.is_empty() {
                    RotationPhase::SeedStorage
                } else {
                    self.current_world_idx = (self.current_world_idx + 1) % self.worlds.len().max(1);
                    RotationPhase::Farm
                }
            }
            RotationPhase::HomePnB => {
                if !self.seed_storage_world.is_empty() {
                    RotationPhase::SeedStorage
                } else {
                    self.current_world_idx = (self.current_world_idx + 1) % self.worlds.len().max(1);
                    RotationPhase::Farm
                }
            }
            RotationPhase::SeedStorage => {
                self.current_world_idx = (self.current_world_idx + 1) % self.worlds.len().max(1);
                RotationPhase::Farm
            }
            RotationPhase::Resting => RotationPhase::Farm,
        };
        self.phase_start = Instant::now();
    }
}

#[async_trait]
impl AutomationTask for WorldRotationTask {
    fn name(&self) -> &'static str {
        "WorldRotationTask"
    }

    fn status(&self) -> TaskStatus {
        self.status
    }

    async fn start(&mut self) {
        self.status = TaskStatus::Running;
        self.phase = RotationPhase::Farm;
        self.phase_start = Instant::now();
    }

    async fn step(&mut self) {
        if self.status != TaskStatus::Running {
            return;
        }

        // If time expired for current farm world, advance to next phase
        if self.phase == RotationPhase::Farm && self.phase_start.elapsed() >= self.farm_duration {
            self.advance_phase();
        }

        tokio::time::sleep(Duration::from_millis(100)).await;
    }

    async fn stop(&mut self) {
        self.status = TaskStatus::Idle;
    }
}
