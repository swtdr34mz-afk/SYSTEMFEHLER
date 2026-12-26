#!/usr/bin/env python3
"""SYSTEMFEHLER's parts as real objects: modelled here, lit by one studio lamp at the upper left, rendered with Blender's Cycles.
   pip install bpy;  python3 render_parts.py OUTDIR [knob|cap|slot|led|key|err ...]
   Lengths are panel units. The camera looks down on the panel, tilted a little (TILT) so that a tall part shows a sliver
   of its body behind the cap; the picture is stretched by 1/cos so that round stays round. Every part that can light up
   is rendered dark and lit: the light is really in it, and falls on what stands beside it."""
import bpy, math, sys, os, random
from mathutils import Vector
OUT = sys.argv[1]; WHAT = sys.argv[2:] or ["knob", "cap", "slot", "led", "key", "err"]
CY = (0.1366, 0.535, 0.00968)                                              # the one light: a dark, poisonous green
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

def blasted(name, col):
    """bead-blasted, anodised aluminium: a fine even grain of facets, some catching the lamp"""
    m = mat(name, col, 0.50, 0.0, 0.5); nt = m.node_tree; p = nt.nodes["Principled BSDF"]
    t = nt.nodes.new("ShaderNodeTexCoord")
    v = nt.nodes.new("ShaderNodeTexVoronoi"); v.inputs["Scale"].default_value = 2.6; nt.links.new(t.outputs["Object"], v.inputs["Vector"])
    n = nt.nodes.new("ShaderNodeTexNoise"); n.inputs["Scale"].default_value = 2.2; n.inputs["Detail"].default_value = 3; nt.links.new(t.outputs["Object"], n.inputs["Vector"])
    b = nt.nodes.new("ShaderNodeBump"); b.inputs["Strength"].default_value = 0.55; b.inputs["Distance"].default_value = 0.10
    nt.links.new(n.outputs[0], b.inputs["Height"]); nt.links.new(b.outputs[0], p.inputs["Normal"])
    r = nt.nodes.new("ShaderNodeSeparateColor"); nt.links.new(v.outputs["Color"], r.inputs[0])
    q = nt.nodes.new("ShaderNodeValToRGB"); q.color_ramp.elements[0].color = (*[c * 0.62 for c in col], 1); q.color_ramp.elements[1].color = (*[c * 2.1 for c in col], 1)
    e = q.color_ramp.elements.new(0.72); e.color = (*[c * 1.12 for c in col], 1)
    nt.links.new(r.outputs[0], q.inputs[0]); nt.links.new(q.outputs[0], p.inputs["Base Color"]); return m

def turned(name, col):
    """an end faced on the lathe: rings so fine that the light fans out over it"""
    m = mat(name, col, 0.30, 1.0, aniso=0.85); nt = m.node_tree; p = nt.nodes["Principled BSDF"]
    g = nt.nodes.new("ShaderNodeTangent"); g.direction_type = "RADIAL"; g.axis = "Z"; nt.links.new(g.outputs[0], p.inputs["Tangent"])
    t = nt.nodes.new("ShaderNodeTexCoord"); w = nt.nodes.new("ShaderNodeTexWave"); w.wave_type = "RINGS"; w.rings_direction = "Z"; w.inputs["Scale"].default_value = 1.1; w.inputs["Distortion"].default_value = 0.6
    nt.links.new(t.outputs["Object"], w.inputs["Vector"]); b = nt.nodes.new("ShaderNodeBump"); b.inputs["Strength"].default_value = 0.12; b.inputs["Distance"].default_value = 0.1
    nt.links.new(w.outputs[1], b.inputs["Height"]); nt.links.new(b.outputs[0], p.inputs["Normal"]); return m

def lathe(s, prof, mats, seg=256, name="l"):
    """prof: [(r, z, material of the ring up to the next point)]"""
    v, f, mi = [], [], []
    for r, z, _ in prof:
        for i in range(seg):
            a = 2 * math.pi * i / seg; v.append((r * math.cos(a), r * math.sin(a), z))
    for k in range(len(prof) - 1):
        for i in range(seg):
            j = (i + 1) % seg; f.append((k * seg + i, k * seg + j, (k + 1) * seg + j, (k + 1) * seg + i)); mi.append(prof[k][2])
    me = bpy.data.meshes.new(name); me.from_pydata(v, [], f)
    for m in mats: me.materials.append(m)
    for i, p in enumerate(me.polygons): p.material_index = mi[i]; p.use_smooth = True
    me.update(); o = bpy.data.objects.new(name, me); s.collection.objects.link(o)
    try: me.set_sharp_from_angle(angle=math.radians(24))
    except Exception: pass
    return o

