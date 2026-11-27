//! Zephyr-identical packet pacer and anti-shadowban rate limiter

use rand::Rng;
use std::collections::VecDeque;
use std::time::{Duration, Instant};

#[derive(Debug, Clone)]
pub struct PacingConfig {
    pub tile_ms: u64,
    pub inventory_ms: u64,
    pub jitter_ms: u64,
    pub walk_ms: u64,
    pub warp_ms: u64,
    pub chat_ms: u64,
    pub pnb_place_ms: u64,
    pub pnb_punch_ms: u64,
}

impl Default for PacingConfig {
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

pub struct PacketPacer {
    config: PacingConfig,
    history: VecDeque<Instant>,
    max_packets_per_second: usize,
    pause_until: Instant,
    last_tile_action: Instant,
    last_move: Instant,
    last_chat: Instant,
    last_inventory: Instant,
}

impl PacketPacer {
    pub fn new(config: PacingConfig) -> Self {
        let now = Instant::now();
        Self {
            config,
            history: VecDeque::with_capacity(32),
            max_packets_per_second: 10,
            pause_until: now,
            last_tile_action: now,
            last_move: now,
            last_chat: now,
            last_inventory: now,
        }
    }

    pub fn pause(&mut self, duration: Duration) {
        let until = Instant::now() + duration;
        if until > self.pause_until {
            self.pause_until = until;
        }
    }

    pub fn pause_for_onsetpos(&mut self) {
        self.pause(Duration::from_millis(600));
    }

    pub fn jitter_delay(&self, base_ms: u64) -> Duration {
        let mut rng = rand::thread_rng();
        let jitter = if self.config.jitter_ms > 0 {
            rng.gen_range(0..self.config.jitter_ms)
        } else {
            0
        };
        Duration::from_millis(base_ms + jitter)
    }

    pub fn can_send(&mut self) -> bool {
        let now = Instant::now();
        if now < self.pause_until {
            return false;
        }

        // Clean packets older than 1 second
        while let Some(&t) = self.history.front() {
            if now.duration_since(t) > Duration::from_secs(1) {
                self.history.pop_front();
            } else {
                break;
            }
        }

        if self.history.len() >= self.max_packets_per_second {
            return false;
        }

        self.history.push_back(now);
        true
    }

    pub fn check_tile_cooldown(&mut self) -> bool {
        let now = Instant::now();
        if now.duration_since(self.last_tile_action) >= Duration::from_millis(self.config.tile_ms) {
            self.last_tile_action = now;
            true
        } else {
            false
        }
    }

    pub fn check_walk_cooldown(&mut self) -> bool {
        let now = Instant::now();
        if now.duration_since(self.last_move) >= Duration::from_millis(self.config.walk_ms) {
            self.last_move = now;
            true
        } else {
            false
        }
    }
}
