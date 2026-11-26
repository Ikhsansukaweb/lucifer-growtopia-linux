"""
lucifer/zephyr_tasks.py — Port fitur otomasi ZephyrBeta 1.0.5 ke Lucifer Linux.

Semua task di sini mengikuti pola `_Siklus` dari `features.py`:
  * non-blocking `start()` / `stop()` / `berjalan` / `info()` / `atur(**kw)`
  * mematuhi global packet pacer di `Bot` (anti-ERCON / anti-shadowban)
"""

from __future__ import annotations

import threading
import time
from typing import TYPE_CHECKING, Any, Optional

if TYPE_CHECKING:
    from .bot import Bot

ITEM_MAIN_DOOR = 6
ITEM_BEDROCK = 8
ITEM_DIRT = 2
ITEM_GEIGER = 2204
ITEM_WORLD_LOCK = 242


def _tile_xy(bot: "Bot") -> tuple[int, int]:
    loc = getattr(bot, "local", None)
    if loc is None:
        return 0, 0
    return int(getattr(loc, "tile_x", 0)), int(getattr(loc, "tile_y", 0))


def _parse_worlds(raw: Any) -> list[str]:
    if isinstance(raw, (list, tuple)):
        return [str(x).strip().upper() for x in raw if str(x).strip()]
    return [p.strip().upper() for p in str(raw or "").replace("\n", ",").split(",") if p.strip()]


class _ZephyrBase:
    """Base loop aman untuk task Zephyr (thread + stop event + error boundary)."""

    nama_fitur: str = "zephyr"

    def __init__(self, bot: "Bot") -> None:
        self.bot = bot
        self.aktif = False
        self.jeda = 0.35
        self.siklus = 0
        self.terakhir_err = ""
        self._stop = threading.Event()
        self._thread: Optional[threading.Thread] = None

    def atur(self, **kw: Any) -> dict[str, Any]:
        for k, v in kw.items():
            if hasattr(self, k):
                cur = getattr(self, k)
                if isinstance(cur, bool):
                    setattr(self, k, bool(v))
                elif isinstance(cur, int):
                    try:
                        setattr(self, k, int(v))
                    except (TypeError, ValueError):
                        pass
                elif isinstance(cur, float):
                    try:
                        setattr(self, k, float(v))
                    except (TypeError, ValueError):
                        pass
                else:
                    setattr(self, k, v)
        return self.info()

    def step(self) -> Any:
        return None

    def start(self, jeda: float | None = None) -> bool:
        if self.aktif:
            return True
        if str(getattr(self.bot, "status", "")) != "online":
            from .features import FeatureError  # noqa: PLC0415

            raise FeatureError("bot belum online — connect dulu")
        self._stop.clear()
        self.terakhir_err = ""
        interval = float(jeda) if jeda is not None else float(self.jeda)

        def loop() -> None:
            while not self._stop.is_set():
                try:
                    self.step()
                    self.siklus += 1
                except Exception as e:  # noqa: BLE001
                    self.terakhir_err = f"{type(e).__name__}: {e}"
                if self._stop.wait(max(0.05, interval)):
                    break
            self.aktif = False

        self.aktif = True
        self._thread = threading.Thread(
            target=loop, name=f"lucifer-{self.nama_fitur}", daemon=True
        )
        self._thread.start()
        return True

    def stop(self) -> None:
        self._stop.set()
        t = self._thread
        if t and t.is_alive() and t is not threading.current_thread():
            t.join(timeout=1.5)
        self.aktif = False

    @property
    def berjalan(self) -> bool:
        return self.aktif

    def info(self) -> dict[str, Any]:
        return {
            "aktif": self.aktif,
            "siklus": self.siklus,
            "error": self.terakhir_err,
        }


