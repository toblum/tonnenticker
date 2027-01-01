"""Checks the parts: closed, clear of the board and each other, printable, stable."""
import sys
import numpy as np
from common import *
import case

failed = False


def check(ok, text):
    global failed
    failed |= not ok
    print("ok    " if ok else "FAILED", text)


def read_stl(path):
    raw = path.read_bytes()
    n = int(np.frombuffer(raw[80:84], "<u4")[0])
    return np.frombuffer(raw[84:], dtype=[("n", "<f4", 3), ("p", "<f4", (3, 3)), ("a", "<u2")], count=n)["p"]


def solids(m):
    return [p for p in m.decompose() if p.volume() > .001]


p, board = case.parts(), Board(True).parts()
for name, m in p.items():
    check(m.status().name == "NoError" and len(solids(m)) == 1, f"{name}: closed, one piece, {m.volume() * 1.24e-3:.1f} g")
    hits = {n: round((m ^ b).volume(), 3) for n, b, _ in board if (m ^ b).volume() > .01}
    if name == "halter-1" or not name.startswith("halter"):
        check(not hits, f"{name}: clear of the board {hits or ''}")
    t = case.triangles(case.on_bed(name, m))
    n = np.cross(t[:, 1] - t[:, 0], t[:, 2] - t[:, 0])
    size = np.linalg.norm(n, axis=1)
    bad = (-n[:, 2] > .72 * size) & (t[:, :, 2].max(axis=1) > .02)
    area = (size[bad] / 2).sum()
    limit = 24 if name.startswith("vorderteil") else 29 if "-holz-" in name else 1   # bridge over the USB opening, 0.8 mm ledge
    check(area < limit, f"{name}: unsupported {area:.1f} mm2 at heights {sorted({round(float(z), 1) for z in t[bad][:, :, 2].mean(axis=1)})[:6]}")

for front, light in (("vorderteil", "leuchteinsatz"), ("vorderteil-fuer-holzfront", "leuchteinsatz-holz")):
    used = [front, "rueckteil", "halter-1", f"{light}-3"]
    for i, a in enumerate(used):
        for b in used[i + 1:]:
            v = (p[a] ^ p[b]).volume()
            check(v < .01, f"{a} / {b}: overlap {v:.3f} mm3")
    s = p[front]
    check((p["rueckteil"].translate((0, 0, -.5)) ^ (s ^ box(70, 99, -9, 60, -99, 9))).volume() > 5, f"{front}: lip holds the cover on the right")
    check((p["rueckteil"].translate((0, 0, .1)) ^ s).volume() > 1, f"{front}: cover rests on bosses and stops")
    check((p[f"{light}-3"].translate((0, 0, .7)) ^ s).volume() > .1, f"{light}: cannot fall out at the front")
    # closing: right edge hooked in with at most 0.6 mm of movement, left side swings down
    worst = 0
    pivot = (case.X1 - case.WALL - 1, 0, case.BACK)
    for a in (.5, 1, 2, 4, 8, 15):
        r = p["rueckteil"].translate([-c for c in pivot]).rotate((0, -a, 0)).translate(pivot)
        best = min((r.translate((dx, 0, dz)) ^ s).volume() for dx in (-.6, -.4, -.2, 0, .2) for dz in (-.6, -.5, -.4, -.2, 0))
        worst = max(worst, best)
    check(worst < .05, f"{front}: cover swings in, tightest spot {worst:.3f} mm3")
    g, d, t = B["glass"], B["ldr"], B["glass"]["top_z"]         # chamfers must be widest at the very front
    probe = lambda x, y: (case.at(box(x - .1, x + .1, y - .1, y + .1, t - .08, t - .01)) ^ (s if front == "vorderteil" else case.wood_front())).volume()
    check(probe(g["left"] - case.GAP_X - .4, H / 2) + probe(d["x"] - 2.3, d["y"]) < 1e-4, f"{front}: glass and sensor openings widen up to the front")
pcb = dict((n, m) for n, m, _ in board)["pcb"]
check((pcb.translate((0, 0, .1)) ^ p["vorderteil"]).volume() > 1, "board rests on the posts in front")
check((pcb.translate((0, 0, -.1)) ^ p["halter-1"]).volume() > 1, "board is held from behind")
check((pcb.translate((1, 0, 0)) ^ p["vorderteil"]).volume() > .5 and (pcb.translate((0, 1, 0)) ^ p["vorderteil"]).volume() > .5, "pins keep the board from sliding")
led = dict((n, m) for n, m, _ in board)["led"]
for n in case.DIFFUSERS:
    for k in ("", "holz-"):
        gap = p[f"leuchteinsatz-{k}{n}"].min_gap(led, 5)
        check(gap > .3, f"leuchteinsatz-{k}{n}: {gap:.2f} mm to the LED")

# tipping: 1.24 g/cm3 for the parts, about 2 g/cm3 for the board
g, moment = 0.0, np.zeros(3)
for m, rho in [(p[n], 1.24e-3) for n in ("vorderteil", "rueckteil", "halter-1")] + [(m, 2.0e-3) for _, m, _ in board]:
    w = case.to_world(m)
    t = case.triangles(w).astype(float)
    v = np.einsum("ij,ij->i", t[:, 0], np.cross(t[:, 1], t[:, 2])) / 6
    g, moment = g + v.sum() * rho, moment + (t.sum(axis=1) / 4 * v[:, None]).sum(axis=0) * rho
c = moment / g
f = to = None
corner = case.to_world(box(0, 1, case.Y0, case.Y0 + .01, -1.01, -1)).bounding_box()[5]
top = case.to_world(box(0, 1, H, H + .01, -.01, 0)).bounding_box()
lever = (top[1] - case.FLOOR) * np.cos(np.radians(case.TILT)) - (top[5] + case.REACH) * np.sin(np.radians(case.TILT))
push = g * 9.81e-3 * (c[2] + case.REACH) / max(lever, .01)
check(corner - c[2] > 5 and c[2] + case.REACH > 5, f"stands: about {g:.0f} g, {corner - c[2]:.0f} mm behind the front edge, {c[2] + case.REACH:.0f} mm before the end of the feet")
print("       tips backwards when pushed at the top edge with", f"{push:.1f} N" if lever > .5 else "any normal tap: no, the push goes into the feet")

for path in sorted((HERE / "druck").glob("*.stl")):
    t = read_stl(path)
    e = np.round(np.concatenate([t[:, [0, 1]], t[:, [1, 2]], t[:, [2, 0]]]), 4)
    a, b = (x[np.lexsort(x.T)] for x in (e.reshape(-1, 6), e[:, ::-1].reshape(-1, 6)))
    volume = np.einsum("ij,ij->i", t[:, 0], np.cross(t[:, 1], t[:, 2])).sum() / 6
    dims = np.ptp(t.reshape(-1, 3), axis=0)
    check(np.array_equal(a, b) and volume > 0 and abs(t[:, :, 2].min()) < 1e-4, f"{path.name}: closed, on the bed, {dims.round(1)} mm")
sys.exit(failed)
