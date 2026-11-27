//! Zephyr Automation Task Trait and Suite

pub mod clear_world;
pub mod farm;
pub mod pnb;
pub mod rotation;

pub use clear_world::*;
pub use farm::*;
pub use pnb::*;
pub use rotation::*;

use async_trait::async_trait;

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum TaskStatus {
    Idle,
    Running,
    Paused,
    Completed,
    Failed,
}

#[async_trait]
pub trait AutomationTask: Send + Sync {
    fn name(&self) -> &'static str;
    fn status(&self) -> TaskStatus;
    async fn start(&mut self);
    async fn step(&mut self);
    async fn stop(&mut self);
}
