use std::time::Duration;
use zephyr_core::game::{find_path, World};
use zephyr_core::net::{make_text_packet, PacingConfig, PacketPacer, PacketType, TankPacket};
use zephyr_core::tasks::{AutoClearWorldTask, WorldRotationTask};

#[test]
fn test_packet_serialization() {
    let tank = TankPacket {
        packet_type: 3,
        net_id: 100,
        tile_x: 25,
        tile_y: 50,
        ..Default::default()
    };
    let serialized = tank.serialize(b"test_extra");
    assert!(serialized.len() >= TankPacket::SIZE + 4);

    let (deserialized, extra) = TankPacket::deserialize(&serialized[4..]).unwrap();
    assert_eq!(deserialized.packet_type, 3);
    let net_id = deserialized.net_id;
    let tile_x = deserialized.tile_x;
    let tile_y = deserialized.tile_y;
    assert_eq!(net_id, 100);
    assert_eq!(tile_x, 25);
    assert_eq!(tile_y, 50);
    assert_eq!(extra, b"test_extra");
}

#[test]
fn test_text_packet() {
    let pkt = make_text_packet(PacketType::GenericText, "action|enter_game\n");
    assert!(pkt.len() > 5);
    assert_eq!(pkt[0..4], [2, 0, 0, 0]);
}

#[test]
fn test_packet_pacer_rate_limit() {
    let mut pacer = PacketPacer::new(PacingConfig::default());
    let mut sent = 0;
    for _ in 0..15 {
        if pacer.can_send() {
            sent += 1;
        }
    }
    // Max 10 packets per second
    assert_eq!(sent, 10);
}

#[test]
fn test_pathfinder_navigates_obstacles() {
    let mut world = World::new("TEST", 100, 60);
    // Place obstacle at (5, 5)
    world.get_tile_mut(5, 5).unwrap().fg = 2; // solid dirt

    let path = find_path(&world, (4, 5), (6, 5));
    assert!(path.is_some());
    let p = path.unwrap();
    assert!(
        !p.contains(&(5, 5)),
        "Path must not walk through solid tile (5, 5)"
    );
    assert_eq!(*p.last().unwrap(), (6, 5));
}

#[test]
fn test_clear_world_scanning_order() {
    let mut world = World::new("CLEAR", 10, 10);
    // Place block at (3, 2) and (1, 5)
    world.get_tile_mut(3, 2).unwrap().fg = 2;
    world.get_tile_mut(1, 5).unwrap().fg = 2;

    let task = AutoClearWorldTask::new(false);
    // Zephyr must pick (3, 2) first because row y=2 comes before row y=5
    let first = task.find_next_tile(&world);
    assert_eq!(first, Some((3, 2)));
}

#[test]
fn test_rotation_phase_transitions() {
    let mut rot = WorldRotationTask::new(
        vec!["FARM1".to_string(), "FARM2".to_string()],
        "HOME".to_string(),
        "STORAGE".to_string(),
    );

    assert_eq!(rot.current_world(), Some(&"FARM1".to_string()));
    rot.advance_phase(); // -> HomePnB
    assert_eq!(rot.current_world(), Some(&"HOME".to_string()));
    rot.advance_phase(); // -> SeedStorage
    assert_eq!(rot.current_world(), Some(&"STORAGE".to_string()));
    rot.advance_phase(); // -> FARM2
    assert_eq!(rot.current_world(), Some(&"FARM2".to_string()));
}
