#!/usr/bin/env python3
"""SYSTEMFEHLER's ERROR button as a real object, its cap cracked: modelled here, lit by one studio lamp at the upper left,
   rendered with Blender's Cycles, dark and lit.   pip install bpy;  python3 render_parts.py OUTDIR
   Lengths are panel units; the camera is tilted a little (TILT), the picture stretched by 1/cos so that round stays round."""
import bpy, math, sys, os, random
from mathutils import Vector
OUT = sys.argv[1]
CY = (0.020, 0.60, 0.88)                                              # the one light: cyan
TILT = math.radians(-3)
PPU = float(os.environ.get("PPU", "0"))
SAMPLES = int(os.environ.get("SAMPLES", "160"))
os.makedirs(OUT, exist_ok=True)

def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    s = bpy.context.scene
    s.render.engine = "CYCLES"; s.cycles.device = "CPU"; s.cycles.samples = SAMPLES
    s.cycles.use_denoising = True; s.cycles.denoiser = "OPENIMAGEDENOISE"
    s.cycles.max_bounces = 8; s.render.film_transparent = True
    s.view_settings.view_transform = "Standard"
    s.render.image_settings.file_format = "PNG"; s.render.image_settings.color_mode = "RGBA"
    w = bpy.data.worlds.new("w"); s.world = w; w.use_nodes = True
    w.node_tree.nodes["Background"].inputs[0].default_value = (0.9, 0.95, 1.0, 1); w.node_tree.nodes["Background"].inputs[1].default_value = 0.42
    def area(loc, size, power, col=(1, 1, 1), sy=None):
        l = bpy.data.lights.new("a", "AREA"); l.energy = power; l.size = size; l.color = col
        if sy: l.shape = "RECTANGLE"; l.size_y = sy
        o = bpy.data.objects.new("a", l); s.collection.objects.link(o); o.location = loc
        o.rotation_euler = (Vector((0, 0, 0)) - Vector(loc)).to_track_quat("-Z", "Y").to_euler(); return o
    area((-215, 245, 420), 130, 3.0e6, (1.0, 0.985, 0.96))            # the lamp: upper left, a softbox
    area((60, -420, 260), 420, 5.0e5, (0.93, 0.96, 1.0), 60)          # the room in front: lets the near edge glint
    return s

def camera(s, w, h, cx, cy, ppu):
    c = bpy.data.cameras.new("c"); c.type = "ORTHO"; c.clip_end = 5000
    hh = h * math.cos(TILT)
    c.sensor_fit = "HORIZONTAL"; c.ortho_scale = w
    o = bpy.data.objects.new("c", c); s.collection.objects.link(o); s.camera = o
    o.rotation_euler = (TILT, 0, 0)
    d = Vector((0, -math.sin(TILT), math.cos(TILT))) * 1000
    o.location = Vector((cx, cy, 0)) + d
    s.render.resolution_x = round(w * ppu); s.render.resolution_y = round(hh * ppu); s.render.resolution_percentage = 100