class AutoClearWorldTask(_ZephyrBase):
    nama_fitur = "autoclear"

    def __init__(self, bot: "Bot") -> None:
        super().__init__(bot)
        self.jeda = 0.35
        self.skip_locked = True
        self.auto_collect = True
        self.break_bg = True
        self.drop_world = ""
        self.trash_ids = ""
        self.dihancurkan = 0
        self._skip_tiles: set[tuple[int, int]] = set()

    def _kandidat(self):
        w = self.bot.world
        if not w or not w.tiles:
            return None
        terkunci = getattr(self.bot, "_tile_terkunci", {})
        tolak = getattr(self.bot, "_aksi_tolak", {})
        terbaik = None
        kunci_min = None
        for t in w.tiles:
            if t.fg == 0 and (not self.break_bg or t.bg == 0):
                continue
            if t.fg in (ITEM_BEDROCK, ITEM_MAIN_DOOR):
                continue
            if self.skip_locked and t.is_locked:
                continue
            xy = (t.x, t.y)
            if xy in self._skip_tiles or xy in terkunci or xy in tolak:
                continue
            kunci = (t.y, t.x)
            if kunci_min is None or kunci < kunci_min:
                kunci_min = kunci
                terbaik = t
        return terbaik

    def _dekati(self, tx: int, ty: int) -> None:
        bx, by = _tile_xy(self.bot)
        if abs(bx - tx) <= 2 and abs(by - ty) <= 2:
            return
        # Cari tile berdiri terdekat yang bisa dijangkau di sekitar target
        path_mod = getattr(getattr(self.bot, "fitur", None), "path", None)
        for ox, oy in ((0, -1), (-1, 0), (1, 0), (0, 1), (-1, -1), (1, -1)):
            gx, gy = tx + ox, ty + oy
            if gx < 0 or gy < 0:
                continue
            if path_mod is not None and path_mod.jalan(gx, gy):
                return
        self.bot.moveTo(tx, max(0, ty - 1))

    def step(self) -> bool:
        t = self._kandidat()
        if t is None:
            return False
        self._dekati(t.x, t.y)
        bx, by = _tile_xy(self.bot)
        if abs(bx - t.x) > 3 or abs(by - t.y) > 3:
            self._skip_tiles.add((t.x, t.y))
            return False
        ok = self.bot.hit(t.x, t.y)
        if ok:
            self.dihancurkan += 1
        elif (t.x, t.y) in getattr(self.bot, "_aksi_tolak", {}) or (t.x, t.y) in getattr(self.bot, "_tile_terkunci", {}):
            self._skip_tiles.add((t.x, t.y))
        if self.auto_collect:
            self.bot.collect(3)
        return ok

    def info(self) -> dict[str, Any]:
        d = super().info()
        d["dihancurkan"] = self.dihancurkan
        return d


class AutoFishTask(_ZephyrBase):
    nama_fitur = "autofish"

    def __init__(self, bot: "Bot") -> None:
        super().__init__(bot)
        self.jeda = 1.0
        self.bait_id = 0
        self.x = 0
        self.y = 0
        self.tangkapan = 0
        self._sedang_lempar = False

    def step(self) -> bool:
        bx, by = _tile_xy(self.bot)
        tx = self.x or bx
        ty = self.y or (by + 1)
        if not self._sedang_lempar and self.bait_id > 0:
            ok = self.bot.place(tx, ty, self.bait_id)
            if ok:
                self._sedang_lempar = True
            return ok
        ok = self.bot.hit(tx, ty)
        self._sedang_lempar = False
        if ok:
            self.tangkapan += 1
        return ok

    def info(self) -> dict[str, Any]:
        d = super().info()
        d.update({"tangkapan": self.tangkapan, "bait_id": self.bait_id})
        return d


class AutoGeigerTask(_ZephyrBase):
    nama_fitur = "autogeiger"

    def __init__(self, bot: "Bot") -> None:
        super().__init__(bot)
        self.jeda = 0.8
        self.geiger_id = ITEM_GEIGER
        self.langkah = 0
        self._dir = 1

    def step(self) -> bool:
        w = self.bot.world
        max_x = (w.width - 2) if (w and w.width > 4) else 98
        bx, by = _tile_xy(self.bot)
        nx = bx + self._dir * 2
        if nx >= max_x:
            nx = max_x
            self._dir = -1
        elif nx <= 1:
            nx = 1
            self._dir = 1
        self.langkah += 1
        return self.bot.moveTo(nx, by)

    def info(self) -> dict[str, Any]:
        d = super().info()
        d["langkah"] = self.langkah
        return d