def catcher(s, hole=None):
    if hole is None: bpy.ops.mesh.primitive_plane_add(size=1200)
    o = bpy.context.object; o.is_shadow_catcher = True
    o.data.materials.append(mat("panel", (0.014, 0.014, 0.0145), 0.38)); return o

def deepen(a):
    """the green a shade darker and more poisonous than the renderer's screen can say: only what is green moves"""
    import numpy as np
    t = np.clip((a[..., 1] - np.maximum(a[..., 0], a[..., 2])) / 90.0, 0, 1)
    for c, k in ((0, 0.42), (1, 0.24), (2, 0.40)): a[..., c] *= 1 - k * t

def render(s, name):
    f = os.path.join(OUT, name + ".png"); s.render.filepath = f; bpy.ops.render.render(write_still=True)
    # upright again (1/cos), and the shadow's last breath fades out before the picture's edge: no box round a part
    import numpy as np
    from PIL import Image
    im = Image.open(f).convert("RGBA"); im = im.resize((im.size[0], round(im.size[1] / math.cos(TILT))), Image.LANCZOS)
    a = np.asarray(im).astype(np.float32); h, w = a.shape[:2]; m = 0.10
    ex = np.clip(np.minimum(np.arange(w) + 0.5, w - 0.5 - np.arange(w)) / (m * w), 0, 1); ey = np.clip(np.minimum(np.arange(h) + 0.5, h - 0.5 - np.arange(h)) / (m * h), 0, 1)
    e = ex[None, :] * ey[:, None]; e = e * e * (3 - 2 * e); al = a[..., 3] / 255
    al = np.where(al < 0.97, np.clip((al - 0.02) / 0.98, 0, 1) * e, al); a[..., 3] = al * 255; a[al <= 0] = 0; deepen(a)
    Image.fromarray(np.clip(a + 0.5, 0, 255).astype(np.uint8)).save(f, optimize=True)

def ribbed(s, prof, ribs, mats, seg=None, name="r"):
    """prof: [(r, z, depth of the ribs, material)]: a turned body whose side is milled with soft ribs"""
    seg = seg or ribs * 10; v, f, mi = [], [], []
    for r, z, d, _ in prof:
        for i in range(seg):
            a = 2 * math.pi * i / seg; w = (0.5 - 0.5 * math.cos(a * ribs)) ** 1.6; q = r - d * w
            v.append((q * math.cos(a), q * math.sin(a), z))
    for k in range(len(prof) - 1):
        for i in range(seg):
            j = (i + 1) % seg; f.append((k * seg + i, k * seg + j, (k + 1) * seg + j, (k + 1) * seg + i)); mi.append(prof[k][3])
    me = bpy.data.meshes.new(name); me.from_pydata(v, [], f)
    for m in mats: me.materials.append(m)
    for i, p in enumerate(me.polygons): p.material_index = mi[i]; p.use_smooth = True
    me.update(); o = bpy.data.objects.new(name, me); s.collection.objects.link(o)
    try: me.set_sharp_from_angle(angle=math.radians(38))
    except Exception: pass
    return o

def soft(name, col, rough, grain=0.35):
    """soft-touch plastic: a fine even grain, dull, with worn spots that shine a little"""
    return mat(name, col, rough, 0.0, 0.45, bump=grain, bscale=3.4, rvar=0.10)

def ring(s, r0, r1, z, lit, power=1.0):
    """the light under a knob: a band of frosted acrylic let into the panel round its foot"""
    m = mat("ring", (0.055, 0.061, 0.066) if not lit else (0.02245, 0.0808, 0.00254), 0.40, 0.0, 0.5, bump=0.12, bscale=2.0, emit=CY if lit else None, power=0.72 * power)
    hot = mat("hot", (0.0438, 0.151, 0.00584), 0.45, emit=(0.1871, 0.623, 0.02788), power=0.90 * power) if lit else m
    lip = mat("lip", (0.006, 0.006, 0.007), 0.5)
    mid = (r0 + r1) / 2
    lathe(s, [(r1 + 1.1, 0.05, 2), (r1 + 0.1, 0.10, 0), (r1 - 0.2, z * 0.85, 0), (mid + 0.5, z, 1), (mid - 0.5, z, 0), (r0 + 0.2, z * 0.85, 0), (r0, 0.2, 2), (r0 - 2.5, 0.1, 2)], [m, hot, lip], 200)

