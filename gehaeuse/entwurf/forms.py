"""Three basic shapes for the Tonnenticker case, to choose from.

Concepts only: outer shape, light, openings, screws. Hooks, board supports and
fits follow for the chosen one. Writes one JSON file for the 3D view.

Face frame: x right, y up, z towards the viewer, glass surface at z = 0.
"""
import base64, json, sys, tomllib
from pathlib import Path
import numpy as np
from manifold3d import CrossSection, JoinType, Manifold

HERE = Path(__file__).parents[1]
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
        lcd = box(8, 68.26, 0.2, 42.92, 0, B["glass"]["top_z"] - 1.5)
        s = l["size"] / 2
        out = [("pcb", pcb, "#d9a21b"), ("lcd", lcd, "#c9ced2"), ("glass", gl, "#0b0c0f"),
               ("module", box(0, 6.0, a["bottom"] + .1, a["top"] - .1, z - 0.8, z) + box(6, 25, a["bottom"], a["top"], z - 0.8, z), "#15171c"),
               ("led", box(l["x"] - s, l["x"] + s, l["y"] - s, l["y"] + s, 0, l["top_z"]), "#f4f4f0"),
               ("ldr", box(d["x"] - d["width"] / 2, d["x"] + d["width"] / 2, d["y"] - d["height"] / 2, d["y"] + d["height"] / 2, 0, d["top_z"]), "#b5533c"),
               ("sockets", white, "#eeeae0"), ("metal", metal, "#b9bcc0"), ("buttons", btn, "#33363b"),
               ("switch", box(W - 21.5, W - 16.7, 40, H + 0.4, z - 1.5, z), "#8b9096")]
        return [(n, self.place(m), c) for n, m, c in out]