def mat(name, col, rough, metal=0.0, spec=0.5, bump=0.0, bscale=3.0, aniso=0.0, emit=None, power=0.0, trans=0.0, rvar=0.0, stretch=(1, 1, 1)):
    m = bpy.data.materials.new(name); m.use_nodes = True; nt = m.node_tree; p = nt.nodes["Principled BSDF"]
    p.inputs["Base Color"].default_value = (*col, 1); p.inputs["Roughness"].default_value = rough; p.inputs["Metallic"].default_value = metal
    p.inputs["Specular IOR Level"].default_value = spec; p.inputs["Anisotropic"].default_value = aniso
    p.inputs["Transmission Weight"].default_value = trans
    if emit: p.inputs["Emission Color"].default_value = (*emit, 1); p.inputs["Emission Strength"].default_value = power
    if bump or rvar:
        t = nt.nodes.new("ShaderNodeTexCoord"); mp = nt.nodes.new("ShaderNodeMapping"); mp.inputs["Scale"].default_value = stretch
        nt.links.new(t.outputs["Object"], mp.inputs[0])
        n = nt.nodes.new("ShaderNodeTexNoise"); n.inputs["Scale"].default_value = bscale; n.inputs["Detail"].default_value = 6
        nt.links.new(mp.outputs[0], n.inputs["Vector"])
        if bump:
            b = nt.nodes.new("ShaderNodeBump"); b.inputs["Strength"].default_value = bump; b.inputs["Distance"].default_value = 0.25
            nt.links.new(n.outputs[0], b.inputs["Height"]); nt.links.new(b.outputs[0], p.inputs["Normal"])
        if rvar:
            n2 = nt.nodes.new("ShaderNodeTexNoise"); n2.inputs["Scale"].default_value = 0.06; n2.inputs["Detail"].default_value = 3
            nt.links.new(mp.outputs[0], n2.inputs["Vector"])
            r = nt.nodes.new("ShaderNodeMapRange"); r.inputs[3].default_value = rough - rvar; r.inputs[4].default_value = rough + rvar; r.inputs[1].default_value = 0.3; r.inputs[2].default_value = 0.7
            nt.links.new(n2.outputs[0], r.inputs[0]); nt.links.new(r.outputs[0], p.inputs["Roughness"])
    return m

def catcher(s, hole=None):
    if hole is None: bpy.ops.mesh.primitive_plane_add(size=1200)
    o = bpy.context.object; o.is_shadow_catcher = True
    o.data.materials.append(mat("panel", (0.014, 0.014, 0.0145), 0.38)); return o

def render(s, name):
    f = os.path.join(OUT, name + ".png"); s.render.filepath = f; bpy.ops.render.render(write_still=True)
    # upright again (1/cos), and the shadow's last breath fades out before the picture's edge: no box round a part
    import numpy as np
    from PIL import Image
    im = Image.open(f).convert("RGBA"); im = im.resize((im.size[0], round(im.size[1] / math.cos(TILT))), Image.LANCZOS)
    a = np.asarray(im).astype(np.float32); h, w = a.shape[:2]; m = 0.10
    ex = np.clip(np.minimum(np.arange(w) + 0.5, w - 0.5 - np.arange(w)) / (m * w), 0, 1); ey = np.clip(np.minimum(np.arange(h) + 0.5, h - 0.5 - np.arange(h)) / (m * h), 0, 1)
    e = ex[None, :] * ey[:, None]; e = e * e * (3 - 2 * e); al = a[..., 3] / 255
    al = np.where(al < 0.97, np.clip((al - 0.02) / 0.98, 0, 1) * e, al); a[..., 3] = al * 255; a[al <= 0] = 0
    Image.fromarray(np.clip(a + 0.5, 0, 255).astype(np.uint8)).save(f, optimize=True)

def rloft(s, w, h, r, prof, mats, name="k", per=12, dish=0.0):
    """a round-cornered solid from (inset, height, material) rings, the first at its foot, the last near its middle; closed.
       dish: how deep its top is hollowed, a fingertip's bowl"""
    v, f, mi = [], [], []
    n = 4 * (per + 1)
    for ins, z, _ in prof:
        a, b = w / 2 - ins, h / 2 - ins; q = max(r - ins, 0.02 + 0.10 * min(a, b)); q = min(q, a, b)
        for c, (sx, sy) in enumerate(((1, 1), (-1, 1), (-1, -1), (1, -1))):
            for i in range(per + 1):
                t = math.pi / 2 * (c + i / per); x, y = sx * (a - q) + q * math.cos(t), sy * (b - q) + q * math.sin(t); v.append((x, y, z - dish * (math.cos(math.pi * x / w) * math.cos(math.pi * y / h)) ** 1.5))
    for k in range(len(prof) - 1):
        for i in range(n):
            j = (i + 1) % n; f.append((k * n + i, k * n + j, (k + 1) * n + j, (k + 1) * n + i)); mi.append(prof[k + 1][2])
    f.append(tuple(range(n))[::-1]); mi.append(prof[0][2]); f.append(tuple((len(prof) - 1) * n + i for i in range(n))); mi.append(prof[-1][2])
    me = bpy.data.meshes.new(name); me.from_pydata(v, [], f)
    for m in mats: me.materials.append(m)
    for q, m in zip(me.polygons, mi): q.material_index = m; q.use_smooth = True
    me.validate(); me.update(); o = bpy.data.objects.new(name, me); s.collection.objects.link(o); return o