def spun(name, col, rough=0.27, rings=1.5, bump=0.16):
    """a face turned on the lathe in anodised metal: the light stands on it as a fan"""
    m = mat(name, col, rough, 1.0, aniso=0.92); nt = m.node_tree; p = nt.nodes["Principled BSDF"]
    g = nt.nodes.new("ShaderNodeTangent"); g.direction_type = "RADIAL"; g.axis = "Z"; nt.links.new(g.outputs[0], p.inputs["Tangent"])
    t = nt.nodes.new("ShaderNodeTexCoord"); w = nt.nodes.new("ShaderNodeTexWave"); w.wave_type = "RINGS"; w.rings_direction = "Z"
    w.inputs["Scale"].default_value = rings; w.inputs["Distortion"].default_value = 0.9; w.inputs["Detail"].default_value = 3
    nt.links.new(t.outputs["Object"], w.inputs["Vector"]); b = nt.nodes.new("ShaderNodeBump"); b.inputs["Strength"].default_value = bump; b.inputs["Distance"].default_value = 0.1
    nt.links.new(w.outputs[1], b.inputs["Height"]); nt.links.new(b.outputs[0], p.inputs["Normal"]); return m

def knob(name, R, H, ppu, seed, cool, lit):
    """milled from the solid: a fluted grip, a polished chamfer, a spun face set a little lower"""
    s = reset(); s.cycles.seed = seed; catcher(s)
    area = bpy.data.lights.new("strip", "AREA"); area.shape = "RECTANGLE"; area.size = 46; area.size_y = 520; area.energy = 1.5e6; area.color = (1.0, 0.99, 0.97)
    o = bpy.data.objects.new("strip", area); s.collection.objects.link(o); o.location = (-330, 330, 560); o.rotation_euler = (Vector((0, 0, 0)) - Vector(o.location)).to_track_quat("-Z", "Y").to_euler()
    ring(s, R * 0.90, R * 1.265, 1.3, lit, 0.62)
    if lit:                                                           # what the ring throws on the grip and the steel round it
        for a in range(48):
            q = bpy.data.lights.new("glow", "POINT"); q.energy = 1300; q.shadow_soft_size = 2.0; q.color = (0.1585, 0.6105, 0.0126)
            g = bpy.data.objects.new("glow", q); s.collection.objects.link(g); t = a * math.pi / 24; g.location = (R * 1.08 * math.cos(t), R * 1.08 * math.sin(t), 4.0)
    k = 1.0 + 0.10 * cool
    side = mat("side", (0.030 * k, 0.031 * k, 0.034 * k), 0.34, 1.0, bump=0.05, bscale=2.2, rvar=0.08)
    face = spun("face", (0.030 * k, 0.0315 * k, 0.035 * k), 0.29 + 0.03 * cool)
    edge = spun("edge", (0.46, 0.475, 0.50), 0.17, 2.0, 0.05)
    G = R * 0.80; d = 0.105 * G                                      # the grip: slim, the light broad round it
    prof = [(G * 1.05, 0.3, 0, 0), (G * 1.045, 1.5, 0, 0), (G * 1.03, 2.2, 0, 0), (G * 1.02, 3.0, d, 0), (G * 0.955, H * 0.80, d, 0), (G * 0.945, H * 0.87, d * 0.35, 0), (G * 0.94, H * 0.90, 0, 2),
            (G * 0.875, H * 0.985, 0, 2), (G * 0.86, H, 0, 2), (G * 0.835, H, 0, 2), (G * 0.82, H - 0.6, 0, 1), (G * 0.60, H - 0.72, 0, 1), (G * 0.30, H - 0.86, 0, 1), (0.02, H - 0.9, 0, 1)]
    o = ribbed(s, prof, 30, [side, face, edge], 600); o.rotation_euler[2] = seed * 1.7
    camera(s, R * 4.4, R * 4.4, R * 0.30, H * math.tan(TILT) - R * 0.30, ppu); render(s, name)

