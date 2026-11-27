//! 100x60 tile grid, dropped items, and GrowScan analytics

use serde::{Deserialize, Serialize};
use std::collections::HashMap;

#[derive(Debug, Clone, Copy, Default, Serialize, Deserialize)]
pub struct Tile {
    pub fg: u16,
    pub bg: u16,
    pub flags: u16,
    pub parent_tile: u16,
    pub hits: u8,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct DroppedItem {
    pub uid: u32,
    pub id: u16,
    pub count: u8,
    pub x: f32,
    pub y: f32,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct WorldPlayer {
    pub net_id: i32,
    pub user_id: u32,
    pub name: String,
    pub country: String,
    pub x: f32,
    pub y: f32,
    pub is_mod: bool,
}

#[derive(Debug, Clone, Default, Serialize, Deserialize)]
pub struct GrowScanStats {
    pub total_gems: u32,
    pub dropped_gems: u32,
    pub total_seeds: u32,
    pub ready_trees: u32,
    pub unready_trees: u32,
    pub floating_items: usize,
    pub blocks_count: HashMap<u16, u32>,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct World {
    pub name: String,
    pub width: usize,
    pub height: usize,
    pub tiles: Vec<Tile>,
    pub drops: HashMap<u32, DroppedItem>,
    pub players: HashMap<i32, WorldPlayer>,
    pub weather: u16,
}

impl Default for World {
    fn default() -> Self {
        Self {
            name: String::new(),
            width: 100,
            height: 60,
            tiles: vec![Tile::default(); 100 * 60],
            drops: HashMap::new(),
            players: HashMap::new(),
            weather: 0,
        }
    }
}

impl World {
    pub fn new(name: &str, width: usize, height: usize) -> Self {
        Self {
            name: name.to_uppercase(),
            width,
            height,
            tiles: vec![Tile::default(); width * height],
            drops: HashMap::new(),
            players: HashMap::new(),
            weather: 0,
        }
    }

    #[inline]
    pub fn get_tile(&self, x: usize, y: usize) -> Option<&Tile> {
        if x < self.width && y < self.height {
            Some(&self.tiles[y * self.width + x])
        } else {
            None
        }
    }

    #[inline]
    pub fn get_tile_mut(&mut self, x: usize, y: usize) -> Option<&mut Tile> {
        if x < self.width && y < self.height {
            Some(&mut self.tiles[y * self.width + x])
        } else {
            None
        }
    }

    pub fn is_solid(&self, x: usize, y: usize) -> bool {
        if let Some(t) = self.get_tile(x, y) {
            // Bedrock (8), Main Door (6), White Door (6), Locks (242, etc.)
            t.fg != 0
        } else {
            true
        }
    }

    pub fn compute_growscan(&self) -> GrowScanStats {
        let mut stats = GrowScanStats::default();

        for d in self.drops.values() {
            stats.floating_items += 1;
            if d.id == 112 {
                // Gem item id
                stats.dropped_gems += d.count as u32;
                stats.total_gems += d.count as u32;
            } else if d.id % 2 != 0 {
                // Seeds are usually odd IDs
                stats.total_seeds += d.count as u32;
            }
        }

        for t in &self.tiles {
            if t.fg != 0 {
                *stats.blocks_count.entry(t.fg).or_insert(0) += 1;
            }
        }

        stats
    }
}