def prism(s, pts, z0, z1, name="cut"):
    if sum(a[0] * b[1] - b[0] * a[1] for a, b in zip(pts, pts[1:] + pts[:1])) < 0: pts = pts[::-1]
    n = len(pts); v = [(x, y, z0) for x, y in pts] + [(x, y, z1) for x, y in pts]
    f = [(i, (i + 1) % n, n + (i + 1) % n, n + i) for i in range(n)] + [tuple(range(n))[::-1], tuple(range(n, 2 * n))]
    me = bpy.data.meshes.new(name); me.from_pydata(v, [], f); me.validate(); me.update(); o = bpy.data.objects.new(name, me); s.collection.objects.link(o)
    o.hide_render = True; return o

def lamp(m, w, h, mid, half, rim, power):
    """light from under the cap: brightest over the lamp, deeper towards the edge"""
    nt = m.node_tree; p = nt.nodes["Principled BSDF"]
    t = nt.nodes.new("ShaderNodeTexCoord"); mp = nt.nodes.new("ShaderNodeMapping"); mp.inputs["Scale"].default_value = (1.62 / w, 1.40 / h, 0)
    g = nt.nodes.new("ShaderNodeTexGradient"); g.gradient_type = "SPHERICAL"; c = nt.nodes.new("ShaderNodeValToRGB")
    c.color_ramp.elements[0].color = (*rim, 1); c.color_ramp.elements[1].color = (*mid, 1); e = c.color_ramp.elements.new(0.45); e.color = (*half, 1)
    nt.links.new(t.outputs["Object"], mp.inputs[0]); nt.links.new(mp.outputs[0], g.inputs[0]); nt.links.new(g.outputs[0], c.inputs[0]); nt.links.new(c.outputs[0], p.inputs["Emission Color"])
    p.inputs["Emission Strength"].default_value = power

# where ERROR's cap has broken: a jagged line (0..1 across the cap, y up), and the shard to the right of it
CRACK = [(0.565, 1.10), (0.585, 0.90), (0.545, 0.80), (0.615, 0.69), (0.600, 0.60), (0.690, 0.53), (0.705, 0.43), (0.790, 0.40), (0.835, 0.30), (0.930, 0.27), (1.08, 0.215)]
HAIR = [(0.600, 0.60), (0.515, 0.505), (0.500, 0.40), (0.425, 0.315), (0.410, 0.20)]