def box(s, w, h, z0, z1, bev, m, loc=(0, 0), seg=5):
    bpy.ops.mesh.primitive_cube_add(size=1, location=(loc[0], loc[1], (z0 + z1) / 2)); o = bpy.context.object; o.scale = (w, h, z1 - z0)
    bpy.ops.object.transform_apply(scale=True); b = o.modifiers.new("b", "BEVEL"); b.width = bev; b.segments = seg; o.data.materials.append(m)
    for p in o.data.polygons: p.use_smooth = True
    return o

def fadercap(name, w, h, H, ppu, seed, lit):
    """a slider's cap: two flanks rising to a ridge, a rod of acrylic let in along it"""
    s = reset(); s.cycles.seed = seed; catcher(s)
    body = mat("body", (0.115, 0.119, 0.129), 0.33, 1.0, bump=0.22, bscale=1.6, rvar=0.05, stretch=(0.05, 1.6, 1.6))   # brushed along its length
    prof = [(-0.5, 0.0), (-0.5, 0.42), (-0.44, 0.56), (-0.20, 0.80), (-0.13, 1.0), (0.13, 1.0), (0.20, 0.80), (0.44, 0.56), (0.5, 0.42), (0.5, 0.0)]
    v, f = [], []; n = len(prof)
    for x in (-w / 2, w / 2):
        for y, z in prof: v.append((x, y * h, 1.2 + z * (H - 1.2)))
    for i in range(n - 1): f.append((i, i + 1, n + i + 1, n + i))
    f += [tuple(range(n))[::-1], tuple(range(n, 2 * n))]
    me = bpy.data.meshes.new("c"); me.from_pydata(v, [], f); me.materials.append(body); o = bpy.data.objects.new("c", me); s.collection.objects.link(o)
    me.validate(); me.update(); b = o.modifiers.new("b", "BEVEL"); b.width = 0.75; b.segments = 4; b.limit_method = "ANGLE"; b.angle_limit = math.radians(20)
    for p in me.polygons: p.use_smooth = True
    rod = mat("rod", (0.24, 0.255, 0.265) if not lit else (0.02335, 0.0815, 0.00298), 0.30, 0.0, 0.6, emit=(0.1676, 0.603, 0.01902) if lit else None, power=0.92)
    box(s, w * 0.94, h * 0.12, H - 1.0, H + 0.45, 0.35, rod)
    camera(s, w * 2.6, h * 4.0, w * 0.12, H * math.tan(TILT) - h * 0.45, ppu); render(s, name)

def slotted(s, w, h, depth, size=700):
    """the panel with a long round-ended hole, its walls and its dark floor"""
    rr = w / 2; n = 48; ring = []
    for i in range(n + 1): a = math.pi * i / n; ring.append((rr * math.cos(a), h / 2 - rr + rr * math.sin(a)))
    for i in range(n + 1): a = math.pi + math.pi * i / n; ring.append((rr * math.cos(a), -h / 2 + rr + rr * math.sin(a)))
    N = len(ring)
    def out(k):                                                       # the same direction, on a far square
        x, y = ring[k]; m = max(abs(x), abs(y) * 0.6, 1e-3); return (x / m * size, y / m * size)
    v = [(x, y, 0) for x, y in ring] + [(*out(k), 0) for k in range(N)]
    f = [(k, N + k, N + (k + 1) % N, (k + 1) % N) for k in range(N)]
    me = bpy.data.meshes.new("p"); me.from_pydata(v, [], f); o = bpy.data.objects.new("p", me); s.collection.objects.link(o)
    me.materials.append(mat("panel", (0.014, 0.014, 0.0145), 0.38)); o.is_shadow_catcher = True
    b = 0.7                                                           # the rounded lip, the wall, the floor
    off = lambda x, y, d: (x * (1 - d / max(math.hypot(x, y), 1e-3)), y * (1 - d / max(math.hypot(x, y), 1e-3)))
    v = [(x * 1.004, y * 1.002, 0.02) for x, y in ring] + [(*off(x, y, b * 0.5), -b * 0.35) for x, y in ring] + [(*off(x, y, b * 0.8), -b) for x, y in ring] + [(*off(x, y, b * 0.8), -depth) for x, y in ring]
    f = [(j * N + k, j * N + (k + 1) % N, (j + 1) * N + (k + 1) % N, (j + 1) * N + k) for j in range(3) for k in range(N)] + [tuple(range(3 * N, 4 * N))]
    me = bpy.data.meshes.new("h"); me.from_pydata(v, [], f); me.materials.append(mat("lip", (0.05, 0.05, 0.05), 0.35, 0.0, 0.6)); me.materials.append(mat("dark", (0.010, 0.010, 0.010), 0.85, bump=1.0, bscale=1.3))
    for i, q in enumerate(me.polygons): q.material_index = 0 if i < 2 * N else 1; q.use_smooth = i < 3 * N
    o = bpy.data.objects.new("h", me); s.collection.objects.link(o)

