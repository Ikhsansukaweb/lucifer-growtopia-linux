//! Safe and raw bindings to the native C++ ENet library compiled in build.rs

use std::ffi::{c_char, c_void};

pub const ENET_HOST_ANY: u32 = 0;
pub const ENET_EVENT_TYPE_NONE: u32 = 0;
pub const ENET_EVENT_TYPE_CONNECT: u32 = 1;
pub const ENET_EVENT_TYPE_DISCONNECT: u32 = 2;
pub const ENET_EVENT_TYPE_RECEIVE: u32 = 3;

pub const ENET_PACKET_FLAG_RELIABLE: u32 = 1;
pub const ENET_PACKET_FLAG_UNSEQUENCED: u32 = 2;
pub const ENET_PACKET_FLAG_NO_ALLOCATE: u32 = 4;
pub const ENET_PACKET_FLAG_UNRELIABLE_FRAGMENT: u32 = 8;

#[repr(C)]
#[derive(Debug, Copy, Clone)]
pub struct ENetAddress {
    pub host: [u8; 16],
    pub port: u16,
}

#[repr(C)]
pub struct ENetPacket {
    pub reference_count: usize,
    pub flags: u32,
    pub data: *mut u8,
    pub data_length: usize,
    pub free_callback: *mut c_void,
    pub user_data: *mut c_void,
}

#[repr(C)]
pub struct ENetPeer {
    _unused: [u8; 0],
}

#[repr(C)]
pub struct ENetHost {
    _unused: [u8; 0],
}

#[repr(C)]
pub struct ENetEvent {
    pub event_type: u32,
    pub peer: *mut ENetPeer,
    pub channel_id: u8,
    pub data: u32,
    pub packet: *mut ENetPacket,
}

extern "C" {
    pub fn enet_initialize() -> i32;
    pub fn enet_deinitialize();
    pub fn enet_host_create(
        address: *const ENetAddress,
        peer_count: usize,
        channel_limit: usize,
        incoming_bandwidth: u32,
        outgoing_bandwidth: u32,
    ) -> *mut ENetHost;
    pub fn enet_host_destroy(host: *mut ENetHost);
    pub fn enet_host_connect(
        host: *mut ENetHost,
        address: *const ENetAddress,
        channel_count: usize,
        data: u32,
    ) -> *mut ENetPeer;
    pub fn enet_host_service(host: *mut ENetHost, event: *mut ENetEvent, timeout_ms: u32) -> i32;
    pub fn enet_host_flush(host: *mut ENetHost);
    pub fn enet_peer_send(peer: *mut ENetPeer, channel_id: u8, packet: *mut ENetPacket) -> i32;
    pub fn enet_peer_disconnect_now(peer: *mut ENetPeer, data: u32);
    pub fn enet_peer_disconnect_later(peer: *mut ENetPeer, data: u32);
    pub fn enet_peer_ping(peer: *mut ENetPeer);
    pub fn enet_packet_create(
        data: *const c_void,
        data_length: usize,
        flags: u32,
    ) -> *mut ENetPacket;
    pub fn enet_packet_destroy(packet: *mut ENetPacket);
    pub fn enet_address_set_host_ip(address: *mut ENetAddress, host_name: *const c_char) -> i32;
}

pub fn init_enet() -> bool {
    unsafe { enet_initialize() == 0 }
}

pub fn cleanup_enet() {
    unsafe { enet_deinitialize() }
}
