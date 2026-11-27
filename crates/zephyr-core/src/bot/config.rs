//! Bot configuration matching Zephyr v1.0.5 bots.json exactly

use serde::{Deserialize, Serialize};

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct PacingConfigJson {
    pub tile_ms: u64,
    pub inventory_ms: u64,
    pub jitter_ms: u64,
    pub walk_ms: u64,
    pub warp_ms: u64,
    pub chat_ms: u64,
    pub pnb_place_ms: u64,
    pub pnb_punch_ms: u64,
}

impl Default for PacingConfigJson {
    fn default() -> Self {
        Self {
            tile_ms: 150,
            inventory_ms: 300,
            jitter_ms: 250,
            walk_ms: 500,
            warp_ms: 3000,
            chat_ms: 900,
            pnb_place_ms: 150,
            pnb_punch_ms: 150,
        }
    }
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct AutoFarmConfig {
    pub auto_collect: bool,
    pub collect_blacklist: Vec<u16>,
    pub ignore_essences: bool,
    pub ignore_gems: bool,
}

impl Default for AutoFarmConfig {
    fn default() -> Self {
        Self {
            auto_collect: false,
            collect_blacklist: Vec::new(),
            ignore_essences: false,
            ignore_gems: false,
        }
    }
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct RotationConfig {
    pub rotation_worlds: Vec<String>,
    pub rotation_farm_seconds: u64,
    pub rotation_home_world: String,
    pub rotation_home_seconds: u64,
    pub rotation_pnb_in_home: bool,
    pub rotation_ignore_plant: bool,
    pub rotation_gem_limit: u32,
    pub rotation_rest_seconds: u64,
    pub rotation_seed_storage_world: String,
    pub rotation_seed_storage_threshold: u32,
    pub rotation_seed_id: u16,
    pub rotation_block_id: u16,
}

impl Default for RotationConfig {
    fn default() -> Self {
        Self {
            rotation_worlds: Vec::new(),
            rotation_farm_seconds: 120,
            rotation_home_world: String::new(),
            rotation_home_seconds: 30,
            rotation_pnb_in_home: true,
            rotation_ignore_plant: false,
            rotation_gem_limit: 0,
            rotation_rest_seconds: 0,
            rotation_seed_storage_world: String::new(),
            rotation_seed_storage_threshold: 0,
            rotation_seed_id: 0,
            rotation_block_id: 0,
        }
    }
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct BotConfig {
    pub name: String,
    pub username: String,
    pub world: String,
    #[serde(default)]
    pub auto_reconnect: bool,
    #[serde(default = "default_reconnect_delay")]
    pub auto_reconnect_delay_seconds: u64,
    #[serde(default)]
    pub auto_accept_lock_access: bool,
    #[serde(default)]
    pub auto_enter_portal: bool,
    #[serde(default)]
    pub auto_leave_on_mod: bool,
    #[serde(default)]
    pub auto_tutorial: bool,
    #[serde(default)]
    pub start_paused: bool,
    #[serde(default = "default_collect_range")]
    pub collect_range_tiles: u8,
    #[serde(default)]
    pub pacing: PacingConfigJson,
    #[serde(default)]
    pub auto_farm: AutoFarmConfig,
    #[serde(default)]
    pub rotation: RotationConfig,
}

fn default_reconnect_delay() -> u64 {
    10
}
fn default_collect_range() -> u8 {
    5
}

impl Default for BotConfig {
    fn default() -> Self {
        Self {
            name: "NewBot".to_string(),
            username: "NewBot".to_string(),
            world: "START".to_string(),
            auto_reconnect: true,
            auto_reconnect_delay_seconds: 10,
            auto_accept_lock_access: false,
            auto_enter_portal: false,
            auto_leave_on_mod: false,
            auto_tutorial: false,
            start_paused: false,
            collect_range_tiles: 5,
            pacing: PacingConfigJson::default(),
            auto_farm: AutoFarmConfig::default(),
            rotation: RotationConfig::default(),
        }
    }
}