class Form:
    """Shallow shell, printed face down, and a flat cover, printed inside down.

    Whatever stands out of the back of the cover grows upwards in the print, so
    neither part needs supports.
    """

    def __init__(self, tilt, flip, outline, floor_y=None, pieces=None, holes=None):
        self.tilt, self.flip, self.board, self.outline = tilt, flip, Board(flip), outline
        o = lambda d: outline.offset(d, JoinType.Round, quality=48)
        self.solid = Manifold()
        for c in pieces or [outline]:    # convex pieces, each with chamfered edges
            i = lambda d: c.offset(d, JoinType.Round, quality=48)
            self.solid += hull(prism(i(-1), -.05, 0), prism(c, BACK - COVER + .8, -1), prism(i(-.8), BACK - COVER, BACK - COVER + .05))
        if holes:
            self.solid -= prism(holes, -99, 9)
        cavity = prism(o(-WALL), BACK, -SKIN)
        self.floor = None
        if floor_y is not None:          # flat underside, resting on the desk
            self.floor = self.to_world(box(0, 1, floor_y, floor_y + .001, -1.001, -1)).bounding_box()[1]
            self.solid ^= self.above(0)
            cavity ^= self.above(WALL)
        # screws beside the board at the socket end, far from the antenna
        inner = BACK - .01
        self.screws = [self.board.xy(W + 4.6, y) for y in (3.0, H - 3.0)]
        boss = drill = Manifold()
        for x, y in self.screws:
            boss += cyl(x, y, 3.9, BACK, -SKIN + .1)
            drill += cyl(x, y, 2.0, inner, BACK + 6) + cyl(x, y, 1.7, BACK - 9, BACK + .1) + cyl(x, y, 3.2, BACK - COVER - .1, BACK - COVER + 1.1, 1.7)
        d = B["ldr"]
        wall = self.board.place(box(d["x"] - 3, d["x"] + 2.9, d["y"] - 5.2, d["y"] - 4, .1, 3))
        shell = (self.solid - cavity + ((boss + wall) ^ self.solid)) - drill
        self.shell, self.cover, self.drill = shell.trim_by_plane((0, 0, 1), BACK), self.solid.trim_by_plane((0, 0, -1), -BACK) - drill, drill
        self.parts = {}

    def to_world(self, m):
        return m.rotate((-self.tilt, 0, 0))

    def from_world(self, m):
        return m.rotate((self.tilt, 0, 0))

    def above(self, d):
        return self.from_world(box(-300, 300, self.floor + d, 300, -300, 300))

    def openings(self):
        g, d, u, b = B["glass"], B["ldr"], B["usb"], B["buttons"]
        glass = rrect(g["left"] - GAP, g["left"] + g["width"] + GAP, g["bottom"] - GAP, g["bottom"] + g["height"] + GAP, .6)
        at = self.board.place
        cut = at(prism(glass, -.5, 12))
        cut += at(hull(prism(glass, 3.5, 3.55), prism(glass.offset(.6, JoinType.Miter), 4.1, 4.15)))
        cut += at(cyl(d["x"], d["y"], 1.7, 0, 6) + cyl(d["x"], d["y"], 1.7, 2.6, 4.2, 2.6))
        pw, pt = u["plug_width"] / 2 + .6, u["plug_thickness"] / 2 + .6
        plug = CrossSection.square((2 * pt - 4, 2 * pw - 4), center=True).offset(2, JoinType.Round, quality=32)
        cut += at(Manifold.extrude(plug, 30).rotate((0, 90, 0)).translate((W + .7, u["y"], -T - u["thickness"] / 2)))
        for x in (b["reset_x"], b["boot_x"]):
            cut += at(cyl(x, b["y"], 1.2, BACK - PCB - 9, -T - 4))
        return cut

    def finish(self, light, cover_extra=None, cover_cut=None, front_cut=None, wood=None):
        """light: cross-section of the light window, filled by a white part."""
        cut = self.openings()
        l, d = B["led"], B["ldr"]
        room = self.board.place(box(l["x"] - 2.9, l["x"] + 2.9, l["y"] - 2.9, l["y"] + 2.9, 0, 2.3) + box(d["x"] - 2, d["x"] + 2, d["y"] - 2.6, d["y"] + 2.6, 0, 2.2))
        window = prism(light, -6, 1)
        front_cut = front_cut or Manifold()
        front = self.shell - cut - window - front_cut
        big = 300
        wood = wood or box(-big, big, -big, big, -WOOD, 1)
        inner = self.solid ^ box(-big, big, -big, big, -WOOD - 1.2, -WOOD) ^ wood.translate((0, 0, -WOOD))
        cover = self.cover + (cover_extra - self.solid if cover_extra else Manifold()) - cut - (cover_cut or Manifold()) - self.drill
        self.parts = {"front": front, "back": cover, "wood": (self.shell ^ wood) - cut - window - front_cut,
                      "front_wood": ((self.shell - wood) + inner) - cut - window - room - self.drill,
                      "light": prism(light, -2.3, 0)}


def icon(cx, cy, s):
    """Small wheelie bin as a cut-out."""
    poly = lambda p: polygon([[(cx + x * s, cy + y * s) for x, y in p]])
    return (poly([(-.72, -1), (.72, -1), (.95, .55), (-.95, .55)]) + poly([(-1.15, .78), (1.15, .78), (1.15, 1.12), (.45, 1.12), (.45, 1.4), (-.45, 1.4), (-.45, 1.12), (-1.15, 1.12)]))


def slots(n, x0, pitch, w, y0, y1, z0, z1):
    s = Manifold()
    for i in range(n):
        s += prism(rrect(x0 + i * pitch, x0 + i * pitch + w, y0, y1, w / 2 - .01), z0, z1)
    return s


def foot(f, x0, x1, reach, notch):
    """Foot of the L: a plate on the desk, with ribs where it meets the cover."""
    zb = BACK - COVER
    plan = CrossSection.square((x1 - x0, 60)).translate((x0, -60)) ^ rrect(x0, x1, -reach, 40, 7)
    m = (x0 + x1) / 2
    plan -= rrect(m - notch / 2, m + notch / 2, -reach - 40, -reach + 13, 9)
    plate = f.from_world(Manifold.extrude(plan, 2.6).rotate((-90, 0, 0)).translate((0, f.floor, 0)).mirror((0, 0, 1)))
    ribs = Manifold()
    for x in (x0 + 4, x1 - 6.4):
        ribs += hull(f.from_world(box(x, x + 2.4, f.floor, f.floor + 1, -reach + 10, -14)), box(x, x + 2.4, f.outline.bounds()[1] + 5, f.outline.bounds()[1] + 19, zb, zb + .5))
    out = (plate + ribs) ^ f.above(0)
    return out.trim_by_plane((0, 0, -1), -(zb + .6))


