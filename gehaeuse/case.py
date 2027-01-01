"""Case for the Tonnenticker: shallow shell, holder for the board, cover with feet.

    python gehaeuse/case.py              writes the print files to gehaeuse/druck/
    python gehaeuse/case.py view FILE    writes the solids for the 3D view

Cable on the left, LED at the top right, light sensor at the bottom right.
Every part prints without supports.
"""
import base64, json, sys
import numpy as np
from common import *

TILT = 24.0                          # a flatter angle would tip when tapped at the top edge
WALL = 1.6
GAP_X = 0.6                          # beside the glass, its position along the board is only estimated
PLAY = 0.2                           # per side, between cover and shell
COVER = 2.0
BACK = -11.5                         # inside of the cover
REAR = BACK - COVER
X0, X1, Y0, Y1 = -9.0, W + 6.5, -7.5, H + 4.5
OUTLINE = rrect(X0, X1, Y0, Y1, 6)
LIP_Y = (4.0, 38.0)                  # lip that holds the cover on the side without screws
SCREW_X, SCREWS = -4.6, (4.6, H - 3.0)
INSERT_D, INSERT_DEPTH = 4.0, 6.0    # hole for an M3 heat-set insert
POST_R, PIN_R = 2.5, 1.25
FEET = ((0.5, 11.5), (64.0, 75.0))
REACH, FOOT_T = 58.0, 3.0            # depth on the desk, thickness of the feet
PCB_THICKNESSES = (1.5, 1.7)         # measured about 1.5: a snug holder and a looser one
LED_Y, LED_X = B["led"]["y"], B["led"]["x"]
LIGHT = (-1.8, 4.8, LED_Y - 7.5, LED_Y + 7.5)   # window in the frame of the board
DIFFUSERS = {1: (0.8, 0.8), 2: (0.8, 1.4), 3: (0.6, 1.8)}   # thickness at the ends, above the LED
at = Board(True).place

to_world = lambda m: m.rotate((-TILT, 0, 0))
from_world = lambda m: m.rotate((TILT, 0, 0))
FLOOR = to_world(box(0, 1, Y0, Y0 + .001, -1.001, -1)).bounding_box()[1]
above = lambda d: from_world(box(-300, 300, FLOOR + d, 300, -300, 300))
grow = lambda cs, d: cs.offset(d, JoinType.Round, quality=48)
board_frame = lambda m: at(m.translate((0, 0, -PCB)))      # x, y of the board, z of the face


def skin(wood):
    """Front and inside of the printed front wall."""
    return (-WOOD, -WOOD - 1.2) if wood else (0.0, -1.6)


def strip(d=0.0):
    return rrect(LIGHT[0] - d, LIGHT[1] + d, LIGHT[2] - d, LIGHT[3] + d, 2.4 + d)


def window(wood, d=0.0):
    """Light window. Wider at the back, so a diffuser cannot fall out."""
    inside = skin(wood)[1]
    if wood:
        return prism(strip(d), inside - .01, 1) + prism(strip(.8 + d), inside - .9, inside)
    return prism(strip(d), -.8, 1) + hull(prism(strip(d), -.801, -.8), prism(strip(.8 + d), inside - .001, inside)) + prism(strip(.8 + d), inside - .5, inside)


def openings():
    g, m, d, u = B["glass"], B["lcd"], B["ldr"], B["usb"]
    t = g["top_z"]
    glass = rrect(g["left"] - GAP_X, g["left"] + g["width"] + GAP_X, g["bottom"] - GAP, g["bottom"] + g["height"] + GAP, .6)
    cut = at(prism(glass, -.5, 12) + hull(prism(glass, t - .6, t - .55), prism(glass.offset(.6, JoinType.Miter), t, t + .05)))
    cut += at(box(m["left"] - GAP_X, m["left"] + m["width"] + GAP_X, m["bottom"] - GAP, m["bottom"] + m["height"] + GAP, -.5, t - 1.4))
    cut += at(cyl(d["x"], d["y"], 1.7, 0, 6) + cyl(d["x"], d["y"], 1.7, t - 1.5, t + .1, 2.6))
    pw, pt = u["plug_width"] / 2 + .6, u["plug_thickness"] / 2 + .6
    plug = grow(CrossSection.square((2 * pt - 4, 2 * pw - 4), center=True), 2)
    return cut + at(Manifold.extrude(plug, 30).rotate((0, 90, 0)).translate((W + .7, u["y"], -T - u["thickness"] / 2)))


