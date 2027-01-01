"""Board dimensions, a simplified board and small helpers shared by all parts.

Face frame: x right, y up, z towards the viewer, glass surface at z = 0.
"""
import tomllib
from pathlib import Path
import numpy as np
from manifold3d import CrossSection, JoinType, Manifold

HERE = Path(__file__).parent
B = {s: {k: v["value"] for k, v in t.items()} for s, t in
     tomllib.loads((HERE / "board.toml").read_text()).items() if s != "sources"}
W, H, T = B["pcb"]["width"], B["pcb"]["height"], B["pcb"]["thickness"]
PCB = -B["glass"]["top_z"]           # front face of the PCB
WALL, SKIN, GAP, WOOD, COVER = 1.6, 1.6, 0.4, 2.0, 1.8
BACK = PCB - T - B["back"]["tallest"] - 0.6   # inside of the cover


def box(x0, x1, y0, y1, z0, z1):
    return Manifold.cube((x1 - x0, y1 - y0, z1 - z0)).translate((x0, y0, z0))


def polygon(rings):
    """Cross-section from one ring in either direction."""
    p = np.array(rings[0], float)
    area = np.sum(p[:, 0] * np.roll(p[:, 1], -1) - p[:, 1] * np.roll(p[:, 0], -1))
    return CrossSection([p if area > 0 else p[::-1]])


def rrect(x0, x1, y0, y1, r):
    return CrossSection.square((x1 - x0 - 2 * r, y1 - y0 - 2 * r)).translate((x0 + r, y0 + r)).offset(r, JoinType.Round, quality=48)


def prism(cs, z0, z1):
    return Manifold.extrude(cs, z1 - z0).translate((0, 0, z0))


def cyl(x, y, r, z0, z1, r1=None):
    return Manifold.cylinder(z1 - z0, r, r if r1 is None else r1, 48).translate((x, y, z0))


def rod(y, z, r, x0, x1):
    """Cylinder along x."""
    return Manifold.cylinder(x1 - x0, r, r, 64).rotate((0, 90, 0)).translate((x0, y, z))


def hull(*parts):
    return Manifold.batch_hull(list(parts))


class Board:
    def __init__(self, flip):
        self.flip = flip             # True: cable on the left

    def place(self, m):
        m = m.translate((0, 0, PCB))
        return m.rotate((0, 0, 180)).translate((W, H, 0)) if self.flip else m

    def xy(self, x, y):
        return (W - x, H - y) if self.flip else (x, y)

    def parts(self):
        h, g, l, d, a, u, b = (B[k] for k in ("holes", "glass", "led", "ldr", "antenna", "usb", "buttons"))
        m = B["lcd"]
        pcb = prism(rrect(0.3, W, 0, H, 1.2), -T, 0) - box(-1, a["depth"], a["bottom"], a["top"], -9, 9)
        for i in (0, 1):
            for j in (0, 1):
                pcb -= cyl(h["left"] + i * h["pitch_x"], h["bottom"] + j * h["pitch_y"], h["diameter"] / 2, -9, 9)
        z = -T
        white = (box(W - 6.2, W - 0.2, 27.7, 34.8, z - 4, z) + box(60.9, 65.3, 37.2, 43, z - 4.81, z) + box(44, 48.4, 37.2, 43, z - 4.81, z)
                 + box(7.25, 14.3, 0, 5.5, z - 4, z) + box(19.2, 26.3, 0, 5.5, z - 4, z))
        metal = (box(W + u["overhang"] - 7.4, W + u["overhang"], u["y"] - u["width"] / 2, u["y"] + u["width"] / 2, z - u["thickness"], z)
                 + box(31.2, 46, 0, 15, z - 1.9, z) + box(5.9, 23.4, 12.4, 30, z - 3.1, z - 0.8))
        btn = Manifold()
        for x in (b["reset_x"], b["boot_x"]):
            btn += box(x - 1.6, x + 1.6, b["y"] - 2.1, b["y"] + 2.1, z - b["height"], z)
        gl = box(g["left"], g["left"] + g["width"], g["bottom"], g["bottom"] + g["height"], B["glass"]["top_z"] - 1.5, B["glass"]["top_z"])
        lcd = box(m["left"], m["left"] + m["width"], m["bottom"], m["bottom"] + m["height"], 0, B["glass"]["top_z"] - 1.5)
        s = l["size"] / 2
        out = [("pcb", pcb, "#d9a21b"), ("lcd", lcd, "#c9ced2"), ("glass", gl, "#0b0c0f"),
               ("module", box(0, 6.0, a["bottom"] + .1, a["top"] - .1, z - 0.8, z) + box(6, 25, a["bottom"], a["top"], z - 0.8, z), "#15171c"),
               ("led", box(l["x"] - s, l["x"] + s, l["y"] - s, l["y"] + s, 0, l["top_z"]), "#f4f4f0"),
               ("ldr", box(d["x"] - d["width"] / 2, d["x"] + d["width"] / 2, d["y"] - d["height"] / 2, d["y"] + d["height"] / 2, 0, d["top_z"]), "#b5533c"),
               ("sockets", white, "#eeeae0"), ("metal", metal, "#b9bcc0"), ("buttons", btn, "#33363b"),
               ("switch", box(W - 21.5, W - 16.7, 40, H + 0.4, z - 1.5, z), "#8b9096")]
        return [(n, self.place(m), c) for n, m, c in out]
