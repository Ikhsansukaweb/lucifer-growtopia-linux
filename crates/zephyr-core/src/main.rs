//! Zephyr Core in-memory verification runner

use zephyr_core::ffi::*;

fn main() {
    println!("Initializing Zephyr Core (pure in-memory)...");
    if !zephyr_init() {
        eprintln!("Failed to initialize Zephyr Core!");
        std::process::exit(1);
    }

    let count = zephyr_bot_count();
    println!("Bot count in RAM: {}", count);

    let mut info = CBotInfo::default();
    if zephyr_get_bot_info(0, &mut info) {
        let name = std::str::from_utf8(&info.name)
            .unwrap_or("")
            .trim_matches('\0');
        let world = std::str::from_utf8(&info.world)
            .unwrap_or("")
            .trim_matches('\0');
        let status = std::str::from_utf8(&info.status)
            .unwrap_or("")
            .trim_matches('\0');
        println!("Bot 0: {} in world {} (status: {})", name, world, status);
        println!("Position: ({}, {}), Gems: {}", info.x, info.y, info.gems);
    }

    zephyr_cleanup();
    println!("Zephyr Core verified cleanly in RAM.");
}