def lip(d):
    """Wedge along the right wall: the edge of the cover hooks under it."""
    x = X1 - WALL
    w = polygon([[(0, 0), (2.4, 0), (0, 2.4)]])              # 45 degrees, prints without supports
    m = Manifold.extrude(w, LIP_Y[1] - LIP_Y[0] + 2 * d).rotate((90, 0, 0)).translate((0, LIP_Y[1] + d, 0))
    return m.mirror((1, 0, 0)).translate((x + .01 - d * 1.5, 0, REAR))


def holes():
    h = B["holes"]
    return [(h["left"] + i * h["pitch_x"], h["bottom"] + j * h["pitch_y"]) for i in (0, 1) for j in (0, 1)]


def shell(wood=False):
    front, inside = skin(wood)
    solid = hull(prism(grow(OUTLINE, -1), front - .05, front), prism(OUTLINE, REAR + .8, front - 1), prism(grow(OUTLINE, -.8), REAR, REAR + .05)) ^ above(0)
    if wood:
        solid = prism(OUTLINE, REAR + .8, front) + solid ^ above(0)
    cavity = prism(grow(OUTLINE, -WALL), REAR - 1, inside) ^ above(WALL)
    fill = Manifold()
    for y in SCREWS:
        fill += cyl(SCREW_X, y, 3.9, BACK, inside + .1)
    for x, y in ((X1 - 3, 2.0), (X1 - 3, H + 2.5), (36, H + 3.5)):   # stops for the cover
        fill += cyl(x, y, 2.2, BACK, inside + .1)
    for x, y in holes()[1:]:                                  # the fourth corner belongs to the light
        fill += board_frame(cyl(x, y, POST_R, PCB, inside + .1))
        fill += board_frame(hull(cyl(x, y, PIN_R, PCB - 3.6, PCB + .1), cyl(x, y, .7, PCB - 4.3, PCB)))
    d = B["ldr"]
    fill += board_frame(box(d["x"] - 3, d["x"] + 2.9, d["y"] - 5.2, d["y"] - 4, PCB + .2, inside + .1))
    m = solid - cavity + (fill ^ solid) + (lip(0) ^ solid)
    for y in SCREWS:
        m -= cyl(SCREW_X, y, INSERT_D / 2, BACK - .01, BACK + INSERT_DEPTH) + cyl(SCREW_X, y, 1.6, BACK, BACK + 8)
    if wood:                                                  # LED and sensor reach into the thin wall
        for k, w, h in (("led", 5, 5), ("ldr", d["width"], d["height"])):
            c = B[k]
            m -= board_frame(box(c["x"] - w / 2 - .4, c["x"] + w / 2 + .4, c["y"] - h / 2 - .4, c["y"] + h / 2 + .4, PCB, -WOOD + .01))
    return m - openings() - board_frame(window(wood))


def holder(thickness):
    """Presses the board against the posts when the cover is screwed on."""
    bar = 1.4
    m = Manifold()
    for x, y in holes():
        m += cyl(x, y, 2.9, BACK, PCB - thickness)
    for x in (holes()[0][0], holes()[2][0]):
        m += box(x - 2.6, x + 2.6, holes()[0][1], holes()[1][1], BACK, BACK + bar)
    m += box(holes()[0][0], holes()[2][0], 24.0, 30.0, BACK, BACK + bar)
    for x, y in holes():
        m -= cyl(x, y, 1.65, BACK - 1, 0)
    for n in range(PCB_THICKNESSES.index(thickness) + 1):     # one or two notches
        m -= box(34 + n * 3, 35.2 + n * 3, 29, 31, BACK - 1, 0)
    return board_frame(m)


