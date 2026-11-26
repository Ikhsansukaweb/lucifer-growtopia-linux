#!/usr/bin/env python3
"""Uji unit fitur Zephyr, Global Packet Pacer, dan sistem Lua."""

import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))

from lucifer.bot import Bot, Player
from lucifer.account import Account
from lucifer.features import skema_fitur
from lucifer.lua_api import LuaEngine
from lucifer.protocol import NetMessage as M
from lucifer.world import Tile, World
from lucifer.zephyr_tasks import ZEPHYR_TASKS

lulus = 0
gagal = 0


def cek(nama: str, kondisi: bool, info: str = "") -> None:
    global lulus, gagal
    if kondisi:
        lulus += 1
        print(f"  ✓ {nama}" + (f"  {info}" if info else ""))
    else:
        gagal += 1
        print(f"  ✗ {nama}" + (f"  {info}" if info else ""))


class _DummyHost:
    def __init__(self, bot=None) -> None:
        self.sent: list[bytes] = []
        self.bot = bot

    def send(self, pkt: bytes) -> bool:
        self.sent.append(pkt)
        if self.bot is not None and b"action|join_request" in pkt:
            for line in pkt.decode("utf-8", "ignore").splitlines():
                if line.startswith("name|"):
                    self.bot.world.name = line.split("|", 1)[1].strip().upper()
                    break
        return True


def _make_bot(online: bool = True) -> Bot:
    b = Bot(Account(username="Tester", method="token", ltoken="TOK"))
    b.host = _DummyHost(b)
    b.status = "online" if online else "offline"
    b.players[1] = Player(netid=1, name="Tester", posx=10 * 32.0, posy=10 * 32.0, isLocalPlayer=True)
    b._local_netid = 1
    w = World(name="TESTZ", width=20, height=10)
    w.tiles = [Tile(x=x, y=y, fg=2 if (x == 5 and y == 5) else 0)
               for y in range(10) for x in range(20)]
    b.world = w
    return b