def slot(name, w, h, ppu):
    s = reset(); s.cycles.seed = 5; slotted(s, w, h, 16)
    camera(s, w + 24, h + 24, 0, 0, ppu); render(s, name)

def led(name, on, ppu):
    s = reset()
    bpy.ops.mesh.primitive_plane_add(size=1200); o = bpy.context.object; o.is_shadow_catcher = True; o.data.materials.append(mat("panel", (0.014, 0.014, 0.0145), 0.38))
    hole = mat("hole", (0.006, 0.006, 0.006), 0.5); lathe(s, [(3.9, 0.05, 0), (3.6, 0.12, 0), (0.001, 0.12, 0)], [hole], 64)
    lens = mat("lens", (0.13, 0.145, 0.15) if not on else (0.0496, 0.175, 0.00608), 0.12, 0.0, 0.5, trans=0.0 if on else 0.35, emit=(0.1243, 0.4962, 0.00756) if on else None, power=0.95)
    lathe(s, [(3.1, 0.1, 0), (3.1, 0.7, 0)] + [(3.1 * math.cos(a * math.pi / 24), 0.7 + 1.7 * math.sin(a * math.pi / 24), 0) for a in range(1, 12)] + [(0.001, 2.4, 0)], [lens], 64)
    if on:
        lathe(s, [(1.5, 2.2, 0), (1.0, 2.46, 0), (0.001, 2.52, 0)], [mat("core", (1, 1, 1), 0.5, emit=(0.244, 0.677, 0.0544), power=1.0)], 48)
    camera(s, 24, 24, 0, 0, ppu); render(s, name)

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
    pit = mat("pit", (0.0008, 0.0008, 0.0008), 0.8, 0.0, 0.1) if not lit else mat("pit", (0.01015, 0.042, 0.00042), 0.6, emit=(0.1617, 0.5935, 0.01676), power=1.25)
    rloft(s, w + 2 * gap + 0.5, h + 2 * gap + 0.5, r + gap, [(0, -1, 0), (0, 0.62, 0), (0.5, 0.64, 0)], [pit], "pit")
    k = mat("key", (0.041, 0.0425, 0.046) if not lit else (0.01799, 0.0442, 0.004772), 0.40, 0.0, 0.5, bump=0.13, bscale=4.2, rvar=0.10)
    if lit: lamp(k, w, h, *(((0.1827, 0.605, 0.0277), (0.0801, 0.3254, 0.00412), (0.01522, 0.063, 0.00063)) if big else ((0.28, 0.705, 0.072), (0.1002, 0.3995, 0.00616), (0.0203, 0.084, 0.00084))), 1.10)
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
        if lit: rloft(s, w - 3, h - 3, 2, [(0, 0.7, 0), (0, 1.2, 0), (0.5, 1.25, 0)], [mat("bulb", (0.0145, 0.06, 0.0006), 0.5, emit=(0.80, 1.0, 1.0), power=6.0)], "bulb")
    camera(s, w + 40, h + 40, 0, 0, ppu); render(s, name)

if "knob" in WHAT:
    for i in range(int(os.environ.get("VARIANTS", "4"))):
        for l in (0, 1): knob(f"knob{i}_{l}", 20.5, 25.0, PPU or 5, 11 + i, (0.0, 0.9, 0.45, -0.4)[i], bool(l))
if "cap" in WHAT:
    for i in range(2):
        for l in (0, 1): fadercap(f"cap{i}_{l}", 31.0, 17.0, 11.0, PPU or 6, 41 + i, bool(l))
if "slot" in WHAT:
    slot("slot", 9.0, 142.0, PPU or 4)
if "led" in WHAT:
    led("led0", False, PPU or 8); led("led1", True, PPU or 8)
if "key" in WHAT:
    for l in (0, 1): key(f"key{l}", 38.0, 21.0, bool(l), PPU or 6)
if "err" in WHAT:
    for l in (0, 1): key(f"err{l}", 62.0, 46.0, bool(l), PPU or 5, 5.2, True)