def angle():
    o = rrect(-6.5, W + 9, -7.5, H + 4.5, 6)
    f = Form(17, False, o, -7.5)
    light = rrect(-3.4, 4.2, 3.4, 27.4, 3.6)
    f.finish(light, foot(f, 6, W - 4, 44, 34), slots(9, 15.5, 5.2, 2.4, 14, 31, -40, 0))
    return f


def lid():
    x0, x1, y0, y1 = -9, W + 7.5, -7.5, H + 2.4
    body = polygon([[(x0 + 2.5, y0), (x1 - 2.5, y0), (x1, y1 + 2), (x0, y1 + 2)]]).offset(-4, JoinType.Round, quality=48).offset(4, JoinType.Round, quality=48)
    cap = rrect(x0 - 2.6, x1 + 2.6, y1, y1 + 8.5, 2.6)
    grip = rrect(W / 2 - 15, W / 2 + 15, y1 + 3, y1 + 14, 3)
    hole = rrect(W / 2 - 10.5, W / 2 + 10.5, y1 + 8.5, y1 + 11.4, 1.2)
    f = Form(15, True, body + cap + grip - hole, y0, [body, cap, grip], hole)
    lx, ly = f.board.xy(B["led"]["x"], B["led"]["y"])
    zf = -40
    wheels = Manifold()
    for x in (2, W - 9):
        guard = polygon([[(0, -7.5), (-26, -7.5), (-26, -6.5), (0, 6)]])      # carries the wheel in the print
        w = Manifold.extrude(CrossSection.batch_hull([CrossSection.circle(7.5, 64), guard.translate((0, 0)) ^ CrossSection.square((60, 4)).translate((-30, -7.5))]), 7) - Manifold.cylinder(1, 4.6, 4.6, 48).translate((0, 0, -.01 if x < 9 else 6.01))
        wheels += f.from_world(w.rotate((0, 90, 0)).translate((x, f.floor + 7.5, zf)))
    extra = foot(f, 2, W - 2, 40, 34) + wheels
    line = box(-90, 190, y1 - .5, y1 + .5, -.7, 1)
    f.finish(icon(lx + 1.7, ly - .8, 3.1), extra, slots(9, 15.5, 5.2, 2.4, 14, 31, -40, 0), line, box(-90, 190, -90, y1, -WOOD, 1))
    return f


def telly():
    o = rrect(-10, W + 11, -7.5, H + 7.5, 9)
    f = Form(10, True, o)
    (lx, ly), (dx, dy) = (f.board.xy(B[k]["x"], B[k]["y"]) for k in ("led", "ldr"))
    kx = W + .6                                   # both knobs on one line
    ring = lambda y: prism(CrossSection.circle(6.3, 64).translate((kx, y)) - CrossSection.circle(5.5, 64).translate((kx, y)), -.6, 1)
    grille = Manifold()
    for i in range(4):
        grille += prism(rrect(kx - 4.5, kx + 4.5, 17.6 + i * 2.6, 18.8 + i * 2.6, .55), -6, 1)
    f.finish(CrossSection.circle(4.6, 64).translate((kx, ly)), None, slots(9, 15.5, 5.2, 2.4, 14, 31, -40, 0), ring(ly) + ring(dy) + grille)
    # two flat side pieces: cradle with splayed legs, print or cut from 4 mm wood
    lo = f.to_world(f.solid).bounding_box()[1]
    slab = f.to_world(hull(f.solid.translate((0, 0, .12)), f.solid.translate((0, 0, -.12))))
    c = lambda z, y, r: CrossSection.circle(r, 32).translate((-z, lo + y))
    h = lambda *p: CrossSection.batch_hull(list(p))
    side = h(c(4, -2.2, 2.4), c(-20, -3.5, 2.4)) + h(c(4, -2.2, 2.4), c(4.6, 3, 1.9)) + h(c(-18, -3, 2.6), c(-20.5, 20, 1.8))
    side += h(c(0, -3, 3.4), c(8, -15, 1.7)) + h(c(-17, -3, 3.4), c(-33, -15, 1.7))
    legs = Manifold()
    for x in (6, W - 7):
        legs += Manifold.extrude(side, 4).rotate((0, 90, 0)).translate((x, 0, 0)) - slab
    f.parts["legs"] = f.from_world(legs)
    f.floor = lo - 16.7
    return f


