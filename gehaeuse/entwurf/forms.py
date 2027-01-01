"""Three basic shapes for the Tonnenticker case, to choose from.

Concepts only: outer shape, light, openings. Screws, hooks and fits follow for
the chosen one. Writes one JSON file for the 3D view.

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
WALL, SKIN, GAP, WOOD = 2.2, 1.8, 0.4, 2.0
SEAM = PCB - T - B["usb"]["thickness"] / 2   # through the middle of the USB socket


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


def front_slab(outline, chamfer=1.4, inset=0.0, depth=2.0):
    """Front edge with a 45 degree chamfer, so it prints face down."""
    z = -SKIN if inset else 0
    o = outline.offset(-inset, JoinType.Round, quality=48) if inset else outline
    return hull(prism(o.offset(-chamfer, JoinType.Round, quality=48), z - 0.05, z), prism(o, z - chamfer - depth, z - chamfer))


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
    """Collects the solids of one shape in the face frame and splits them."""

    def __init__(self, tilt, flip):
        self.tilt, self.board, self.flip = tilt, Board(flip), flip
        self.parts = {}

    def to_world(self, m):
        return m.rotate((-self.tilt, 0, 0))

    def from_world(self, m):
        return m.rotate((self.tilt, 0, 0))

    def openings(self, outer, back_z=-60):
        """Everything every shape needs, as one solid to subtract."""
        g, d, u, b = B["glass"], B["ldr"], B["usb"], B["buttons"]
        x0, y0 = g["left"], g["bottom"]
        glass = rrect(x0 - GAP, x0 + g["width"] + GAP, y0 - GAP, y0 + g["height"] + GAP, 0.6)
        at = self.board.place
        cut = at(prism(glass, -3, 12))
        cut += at(hull(prism(glass, 3.3, 3.35), prism(glass.offset(0.8, JoinType.Miter), 4.1, 4.15)))   # shallow edge around the glass
        cut += at(cyl(d["x"], d["y"], 2.0, 0, 6) + cyl(d["x"], d["y"], 1.6, 2.2, 4.2, 2.8))
        pw, pt = u["plug_width"] / 2 + 0.6, u["plug_thickness"] / 2 + 0.6
        plug = CrossSection.square((2 * pt - 4, 2 * pw - 4), center=True).offset(2, JoinType.Round, quality=32)
        cut += at(Manifold.extrude(plug, 30).rotate((0, 90, 0)).translate((W + 0.5, u["y"], -T - u["thickness"] / 2)))
        for x in (b["reset_x"], b["boot_x"]):
            cut += at(cyl(x, b["y"], 1.1, back_z, -T - 4))
        return cut

    def split(self, outer, cavity, light, extra_cut=None, wood_region=None, light_cut=None):
        shell = outer - cavity
        ld = self.board.place(box(*[B["ldr"]["x"] + s for s in (-3.0, 2.9)], B["ldr"]["y"] - 5.2, B["ldr"]["y"] - 4.0, 0.1, 3))
        shell += ld ^ outer          # wall between light sensor and LED
        cut = self.openings(outer)
        if extra_cut: cut += extra_cut
        insert = (shell ^ light) - cut if light else None
        body = shell - cut - (light_cut if light_cut else light if light else Manifold())
        big = 400
        fhalf = box(-big, big, -big, big, SEAM, big)
        front, back = body ^ fhalf, body - fhalf
        self.parts = {"front": front, "back": back}
        if insert: self.parts["light"] = insert
        slab = box(-big, big, -big, big, -WOOD, 1) if wood_region is None else wood_region
        self.parts["wood"] = (front ^ slab)
        keep = (outer ^ box(-big, big, -big, big, -WOOD - 1.2, -WOOD)) ^ (slab.translate((0, 0, -WOOD)))
        l, d = B["led"], B["ldr"]
        keep -= self.board.place(box(l["x"] - 2.9, l["x"] + 2.9, l["y"] - 2.9, l["y"] + 2.9, 0, 2.2)
                                 + box(d["x"] - 2, d["x"] + 2, d["y"] - 2.6, d["y"] + 2.6, 0, 2.2))
        self.parts["front_wood"] = (front - slab) + (keep - cut - (light_cut or light or Manifold()))


def icon(cx, cy, s):
    """Small wheelie bin as a cut-out."""
    poly = lambda p: polygon([[(cx + x * s, cy + y * s) for x, y in p]])
    return (poly([(-.72, -1), (.72, -1), (.95, .55), (-.95, .55)]) + poly([(-1.15, .78), (1.15, .78), (1.15, 1.12), (.45, 1.12), (.45, 1.4), (-.45, 1.4), (-.45, 1.12), (-1.15, 1.12)]))


def slots(n, x0, pitch, w, y0, y1, z0, z1):
    s = Manifold()
    for i in range(n):
        s += prism(rrect(x0 + i * pitch, x0 + i * pitch + w, y0, y1, w / 2 - .01), z0, z1)
    return s


def desk():
    f = Form(20, False)
    x0, x1, y0, y1 = -6.5, W + 8.5, -6, H + 5
    def body(i):
        front = front_slab(rrect(x0, x1, y0, y1, 6), inset=i)
        ph = prism(rrect(x0 + 4 + i, x1 - 4 - i, 2 + i, 41 - i, 5), 0, 1).translate((0, 0, -40 + i))
        return hull(front, f.from_world(ph.translate((0, FLOOR, 0))))
    FLOOR = f.to_world(box(x0, x1, y0, y0 + .01, -2, -1.9)).bounding_box()[1]
    floor = lambda i: f.from_world(box(-300, 300, FLOOR + i, 300, -300, 300))
    outer, cav = body(0) ^ floor(0), body(WALL) ^ floor(WALL)
    light = prism(rrect(-30, 4.3, 3.2, 27.6, 2.5), SEAM + 1.2, 5)
    vents = f.from_world(slots(9, 15, 5.2, 2.2, FLOOR + 9, FLOOR + 22, -60, -30))
    vents += f.from_world(slots(9, 15, 5.2, 2.2, -32, -16, 0, 9).rotate((90, 0, 0)).translate((0, FLOOR + 5, -44)))
    f.split(outer, cav, light, vents)
    return f, FLOOR


def lid():
    f = Form(16, True)
    x0, x1, y0, y1 = -8.5, W + 7, -5, H + 3
    o = polygon([[(x0 + 3.5, y0), (x1 - 3.5, y0), (x1, y1), (x0, y1)]]).offset(-4, JoinType.Round, quality=48).offset(4, JoinType.Round, quality=48)
    zb = -19
    def body(i):
        oi = o.offset(-i, JoinType.Round, quality=48) if i else o
        return hull(front_slab(o, inset=i), prism(oi, zb + 2 + i, zb + 3 + i), prism(oi.offset(-2, JoinType.Round, quality=48), zb + i, zb + .1 + i))
    lo = rrect(x0 - 2, x1 + 2, H + 1.6, H + 10, 3)
    lidb = hull(prism(lo.offset(-1, JoinType.Round, quality=48), 1.6, 1.7), prism(lo, zb - 1, .6), prism(lo.offset(-1, JoinType.Round, quality=48), zb - 2, zb - 1.9))
    grip = hull(prism(rrect(W / 2 - 14, W / 2 + 14, H + 6, H + 13.5, 3), -12, -5))
    grip -= prism(rrect(W / 2 - 9, W / 2 + 9, H + 9.9, H + 11.6, .8), -20, 9)
    FLOOR = f.to_world(body(0)).bounding_box()[1] + .8
    wheel = lambda x: f.from_world(Manifold.cylinder(6, 8, 8, 64).rotate((0, 90, 0)).translate((x, FLOOR + 8, -31)))
    leg = hull(box(10, W - 10, 0, 22, zb, zb + 2), f.from_world(box(10, W - 10, FLOOR, FLOOR + 3, -37, -20)))
    inner = hull(box(12.2, W - 12.2, 3, 20, zb + .5, zb + 2.3), f.from_world(box(12.2, W - 12.2, FLOOR + 2.2, FLOOR + 4, -34.5, -20)))
    outer = (body(0) + lidb + grip + leg + wheel(4.3) + wheel(W - 10.3)) ^ f.from_world(box(-300, 300, FLOOR, 300, -300, 300))
    cav = body(WALL) + inner
    lx, ly = f.board.xy(B["led"]["x"], B["led"]["y"])
    sym = prism(icon(lx + .9, ly - 1.0, 3.3), -4, 5)
    pocket = prism(rrect(lx - 2.9, lx + 5.2, ly - 5.5, ly + 5.2, 1), -SKIN - 1.0, -.8)   # recess behind the symbol for the diffuser
    vents = slots(9, 15.5, 5.2, 2.2, 27, 40, -60, zb + 5)
    region = box(-90, 190, -90, H + 1.6, -WOOD, 1)
    f.split(outer, cav, None, vents + sym + (pocket ^ box(-90, 190, -90, 90, -4, -.8)), region)
    f.parts["light"] = (prism(rrect(lx - 2.7, lx + 5.0, ly - 5.3, ly + 5.0, 1), -SKIN, -.8)) - f.openings(outer)
    f.parts["light"] -= f.parts["front"]
    return f, FLOOR


def bin_():
    f = Form(12, False)
    y0, y1 = -9, H + 3.5
    o = polygon([[(-4, y0), (W + 6, y0), (W + 10.5, y1), (-8.5, y1)]]).offset(-3, JoinType.Round, quality=48).offset(3, JoinType.Round, quality=48)
    def body(i):
        backs = [f.from_world(box(-1 + i, W + 3 - i, BOT + i, BOT + i + 1, -30 + i, -29 + i)), f.from_world(box(-5.5 + i, W + 7.5 - i, TOP - 1, TOP, -43 + i, -42 + i))]
        return hull(front_slab(o, inset=i), *backs)
    bb = f.to_world(prism(o, -3, 0)).bounding_box()
    BOT, TOP = bb[1], bb[4]
    FLOOR = BOT - 7.5
    outer, cav = body(0), body(WALL)
    # domed lid along x, with a lip at the front and a grip
    zf = f.to_world(box(0, 1, y1, y1 + .1, -1, 0)).bounding_box()[5]
    prof = [(3.2 + zf, TOP), (3.2 + zf, TOP + 2.6)] + [(zf + 1.5 - 46 * t, TOP + 2.6 + 9.5 * np.sin(np.pi * min(1, .12 + t * .88)) ** .8) for t in np.linspace(0, 1, 28)] + [(-46, TOP)]
    lid_ = hull(*[Manifold.extrude(polygon([[(-z + 0, y) for z, y in prof]]), W + 23 - 2 * s).rotate((0, 90, 0)).translate((-10.5 + s, 0, 0)) for s in (0,)])
    lid_w = lid_
    for x in (8, W - 6):              # strengthening ribs on the lid
        lid_w += box(x, x + 4, TOP + 3, TOP + 12.9, -34, -8)
    grip = box(W / 2 - 15, W / 2 + 15, TOP - .4, TOP + 2.2, zf + 2, zf + 6.5)
    outer_w = f.from_world(lid_w + grip)
    wheels = Manifold()
    for x in (6, W - 12):
        for z in (-9, -30):
            wheels += Manifold.cylinder(5, 4.6, 4.6, 48).rotate((0, 90, 0)).translate((x, FLOOR + 4.6, z))
            wheels += box(x + 1, x + 4, FLOOR + 4, BOT + 1.5, z - 2.2, z + 2.2) + box(x - 1, x + 6, BOT - .8, BOT + 1, z - 4, z + 4)
    pins = Manifold.cylinder(W + 23, 2.6, 2.6, 48).rotate((0, 90, 0)).translate((-10.5, TOP - 9, -24))
    for s in (-1, 1):                 # vertical ribs, as pressed into sheet metal
        for z in (-14, -34):
            xo = W / 2 + 1 + s * (W / 2 + 4)
            pins += hull(box(xo - 1.5, xo + 1.5, BOT + 2, BOT + 3, z + 4, z + 6), box(xo - 1.5 + s * 4, xo + 1.5 + s * 4, TOP - 1, TOP, z, z + 3))
    outer = outer + outer_w + f.from_world(wheels + pins)
    # light leaves through the floor, below the LED
    lx, ly = B["led"]["x"], B["led"]["y"]
    glow = prism(rrect(lx - 4.2, lx + 9, -30, ly + 3.5, 1.5), -12.5, -SKIN)
    duct = glow ^ body(WALL - 1.2)
    lip = f.from_world(prism(rrect(1, 15, -11.5, -3.5, 1.5), 0, 20).rotate((-90, 0, 0)).translate((0, BOT + 6, 0)))
    vents = f.from_world(slots(9, 15, 5.2, 2.2, BOT + 14, BOT + 30, -70, -30))
    region = f.from_world(box(-90, 190, -90, TOP - .6, -90, 90)) ^ box(-90, 190, -90, 90, -WOOD, 1)
    f.split(outer, cav, None, vents + lip, region)
    liner = box(lx - 4, lx + 3, y0 + 4, ly + 3, -SKIN - .45, -SKIN)     # white paper behind the front wall
    f.parts["light"] = (liner ^ cav) - f.parts["front"]
    return f, FLOOR


def pack(m):
    me = m.to_mesh()
    v, t = np.asarray(me.vert_properties)[:, :3].astype("<f4"), np.asarray(me.tri_verts).astype("<u4")
    return {"v": base64.b64encode(v.tobytes()).decode(), "i": base64.b64encode(t.tobytes()).decode()}


def main(out):
    data = {}
    for key, make in (("pult", desk), ("deckel", lid), ("container", bin_)):
        f, floor = make()
        place = lambda m: f.to_world(m).translate((-W / 2, -floor, 0))
        solid = f.board.parts()
        parts = {}
        for name, m in f.parts.items():
            hit = {n: round((m ^ b).volume(), 2) for n, b, _ in solid}
            hit = {n: v for n, v in hit.items() if v > .01}
            pieces = sorted((p.volume() for p in m.decompose()), reverse=True)
            print(key, name, m.status().name, f"{m.volume() / 1000:.1f} cm3", "pieces", [round(p, 1) for p in pieces][:5], "HITS BOARD" if hit else "", hit or "")
            parts[name] = pack(place(m))
        whole = place(sum((m for n, m in f.parts.items() if n in ("front", "back")), Manifold())).bounding_box()
        g = B["image"]
        q = f.board.place(Manifold.cube((g["width"], g["height"], .02)).translate((g["left"], g["bottom"], B["glass"]["top_z"]))).bounding_box()
        pt = lambda x, y, z: [round(float(c), 3) for c in place(Manifold.cube((.001, .001, .001)).translate((x, y, z))).bounding_box()[:3]]
        lx, ly = f.board.xy(B["led"]["x"], B["led"]["y"])
        data[key] = {"parts": parts, "board": [{"name": n, "color": c, **pack(place(m))} for n, m, c in solid], "tilt": f.tilt, "grams": round(sum(f.parts[n].volume() for n in ("front", "back", "light")) * 1.24e-3),
                     "size": [round(whole[i + 3] - whole[i]) for i in range(3)], "screen": [pt(q[0], q[1], .03), pt(q[3], q[1], .03), pt(q[3], q[4], .03), pt(q[0], q[4], .03)],
                     "led": pt(lx, ly, PCB + 1.7), "usb": pt(*f.board.xy(W, B["usb"]["y"]), PCB - T - 1.6), "cable": -1 if f.flip else 1}
        print(key, "size", data[key]["size"])
    img = lambda n: "data:image/png;base64," + base64.b64encode((HERE.parent / f"docs/bilder/{n}.png").read_bytes()).decode()
    data["screens"] = {"normal": img("hauptansicht"), "reminder": img("rausstellen")}
    Path(out).write_text(json.dumps(data))
    print(Path(out).stat().st_size // 1024, "KB")


if __name__ == "__main__":
    main(sys.argv[1])