def cover():
    plate = prism(grow(OUTLINE, -WALL - PLAY), REAR, BACK) ^ above(WALL + PLAY)
    plate -= lip(PLAY) ^ box(X1 - 9, X1, LIP_Y[0] - 1, LIP_Y[1] + 1, REAR - 1, BACK + 1)
    plate -= box(X1 - WALL - .35, X1, -50, 90, REAR - 1, BACK + 1)
    low = plate.trim_by_plane((0, 0, -1), -REAR - .05).bounding_box()[1]
    plate ^= box(-99, 199, low, 99, REAR - 1, BACK + 1)        # straight edge: the floor of the shell leans inwards
    for x0, x1 in FEET:
        root = box(x0, x1, low, low + 8, REAR, REAR + .3)
        knee = from_world(box(x0, x1, FLOOR, FLOOR + FOOT_T, -21.5, -21))
        plan = rrect(x0, x1, -REACH, 0, 4)
        sole = from_world(Manifold.extrude(plan, FOOT_T).rotate((90, 0, 0)).translate((0, FLOOR + FOOT_T, 0)))
        sole = from_world(to_world(sole) ^ box(-99, 199, -99, 99, -99, -21))
        plate += hull(root, knee) + sole
    for y in SCREWS:
        plate -= cyl(SCREW_X, y, 1.7, REAR - 9, BACK + 1)
    for i in range(9):                                        # air
        plate -= prism(rrect(15 + i * 5.2, 17.4 + i * 5.2, 9, 20, 1.19) + rrect(15 + i * 5.2, 17.4 + i * 5.2, 26, 37, 1.19), -60, 0)
    b = B["buttons"]
    for x in (b["reset_x"], b["boot_x"]):
        plate -= board_frame(cyl(x, b["y"], 1.3, -60, 0))
    return plate


def diffuser(number, wood=False):
    """Optional white part: lit face in front, skirt around the LED behind it."""
    ends, middle = DIFFUSERS[number]
    p, wall, inside = .15, .8, skin(wood)[1]
    outer = window(wood, -p).trim_by_plane((0, 0, -1), 0).trim_by_plane((0, 0, 1), inside - .01)
    back = strip(.8 - p - wall)
    start = -1.6 if wood else inside
    hollow = hull(prism(strip(-p - wall), -ends - .001, -ends), prism(strip(-p - wall) if wood else back, start - .001, start))
    hollow += prism(strip(-p - wall) if wood else back, PCB, start)
    m = outer + prism(strip(.8 - p), PCB + .1, inside) - hollow
    steps = round((middle - ends) / .2)
    for n in range(steps):                                    # terraces, thickest above the LED
        r = 6.6 - 4.0 * n / max(1, steps - 1)
        m += prism(CrossSection.circle(r, 48).translate((LED_X, LED_Y)) ^ strip(-p - wall + .1), -ends - (n + 1) * .2, -ends + .01)
    s = B["led"]["size"] / 2 + .4
    m -= box(LED_X - s, 20, LED_Y - s, LED_Y + s, -9, PCB + B["led"]["top_z"] + .4)
    for n in range(number):
        m -= box(-1 + n * 1.6, -.2 + n * 1.6, LIGHT[3] - .5, LIGHT[3] + 3, -9, PCB + .7)
    return board_frame(m)


def wood_front():
    return prism(OUTLINE, -WOOD, 0) - openings() - board_frame(prism(strip(), -9, 9))


def parts():
    p = {"vorderteil": shell(), "vorderteil-fuer-holzfront": shell(True), "rueckteil": cover()}
    for t, n in zip(PCB_THICKNESSES, (1, 2)):
        p[f"halter-{n}"] = holder(t)
    for n in DIFFUSERS:
        p[f"leuchteinsatz-{n}"] = diffuser(n)
        p[f"leuchteinsatz-holz-{n}"] = diffuser(n, True)
    return p


def on_bed(name, m):
    """As it lies on the printer: front down, cover and holder inside up or down."""
    m = m.rotate((180, 0, 0)) if not name.startswith("halter") else m
    b = m.bounding_box()
    return m.translate((-b[0], -b[1], -b[2]))


def triangles(m):
    me = m.to_mesh()
    return np.asarray(me.vert_properties)[:, :3][np.asarray(me.tri_verts)].astype("<f4")


