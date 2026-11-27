//! Pure in-memory FFI interface for C++ GUI (Zero socket, zero HTTP, zero IP)

use crate::game::{Tile, World};
use crate::net::{cleanup_enet, init_enet, PacingConfig, PacketPacer};
use std::ffi::{c_char, CStr};
use std::sync::Mutex;

#[repr(C)]
#[derive(Debug, Clone, Copy, Default)]
pub struct CWorldTile {
    pub fg: u16,
    pub bg: u16,
    pub flags: u16,
}

#[repr(C)]
#[derive(Debug, Clone, Copy)]
pub struct CInventoryItem {
    pub id: u16,
    pub count: u8,
    pub is_equipped: bool,
    pub name: [u8; 32],
}

impl Default for CInventoryItem {
    fn default() -> Self {
        Self {
            id: 0,
            count: 0,
            is_equipped: false,
            name: [0u8; 32],
        }
    }
}

#[repr(C)]
#[derive(Debug, Clone, Copy)]
pub struct CBotInfo {
    pub name: [u8; 32],
    pub world: [u8; 32],
    pub status: [u8; 16],
    pub x: f32,
    pub y: f32,
    pub gems: u32,
    pub level: u32,
    pub ping_ms: u32,
    pub inventory_count: u32,
    pub players_count: u32,
}

impl Default for CBotInfo {
    fn default() -> Self {
        Self {
            name: [0u8; 32],
            world: [0u8; 32],
            status: [0u8; 16],
            x: 0.0,
            y: 0.0,
            gems: 0,
            level: 1,
            ping_ms: 0,
            inventory_count: 0,
            players_count: 0,
        }
    }
}

pub struct BotInstance {
    pub name: String,
    pub world: World,
    pub status: String,
    pub x: f32,
    pub y: f32,
    pub gems: u32,
    pub level: u32,
    pub ping_ms: u32,
    pub pacer: PacketPacer,
    pub inventory: Vec<CInventoryItem>,
    pub active_task: u32,
}

static ENGINE_STATE: Mutex<Option<Vec<BotInstance>>> = Mutex::new(None);

fn copy_to_c_buf(src: &str, dst: &mut [u8]) {
    let bytes = src.as_bytes();
    let len = bytes.len().min(dst.len() - 1);
    dst[..len].copy_from_slice(&bytes[..len]);
    dst[len] = 0;
}

#[no_mangle]
pub extern "C" fn zephyr_init() -> bool {
    let mut state = ENGINE_STATE.lock().unwrap();
    if state.is_some() {
        return true;
    }

    if !init_enet() {
        return false;
    }

    let mut bots = Vec::new();
    let mut sample_bot = BotInstance {
        name: "IsanLucu".to_string(),
        world: World::new("ISANHUJI", 100, 60),
        status: "In World".to_string(),
        x: 39.0,
        y: 53.0,
        gems: 141,
        level: 4,
        ping_ms: 120,
        pacer: PacketPacer::new(PacingConfig::default()),
        inventory: Vec::new(),
        active_task: 0,
    };

    let mut fist = CInventoryItem {
        id: 18,
        count: 1,
        is_equipped: true,
        name: [0u8; 32],
    };
    copy_to_c_buf("Fist", &mut fist.name);
    sample_bot.inventory.push(fist);

    let mut wrench = CInventoryItem {
        id: 32,
        count: 1,
        is_equipped: false,
        name: [0u8; 32],
    };
    copy_to_c_buf("Wrench", &mut wrench.name);
    sample_bot.inventory.push(wrench);

    bots.push(sample_bot);
    *state = Some(bots);
    true
}

#[no_mangle]
pub extern "C" fn zephyr_cleanup() {
    let mut state = ENGINE_STATE.lock().unwrap();
    *state = None;
    cleanup_enet();
}

#[no_mangle]
pub extern "C" fn zephyr_bot_count() -> usize {
    let state = ENGINE_STATE.lock().unwrap();
    state.as_ref().map(|b| b.len()).unwrap_or(0)
}

#[no_mangle]
pub extern "C" fn zephyr_get_bot_info(index: usize, out: *mut CBotInfo) -> bool {
    if out.is_null() {
        return false;
    }
    let state = ENGINE_STATE.lock().unwrap();
    if let Some(bots) = state.as_ref() {
        if let Some(bot) = bots.get(index) {
            let mut info = CBotInfo::default();
            copy_to_c_buf(&bot.name, &mut info.name);
            copy_to_c_buf(&bot.world.name, &mut info.world);
            copy_to_c_buf(&bot.status, &mut info.status);
            info.x = bot.x;
            info.y = bot.y;
            info.gems = bot.gems;
            info.level = bot.level;
            info.ping_ms = bot.ping_ms;
            info.inventory_count = bot.inventory.len() as u32;
            info.players_count = bot.world.players.len() as u32;
            unsafe {
                *out = info;
            }
            return true;
        }
    }
    false
}

#[no_mangle]
pub extern "C" fn zephyr_bot_warp(index: usize, world_name: *const c_char) -> bool {
    if world_name.is_null() {
        return false;
    }
    let c_str = unsafe { CStr::from_ptr(world_name) };
    let Ok(target) = c_str.to_str() else {
        return false;
    };

    let mut state = ENGINE_STATE.lock().unwrap();
    if let Some(bots) = state.as_mut() {
        if let Some(bot) = bots.get_mut(index) {
            bot.world.name = target.to_uppercase();
            return true;
        }
    }
    false
}

#[no_mangle]
pub extern "C" fn zephyr_bot_chat(index: usize, message: *const c_char) -> bool {
    if message.is_null() {
        return false;
    }
    let c_str = unsafe { CStr::from_ptr(message) };
    let Ok(_msg) = c_str.to_str() else {
        return false;
    };

    let state = ENGINE_STATE.lock().unwrap();
    state
        .as_ref()
        .map(|b| b.get(index).is_some())
        .unwrap_or(false)
}

#[no_mangle]
pub extern "C" fn zephyr_bot_get_tiles(index: usize) -> *const Tile {
    let state = ENGINE_STATE.lock().unwrap();
    if let Some(bots) = state.as_ref() {
        if let Some(bot) = bots.get(index) {
            return bot.world.tiles.as_ptr();
        }
    }
    std::ptr::null()
}

#[no_mangle]
pub extern "C" fn zephyr_task_start(index: usize, task_id: u32) -> bool {
    let mut state = ENGINE_STATE.lock().unwrap();
    if let Some(bots) = state.as_mut() {
        if let Some(bot) = bots.get_mut(index) {
            bot.active_task = task_id;
            return true;
        }
    }
    false
}

#[no_mangle]
pub extern "C" fn zephyr_task_stop(index: usize) -> bool {
    let mut state = ENGINE_STATE.lock().unwrap();
    if let Some(bots) = state.as_mut() {
        if let Some(bot) = bots.get_mut(index) {
            bot.active_task = 0;
            return true;
        }
    }
    false
}
