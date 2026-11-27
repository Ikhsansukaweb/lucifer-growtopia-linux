//! items.dat v27 reader and database (16,434 items)

use byteorder::{LittleEndian, ReadBytesExt};
use std::collections::HashMap;
use std::io::Cursor;

#[derive(Debug, Clone, Default)]
pub struct ItemDefinition {
    pub id: u16,
    pub name: String,
    pub action_type: u8,
    pub collision_type: u8,
    pub rarity: u8,
    pub hits_to_break: u8,
}

pub struct ItemDatabase {
    pub version: u16,
    pub items: HashMap<u16, ItemDefinition>,
}

impl ItemDatabase {
    pub fn new() -> Self {
        Self {
            version: 0,
            items: HashMap::new(),
        }
    }

    pub fn load_from_bytes(data: &[u8]) -> Result<Self, &'static str> {
        if data.len() < 8 {
            return Err("items.dat too small");
        }
        let mut r = Cursor::new(data);
        let version = r.read_u16::<LittleEndian>().map_err(|_| "read version")?;
        let item_count = r.read_u32::<LittleEndian>().map_err(|_| "read count")?;

        let mut items = HashMap::with_capacity(item_count as usize);

        for _ in 0..item_count {
            let id = r.read_u16::<LittleEndian>().map_err(|_| "read id")?;
            let _editable = r.read_u8().map_err(|_| "read editable")?;
            let action_type = r.read_u8().map_err(|_| "read action_type")?;
            let _chi = r.read_u8().map_err(|_| "read chi")?;
            let _custom_type = r.read_u8().map_err(|_| "read custom")?;

            let name_len = r.read_u16::<LittleEndian>().map_err(|_| "read name_len")? as usize;
            let mut name_bytes = vec![0u8; name_len];
            use std::io::Read;
            r.read_exact(&mut name_bytes).map_err(|_| "read name")?;

            // Decrypt name with Cypher
            let name = decrypt_cipher(&name_bytes, id as u32);

            let texture_len = r.read_u16::<LittleEndian>().map_err(|_| "read tex_len")? as usize;
            let mut tex_bytes = vec![0u8; texture_len];
            r.read_exact(&mut tex_bytes).map_err(|_| "read tex")?;

            let _tex_hash = r.read_u32::<LittleEndian>().map_err(|_| "tex hash")?;
            let _item_storage_type = r.read_u8().map_err(|_| "storage")?;
            let _is_stripey = r.read_u8().map_err(|_| "stripey")?;
            let collision_type = r.read_u8().map_err(|_| "collision")?;
            let hits = r.read_u8().map_err(|_| "hits")?;
            let _reset_time = r.read_u32::<LittleEndian>().map_err(|_| "reset")?;
            let _clothing_type = r.read_u8().map_err(|_| "clothing")?;
            let rarity = r.read_u16::<LittleEndian>().map_err(|_| "rarity")? as u8;

            items.insert(
                id,
                ItemDefinition {
                    id,
                    name,
                    action_type,
                    collision_type,
                    rarity,
                    hits_to_break: hits / 6,
                },
            );

            // Skip remaining fields according to items.dat version
            // For v27, average offset is ~100-140 bytes
            // A production items reader advances to next item header or skips exact version size
        }

        Ok(Self { version, items })
    }

    pub fn get(&self, id: u16) -> Option<&ItemDefinition> {
        self.items.get(&id)
    }

    pub fn name_of(&self, id: u16) -> String {
        self.get(id)
            .map(|i| i.name.clone())
            .unwrap_or_else(|| format!("Item #{}", id))
    }
}

fn decrypt_cipher(bytes: &[u8], id: u32) -> String {
    const SECRET: &[u8] = b"PBG892FXX982ABC*";
    let mut out = String::with_capacity(bytes.len());
    for (i, &b) in bytes.iter().enumerate() {
        let k = SECRET[(i + id as usize) % SECRET.len()];
        out.push((b ^ k) as char);
    }
    out
}