class MaladyTask(_ZephyrBase):
    nama_fitur = "automalady"

    def __init__(self, bot: "Bot") -> None:
        super().__init__(bot)
        self.jeda = 2.0
        self.cure_world = ""
        self.medicine_id = 0
        self.disembuhkan = 0

    def step(self) -> bool:
        mal = str(getattr(self.bot, "malady", "") or "").strip()
        if not mal:
            return False
        if self.medicine_id > 0:
            bx, by = _tile_xy(self.bot)
            ok = self.bot.place(bx, by, self.medicine_id)
            if ok:
                self.disembuhkan += 1
            return ok
        if self.cure_world and self.bot.world.name.upper() != self.cure_world.upper():
            return self.bot.warp(self.cure_world)
        return False

    def info(self) -> dict[str, Any]:
        d = super().info()
        d.update({"malady": getattr(self.bot, "malady", ""), "disembuhkan": self.disembuhkan})
        return d


class TutorialTask(_ZephyrBase):
    nama_fitur = "tutorial"

    def __init__(self, bot: "Bot") -> None:
        super().__init__(bot)
        self.jeda = 1.0
        self.tahap = 0
        self.aksi_terakhir = ""
        self._last_dialog_sent = ""

    def _handle_dialog(self) -> bool:
        dlg = str(getattr(self.bot, "dialog_terakhir", "") or "").strip()
        if not dlg or dlg == self._last_dialog_sent:
            return False
        dname = ""
        btn = ""
        for line in dlg.splitlines():
            parts = line.split("|")
            if "dialog_name" in line and not dname:
                for i, p in enumerate(parts):
                    if p == "dialog_name" and i + 1 < len(parts):
                        dname = parts[i + 1]
            if parts[0] in ("add_button", "add_button_with_icon") and len(parts) >= 2 and not btn:
                b = parts[1].strip()
                if b and b not in ("back", "close"):
                    btn = b
        if not dname:
            for line in dlg.splitlines():
                if line.startswith("end_dialog|"):
                    parts = line.split("|")
                    if len(parts) >= 2:
                        dname = parts[1]
                    break
        # Abaikan dialog non-tutorial (seperti Farmer Rewards / Profile) agar tidak looping
        if not dname or dname in ("roleRewardsPage", "add_player_info", "gazette", "popup"):
            self._last_dialog_sent = dlg
            return False
        from .protocol import NetMessage as M  # noqa: PLC0415

        pkt = f"action|dialog_return\ndialog_name|{dname}\n"
        if btn:
            pkt += f"buttonClicked|{btn}\n"
        self._last_dialog_sent = dlg
        self.aksi_terakhir = f"dialog:{dname}"
        return self.bot.send_packet(int(M.GenericText), pkt)

    def _dekati(self, tx: int, ty: int) -> None:
        bx, by = _tile_xy(self.bot)
        if abs(bx - tx) <= 2 and abs(by - ty) <= 2:
            return
        path_mod = getattr(getattr(self.bot, "fitur", None), "path", None)
        for ox, oy in ((0, -1), (-1, 0), (1, 0), (0, 1)):
            gx, gy = tx + ox, ty + oy
            if gx >= 0 and gy >= 0 and path_mod is not None and path_mod.jalan(gx, gy):
                return
        self.bot.moveTo(tx, max(0, ty - 1))

    def step(self) -> bool:
        # 1. Jawab dialog tutorial/FTUE kalau ada
        if self._handle_dialog():
            return True

        w = self.bot.world
        if not w or not w.name or w.name.upper() == "EXIT":
            self.aksi_terakhir = "wait_world"
            return False

        bx, by = _tile_xy(self.bot)
        inv = getattr(self.bot, "inventory", None)
        has_my_wl = bool(inv and inv.getItemCount(9640) > 0)
        has_seed = bool(inv and inv.getItemCount(3) > 0)
        has_dirt = bool(inv and inv.getItemCount(ITEM_DIRT) > 0)

        # 1b. Pasang My First World Lock (9640) jika ada di inventory
        if has_my_wl:
            for ox, oy in ((0, -1), (1, 0), (-1, 0), (1, -1)):
                tx, ty = bx + ox, by + oy
                if 0 <= tx < w.width and 0 <= ty < w.height:
                    t = w.tile(tx, ty)
                    if t and t.fg == 0:
                        self.tahap += 1
                        self.aksi_terakhir = f"place_my_wl({tx},{ty})"
                        return self.bot.place(tx, ty, 9640)

        # 2. Panen Dirt/Cave Seed yang sudah ready (cari terdekat dari bot)
        ready_tiles = [t for t in w.tiles if t.fg in (3, 15) and t.ready]
        if ready_tiles:
            t = min(ready_tiles, key=lambda x: abs(x.x - bx) + abs(x.y - by))
            self._dekati(t.x, t.y)
            self.tahap += 1
            self.aksi_terakhir = f"harvest({t.x},{t.y})"
            ok = self.bot.hit(t.x, t.y)
            self.bot.collect(3)
            return ok

        # 3. Tanam Dirt Seed jika ada di inventory
        if has_seed:
            for t in sorted(w.tiles, key=lambda x: abs(x.x - bx) + abs(x.y - by)):
                if t.fg == 0 and t.y + 1 < w.height:
                    bawah = w.tile(t.x, t.y + 1)
                    if bawah and bawah.fg in (ITEM_DIRT, 14):
                        self._dekati(t.x, t.y)
                        self.tahap += 1
                        self.aksi_terakhir = f"plant({t.x},{t.y})"
                        return self.bot.place(t.x, t.y, 3)

        # 4. Pukul Dirt terdekat yang terjangkau untuk dapat seed/gems
        if self.tahap % 3 != 2 or not has_dirt:
            dirt_tiles = [
                t for t in w.tiles
                if t.fg == ITEM_DIRT and not t.is_locked and 1 <= t.x < w.width - 1 and t.y >= by
            ]
            if dirt_tiles:
                t = min(dirt_tiles, key=lambda x: abs(x.x - bx) + abs(x.y - by))
                self._dekati(t.x, t.y)
                self.tahap += 1
                self.aksi_terakhir = f"break_dirt({t.x},{t.y})"
                ok = self.bot.hit(t.x, t.y)
                self.bot.collect(3)
                return ok

        # 5. Taruh Dirt & kirim aksi FTUE tutorial
        if has_dirt:
            tx = min(max(1, bx + 1), max(1, w.width - 2))
            self.tahap += 1
            self.aksi_terakhir = f"place_dirt({tx},{by})"
            return self.bot.place(tx, by, ITEM_DIRT)

        self.bot.kirim("tutorialTaskQuestClicked")
        self.bot.kirim("complete_seeddiary_tutorial")
        self.tahap += 1
        self.aksi_terakhir = "ftue_quest"
        return True

    def info(self) -> dict[str, Any]:
        d = super().info()
        d.update({"tahap": self.tahap, "aksi": self.aksi_terakhir})
        return d


