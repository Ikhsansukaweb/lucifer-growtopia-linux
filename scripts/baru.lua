--------------------------------------------------
-- AUTO CLEAR WORLD — urut, deterministik
-- TornAi | GrowLauncher
--------------------------------------------------
-- URUTAN KERJA (tidak acak):
--   1. baca semua tile SEKALI di awal -> daftar sasaran tetap
--      (dulu dibaca sambil jalan, jadi urutan berubah saat peta berubah)
--   2. urut per BARIS (y naik), lalu per KOLOM:
--        baris genap : kiri -> kanan
--        baris ganjil: kanan -> kiri
--      jadi menyapu lahan, tidak melompat balik ke kiri tiap baris
--   3. selesaikan satu tile, baru pindah ke berikutnya
--
-- Yang dipukul: fg ~= 0 (blok apa pun), atau fg == 0 dengan bg ~= 0.
-- Yang dilewati: fg == 8 (Bedrock), tile ber-extra (bibit), tile berlabel.
--------------------------------------------------

local DELAY_BREAK  = 140    -- jeda antar pukulan (ms)
local MAX_DIAM     = 6      -- pukulan beruntun tanpa balasan -> lewati
local JANGKAU      = 4      -- server menolak tile > 4 dari pemain
local DELAY_PINDAI = 120    -- jeda setelah pindah (ms)

local WORLD_LIST = {
    "bujioa|isans", -- ganti nama world lo
}

-------------------------
-- UTIL
-------------------------
local function pos()
    return {
        x = GetLocal().posX // 32,
        y = GetLocal().posY // 32,
    }
end

local function log(...)
    LogToConsole("`c[`9TornAi``]`9>> `0" .. table.concat({...}, " : "))
end

local function punch(x, y)
    SendPacketRaw(false, {
        type  = 3,
        value = 18,          -- Fist
        px    = x,
        py    = y,
        x     = GetLocal().posX,
        y     = GetLocal().posY,
    })
end

local function randomSleep(base)
    Sleep(math.random(base, base + 50))
end

local function bisaDipecah(t)
    if not t then return false end
    if t.extra then return false end      -- bibit / plant
    if t.fg == 8 then return false end    -- Bedrock
    if t.fg ~= 0 then return true end     -- blok apa pun
    return t.bg ~= 0                      -- sisa background
end

-- Tile (x,y) masih dalam jangkau pukul dari posisi sekarang?
local function dalamJangkau(x, y)
    local p = pos()
    return math.abs(p.x - x) <= JANGKAU and math.abs(p.y - y) <= JANGKAU
end

-------------------------
-- JALAN KE TILE
-------------------------
-- Prioritas: kalau sudah dalam jangkau -> pukul dari sini (tanpa jalan).
-- Kalau tidak -> FindPath. Hasil FindPath: TRUE = gagal, FALSE = sampai.
local function siapPukul(x, y)
    if dalamJangkau(x, y) then return true end

    if FindPath(x, y) then
        -- Path gagal; kalau ternyata sudah dekat, tetap boleh pukul.
        return dalamJangkau(x, y)
    end
    Sleep(DELAY_PINDAI)
    return dalamJangkau(x, y)
end

-------------------------
-- DAFTAR SASARAN (urut, tetap)
-------------------------
local function daftarSasaran()
    local w = GetWorldTileMap()
    local lebar  = w.size.x
    local tinggi = w.size.y
    local hasil = {}

    for y = 0, tinggi - 1 do
        local baris = {}
        for x = 0, lebar - 1 do
            if bisaDipecah(GetTile(x, y)) then
                baris[#baris + 1] = x
            end
        end
        if y % 2 == 1 then               -- baris ganjil: kanan -> kiri
            local n = #baris
            for i = 1, math.floor(n / 2) do
                baris[i], baris[n - i + 1] = baris[n - i + 1], baris[i]
            end
        end
        for i = 1, #baris do
            hasil[#hasil + 1] = { x = baris[i], y = y }
        end
    end
    return hasil
end

-------------------------
-- PECAH SATU TILE
-------------------------
local function pecahTile(x, y)
    if not siapPukul(x, y) then
        log("Lewati (tak terjangkau)", x, y)
        return false
    end

    local diam = 0
    while bisaDipecah(GetTile(x, y)) do
        if TileBalas() >= MAX_DIAM then
            log("Lewati (server tidak membalas)", x, y)
            return false
        end
        if TileDitolak(x, y) then
            log("Lewati (tile terkunci)", x, y)
            return false
        end
        punch(x, y)
        randomSleep(DELAY_BREAK)
    end
    return true
end

-------------------------
-- SATU DUNIA
-------------------------
local function clearWorld()
    local sasaran = daftarSasaran()
    log("Sasaran", #sasaran, "tile")

    local ok, gagal = 0, 0
    for i = 1, #sasaran do
        local t = sasaran[i]
        if pecahTile(t.x, t.y) then
            ok = ok + 1
        else
            gagal = gagal + 1
        end
        if i % 25 == 0 then
            log("Progres", i .. "/" .. #sasaran,
                "berhasil=" .. ok, "dilewati=" .. gagal)
        end
    end
    log("Selesai", ok .. " pecah", gagal .. " dilewati")
end

-------------------------
-- MAIN
-------------------------
log("TornAi Started")

for _, dunia in ipairs(WORLD_LIST) do
    log("Warping to", dunia)
    SendPacket(3, "action|join_request\nname|" .. dunia)
    Sleep(4000)

    log("Clearing", dunia)
    clearWorld()

    log("Done", dunia)
    Sleep(2000)
end

log("Semua world selesai di clear!")
