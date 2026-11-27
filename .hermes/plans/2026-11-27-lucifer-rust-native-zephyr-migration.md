# Zephyr Native Architecture Implementation Plan (Rust Core + C++ UI)

> **For Hermes:** Pure ground-up rewrite based on reverse-engineered Zephyr v1.0.5 binary and `bots.json`. Discard all legacy Python Lucifer Linux code.

**Goal:** Build a 100% native clone of Zephyr v1.0.5 with a high-performance **Rust** engine (`zephyr-core`) and a native **C++** desktop frontend (`zephyr-ui`), mirroring Zephyr's exact class hierarchy, event bus, packet pacing, and 16 automation tasks.

**Tech Stack:**
- **Core Engine (Rust):** `tokio`, native ENet UDP protocol, `serde_json`, `mlua` (embedded Lua 5.4), Unix Domain Socket IPC.
- **Desktop Client (C++):** Modern C++17, GTK+ 3.0 / Adwaita Dark, Cairo 2D map renderer, POSIX IPC client.
- **Specification Source:** Reverse-engineered MSVC RTTI symbols & `bots.json` schema from Zephyr v1.0.5.

---

## 1. Zephyr Architecture Blueprint (Exact Parity)

```
                       [ zephyr-ui (C++ Desktop) ]
                                    │
                         Unix Domain Socket IPC
                        (/tmp/zephyr_ipc.sock)
                                    │
                                    ▼
                      [ zephyr-core (Rust Engine) ]
   ┌──────────────────────────────┬──────────────────────────────┐
   ▼                              ▼                              ▼
[ zephyr::net ]            [ zephyr::core ]               [ zephyr::game ]
- EnetSocket               - EventBus                     - World (100x60 grid)
- LoginGate (anti-429)     - AppContext                   - ItemDatabase (items.dat v27)
- PacketPacer (10 pkt/s)   - LogSink                      - A* Pathfinder
- Tcp/TlsSocket            - CommandRegistry              - GrowScan Engine
   │                              │                              │
   └──────────────────────────────┴──────────────────────────────┘
                                  │
                                  ▼
                            [ zephyr::bot ]
   ┌─────────────────────────────────────────────────────────────┐
   │ - BotManager & BotConnection                                │
   │ - PresetLibrary & FleetModule                               │
   │ - CollectModule & SpreadModule                              │
   │ - 16 Exact Tasks:                                           │
   │   1. AutoClearWorldTask       9. FactoryTask                │
   │   2. AutoFarmTask            10. MaladyTask                 │
   │   3. DirtFarmTask            11. TutorialTask (FTUE)        │
   │   4. FarmRotationTask        12. AutoBuyWlTask              │
   │   5. WorldRotationTask       13. ChatSpamTask               │
   │   6. PlantHarvestTask        14. WorldSetupTask             │
   │   7. NoTileFarmingTask       15. AutoCollectTask            │
   │   8. PlaceBreakTask          16. AutoFishTask & AutoGeiger  │
   └─────────────────────────────────────────────────────────────┘
                                  │
                                  ▼
                         [ zephyr::scripting ]
   - LuaManager (Lua 5.4 runtime)
   - HTTP GET/POST, Discord webhook, event bindings
```

---

## 2. Configuration & Parameter Parity (`bots.json`)

```json
{
  "pacing": {
    "tile_ms": 150,
    "inventory_ms": 300,
    "jitter_ms": 250,
    "walk_ms": 500,
    "warp_ms": 3000,
    "chat_ms": 900,
    "pnb_place_ms": 150,
    "pnb_punch_ms": 150
  },
  "preferences": {
    "auto_reconnect": true,
    "auto_reconnect_delay_seconds": 10,
    "auto_accept_lock_access": false,
    "auto_enter_portal": false,
    "auto_leave_on_mod": false,
    "auto_tutorial": false,
    "start_paused": false,
    "dig_through_blocks": false,
    "collect_range_tiles": 5
  }
}
```

---

## 3. Step-by-Step Implementation Tasks

### Task 1: Scaffolding Pure Rust Workspace (`zephyr-core`)
- **Objective:** Create the clean Cargo workspace without any legacy Python files.
- **Files:**
  - Create: `crates/zephyr-core/Cargo.toml`
  - Create: `crates/zephyr-core/src/main.rs`
  - Create: `crates/zephyr-core/src/lib.rs`
- **Verification:** `cargo build` compiles in < 5 seconds.

### Task 2: Network Layer & ENet Protocol (`zephyr::net`)
- **Objective:** Pure Rust ENet protocol parser: Tank packets, Text packets, Call Function variant lists.
- **Files:**
  - Create: `crates/zephyr-core/src/net/mod.rs`
  - Create: `crates/zephyr-core/src/net/enet.rs`
  - Create: `crates/zephyr-core/src/net/packet.rs`
  - Create: `crates/zephyr-core/src/net/pacer.rs` (10 pkt/s + jitter_ms)
- **Verification:** Unit tests parse real Growtopia capture packets without errors.