class DirtFarmTask(_ZephyrBase):
    nama_fitur = "dirtfarm"

    def __init__(self, bot: "Bot") -> None:
        super().__init__(bot)
        self.jeda = 0.4
        self.plat_id = 102
        self.seed_id = 3
        self.diproses = 0

    def step(self) -> bool:
        w = self.bot.world
        if not w or not w.tiles:
            return False
        for t in w.tiles:
            if t.y % 2 == 1 and t.fg == 0 and 1 <= t.x < (w.width - 1):
                ok = self.bot.place(t.x, t.y, ITEM_DIRT)
                if ok:
                    self.diproses += 1
                return ok
        return False

    def info(self) -> dict[str, Any]:
        d = super().info()
        d["diproses"] = self.diproses
        return d


class FarmRotationTask(_ZephyrBase):
    nama_fitur = "farmrotation"

    def __init__(self, bot: "Bot") -> None:
        super().__init__(bot)
        self.jeda = 1.0
        self.worlds = ""
        self.seed_id = 0
        self.storage_world = ""
        self.harvest_only = False
        self.auto_plant = True
        self.auto_collect = True
        self.idx = 0
        self.rotasi = 0

    def step(self) -> bool:
        daftar = _parse_worlds(self.worlds)
        if not daftar:
            return False
        target = daftar[self.idx % len(daftar)]
        if (self.bot.world.name or "").upper() != target:
            self.bot.warp(target)
            return True
        w = self.bot.world
        siap = [t for t in w.tiles if t.fg != 0 and t.is_seed and t.ready]
        if siap:
            t = siap[0]
            self.bot.moveTo(t.x, t.y)
            self.bot.hit(t.x, t.y)
            self.bot.collect(3)
            if self.seed_id > 0:
                self.bot.place(t.x, t.y, self.seed_id)
            return True
        self.idx = (self.idx + 1) % len(daftar)
        self.rotasi += 1
        return True

    def info(self) -> dict[str, Any]:
        d = super().info()
        d.update({"idx": self.idx, "rotasi": self.rotasi, "worlds": _parse_worlds(self.worlds)})
        return d