def main() -> int:
    print("== 1. Global Packet Pacer (Anti-ERCON) ==")
    b = _make_bot(online=True)
    ok_count = sum(1 for _ in range(20) if b.send_packet(int(M.GenericText), "action|input\n|text|hi\n"))
    cek("send_packet online dibatasi <= 10/dtk", ok_count == 10, f"terkirim={ok_count}")
    cek("paket ditahan tercatat", b._paket_ditahan == 10, f"ditahan={b._paket_ditahan}")

    b2 = _make_bot(online=True)
    b2.pacer_pause(0.5)
    cek("pacer_pause menahan paket segera", not b2.send_packet(int(M.GenericText), "action|input\n|text|x\n"))

    print("\n== 2. Lua Zephyr globals & error boundary ==")
    eng = LuaEngine()
    cek("httpGet ada di Lua", eng.lua.globals().httpGet is not None)
    cek("httpPost ada di Lua", eng.lua.globals().httpPost is not None)
    cek("webhookSend ada di Lua", eng.lua.globals().webhookSend is not None)
    ok_err = eng.run_script_source("error('sengaja')", "uji_err")
    cek("error skrip tertangkap rapi (tidak crash)", ok_err is False)
    ok_next = eng.run_script_source("hasil_uji = 42", "uji_lanjut")
    cek("skrip berikutnya tetap jalan setelah error", ok_next and eng.lua.globals().hasil_uji == 42)

    print("\n== 3. Semua 14 Fitur Zephyr di FiturBot & SKEMA_FITUR ==")
    bot = _make_bot(online=True)
    skema_names = {k["fitur"] for k in skema_fitur()}
    for name in ZEPHYR_TASKS:
        cek(f"FiturBot punya '{name}'", hasattr(bot.fitur, name))
        cek(f"SKEMA_FITUR punya '{name}'", name in skema_names)

    # Uji step() setiap task (tiap skenario pakai bot bersih agar pacer/gerbang aksi independen)
    b_clr = _make_bot(online=True)
    b_clr.fitur.autoclear.step()
    cek("autoclear step() jalan", b_clr.fitur.autoclear.dihancurkan >= 0)

    b_fsh = _make_bot(online=True)
    b_fsh.fitur.autofish.atur(bait_id=3004)
    b_fsh.fitur.autofish.step()
    cek("autofish step() lempar bait", b_fsh.fitur.autofish._sedang_lempar is True)
    b_fsh._paket_ts.clear()
    b_fsh._aksi_dibalas()
    b_fsh.fitur.autofish.step()
    cek("autofish step() tarik ikan", b_fsh.fitur.autofish.tangkapan == 1)

    b_gei = _make_bot(online=True)
    b_gei.fitur.autogeiger.step()
    cek("autogeiger step() jalan", b_gei.fitur.autogeiger.langkah == 1)

    b_mal = _make_bot(online=True)
    b_mal.malady = "Lupus"
    b_mal.fitur.automalady.atur(cure_world="CUREME")
    cek("automalady step() warp ke cure_world", b_mal.fitur.automalady.step() is True)

    b_tut = _make_bot(online=True)
    cek("tutorial step() jalan", b_tut.fitur.tutorial.step() is True)

    b_drt = _make_bot(online=True)
    cek("dirtfarm step() jalan", b_drt.fitur.dirtfarm.step() is True)

    b_frm = _make_bot(online=True)
    b_frm.fitur.farmrotation.atur(worlds="FARM1,FARM2")
    cek("farmrotation step() jalan", b_frm.fitur.farmrotation.step() is True)

    b_wrot = _make_bot(online=True)
    b_wrot.fitur.worldrotation.atur(worlds="W1,W2", say_text="hi")
    cek("worldrotation step() jalan", b_wrot.fitur.worldrotation.step() is True)

    b_wset = _make_bot(online=True)
    cek("worldsetup step() jalan", b_wset.fitur.worldsetup.step() is True and b_wset.fitur.worldsetup.selesai)

    b_nt = _make_bot(online=True)
    cek("notilefarm step() jalan", b_nt.fitur.notilefarm.step() is True)

    b_pb = _make_bot(online=True)
    cek("placebreak step() jalan", b_pb.fitur.placebreak.step() is True)

    b_fac = _make_bot(online=True)
    b_fac.world.tiles[0].fg = 200
    b_fac.world.tiles[0].ready = True
    cek("factory step() panen provider", b_fac.fitur.factory.step() is True and b_fac.fitur.factory.dipanen == 1)

    b_wl = _make_bot(online=True)
    b_wl.gems = 2500
    cek("autobuywl step() beli saat gems cukup", b_wl.fitur.autobuywl.step() is True and b_wl.fitur.autobuywl.dibeli == 1)

    b_fl = _make_bot(online=True)
    b_fl.fitur.fleet.atur(worlds="A,B,C", bot_index=1, total_bots=2)
    cek("fleet assign_world", b_fl.fitur.fleet.assign_world() == "B")
    cek("fleet tile_range", b_fl.fitur.fleet.tile_range(100) == (50, 99))

    st = bot.fitur.status()
    cek("FiturBot.status() memuat semua fitur Zephyr", all(k in st for k in ZEPHYR_TASKS))
    bot.fitur.stop_semua()
    cek("FiturBot.stop_semua() aman", True)

    print("\n== 4. HTTP /api/feature untuk fitur Zephyr ==")
    from types import SimpleNamespace
    from lucifer.web import create_server
    dummy_runner = SimpleNamespace(
        engine=SimpleNamespace(bots={"Tester": bot}, parent=bot),
        _stop=SimpleNamespace(is_set=lambda: False),
    )
    httpd, _ = create_server(host="127.0.0.1", port=0, runner=dummy_runner)
    port = httpd.server_address[1]
    import threading as _th, urllib.request as _ur, json as _js
    t_srv = _th.Thread(target=httpd.serve_forever, daemon=True)
    t_srv.start()
    try:
        req = _ur.Request(
            f"http://127.0.0.1:{port}/api/feature",
            data=_js.dumps({"label": "Tester", "feature": "autoclear", "action": "start", "opts": {"skip_locked": True}}).encode(),
            headers={"Content-Type": "application/json"},
            method="POST",
        )
        with _ur.urlopen(req, timeout=5) as r:
            res_start = _js.loads(r.read().decode())
        cek("POST /api/feature autoclear start -> ok", res_start.get("ok") is True, str(res_start.get("error", "")))
        req2 = _ur.Request(
            f"http://127.0.0.1:{port}/api/feature",
            data=_js.dumps({"label": "Tester", "feature": "autoclear", "action": "stop"}).encode(),
            headers={"Content-Type": "application/json"},
            method="POST",
        )
        with _ur.urlopen(req2, timeout=5) as r:
            res_stop = _js.loads(r.read().decode())
        cek("POST /api/feature autoclear stop -> ok", res_stop.get("ok") is True)
    finally:
        httpd.shutdown()
        httpd.server_close()

    print(f"\n lulus: {lulus}   gagal: {gagal}")
    return 0 if gagal == 0 else 1


if __name__ == "__main__":
    raise SystemExit(main())
