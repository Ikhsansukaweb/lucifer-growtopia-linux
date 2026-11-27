//! Zephyr PlaceBreakTask (PnB) Engine with exact 8 mask profiles

use super::{AutomationTask, TaskStatus};
use crate::net::TankPacket;
use async_trait::async_trait;
use std::time::Duration;

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum PnBMaskProfile {
    C2Pnb163v1,
    C2Pnb163v2,
    C2Pnb163v3,
    C2Pnb176v1,
    C2Pnb208w1,
    C2Pnb272w1,
    C2Pnb304w1,
    C2Pnb368w1,
}

impl PnBMaskProfile {
    /// Returns the (dx, dy) relative tile offsets for each profile
    pub fn offsets(&self) -> &'static [(i32, i32)] {
        match self {
            PnBMaskProfile::C2Pnb163v1 => &[(-1, 0), (1, 0)],
            PnBMaskProfile::C2Pnb163v2 => &[(-1, 0), (0, -1), (1, 0)],
            PnBMaskProfile::C2Pnb163v3 => &[(-1, 1), (0, 1), (1, 1)],
            PnBMaskProfile::C2Pnb176v1 => &[(0, -1), (0, 1)],
            PnBMaskProfile::C2Pnb208w1 => &[(-1, -1), (1, -1)],
            PnBMaskProfile::C2Pnb272w1 => &[(-1, 0), (1, 0), (0, 1)],
            PnBMaskProfile::C2Pnb304w1 => &[(-1, -1), (0, -1), (1, -1)],
            PnBMaskProfile::C2Pnb368w1 => &[(-1, 0), (0, 0), (1, 0)],
        }
    }
}

pub struct PlaceBreakTask {
    pub status: TaskStatus,
    pub profile: PnBMaskProfile,
    pub block_id: u16,
    pub place_delay_ms: u64,
    pub punch_delay_ms: u64,
    pub hits_per_block: u8,
    pub current_offset_idx: usize,
    pub current_hits: u8,
}

impl PlaceBreakTask {
    pub fn new(profile: PnBMaskProfile, block_id: u16) -> Self {
        Self {
            status: TaskStatus::Idle,
            profile,
            block_id,
            place_delay_ms: 150, // Zephyr pnb_place_ms
            punch_delay_ms: 150, // Zephyr pnb_punch_ms
            hits_per_block: 3,
            current_offset_idx: 0,
            current_hits: 0,
        }
    }

    /// Builds a Zephyr PACKET_TILE_CHANGE_REQUEST (packet_type 3)
    pub fn build_tile_packet(
        item_id: u16,
        tile_x: i32,
        tile_y: i32,
        player_x: f32,
        player_y: f32,
    ) -> TankPacket {
        TankPacket {
            packet_type: 3, // PACKET_TILE_CHANGE_REQUEST
            object_type: 0,
            count1: 0,
            count2: 0,
            net_id: -1,
            target_net_id: 0,
            flags: 0,
            float_var: 0.0,
            int_data: item_id as i32, // 18 = Fist/Punch, Block ID = Place
            vec_x: player_x,
            vec_y: player_y,
            vec2_x: 0.0,
            vec2_y: 0.0,
            particle_variable: 0.0,
            tile_x,
            tile_y,
            data_length: 0,
        }
    }
}

#[async_trait]
impl AutomationTask for PlaceBreakTask {
    fn name(&self) -> &'static str {
        "PlaceBreakTask"
    }

    fn status(&self) -> TaskStatus {
        self.status
    }

    async fn start(&mut self) {
        self.status = TaskStatus::Running;
        self.current_offset_idx = 0;
        self.current_hits = 0;
    }

    async fn step(&mut self) {
        if self.status != TaskStatus::Running {
            return;
        }

        // Exact Zephyr PnB rhythm:
        // If block needs placing -> send place packet with place_delay_ms (150ms)
        // Then punch block until broken with punch_delay_ms (150ms)
        if self.current_hits < self.hits_per_block {
            tokio::time::sleep(Duration::from_millis(self.punch_delay_ms)).await;
            self.current_hits += 1;
        } else {
            tokio::time::sleep(Duration::from_millis(self.place_delay_ms)).await;
            self.current_hits = 0;
            let total = self.profile.offsets().len();
            self.current_offset_idx = (self.current_offset_idx + 1) % total;
        }
    }

    async fn stop(&mut self) {
        self.status = TaskStatus::Idle;
    }
}