def key(name, w, h, lit, ppu, tall=3.6, broken=False):
    """a button: a round-cornered cap of satin plastic with a dished top, in a dark bezel; the lamp sits under it,
       shows through the cap and leaks out round its edge. broken: ERROR's, cracked, a corner of it sunk a little"""
    s = reset(); catcher(s); big = broken; r = 4.2 if big else 2.9; f = 1.9 if big else 1.35; gap = 0.75 if big else 0.62
    bez = mat("bezel", (0.020, 0.0205, 0.022), 0.30, 0.0, 0.55, bump=0.05, rvar=0.08)
    W, H = w + 2 * (gap + f), h + 2 * (gap + f)
    rloft(s, W, H, r + gap + f, [(0, -1, 0), (0, 0.55, 0), (0.12, 0.95, 0), (0.40, 1.15, 0), (f - 0.35, 1.15, 0), (f - 0.08, 0.95, 0), (f, 0.6, 0), (f + 0.3, 0.5, 0)], [bez], "bezel")
    pit = mat("pit", (0.0008, 0.0008, 0.0008), 0.8, 0.0, 0.1) if not lit else mat("pit", (0.0, 0.05, 0.07), 0.6, emit=(0.05, 0.72, 0.96), power=1.25)
    rloft(s, w + 2 * gap + 0.5, h + 2 * gap + 0.5, r + gap, [(0, -1, 0), (0, 0.62, 0), (0.5, 0.64, 0)], [pit], "pit")
    k = mat("key", (0.041, 0.0425, 0.046) if not lit else (0.02, 0.05, 0.062), 0.40, 0.0, 0.5, bump=0.13, bscale=4.2, rvar=0.10)
    if lit: lamp(k, w, h, *(((0.10, 0.74, 0.95), (0.004, 0.34, 0.54), (0.0, 0.06, 0.105)) if big else ((0.30, 0.90, 1.0), (0.010, 0.44, 0.66), (0.0, 0.085, 0.14))), 1.10)
    dish = 0.95 if big else 0.62; m = min(w, h) / 2 - 0.12
    prof = [(0.35, -1, 0), (0.12, 0.2, 0), (0.0, tall - 1.15, 0), (0.07, tall - 0.62, 0), (0.26, tall - 0.25, 0), (0.58, tall - 0.05, 0), (0.95, tall, 0)]
    prof += [(0.95 + (m - 0.95) * i / 14, tall, 0) for i in range(1, 15)]
    cap = rloft(s, w, h, r, prof, [k], "cap", dish=dish)
    if broken:
        P = lambda q: [((x - 0.5) * w, (y - 0.5) * h) for x, y in q]
        c = P(CRACK); slit = 0.55
        def wedge(q, g):                         # a thin, tapering split along a line
            up, dn = [], []
            for i, (x, y) in enumerate(q):
                x0, y0 = q[max(i - 1, 0)]; x1, y1 = q[min(i + 1, len(q) - 1)]; L = math.hypot(x1 - x0, y1 - y0); t = g[i]
                up.append((x - (y1 - y0) / L * t, y + (x1 - x0) / L * t)); dn.append((x + (y1 - y0) / L * t, y - (x1 - x0) / L * t))
            return up + dn[::-1]
        def cut(o, c2, op):
            b = o.modifiers.new("b", "BOOLEAN"); b.object = c2; b.operation = op; b.solver = "EXACT"
        shard = cap.copy(); shard.data = cap.data.copy(); s.collection.objects.link(shard)
        far = [(w, -h * 0.9), (w * 1.2, h), (c[0][0], h)]
        cut(cap, prism(s, c + far, -5, 20), "DIFFERENCE"); cut(cap, prism(s, wedge(P(HAIR), [0.20, 0.17, 0.13, 0.09, 0.03]), -5 if lit else tall - 2.6, 20), "DIFFERENCE")
        cut(cap, prism(s, wedge(c, [slit * 0.5] * len(c)), -5, 20), "DIFFERENCE")
        cut(shard, prism(s, c + far, -5, 20), "INTERSECT"); cut(shard, prism(s, wedge(c, [slit * 0.7] * len(c)), -5, 20), "DIFFERENCE")
        shard.location = (0.12, 0.10, -0.55); shard.rotation_euler = (math.radians(-1.3), math.radians(1.5), math.radians(-0.5))
        if lit: rloft(s, w - 3, h - 3, 2, [(0, 0.7, 0), (0, 1.2, 0), (0.5, 1.25, 0)], [mat("bulb", (0, 0.1, 0.1), 0.5, emit=(0.80, 1.0, 1.0), power=6.0)], "bulb")
    camera(s, w + 40, h + 40, 0, 0, ppu); render(s, name)

for l in (0, 1): key(f"err{l}", 62.0, 46.0, bool(l), PPU or 5, 5.2, True)
