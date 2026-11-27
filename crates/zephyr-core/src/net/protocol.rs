//! Growtopia network packet types and serialization

use byteorder::{LittleEndian, ReadBytesExt, WriteBytesExt};
use std::io::{Cursor, Read, Write};

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum PacketType {
    Hello,
    GenericText,
    GameMessage,
    GameUpdate,
    Track,
    LogRequest,
    LogResponse,
    Unknown(u32),
}

impl From<u32> for PacketType {
    fn from(val: u32) -> Self {
        match val {
            1 => PacketType::Hello,
            2 => PacketType::GenericText,
            3 => PacketType::GameMessage,
            4 => PacketType::GameUpdate,
            5 => PacketType::Track,
            6 => PacketType::LogRequest,
            7 => PacketType::LogResponse,
            x => PacketType::Unknown(x),
        }
    }
}

impl From<PacketType> for u32 {
    fn from(pt: PacketType) -> Self {
        match pt {
            PacketType::Hello => 1,
            PacketType::GenericText => 2,
            PacketType::GameMessage => 3,
            PacketType::GameUpdate => 4,
            PacketType::Track => 5,
            PacketType::LogRequest => 6,
            PacketType::LogResponse => 7,
            PacketType::Unknown(x) => x,
        }
    }
}

/// 56-byte standard Growtopia GameUpdatePacket
#[repr(C, packed)]
#[derive(Debug, Clone, Copy, Default)]
pub struct TankPacket {
    pub packet_type: u8,
    pub object_type: u8,
    pub count1: u8,
    pub count2: u8,
    pub net_id: i32,
    pub target_net_id: i32,
    pub flags: u32,
    pub float_var: f32,
    pub int_data: i32,
    pub vec_x: f32,
    pub vec_y: f32,
    pub vec2_x: f32,
    pub vec2_y: f32,
    pub particle_variable: f32,
    pub tile_x: i32,
    pub tile_y: i32,
    pub data_length: u32,
}

impl TankPacket {
    pub const SIZE: usize = 56;

    pub fn serialize(&self, extra: &[u8]) -> Vec<u8> {
        let mut buf = Vec::with_capacity(4 + Self::SIZE + extra.len());
        buf.write_u32::<LittleEndian>(4).unwrap(); // PacketType::GameUpdate

        buf.write_u8(self.packet_type).unwrap();
        buf.write_u8(self.object_type).unwrap();
        buf.write_u8(self.count1).unwrap();
        buf.write_u8(self.count2).unwrap();
        buf.write_i32::<LittleEndian>(self.net_id).unwrap();
        buf.write_i32::<LittleEndian>(self.target_net_id).unwrap();
        buf.write_u32::<LittleEndian>(self.flags).unwrap();
        buf.write_f32::<LittleEndian>(self.float_var).unwrap();
        buf.write_i32::<LittleEndian>(self.int_data).unwrap();
        buf.write_f32::<LittleEndian>(self.vec_x).unwrap();
        buf.write_f32::<LittleEndian>(self.vec_y).unwrap();
        buf.write_f32::<LittleEndian>(self.vec2_x).unwrap();
        buf.write_f32::<LittleEndian>(self.vec2_y).unwrap();
        buf.write_f32::<LittleEndian>(self.particle_variable)
            .unwrap();
        buf.write_i32::<LittleEndian>(self.tile_x).unwrap();
        buf.write_i32::<LittleEndian>(self.tile_y).unwrap();
        buf.write_u32::<LittleEndian>(extra.len() as u32).unwrap();
        buf.extend_from_slice(extra);
        buf
    }

    pub fn deserialize(bytes: &[u8]) -> Option<(Self, Vec<u8>)> {
        if bytes.len() < Self::SIZE {
            return None;
        }
        let mut r = Cursor::new(bytes);
        let packet_type = r.read_u8().ok()?;
        let object_type = r.read_u8().ok()?;
        let count1 = r.read_u8().ok()?;
        let count2 = r.read_u8().ok()?;
        let net_id = r.read_i32::<LittleEndian>().ok()?;
        let target_net_id = r.read_i32::<LittleEndian>().ok()?;
        let flags = r.read_u32::<LittleEndian>().ok()?;
        let float_var = r.read_f32::<LittleEndian>().ok()?;
        let int_data = r.read_i32::<LittleEndian>().ok()?;
        let vec_x = r.read_f32::<LittleEndian>().ok()?;
        let vec_y = r.read_f32::<LittleEndian>().ok()?;
        let vec2_x = r.read_f32::<LittleEndian>().ok()?;
        let vec2_y = r.read_f32::<LittleEndian>().ok()?;
        let particle_variable = r.read_f32::<LittleEndian>().ok()?;
        let tile_x = r.read_i32::<LittleEndian>().ok()?;
        let tile_y = r.read_i32::<LittleEndian>().ok()?;
        let data_length = r.read_u32::<LittleEndian>().ok()? as usize;

        let extra_start = Self::SIZE;
        let extra = if bytes.len() >= extra_start + data_length {
            bytes[extra_start..extra_start + data_length].to_vec()
        } else {
            bytes[extra_start..].to_vec()
        };

        Some((
            Self {
                packet_type,
                object_type,
                count1,
                count2,
                net_id,
                target_net_id,
                flags,
                float_var,
                int_data,
                vec_x,
                vec_y,
                vec2_x,
                vec2_y,
                particle_variable,
                tile_x,
                tile_y,
                data_length: data_length as u32,
            },
            extra,
        ))
    }
}

pub fn make_text_packet(pt: PacketType, text: &str) -> Vec<u8> {
    let mut buf = Vec::with_capacity(5 + text.len());
    buf.write_u32::<LittleEndian>(pt.into()).unwrap();
    buf.extend_from_slice(text.as_bytes());
    buf.push(0); // null terminator
    buf
}