### Task 3: Game Engine & Item Database (`zephyr::game`)
- **Objective:** Fast binary parser for `items.dat` v27 (16,434 items) and 100x60 tile grid with collision and drop tracking.
- **Files:**
  - Create: `crates/zephyr-core/src/game/mod.rs`
  - Create: `crates/zephyr-core/src/game/items.rs`
  - Create: `crates/zephyr-core/src/game/world.rs`
  - Create: `crates/zephyr-core/src/game/pathfinder.rs` (A* pathfinding with jump physics)
- **Verification:** Pathfinder computes valid jumps and paths across obstacles in < 500 µs.

### Task 4: Bot Runtime & LoginGate (`zephyr::bot`)
- **Objective:** Manage bot connection lifecycle, exponential backoff reconnect, and anti-429 LoginGate.
- **Files:**
  - Create: `crates/zephyr-core/src/bot/mod.rs`
  - Create: `crates/zephyr-core/src/bot/connection.rs`
  - Create: `crates/zephyr-core/src/bot/login_gate.rs`
  - Create: `crates/zephyr-core/src/bot/manager.rs`
- **Verification:** Multi-bot connect staggers logins by 3 seconds without Microsoft/Ubisoft rate limits.

### Task 5: Automation Task Suite (16 Zephyr Tasks)
- **Objective:** Implement all 16 tasks in Rust with exact Zephyr logic:
  - `AutoClearWorldTask`: Sequential `(y, x)` tile sweep, skip bedrock/main door/locks, break FG then BG.
  - `DirtFarmTask`: Find random world, place small lock/jammer, distribute tiles among crew.
  - `FarmRotationTask` & `WorldRotationTask`: Cycle through farm worlds, monitor gem limits, offload seeds to storage.
  - `AutoFarmTask` / `PlantHarvestTask`: Harvest mature trees, replant seeds, avoid unready tiles.
  - `PlaceBreakTask`: PnB with exact 150ms punch/place cadence.
  - `AutoFishTask` & `AutoGeigerTask`: Fishing cast/reel timers and Geiger radiation triangulation.
  - `FactoryTask` & `MaladyTask`: Grinder processing and disease doctor sequences.
  - `TutorialTask`: FTUE quest automation (punch dirt, plant seed, lock placement).
- **Files:**
  - Create: `crates/zephyr-core/src/tasks/mod.rs`
  - Create: `crates/zephyr-core/src/tasks/clear_world.rs`
  - Create: `crates/zephyr-core/src/tasks/dirt_farm.rs`
  - Create: `crates/zephyr-core/src/tasks/rotation.rs`
  - Create: `crates/zephyr-core/src/tasks/farm.rs`
  - Create: `crates/zephyr-core/src/tasks/pnb.rs`
  - Create: `crates/zephyr-core/src/tasks/fish_geiger.rs`
  - Create: `crates/zephyr-core/src/tasks/factory_malady.rs`
  - Create: `crates/zephyr-core/src/tasks/tutorial.rs`
- **Verification:** Task suite tests verify state transitions, cooldowns, and item offloading.

### Task 6: Lua Scripting Engine (`zephyr::scripting`)
- **Objective:** Embedded Lua 5.4 engine exposing `bot:sendPacket`, `bot:findPath`, `bot:say`, `httpGet`, `httpPost`.
- **Files:**
  - Create: `crates/zephyr-core/src/scripting/mod.rs`
  - Create: `crates/zephyr-core/src/scripting/lua_manager.rs`
- **Verification:** Lua script executes and manipulates bot movement and packets asynchronously.

### Task 7: High-Speed IPC Server (Unix Socket)
- **Objective:** Stream real-time bot status, world tiles, inventory, and logs to the C++ frontend at 30–60 FPS.
- **Files:**
  - Create: `crates/zephyr-core/src/ipc/mod.rs`
  - Create: `crates/zephyr-core/src/ipc/socket.rs`
- **Verification:** Zero-copy serialization transmits world grid state in < 1ms.

### Task 8: Native C++ Desktop UI (`desktop/`)
- **Objective:** Pure C++ (GTK3/Modern GUI) matching Zephyr's exact layout:
  - Top navigation bar: `Bots`, `List`, `Executor`, `Proxy`, `Database`, `Tools`, `Settings`.
  - Left panel: `Fleet` list, `Add bot` dialog (Grow ID, Google OAuth, Token), `Start/Stop All`.
  - Right panel: 7 subtabs (`Main`, `World` with 2D tile visualizer, `Inventory`, `Players`, `Automation`, `Rotation`, `Logs`).
  - Tools view: `GrowScan` panel, `Console` live packet log, `World` inspection.
- **Files:**
  - Modify: `desktop/src/main.cpp`
  - Modify: `desktop/src/ui.cpp`
  - Modify: `desktop/src/ui.h`
  - Modify: `desktop/src/data.cpp` (IPC client)
- **Verification:** Build with CMake; app launches with Zephyr dark theme and connects to `zephyr-core`.

---

## 4. End-to-End Acceptance Criteria
1. **Zero Python dependencies:** Everything runs as native ELF binaries (`zephyr-core` and `zephyr-ui`).
2. **Resource consumption:** RAM usage < 25 MB per bot, CPU idle < 1%.
3. **Exact Zephyr UI & UX:** Pixel-perfect layout matching Zephyr v1.0.5.
4. **Tested in real world:** Bot connects to Growtopia, moves, navigates via A*, and executes automation tasks smoothly.