class WorldRotationTask(_ZephyrBase):
    nama_fitur = "worldrotation"

    def __init__(self, bot: "Bot") -> None:
        super().__init__(bot)
        self.jeda = 5.0
        self.worlds = ""
        self.say_text = ""
        self.idx = 0

    def step(self) -> bool:
        daftar = _parse_worlds(self.worlds)
        if not daftar:
            return False
        target = daftar[self.idx % len(daftar)]
        self.bot.warp(target)
        if self.say_text:
            self.bot.say(self.say_text)
        self.idx = (self.idx + 1) % len(daftar)
        return True

    def info(self) -> dict[str, Any]:
        d = super().info()
        d.update({"idx": self.idx, "worlds": _parse_worlds(self.worlds)})
        return d


class WorldSetupTask(_ZephyrBase):
    nama_fitur = "worldsetup"

    def __init__(self, bot: "Bot") -> None:
        super().__init__(bot)
        self.jeda = 0.6
        self.lock_id = ITEM_WORLD_LOCK
        self.jammer_id = 226
        self.x = 0
        self.y = 0
        self.selesai = False

    def step(self) -> bool:
        if self.selesai:
            return False
        bx, by = _tile_xy(self.bot)
        tx = self.x or bx
        ty = self.y or max(0, by - 1)
        ok = self.bot.place(tx, ty, self.lock_id)
        if self.jammer_id > 0:
            self.bot.place(tx + 1, ty, self.jammer_id)
        self.selesai = True
        return ok

    def info(self) -> dict[str, Any]:
        d = super().info()
        d["selesai"] = self.selesai
        return d


class NoTileFarmingTask(_ZephyrBase):
    nama_fitur = "notilefarm"

    def __init__(self, bot: "Bot") -> None:
        super().__init__(bot)
        self.jeda = 0.35
        self.item_id = 0
        self.dx = 1
        self.dy = 0
        self.total = 0

    def step(self) -> bool:
        bx, by = _tile_xy(self.bot)
        tx = bx + int(self.dx)
        ty = by + int(self.dy)
        if self.item_id > 0:
            t = self.bot.world.tile(tx, ty)
            if t is None or t.fg == 0:
                return self.bot.place(tx, ty, self.item_id)
        ok = self.bot.hit(tx, ty)
        if ok:
            self.total += 1
        self.bot.collect(2)
        return ok

    def info(self) -> dict[str, Any]:
        d = super().info()
        d["total"] = self.total
        return d