def write_stl(path, m):
    p = triangles(m)
    n = np.cross(p[:, 1] - p[:, 0], p[:, 2] - p[:, 0])
    n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)
    rec = np.zeros(len(p), dtype=[("n", "<f4", 3), ("p", "<f4", (3, 3)), ("a", "<u2")])
    rec["n"], rec["p"] = n, p
    path.write_bytes(b"Tonnenticker".ljust(80) + np.uint32(len(p)).tobytes() + rec.tobytes())


def write_svg(path, m):
    """Outline for the laser, in millimetres, seen from the front."""
    rings = m.slice(-WOOD / 2).to_polygons()
    w, h = X1 - X0, Y1 - Y0
    d = " ".join("M" + "L".join(f"{x - X0:.3f},{Y1 - y:.3f}" for x, y in r) + "Z" for r in rings)
    path.write_text(f'<svg xmlns="http://www.w3.org/2000/svg" width="{w:.2f}mm" height="{h:.2f}mm" viewBox="0 0 {w:.3f} {h:.3f}"><path d="{d}" fill="none" stroke="#f00" stroke-width="0.1"/></svg>\n')


def plates():
    """Print file -> solids side by side."""
    p = {n: on_bed(n, m) for n, m in parts().items()}
    row = lambda names, step: sum((p[n].translate((0, i * step, 0)) for i, n in enumerate(names)), Manifold())
    return {"1-vorderteil": p["vorderteil"], "2-halter": row(["halter-1", "halter-2"], 48), "3-rueckteil": p["rueckteil"],
            "optional-leuchteinsaetze": row([f"leuchteinsatz-{n}" for n in DIFFUSERS], 20),
            "holz-vorderteil": p["vorderteil-fuer-holzfront"], "holz-leuchteinsaetze": row([f"leuchteinsatz-holz-{n}" for n in DIFFUSERS], 20)}


def view(path):
    p = parts()
    place = lambda m: to_world(m).translate((-(X0 + X1) / 2, -FLOOR, 0))
    pack = lambda m: (lambda me: {"v": base64.b64encode(np.asarray(me.vert_properties)[:, :3].astype("<f4").tobytes()).decode(),
                                  "i": base64.b64encode(np.asarray(me.tri_verts).astype("<u4").tobytes()).decode()})(place(m).to_mesh())
    pt = lambda x, y, z: [round(float(c), 3) for c in place(Manifold.cube((.001, .001, .001)).translate((x, y, z))).bounding_box()[:3]]
    g, b = B["image"], Board(True)
    q = at(Manifold.cube((g["width"], g["height"], .02)).translate((g["left"], g["bottom"], B["glass"]["top_z"]))).bounding_box()
    size = place(p["vorderteil"] + p["rueckteil"]).bounding_box()
    img = lambda n: "data:image/png;base64," + base64.b64encode((HERE.parent / f"docs/bilder/{n}.png").read_bytes()).decode()
    data = {"winkel": {"parts": {"front": pack(p["vorderteil"]), "back": pack(p["rueckteil"]), "holder": pack(p["halter-1"]), "light": pack(p["leuchteinsatz-2"]),
                                 "wood": pack(wood_front()), "front_wood": pack(p["vorderteil-fuer-holzfront"]), "light_wood": pack(p["leuchteinsatz-holz-2"])},
                       "board": [{"name": n, "color": c, **pack(m)} for n, m, c in b.parts()], "tilt": TILT,
                       "size": [round(size[i + 3] - size[i]) for i in range(3)], "screen": [pt(q[0], q[1], .03), pt(q[3], q[1], .03), pt(q[3], q[4], .03), pt(q[0], q[4], .03)],
                       "grams": round((p["vorderteil"].volume() + p["rueckteil"].volume() + p["halter-1"].volume()) * 1.24e-3),
                       "led": pt(*b.xy(LED_X, LED_Y), PCB + 1.7), "usb": pt(*b.xy(W, B["usb"]["y"]), PCB - T - 1.6), "cable": -1},
            "screens": {"normal": img("hauptansicht"), "reminder": img("rausstellen")}}
    open(path, "w").write(json.dumps(data))


if __name__ == "__main__":
    if sys.argv[1:2] == ["view"]:
        view(sys.argv[2])
    else:
        out = HERE / "druck"
        out.mkdir(exist_ok=True)
        for name, m in plates().items():
            write_stl(out / f"{name}.stl", m)
        write_svg(out / "holzfront.svg", wood_front())