def pack(m):
    me = m.to_mesh()
    v, t = np.asarray(me.vert_properties)[:, :3].astype("<f4"), np.asarray(me.tri_verts).astype("<u4")
    return {"v": base64.b64encode(v.tobytes()).decode(), "i": base64.b64encode(t.tobytes()).decode()}


def main(out):
    data = {}
    for key, make in (("winkel", angle), ("deckel", lid), ("fernseher", telly)):
        f = make()
        floor = f.floor
        place = lambda m: f.to_world(m).translate((-W / 2, -floor, 0))
        solid = f.board.parts()
        parts = {}
        for name, m in f.parts.items():
            hit = {n: round((m ^ b).volume(), 2) for n, b, _ in solid}
            hit = {n: v for n, v in hit.items() if v > .01}
            pieces = sorted((p.volume() for p in m.decompose()), reverse=True)
            print(key, name, m.status().name, f"{m.volume() / 1000:.1f} cm3", "pieces", [round(p, 1) for p in pieces][:5], "HITS BOARD" if hit else "", hit or "")
            parts[name] = pack(place(m))
        for name, bed in (("front", 0), ("front_wood", None), ("back", BACK)):
            m = f.parts[name].to_mesh()
            p = np.asarray(m.vert_properties)[:, :3][np.asarray(m.tri_verts)]
            n = np.cross(p[:, 1] - p[:, 0], p[:, 2] - p[:, 0])
            area = np.linalg.norm(n, axis=1) / 2 + 1e-12
            low = p[:, :, 2].max() if bed is None else bed
            bad = (n[:, 2] / (2 * area) > .72) & (p[:, :, 2].max(axis=1) < low - .05)
            print(key, name, f"overhang {area[bad].sum():.0f} mm2", "at z", sorted({round(float(z), 1) for z in p[bad][:, :, 2].mean(axis=1)}, reverse=True)[:8])
        whole = place(sum((m for n, m in f.parts.items() if n in ("front", "back", "legs")), Manifold())).bounding_box()
        g = B["image"]
        q = f.board.place(Manifold.cube((g["width"], g["height"], .02)).translate((g["left"], g["bottom"], B["glass"]["top_z"]))).bounding_box()
        pt = lambda x, y, z: [round(float(c), 3) for c in place(Manifold.cube((.001, .001, .001)).translate((x, y, z))).bounding_box()[:3]]
        lx, ly = f.board.xy(B["led"]["x"], B["led"]["y"])
        data[key] = {"parts": parts, "board": [{"name": n, "color": c, **pack(place(m))} for n, m, c in solid], "tilt": f.tilt, "grams": round(sum(f.parts[n].volume() for n in ("front", "back", "light", "legs") if n in f.parts) * 1.24e-3),
                     "size": [round(whole[i + 3] - whole[i]) for i in range(3)], "screen": [pt(q[0], q[1], .03), pt(q[3], q[1], .03), pt(q[3], q[4], .03), pt(q[0], q[4], .03)],
                     "led": pt(lx, ly, PCB + 1.7), "usb": pt(*f.board.xy(W, B["usb"]["y"]), PCB - T - 1.6), "cable": -1 if f.flip else 1}
        print(key, "size", data[key]["size"])
    img = lambda n: "data:image/png;base64," + base64.b64encode((HERE.parent / f"docs/bilder/{n}.png").read_bytes()).decode()
    data["screens"] = {"normal": img("hauptansicht"), "reminder": img("rausstellen")}
    Path(out).write_text(json.dumps(data))
    print(Path(out).stat().st_size // 1024, "KB")


if __name__ == "__main__":
    main(sys.argv[1])