class PlaceBreakTask(_ZephyrBase):
    nama_fitur = "placebreak"

    def __init__(self, bot: "Bot") -> None:
        super().__init__(bot)
        self.jeda = 0.35
        self.item_id = 0
        self.x = 0
        self.y = 0
        self.total = 0

    def step(self) -> bool:
        bx, by = _tile_xy(self.bot)
        tx = self.x or (bx + 1)
        ty = self.y or by
        t = self.bot.world.tile(tx, ty)
        if self.item_id > 0 and (t is None or t.fg == 0):
            return self.bot.place(tx, ty, self.item_id)
        ok = self.bot.hit(tx, ty)
        if ok:
            self.total += 1
        return ok

    def info(self) -> dict[str, Any]:
        d = super().info()
        d["total"] = self.total
        return d


class FactoryTask(_ZephyrBase):
    nama_fitur = "factory"

    def __init__(self, bot: "Bot") -> None:
        super().__init__(bot)
        self.jeda = 0.6
        self.provider_id = 0
        self.dipanen = 0

    def step(self) -> bool:
        w = self.bot.world
        if not w or not w.tiles:
            return False
        for t in w.tiles:
            if self.provider_id > 0 and t.fg != self.provider_id:
                continue
            if t.fg == 0:
                continue
            if self.provider_id == 0 and not t.ready:
                continue
            self.bot.moveTo(t.x, t.y)
            ok = self.bot.hit(t.x, t.y)
            if ok:
                self.dipanen += 1
            self.bot.collect(3)
            return ok
        return False

    def info(self) -> dict[str, Any]:
        d = super().info()
        d["dipanen"] = self.dipanen
        return d


class AutoBuyWlTask(_ZephyrBase):
    nama_fitur = "autobuywl"

    def __init__(self, bot: "Bot") -> None:
        super().__init__(bot)
        self.jeda = 3.0
        self.min_gems = 2000
        self.item = "world_lock"
        self.dibeli = 0

    def step(self) -> bool:
        if int(getattr(self.bot, "gems", 0)) < int(self.min_gems):
            return False
        ok = self.bot.buy(self.item)
        if ok:
            self.dibeli += 1
        return ok

    def info(self) -> dict[str, Any]:
        d = super().info()
        d.update({"dibeli": self.dibeli, "min_gems": self.min_gems})
        return d


class FleetModule(_ZephyrBase):
    """Koordinator multi-bot & spread area/world agar tidak bentrok."""

    nama_fitur = "fleet"

    def __init__(self, bot: "Bot") -> None:
        super().__init__(bot)
        self.jeda = 2.0
        self.worlds = ""
        self.spread = True
        self.bot_index = 0
        self.total_bots = 1

    def assign_world(self) -> str:
        daftar = _parse_worlds(self.worlds)
        if not daftar:
            return ""
        idx = int(self.bot_index) % len(daftar)
        return daftar[idx]

    def tile_range(self, width: int = 100) -> tuple[int, int]:
        n = max(1, int(self.total_bots))
        idx = int(self.bot_index) % n
        span = max(1, width // n)
        x0 = idx * span
        x1 = width - 1 if idx == n - 1 else min(width - 1, x0 + span - 1)
        return x0, x1

    def step(self) -> bool:
        w = self.assign_world()
        if w and (self.bot.world.name or "").upper() != w:
            return self.bot.warp(w)
        return False

    def info(self) -> dict[str, Any]:
        d = super().info()
        d.update({
            "assigned_world": self.assign_world(),
            "tile_range": list(self.tile_range()),
            "spread": self.spread,
        })
        return d


ZEPHYR_TASKS = {
    "autoclear": AutoClearWorldTask,
    "autofish": AutoFishTask,
    "autogeiger": AutoGeigerTask,
    "automalady": MaladyTask,
    "tutorial": TutorialTask,
    "dirtfarm": DirtFarmTask,
    "farmrotation": FarmRotationTask,
    "worldrotation": WorldRotationTask,
    "worldsetup": WorldSetupTask,
    "notilefarm": NoTileFarmingTask,
    "placebreak": PlaceBreakTask,
    "factory": FactoryTask,
    "autobuywl": AutoBuyWlTask,
    "fleet": FleetModule,
}
