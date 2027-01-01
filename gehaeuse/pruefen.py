"""Checks the printable parts: closed, in one piece, clear of the board, no supports."""
import sys
import numpy as np
from common import *
import lichtprobe

failed = False


def check(ok, text):
    global failed
    failed |= not ok
    print("ok    " if ok else "FAILED", text)


def read_stl(path):
    raw = path.read_bytes()
    n = int(np.frombuffer(raw[80:84], "<u4")[0])
    return np.frombuffer(raw[84:], dtype=[("n", "<f4", 3), ("p", "<f4", (3, 3)), ("a", "<u2")], count=n)["p"]


parts, board = lichtprobe.parts(), Board(False).parts()
for name, m in parts.items():
    check(m.status().name == "NoError" and len([p for p in m.decompose() if p.volume() > .001]) == 1, f"{name}: closed, one piece, {m.volume() * 1.24e-3:.1f} g")
    hits = {n: round((m ^ b).volume(), 3) for n, b, _ in board if (m ^ b).volume() > .001}
    check(not hits, f"{name}: clear of the board {hits or ''}")
    me = m.to_mesh()
    p = np.asarray(me.vert_properties)[:, :3][np.asarray(me.tri_verts)]
    n = np.cross(p[:, 1] - p[:, 0], p[:, 2] - p[:, 0])
    size = np.linalg.norm(n, axis=1)
    bad = (n[:, 2] > .72 * size) & (p[:, :, 2].max(axis=1) < -.01)      # printed face down
    check((size[bad] / 2).sum() < .5, f"{name}: overhangs {(size[bad] / 2).sum():.1f} mm2")
f = parts["rahmen"]
for n in lichtprobe.DIFFUSERS:
    d = parts[f"einsatz-{n}"]
    check((d ^ f).volume() < .001, f"einsatz-{n}: fits the window")
    check((d.translate((0, 0, .6)) ^ f).volume() > .1, f"einsatz-{n}: cannot fall out at the front")
    gap = d.min_gap(dict((a, b) for a, b, _ in board)["led"], 5)
    check(gap > .2, f"einsatz-{n}: {gap:.2f} mm to the LED")
for path in sorted((HERE / "druck").glob("*.stl")):
    p = read_stl(path)
    e = np.round(np.concatenate([p[:, [0, 1]], p[:, [1, 2]], p[:, [2, 0]]]), 4)
    there, back = e.reshape(-1, 6), e[:, ::-1].reshape(-1, 6)
    a, b = (x[np.lexsort(x.T)] for x in (there, back))
    volume = np.einsum("ij,ij->i", p[:, 0], np.cross(p[:, 1], p[:, 2])).sum() / 6
    dims = np.ptp(p.reshape(-1, 3), axis=0)
    check(np.array_equal(a, b) and volume > 0, f"{path.name}: every edge closed, {dims.round(1)} mm")
    check(abs(p[:, :, 2].min()) < 1e-4, f"{path.name}: stands on the bed")
sys.exit(failed)
