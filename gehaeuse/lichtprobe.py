"""Light test: the left end of the case and three diffusers to compare.

Checks how evenly the LED lights the strip, before the whole case is printed.
Also shows whether the hole, the glass edge and the light sensor sit where
board.toml says.

    python gehaeuse/lichtprobe.py        writes gehaeuse/druck/lichtprobe-*.stl
"""
import numpy as np
from common import *

L, D, G, HOLE = B["led"], B["ldr"], B["glass"], B["holes"]
LENGTH, WIDTH = 15.0, 6.6            # visible light strip
RIGHT = 5.0                          # its right edge, keeps a web next to the glass
X0, X1, Y0, Y1 = RIGHT - WIDTH, RIGHT, L["y"] - LENGTH / 2, L["y"] + LENGTH / 2
TAPER, FLARE = 0.8, 0.8              # the window widens towards the back, so nothing falls out
PLAY = 0.15                          # per side, between diffuser and window
SKIRT = 0.8                          # wall of the white light box
LED_TOP = PCB + L["top_z"]
LAYER = 0.2
# thickness at the ends and above the LED, in whole layers
DIFFUSERS = {1: (0.8, 0.8), 2: (0.8, 1.4), 3: (0.6, 1.8)}


def window(offset=0.0):
    """The strip through the front wall: straight, then wider at 45 degrees."""
    c = lambda d: rrect(X0 - d, X1 + d, Y0 - d, Y1 + d, 2.4 + d)
    z = -(SKIN - TAPER)
    return prism(c(offset), z, 1) + hull(prism(c(offset), z - .001, z), prism(c(offset + FLARE), -SKIN - .001, -SKIN)) + prism(c(offset + FLARE), -SKIN - .5, -SKIN)


def frame():
    x0, x1, y0, y1, deep = -6.5, 20.0, -7.5, H + 4.5, PCB - T - 2.0
    o = rrect(x0, x1 + 20, y0, y1, 6) ^ rrect(x0, x1, y0 - 9, y1 + 9, .01)
    i = lambda d: o.offset(-d, JoinType.Round, quality=48)
    solid = hull(prism(i(1), -.05, 0), prism(o, deep, -1))
    inside = rrect(x0 + WALL, x1 + 30, y0 + WALL, y1 - WALL, 6 - WALL)      # open at the right
    shell = solid - prism(inside, deep - 1, -SKIN)
    shell -= prism(rrect(G["left"] - GAP, 60, G["bottom"] - GAP, G["bottom"] + G["height"] + GAP, .6), -9, 9)
    hx, hy = HOLE["left"], HOLE["bottom"] + HOLE["pitch_y"]
    shell += cyl(hx, hy, 2.5, PCB, -SKIN + .1)                               # the board rests here
    shell += cyl(hx, hy, 1.3, PCB - T, PCB) + cyl(hx, hy, .8, PCB - T - .8, PCB - T, 1.3)
    for x in (1.0, 14.0):                                                    # keep the board straight
        shell += box(x, x + 1.6, y0 + .5, -.4, deep, -SKIN + .1) + box(x, x + 1.6, H + .4, y1 - .5, deep, -SKIN + .1)
    sensor = cyl(D["x"], D["y"], 1.7, -9, 1) + cyl(D["x"], D["y"], 1.7, -1.5, .1, 2.6)
    return shell - window() - sensor


def diffuser(number):
    """White part: lit face in front, skirt around the LED behind it."""
    ends, middle = DIFFUSERS[number]
    outer = window(-PLAY).trim_by_plane((0, 0, -1), 0).trim_by_plane((0, 0, 1), -SKIN - .01)
    c = lambda d: rrect(X0 - d, X1 + d, Y0 - d, Y1 + d, 2.4 + d)
    skirt = prism(c(FLARE - PLAY), PCB + .1, -SKIN)
    back = c(FLARE - PLAY - SKIRT)
    hollow = hull(prism(c(-PLAY - SKIRT), -ends - .001, -ends), prism(back, -SKIN - .001, -SKIN)) + prism(back, PCB, -SKIN)
    body = outer + skirt - hollow
    for n in range(round((middle - ends) / LAYER)):      # terraces, thickest above the LED
        r = 6.6 - 4.0 * n / max(1, round((middle - ends) / LAYER) - 1)
        body += prism(CrossSection.circle(r, 48).translate((L["x"], L["y"])) ^ c(-PLAY - SKIRT + .1), -ends - (n + 1) * LAYER, -ends + .01)
    s = L["size"] / 2 + .4
    body -= box(L["x"] - s, 20, L["y"] - s, L["y"] + s, -9, LED_TOP + .4)   # room for the LED
    for n in range(number):                              # one to three notches tell them apart
        body -= box(-.6 + n * 1.6, .2 + n * 1.6, Y1 - .5, Y1 + 3, -9, PCB + .9)
    return body


def face_down(m):
    """Front on the print bed, corner at the origin."""
    m = m.rotate((180, 0, 0))
    b = m.bounding_box()
    return m.translate((-b[0], -b[1], -b[2]))


def write_stl(path, m):
    """Binary STL with outward normals."""
    me = m.to_mesh()
    p = np.asarray(me.vert_properties)[:, :3][np.asarray(me.tri_verts)].astype("<f4")
    n = np.cross(p[:, 1] - p[:, 0], p[:, 2] - p[:, 0])
    n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)
    rec = np.zeros(len(p), dtype=[("n", "<f4", 3), ("p", "<f4", (3, 3)), ("a", "<u2")])
    rec["n"], rec["p"] = n, p
    path.write_bytes(b"Tonnenticker".ljust(80) + np.uint32(len(p)).tobytes() + rec.tobytes())


def parts():
    return {"rahmen": frame(), **{f"einsatz-{n}": diffuser(n) for n in DIFFUSERS}}


if __name__ == "__main__":
    out = HERE / "druck"
    out.mkdir(exist_ok=True)
    p = parts()
    write_stl(out / "lichtprobe-rahmen.stl", face_down(p["rahmen"]))
    plate = Manifold()
    for n in DIFFUSERS:
        plate += face_down(p[f"einsatz-{n}"]).translate(((n - 1) * 14, 0, 0))
    write_stl(out / "lichtprobe-einsaetze.stl", plate)
