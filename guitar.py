# -*- coding: utf-8 -*-
# ============================================================================
#  GTR_  —  процедурная модель кастомной баритон-электрогитары (27", B-standard)
#  Blender 4.2+.  Только bpy / bmesh / mathutils / math. Внешних ассетов нет.
#  Запуск: Text Editor -> Run Script  или  blender --background --python guitar.py
# ============================================================================
import bpy
import bmesh
import math
from math import radians, sin, cos, pi, atan2, sqrt
from mathutils import Vector, Matrix

MM = 0.001

# ----------------------------------------------------------------------------
#  КОНФИГ: все размеры в миллиметрах
# ----------------------------------------------------------------------------
CONFIG = {
    # --- база -----------------------------------------------------------------
    "scale": 685.8,                 # мензура 27"
    "body_thick": 45.0,             # дека Z = 0..45
    "body_bevel": 3.0,              # фаска кромок деки
    "body_outline_seg": 8,
    # Правая половина контура (X>=0); левая зеркалится автоматически.
    # Короткие массивные рога для рок-гитары: острие на (150, 285)
    "body_half": [
        (0.0, -165.0), (75.0, -158.0), (135.0, -125.0), (168.0, -65.0),
        (165.0, 5.0), (140.0, 75.0), (122.0, 130.0), (143.0, 190.0),
        (158.0, 245.0), (150.0, 285.0), (125.0, 262.0), (93.0, 232.0),
        (62.0, 192.0), (30.0, 175.0), (0.0, 175.0),
    ],
    "horn_tip": (150.0, 285.0),     # острие рога (не скруглять)
    "belly_cut": ((-100.0, -120.0), (40.0, 80.0), 8.0),  # зона и глубина скоса спинки

    # --- выборки в деке -------------------------------------------------------
    "neck_pocket": (57.2, 160.0, 235.0, 29.0),   # ширина, Y0, Y1, дно Z
    "pu_cavity": (86.0, 39.0, 25.0),             # размер и дно Z, центры в pickup_y
    "screen_niche": (32.0, 52.0, 35.0),          # ниша экрана: 32 по X, 52 по Y, дно Z
    "cavity": (82.0, 132.0, (96.0, 6.0), 34.0),  # темброблок: ширина, длина, центр, дно Z
    "cavity_rabbet": (6.0, 3.2),                 # ширина и глубина уступа крышки
    "knob_hole_r": 3.5,                          # Ø7 под валы ручек
    "jack_hole_r": 10.0,                         # канал Ø20 под PJ-669

    # --- задняя крышка и принт -------------------------------------------------
    "cover_t": 3.0,
    "cover_gap": 0.2,
    "cover_screws_rel": ((-38.0, -60.0), (38.0, -60.0), (-38.0, 0.0),
                         (38.0, 0.0), (-38.0, 60.0), (38.0, 60.0)),
    "print_text": "HELLO KITTY",
    "print_text_size": 14.0,
    "print_t": 0.4,
    "bow_size": (22.0, 14.0, 0.5),

    # --- экран ----------------------------------------------------------------
    "screen_pos": (-105.0, 45.0),
    "bezel": (36.0, 56.0, 3.0),     # рамка: 36 по X, 56 по Y
    "glass": (30.0, 50.0, 1.0),
    "pcb": (32.0, 52.0, 1.6),

    # --- ручки, потенциометры, энкодер ----------------------------------------
    "knob_pos": ((105.0, 55.0), (118.0, 8.0), (105.0, -38.0)),
    "knob_turn": (-35.0, 20.0, 65.0),
    "knob": (15.0, 17.0),           # WH148: диаметр, высота
    "knob_teeth": 36,
    "pot": (9.5, 11.0, 12.0),       # RK097: ширина, глубина, высота
    "pot_bush_r": 3.5,
    "enc_pcb": (23.5, 23.5, 1.6),
    "enc_body": (12.0, 12.0, 6.0),

    # --- гриф, накладка, порожек ----------------------------------------------
    "neck_y0": 160.0,               # пятка в кармане
    "nut_y": 685.8,
    "fb_y0": 160.0,
    "fb_z_bottom": 52.0,
    "fb_z_top": 58.0,
    "fb_radius": 304.8,
    "fb_w_nut": 43.0,
    "fb_w_24": 57.0,
    "neck_depth_1": 20.0,
    "neck_depth_12": 23.0,
    "nut": (43.0, 6.0, 10.0),
    "nut_z_top": 62.0,
    "nut_slot_extra": 0.12,
    "bolt_pos": ((-19.0, 170.0), (19.0, 170.0), (-19.0, 225.0), (19.0, 225.0)),

    # --- лады, инлеи ----------------------------------------------------------
    "fret_count": 24,
    "fret_w": 2.4,
    "fret_h": 1.2,
    "fret_tang_w": 0.6,
    "fret_tang_h": 1.5,
    "fret_end_gap": 0.15,
    "inlay_r": 3.0,
    "inlay_h": 1.2,
    "inlay_single": (3, 5, 7, 9, 15, 17, 19, 21),
    "inlay_double": (12, 24),
    "inlay_dx": 10.0,
    "inlay_side_r": 1.5,
    "side_frets": (3, 5, 7, 9, 12, 15, 17, 19, 21, 24),

    # --- голова грифа ---------------------------------------------------------
    "hs_tilt": 13.0,
    "hs_thick": 15.0,
    "hs_face_z": 5.0,
    "hs_outline": [
        (-22, 0), (-42, 32), (-40, 105), (-32, 172), (-13, 142), (0, 205),
        (13, 142), (32, 172), (40, 105), (42, 32), (22, 0),
    ],
    "hs_tips": [(-32, 172), (0, 205), (32, 172)],
    "hs_bevel": 1.0,
    "truss_cover": (22.0, 28.0, 2.0),
    "truss_cover_y": 32.0,

    # --- колки ----------------------------------------------------------------
    "tuner_post_x": 26.0,
    "tuner_posts_y": (55.0, 95.0, 135.0),
    "post_r": 2.5,
    "post_h": 13.0,
    "post_hole_z": 5.0,
    "bushing_r": 5.0,
    "bushing_h": 3.0,
    "housing": (18.0, 14.0, 10.0),
    "housing_z": -20.0,
    "shaft_r": 2.0,
    "shaft_len": 9.0,
    "bow_hub": (6.0, 7.0, 6.0),     # узел бантика
    "bow_wing": (4.0, 9.0, 14.0),   # крыло: толщина, длина, высота

    # --- бридж ----------------------------------------------------------------
    "bridge_base": (76.0, 40.0, 4.0),
    "saddle": (10.0, 18.0, 6.0),
    "saddle_riser_h": 10.5,
    "saddle_top_z": 63.5,
    "saddle_comp": (7.5, 6.0, 5.0, 4.0, 2.5, 1.5),   # ступенчатая компенсация по Y
    "saddle_screw_r": 1.4,
    "spring_r": 2.4,
    "spring_wire_r": 0.35,
    "spring_turns": 7.0,
    "bridge_screw_rel": ((0.0, -15.0), (-28.0, 15.0), (28.0, 15.0)),
    "string_pitch_bridge": 10.5,
    "string_pitch_nut": 7.0,
    "string_nut_z": 60.5,

    # --- датчики --------------------------------------------------------------
    "pickup_y": {"Neck": 145.0, "Bridge": 42.0},
    "pu_ring": (89.0, 45.0, 4.0),
    "pu_ring_hole": (74.0, 30.0),
    "pu_ring_screws": ((-40.0, -18.0), (40.0, -18.0), (-40.0, 18.0), (40.0, 18.0)),
    "pu_height_screws": ((-41.0, 0.0), (41.0, 0.0)),
    "pu_base": (70.0, 37.0, 1.5),
    "pu_ear_span": 84.0,
    "pu_bobbin": (68.0, 17.0, 11.0),
    "pu_pole_r": 2.5,
    "pu_pole_h": 12.5,
    "pu_pole_span": 52.0,
    "pole_row_dy": 5.2,
    "pu_cable_r": 2.0,
    "pu_wire_r": 0.45,

    # --- гнездо и стрэплоки ---------------------------------------------------
    "jack_pos": (150.0, -95.0),
    "jack_inset": 8.0,
    "jack_plate": (36.0, 20.0, 2.0),
    "jack_body": (30.0, 16.0, 16.0),
    "jack_z": 18.0,
    "strap_pos": ((0.0, -155.0), (135.0, 248.0)),
    "strap_r": 6.0,
    "strap_h": 8.0,

    # --- струны: нота, калибр (дюйм), радиус (мм) -----------------------------
    "strings": [
        ("B1", 0.062, 0.787),
        ("E2", 0.046, 0.584),
        ("A2", 0.036, 0.457),
        ("D3", 0.026, 0.330),
        ("F#3", 0.017, 0.216),
        ("B3", 0.013, 0.165),
    ],
    "string_wraps": 2.5,
    "wound_count": 4,

    # --- палитра --------------------------------------------------------------
    "col": {
        "ash_grain": "#16213E", "ash_bg": "#05070F",
        "neck": "#24170E", "fretboard": "#070709", "nickel": "#C8C8CC",
        "nickel_silver": "#D6D3C4", "black_chrome": "#1A1D24",
        "chrome": "#E8E8EC", "brass": "#D4AF37",
        "nut": "#0C0C0C", "steel": "#D0D4D8", "pearl": "#111624",
        "neon": "#00F5D4", "black_matte": "#0B0B0F", "world": "#030712",
        "cover_abs": "#0D0D11", "pink": "#FF4D94",
        "bobbin": "#0A0A0C", "copper": "#B86228", "anodized": "#141519",
        "pcb_blue": "#0A1A5E", "enc_blue": "#2A5CAA", "pot_green": "#1F6E43",
        "felt": "#1C1C20", "spring": "#B9BDC4", "pvc": "#101012",
        "wire_red": "#B02020", "wire_white": "#D8D8D2",
        "wire_green": "#1F8A3C", "wire_black": "#0A0A0B",
    },
    "neon_strength": 2.5,
    "screen_strength": 3.2,
    "pink_strength": 0.25,
}

COL_ORDER = ("Body", "Electronics", "Neck", "Frets", "Inlays", "Headstock",
             "Tuners", "Bridge", "Pickups", "Strings")
COLS = {}
ROOT = None
M = {}
HS = None         # матрица головы грифа (наклон 13°)


# ----------------------------------------------------------------------------
#  Утилиты
# ----------------------------------------------------------------------------
def hex2lin(h):
    """sRGB hex -> линейный RGB"""
    h = h.lstrip("#")
    out = []
    for i in (0, 2, 4):
        c = int(h[i:i + 2], 16) / 255.0
        out.append(c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4)
    return tuple(out)


def V(x, y, z=0.0):
    """миллиметры -> метры"""
    return Vector((x * MM, y * MM, z * MM))


def T(x, y, z=0.0):
    return Matrix.Translation(V(x, y, z))


def smooth_bm(bm, angle=30.0):
    """сглаживание по углу: кромки круче angle остаются резкими"""
    thr = radians(angle)
    for f in bm.faces:
        f.smooth = True
    for e in bm.edges:
        e.smooth = (len(e.link_faces) == 2 and e.calc_face_angle(0.0) <= thr)


def bevel_bm(bm, offset, segments=3, edges=None):
    geom = list(bm.edges) if edges is None else edges
    if not geom:
        return
    bmesh.ops.bevel(bm, geom=geom, offset=offset * MM, offset_type='OFFSET',
                    segments=segments, profile=0.5, affect='EDGES',
                    clamp_overlap=True)


def loft(bm, rings, closed_loop=True, closed_path=False, caps=True):
    """соединяет последовательность колец точек в поверхность"""
    vr = [[bm.verts.new(p) for p in r] for r in rings]
    n, m = len(rings[0]), len(rings)
    pairs = [(i, i + 1) for i in range(m - 1)]
    if closed_path:
        pairs.append((m - 1, 0))
    for i, j in pairs:
        for k in range(n if closed_loop else n - 1):
            k2 = (k + 1) % n
            bm.faces.new((vr[i][k], vr[i][k2], vr[j][k2], vr[j][k]))
    if caps and not closed_path:
        bm.faces.new(vr[0][::-1])
        bm.faces.new(vr[-1])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return vr


def _new_verts(bm, old):
    return [v for v in bm.verts if v not in old]


def bm_box(bm, sx, sy, sz, m=None, r=0.0, seg=3):
    """бокс с центром в начале координат (мм), опционально скруглённый"""
    old = set(bm.verts)
    bmesh.ops.create_cube(bm, size=1.0)
    vs = _new_verts(bm, old)
    bmesh.ops.scale(bm, vec=Vector((sx * MM, sy * MM, sz * MM)), verts=vs)
    if r > 0:
        bevel_bm(bm, r, seg, [e for e in bm.edges if all(v not in old for v in e.verts)])
        vs = _new_verts(bm, old)
    if m is not None:
        bmesh.ops.transform(bm, matrix=m, verts=vs)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return vs


def bm_cyl(bm, r, h, m=None, seg=32, r2=None, caps=True):
    """цилиндр/конус, ось Z, центр в начале координат (мм)"""
    old = set(bm.verts)
    bmesh.ops.create_cone(bm, cap_ends=caps, cap_tris=False, segments=seg,
                          radius1=r * MM, radius2=(r if r2 is None else r2) * MM,
                          depth=h * MM)
    vs = _new_verts(bm, old)
    if m is not None:
        bmesh.ops.transform(bm, matrix=m, verts=vs)
    return vs


def bm_sphere(bm, r, m=None, u=32, v=16):
    old = set(bm.verts)
    bmesh.ops.create_uvsphere(bm, u_segments=u, v_segments=v, radius=r * MM)
    vs = _new_verts(bm, old)
    if m is not None:
        bmesh.ops.transform(bm, matrix=m, verts=vs)
    return vs


def bm_torus(bm, R, r, m=None, seg_major=48, seg_minor=12):
    rings = []
    for i in range(seg_major):
        a = 2 * pi * i / seg_major
        cx, cy = cos(a), sin(a)
        ring = []
        for k in range(seg_minor):
            b = 2 * pi * k / seg_minor
            ring.append(V((R + r * cos(b)) * cx, (R + r * cos(b)) * cy, r * sin(b)))
        rings.append(ring)
    loft(bm, rings, closed_loop=True, closed_path=True, caps=False)
    if m is not None:
        bmesh.ops.transform(bm, matrix=m, verts=bm.verts)


def bm_helix(bm, p0, p1, R, wire_r, turns, axis='Y', seg_per_turn=14, ring_n=8):
    """пружина: проволока, навитая вокруг оси axis от p0 до p1"""
    ring = []
    for k in range(ring_n):
        a = 2 * pi * k / ring_n
        if axis == 'Y':
            ring.append((wire_r * cos(a), 0.0, wire_r * sin(a)))
        else:
            ring.append((wire_r * cos(a), wire_r * sin(a), 0.0))
    n = int(turns * seg_per_turn)
    rings = []
    for i in range(n + 1):
        t = i / n
        cc = p0.lerp(p1, t)
        a = 2 * pi * turns * t
        if axis == 'Y':
            off = (R * cos(a), 0.0, R * sin(a))
        else:
            off = (R * cos(a), R * sin(a), 0.0)
        center = V(cc.x + off[0], cc.y + off[1], cc.z + off[2])
        rings.append([center + V(*ring[k]) for k in range(ring_n)])
    loft(bm, rings, closed_loop=True, closed_path=False, caps=True)


def bm_tube(bm, pts, r, seg=10, caps=True):
    """трубка по ломаной точек (мм) — провода и кабели"""
    rings = []
    n = len(pts)
    for i, p in enumerate(pts):
        if i == 0:
            d = (pts[1] - pts[0])
        elif i == n - 1:
            d = (pts[-1] - pts[-2])
        else:
            d = (pts[i + 1] - pts[i - 1])
        d = d.normalized()
        up = Vector((0, 0, 1)) if abs(d.z) < 0.95 else Vector((1, 0, 0))
        e1 = d.cross(up).normalized()
        e2 = d.cross(e1).normalized()
        ring = []
        for k in range(seg):
            a = 2 * pi * k / seg
            q = p + (e1 * cos(a) + e2 * sin(a)) * (r * MM)
            ring.append(V(q.x * 1000, q.y * 1000, q.z * 1000))
        rings.append(ring)
    loft(bm, rings, closed_loop=True, closed_path=False, caps=caps)


def make_obj(name, bm, col, mat, origin=(0, 0, 0), parent=None, frame=None,
             smooth=30.0):
    """bmesh -> объект; origin в мм, frame — внешняя система координат"""
    if smooth is not None:
        smooth_bm(bm, smooth)
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    ob = bpy.data.objects.new(name, me)
    col.objects.link(ob)
    loc = Matrix.Translation(V(*origin))
    ob.matrix_world = (frame @ loc) if frame is not None else loc
    ob.parent = parent if parent is not None else ROOT
    if mat is not None:
        me.materials.append(mat)
    return ob


def make_mesh_obj(name, me, col, mat, origin=(0, 0, 0), parent=None, frame=None):
    ob = bpy.data.objects.new(name, me)
    col.objects.link(ob)
    loc = Matrix.Translation(V(*origin))
    ob.matrix_world = (frame @ loc) if frame is not None else loc
    ob.parent = parent if parent is not None else ROOT
    if mat is not None:
        me.materials.append(mat)
    return ob


def make_empty(name, col, loc=(0, 0, 0), frame=None, parent=None):
    emp = bpy.data.objects.new(name, None)
    emp.empty_display_type = 'PLAIN_AXES'
    emp.empty_display_size = 0.012
    col.objects.link(emp)
    m = Matrix.Translation(V(*loc))
    emp.matrix_world = (frame @ m) if frame is not None else m
    emp.parent = parent if parent is not None else ROOT
    return emp


def apply_bool(target, cutter, op='DIFFERENCE'):
    """булева операция cutter -> target, модификатор применяется, cutter удаляется"""
    md = target.modifiers.new("Bool", 'BOOLEAN')
    md.operation = op
    md.object = cutter
    md.solver = 'EXACT'
    bpy.context.view_layer.update()
    with bpy.context.temp_override(object=target, active_object=target,
                                   selected_objects=[target],
                                   selected_editable_objects=[target]):
        bpy.ops.object.modifier_apply(modifier=md.name)
    me = cutter.data
    bpy.data.objects.remove(cutter, do_unlink=True)
    if me.users == 0:
        bpy.data.meshes.remove(me)


def cutter_mesh(name, col, bm, frame=None, origin=(0, 0, 0)):
    return make_obj(name, bm, col, None, smooth=None, frame=frame, origin=origin)


def cutter_box(name, col, sx, sy, sz, m=None):
    bm = bmesh.new()
    bm_box(bm, sx, sy, sz, m=m)
    return make_obj(name, bm, col, None, smooth=None)


def cutter_cyl(name, col, r, h, m=None, seg=24):
    bm = bmesh.new()
    bm_cyl(bm, r, h, m=m, seg=seg)
    return make_obj(name, bm, col, None, smooth=None)


def channel_cutter(name, col, p0, p1, r, seg=24):
    """цилиндрический канал между двумя точками (мм)"""
    a, b = Vector(p0), Vector(p1)
    d = (b - a).normalized()
    cen = (a + b) / 2
    ln = (b - a).length
    ang = atan2(d.y, d.x) - pi / 2
    m = T(cen.x, cen.y, cen.z) @ Matrix.Rotation(ang, 4, 'Z') \
        @ Matrix.Rotation(radians(90), 4, 'Y')
    return cutter_cyl(name, col, r, ln + 20.0, m=m, seg=seg)


def curve_to_mesh(name, cu, col, mat, origin, parent=None, frame=None):
    """кривая -> меш-объект (конвертация через депсграф)"""
    tmp = bpy.data.objects.new(name + "_tmp", cu)
    col.objects.link(tmp)
    tmp.matrix_world = (frame @ Matrix.Translation(origin)) if frame \
        else Matrix.Translation(origin)
    dg = bpy.context.evaluated_depsgraph_get()
    me = bpy.data.meshes.new_from_object(tmp.evaluated_get(dg))
    me.name = name
    for p in me.polygons:
        p.use_smooth = True
    bpy.data.objects.remove(tmp, do_unlink=True)
    bpy.data.curves.remove(cu)
    ob = make_mesh_obj(name, me, col, mat, origin=(0, 0, 0), parent=parent)
    ob.matrix_world = (frame @ Matrix.Translation(origin)) if frame \
        else Matrix.Translation(origin)
    return ob


# ----------------------------------------------------------------------------
#  Материалы
# ----------------------------------------------------------------------------
def find_bsdf(nt):
    """Principled BSDF по типу нода — работает при любой локали Blender"""
    for nd in nt.nodes:
        if nd.type == 'BSDF_PRINCIPLED':
            return nd
    nd = nt.nodes.new("ShaderNodeBsdfPrincipled")
    return nd


def principled(name, color, metallic=0.0, rough=0.5, coat=0.0,
               emission=None, em_str=0.0):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    b = find_bsdf(m.node_tree)
    b.inputs["Base Color"].default_value = (*hex2lin(color), 1.0)
    b.inputs["Metallic"].default_value = metallic
    b.inputs["Roughness"].default_value = rough
    if coat > 0:
        b.inputs["Coat Weight"].default_value = coat
        b.inputs["Coat Roughness"].default_value = 0.08
    if emission is not None:
        b.inputs["Emission Color"].default_value = (*hex2lin(emission), 1.0)
        b.inputs["Emission Strength"].default_value = em_str
    return m


def build_materials():
    c = CONFIG["col"]

    # --- морёный ясень: волокна + шум + лак -----------------------------------
    m = principled("M_Ash_Dark", c["ash_bg"], rough=0.35, coat=0.6)
    n, l = m.node_tree.nodes, m.node_tree.links
    b = find_bsdf(m.node_tree)
    tc = n.new("ShaderNodeTexCoord")
    wave = n.new("ShaderNodeTexWave")
    wave.wave_type = 'BANDS'
    wave.bands_direction = 'X'
    wave.inputs["Scale"].default_value = 28.0
    wave.inputs["Distortion"].default_value = 7.0
    wave.inputs["Detail"].default_value = 3.0
    wave.inputs["Detail Scale"].default_value = 1.2
    noise = n.new("ShaderNodeTexNoise")
    noise.inputs["Scale"].default_value = 9.0
    noise.inputs["Detail"].default_value = 5.0
    mad = n.new("ShaderNodeMath")
    mad.operation = 'MULTIPLY_ADD'
    mad.inputs[1].default_value = 0.35
    ramp = n.new("ShaderNodeValToRGB")
    cr = ramp.color_ramp
    cr.elements[0].position = 0.42
    cr.elements[0].color = (*hex2lin(c["ash_bg"]), 1.0)
    cr.elements[1].position = 0.88
    cr.elements[1].color = (*hex2lin(c["ash_grain"]), 1.0)
    bump = n.new("ShaderNodeBump")
    bump.inputs["Strength"].default_value = 0.10
    bump.inputs["Distance"].default_value = 0.0004
    l.new(tc.outputs["Object"], wave.inputs["Vector"])
    l.new(tc.outputs["Object"], noise.inputs["Vector"])
    l.new(noise.outputs["Fac"], mad.inputs[0])
    l.new(wave.outputs["Fac"], mad.inputs[2])
    l.new(mad.outputs["Value"], ramp.inputs["Fac"])
    l.new(ramp.outputs["Color"], b.inputs["Base Color"])
    l.new(mad.outputs["Value"], bump.inputs["Height"])
    l.new(bump.outputs["Normal"], b.inputs["Normal"])
    M["Ash"] = m

    # --- печёный клён грифа ----------------------------------------------------
    m = principled("M_Neck_Roast", c["neck"], rough=0.45)
    n, l = m.node_tree.nodes, m.node_tree.links
    b = find_bsdf(m.node_tree)
    tc = n.new("ShaderNodeTexCoord")
    wave = n.new("ShaderNodeTexWave")
    wave.wave_type = 'BANDS'
    wave.bands_direction = 'X'
    wave.inputs["Scale"].default_value = 40.0
    wave.inputs["Distortion"].default_value = 5.0
    ramp = n.new("ShaderNodeValToRGB")
    cr = ramp.color_ramp
    cr.elements[0].position = 0.35
    cr.elements[0].color = (*hex2lin(c["neck"]), 1.0)
    cr.elements[1].position = 0.75
    cr.elements[1].color = (*hex2lin("#3A2818"), 1.0)
    l.new(tc.outputs["Object"], wave.inputs["Vector"])
    l.new(wave.outputs["Fac"], ramp.inputs["Fac"])
    l.new(ramp.outputs["Color"], b.inputs["Base Color"])
    M["Neck"] = m

    # --- экран: шкала тюнера + спектрограмма -----------------------------------
    m = principled("M_Screen", "#021412", rough=0.2, emission=c["neon"],
                   em_str=CONFIG["screen_strength"])
    n, l = m.node_tree.nodes, m.node_tree.links
    b = find_bsdf(m.node_tree)
    tc = n.new("ShaderNodeTexCoord")
    wave = n.new("ShaderNodeTexWave")          # шкала тюнера: штрихи поперёк длинной оси Y
    wave.wave_type = 'BANDS'
    wave.bands_direction = 'Y'
    wave.inputs["Scale"].default_value = 7.0
    spectro = n.new("ShaderNodeTexNoise")      # спектрограмма
    spectro.inputs["Scale"].default_value = 11.0
    spectro.inputs["Detail"].default_value = 3.0
    sep = n.new("ShaderNodeSeparateXYZ")
    zone = n.new("ShaderNodeMath")             # верх экрана — зона шкалы
    zone.operation = 'GREATER_THAN'
    zone.inputs[1].default_value = 0.62
    gspec = n.new("ShaderNodeMath")
    gspec.operation = 'GREATER_THAN'
    gspec.inputs[1].default_value = 0.52
    mul = n.new("ShaderNodeMath")
    mul.operation = 'MULTIPLY'
    s = n.new("ShaderNodeMath")
    s.operation = 'MULTIPLY_ADD'
    s.inputs[1].default_value = CONFIG["screen_strength"]
    s.inputs[2].default_value = 0.30
    l.new(tc.outputs["Generated"], wave.inputs["Vector"])
    l.new(tc.outputs["Generated"], spectro.inputs["Vector"])
    l.new(tc.outputs["Generated"], sep.inputs["Vector"])
    l.new(sep.outputs["Z"], zone.inputs[0])
    l.new(spectro.outputs["Fac"], gspec.inputs[0])
    l.new(zone.outputs["Value"], mul.inputs[0])
    l.new(gspec.outputs["Value"], mul.inputs[1])
    l.new(mul.outputs["Value"], s.inputs[0])
    l.new(s.outputs["Value"], b.inputs["Emission Strength"])
    M["Screen"] = m

    # --- неон ----------------------------------------------------------------
    M["Neon"] = principled("M_Neon_Cyan", "#00100D", rough=0.3,
                           emission=c["neon"], em_str=CONFIG["neon_strength"])

    # --- струны: чистая сталь и круглая обмотка --------------------------------
    M["String"] = principled("M_String_Steel", c["steel"], metallic=1.0, rough=0.3)
    m = principled("M_String_Wound", c["steel"], metallic=1.0, rough=0.34)
    n, l = m.node_tree.nodes, m.node_tree.links
    b = find_bsdf(m.node_tree)
    tc = n.new("ShaderNodeTexCoord")
    wave = n.new("ShaderNodeTexWave")
    wave.wave_type = 'BANDS'
    wave.bands_direction = 'Y'
    wave.inputs["Scale"].default_value = 1400.0
    bump = n.new("ShaderNodeBump")
    bump.inputs["Strength"].default_value = 0.6
    bump.inputs["Distance"].default_value = 0.00015
    l.new(tc.outputs["Object"], wave.inputs["Vector"])
    l.new(wave.outputs["Fac"], bump.inputs["Height"])
    l.new(bump.outputs["Normal"], b.inputs["Normal"])
    M["StringWound"] = m

    # --- розовый глянец принта с лёгкой эмиссией -------------------------------
    M["Pink"] = principled("M_HelloKitty_Pink", c["pink"], rough=0.18, coat=0.7,
                           emission=c["pink"], em_str=CONFIG["pink_strength"])

    # --- остальная палитра -----------------------------------------------------
    M["Fretboard"] = principled("M_Fretboard", c["fretboard"], rough=0.4)
    M["Nickel"] = principled("M_Fret_Nickel", c["nickel"], metallic=1.0, rough=0.25)
    M["NickelSilver"] = principled("M_NickelSilver", c["nickel_silver"],
                                   metallic=1.0, rough=0.24)
    M["BlackChrome"] = principled("M_BlackChrome", c["black_chrome"],
                                  metallic=1.0, rough=0.3)
    M["Chrome"] = principled("M_Chrome", c["chrome"], metallic=1.0, rough=0.15)
    M["Brass"] = principled("M_Brass", c["brass"], metallic=1.0, rough=0.35)
    M["Nut"] = principled("M_Nut_TUSQ", c["nut"], rough=0.5)
    M["Pearl"] = principled("M_Pearl_Bow", c["pearl"], metallic=0.3, rough=0.25)
    M["CoverABS"] = principled("M_Cover_ABS", c["cover_abs"], rough=0.55)
    M["Bobbin"] = principled("M_Bobbin_Black", c["bobbin"], rough=0.25, coat=0.4)
    M["Copper"] = principled("M_Copper_Waxed", c["copper"], metallic=1.0,
                             rough=0.35, coat=0.8)
    M["Anodized"] = principled("M_Anodized_Black", c["anodized"],
                               metallic=0.9, rough=0.4)
    M["PCB"] = principled("M_PCB_Blue", c["pcb_blue"], rough=0.5)
    M["EncBlue"] = principled("M_Enc_Blue", c["enc_blue"], metallic=0.6, rough=0.35)
    M["PotGreen"] = principled("M_Pot_Green", c["pot_green"], rough=0.5)
    M["Felt"] = principled("M_Felt", c["felt"], rough=0.9)
    M["Spring"] = principled("M_Spring_Steel", c["spring"], metallic=1.0, rough=0.3)
    M["PVC"] = principled("M_Cable_PVC", c["pvc"], rough=0.6)
    M["WireRed"] = principled("M_Wire_Red", c["wire_red"], rough=0.5)
    M["WireWhite"] = principled("M_Wire_White", c["wire_white"], rough=0.5)
    M["WireGreen"] = principled("M_Wire_Green", c["wire_green"], rough=0.5)
    M["WireBlack"] = principled("M_Wire_Black", c["wire_black"], rough=0.5)
    M["BlackMatte"] = principled("M_BlackMatte", c["black_matte"], rough=0.8)
    M["Socket"] = principled("M_Socket_Black", "#000000", rough=0.6)


# ----------------------------------------------------------------------------
#  Формулы ладов, накладки, контура корпуса
# ----------------------------------------------------------------------------
def fret_y(n):
    return CONFIG["nut_y"] - CONFIG["scale"] * (1.0 - 2.0 ** (-n / 12.0))


def fb_width(y):
    c = CONFIG
    t = (c["nut_y"] - y) / (c["nut_y"] - fret_y(24))
    t = max(0.0, min(1.0, t))
    return c["fb_w_nut"] + (c["fb_w_24"] - c["fb_w_nut"]) * t


def fb_top(x):
    r = CONFIG["fb_radius"]
    return CONFIG["fb_z_top"] + r - sqrt(r * r - x * x)


def string_x_bridge(i):
    return (i - 2.5) * CONFIG["string_pitch_bridge"]


def string_x_nut(i):
    return (i - 2.5) * CONFIG["string_pitch_nut"]


def string_radius(i):
    return CONFIG["strings"][i][2] / 2.0


def bez(p0, p1, p2, p3, t):
    u = 1.0 - t
    return p0 * (u ** 3) + p1 * (3 * u * u * t) + p2 * (3 * u * t * t) + p3 * (t ** 3)


def smooth_outline(pts, sharp, seg=8):
    """замкнутый сплайн через точки; в точках sharp угол сохраняется"""
    n = len(pts)
    out = []
    for i in range(n):
        p0, p1 = pts[(i - 1) % n], pts[i]
        p2, p3 = pts[(i + 1) % n], pts[(i + 2) % n]
        j = (i + 1) % n
        d1 = (p2 - p1) / 3.2 if i in sharp else (p2 - p0) / 6.0
        d2 = (p2 - p1) / 3.2 if j in sharp else (p3 - p1) / 6.0
        a, b = p1 + d1, p2 - d2
        for k in range(seg):
            out.append(bez(p1, a, b, p2, k / seg))
    return out


def full_body_outline():
    """правая половина ТЗ + зеркальная левая, обход против часовой"""
    half = [Vector((p[0], p[1], 0.0)) for p in CONFIG["body_half"]]
    mirror = [Vector((-p.x, p.y, 0.0)) for p in reversed(half[1:-1])]
    return half + mirror


def tip_indices(pts, tips):
    t = [tuple(p) for p in tips]
    return {i for i, p in enumerate(pts) if (p[0], p[1]) in t}


def extrude_outline(pts, sharp, z0, z1, bevel=0.0, seg=8, bevel_seg=3):
    outline = smooth_outline([Vector((p[0], p[1], 0.0)) for p in pts], sharp, seg)
    bm = bmesh.new()
    loft(bm, [[V(p.x, p.y, z0) for p in outline],
              [V(p.x, p.y, z1) for p in outline]], closed_loop=True, caps=True)
    if bevel > 0:
        rim = [e for e in bm.edges if abs(e.verts[0].co.z - e.verts[1].co.z) < 1e-9]
        bevel_bm(bm, bevel, bevel_seg, rim)
    return bm


def channel_cutter(name, col, p0, p1, r, seg=24):
    """цилиндрический канал между двумя точками (мм)"""
    a, b = Vector(p0), Vector(p1)
    d = (b - a).normalized()
    cen = (a + b) / 2
    ln = (b - a).length
    ang = atan2(d.y, d.x) - pi / 2
    m = T(cen.x, cen.y, cen.z) @ Matrix.Rotation(ang, 4, 'Z') \
        @ Matrix.Rotation(radians(90), 4, 'Y')
    return cutter_cyl(name, col, r, ln + 20.0, m=m, seg=seg)


# ----------------------------------------------------------------------------
#  Крепёж: винт с крестообразным шлицем, гайка, стрэплок
# ----------------------------------------------------------------------------
def phillips_screw(name, col, mat, pos, head_r, head_h, shank_r, shank_h,
                   frame=None, head_up=True):
    """винт: шляпка + стержень, крестовое углубление булевым вырезом;
    head_up=True — головка в +Z, стержень в -Z"""
    sgn = 1.0 if head_up else -1.0
    bm = bmesh.new()
    bm_cyl(bm, head_r, head_h, m=T(0, 0, sgn * head_h / 2), seg=24)
    bm_cyl(bm, shank_r, shank_h, m=T(0, 0, -sgn * shank_h / 2), seg=16)
    ob = make_obj(name, bm, col, mat, origin=pos, frame=frame, smooth=30.0)
    cbm = bmesh.new()
    bm_box(cbm, head_r * 2.1, head_r * 0.36, head_h * 1.2, m=T(0, 0, sgn * head_h / 2))
    bm_box(cbm, head_r * 0.36, head_r * 2.1, head_h * 1.2, m=T(0, 0, sgn * head_h / 2))
    cut = cutter_mesh(name + "_cut", col, cbm, frame=frame, origin=pos)
    apply_bool(ob, cut)
    return ob


def hex_nut(bm, r, h, m=None, washer_r=0.0, washer_h=1.0):
    """шестигранная гайка + шайба одной деталью"""
    bm_cyl(bm, r, h, m=m, seg=6)
    if washer_r > 0:
        m2 = (m @ T(0, 0, h / 2 + washer_h / 2)) if m is not None \
            else T(0, 0, h / 2 + washer_h / 2)
        bm_cyl(bm, washer_r, washer_h, m=m2, seg=24)


def strap_lock(name, col, pos):
    """держатель ремня: фетровая шайба + хромовая пята + штифт с головкой"""
    bm = bmesh.new()
    bm_cyl(bm, 8.0, 1.0, m=T(0, 0, 0.5), seg=32)              # фетровая прокладка
    bm_cyl(bm, 6.5, 1.6, m=T(0, 0, 1.8), seg=32)              # хромовая пята
    bm_cyl(bm, 3.0, 5.0, m=T(0, 0, 4.1), seg=24)              # штифт
    bm_cyl(bm, 4.6, 2.4, m=T(0, 0, 7.8), seg=32, r2=3.2)      # головка-грибок
    bm_sphere(bm, 3.2, m=T(0, 0, 9.0)
              @ Matrix.Diagonal((1.0, 1.0, 0.55, 1.0)), u=24, v=10)   # купол
    ob = make_obj(name, bm, col, None, origin=pos, smooth=None)
    ob.data.materials.append(M["Felt"])
    ob.data.materials.append(M["Chrome"])
    for i, f in enumerate(ob.data.polygons):
        f.material_index = 0 if i < 34 else 1   # фетровая шайба построена первой
    return ob


# ----------------------------------------------------------------------------
#  Очистка сцены (идемпотентность)
# ----------------------------------------------------------------------------
def cleanup():
    for ob in list(bpy.data.objects):
        if ob.name.startswith(("GTR_", "COL_")) or ob.name in {"Cube", "Camera", "Light"}:
            bpy.data.objects.remove(ob, do_unlink=True)
    for c in list(bpy.data.collections):
        if c.name.startswith("COL_"):
            bpy.data.collections.remove(c)
    for m in list(bpy.data.materials):
        if m.name.startswith("M_"):
            bpy.data.materials.remove(m)
    for pool in (bpy.data.meshes, bpy.data.curves, bpy.data.lights,
                 bpy.data.cameras):
        for d in list(pool):
            if d.users == 0:
                pool.remove(d)


def build_scene():
    global ROOT
    sc = bpy.context.scene
    sc.unit_settings.system = 'METRIC'
    sc.unit_settings.length_unit = 'MILLIMETERS'
    sc.unit_settings.scale_length = 1.0
    for key in COL_ORDER:
        col = bpy.data.collections.new("COL_" + key)
        sc.collection.children.link(col)
        COLS[key] = col
    ROOT = bpy.data.objects.new("GTR_Root", None)
    ROOT.empty_display_type = 'ARROWS'
    ROOT.empty_display_size = 0.05
    sc.collection.objects.link(ROOT)


# ----------------------------------------------------------------------------
#  Корпус: дека, все выборки, каналы
# ----------------------------------------------------------------------------
def build_body():
    c = CONFIG
    h = c["body_thick"]
    outline = full_body_outline()
    sharp = set()        # рога закруглённые: сплайн сглаживает острие сам
    bm = extrude_outline(outline, sharp, 0.0, h,
                         bevel=c["body_bevel"], seg=c["body_outline_seg"], bevel_seg=3)
    body = make_obj("GTR_Body_Ash", bm, COLS["Body"], M["Ash"], smooth=40.0)

    # 1. эргономический скос спинки (belly cut)
    (x0, y0), (x1, y1), depth = c["belly_cut"]
    cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
    bm = bmesh.new()
    bm_box(bm, x1 - x0 + 40, y1 - y0 + 40, depth + 30, m=T(cx, cy, depth - 15), r=25.0)
    apply_bool(body, cutter_mesh("GTR_Cut", COLS["Body"], bm))

    # 2. карман грифа
    pw, py0, py1, pz = c["neck_pocket"]
    apply_bool(body, cutter_box("GTR_Cut", COLS["Body"], pw, py1 - py0, h,
                                m=T(0, (py0 + py1) / 2, (pz + h) / 2)))

    # 3. полости под хамбакеры
    cw, cd, cz = c["pu_cavity"]
    for py in c["pickup_y"].values():
        bm = bmesh.new()
        bm_box(bm, cw, cd, h, m=T(0, py, (cz + h) / 2), r=6.0)
        apply_bool(body, cutter_mesh("GTR_Cut", COLS["Body"], bm))

    # 4. ниша экрана
    nw, nd, nz = c["screen_niche"]
    sx, sy = c["screen_pos"]
    apply_bool(body, cutter_box("GTR_Cut", COLS["Body"], nw, nd, h,
                                m=T(sx, sy, (nz + h) / 2)))

    # 5. темброблок сзади: полость + четвертной уступ под крышку
    cav_w, cav_l, (cav_x, cav_y), cav_z = c["cavity"]
    rb_w, rb_d = c["cavity_rabbet"]
    apply_bool(body, cutter_box("GTR_Cut", COLS["Body"], cav_w, cav_l, cav_z,
                                m=T(cav_x, cav_y, cav_z / 2)))
    apply_bool(body, cutter_box("GTR_Cut", COLS["Body"], cav_w - rb_w * 2,
                                cav_l - rb_w * 2, cav_z - rb_d,
                                m=T(cav_x, cav_y, (cav_z - rb_d) / 2)))

    # 6. отверстия Ø7 под валы ручек: с лицевой деки в полость
    for kx, ky in c["knob_pos"]:
        apply_bool(body, cutter_cyl("GTR_Cut", COLS["Body"], c["knob_hole_r"],
                                    h, m=T(kx, ky, h / 2 + 1.0)))

    # 7. канал Ø20 под гнездо Jack с нижнего правого торца
    (ax, ay), (bx, by) = (168.0, -65.0), (135.0, -125.0)
    dx, dy = bx - ax, by - ay
    ln = sqrt(dx * dx + dy * dy)
    nx, ny = -dy / ln, dx / ln               # нормаль внутрь корпуса
    t = ((c["jack_pos"][1] - ay) / dy) if dy else 0.5
    px = ax + dx * t
    py = c["jack_pos"][1]
    p0 = (px - nx * 20.0, py - ny * 20.0, c["jack_z"])
    p1 = (px + nx * 170.0, py + ny * 170.0, c["jack_z"])
    apply_bool(body, channel_cutter("GTR_Cut", COLS["Body"], p0, p1,
                                    c["jack_hole_r"]))

    # 8. туннели кабелей от хамбакеров и ниши экрана в темброблок
    for pcy in c["pickup_y"].values():
        apply_bool(body, channel_cutter("GTR_Cut", COLS["Body"],
                                        (0.0, pcy, 30.0), (cav_x, cav_y, 30.0), 6.0))
    apply_bool(body, channel_cutter("GTR_Cut", COLS["Body"],
                                    (sx, sy, 38.0), (cav_x, cav_y, 38.0), 5.0))
    return body, (px, py, nx, ny)


# ----------------------------------------------------------------------------
#  Задняя крышка, принт «HELLO KITTY», крепёж
# ----------------------------------------------------------------------------
def build_cover():
    c = CONFIG
    cav_w, cav_l, (cav_x, cav_y), cav_z = c["cavity"]
    rb_w, rb_d = c["cavity_rabbet"]
    cw, cl = cav_w - rb_w * 2 - c["cover_gap"], cav_l - rb_w * 2 - c["cover_gap"]
    bm = bmesh.new()
    bm_box(bm, cw, cl, c["cover_t"], m=T(0, 0, c["cover_t"] / 2), r=2.0)
    make_obj("GTR_Cavity_Cover", bm, COLS["Body"], M["CoverABS"],
             origin=(cav_x, cav_y, 0.0), smooth=30.0)

    # 6 шурупов с крестом, утопленных в зенковку
    for i, (rx, ry) in enumerate(c["cover_screws_rel"], start=1):
        phillips_screw(f"GTR_Cover_Screw_{i:02d}", COLS["Body"], M["Chrome"],
                       (cav_x + rx, cav_y + ry, 0.4), 2.5, 1.2, 1.4, 2.0,
                       head_up=False)

    # рельефная надпись через встроенный шрифт Blender
    cu = bpy.data.curves.new("GTR_Cover_Print_Text", type='FONT')
    cu.body = c["print_text"]
    cu.size = c["print_text_size"] * MM
    cu.align_x = 'CENTER'
    cu.align_y = 'CENTER'
    cu.extrude = c["print_t"] / 2 * MM
    cu.resolution_u = 2
    curve_to_mesh("GTR_Cover_Print_Text", cu, COLS["Body"], M["Pink"],
                  V(cav_x, cav_y - 18.0, -c["print_t"] / 2),
                  frame=Matrix.Rotation(pi, 4, 'X'))

    # бантик: плоский принт в плоскости XY, толщина 0.5 мм
    bx, by = cav_x, cav_y + 12.0
    hw, hh, hz = c["bow_hub"]
    bw2, bh2, bt2 = c["bow_size"]
    wl = c["bow_wing"][1]                       # длина крыла бантика
    bm = bmesh.new()
    bm_sphere(bm, hh / 2,
              m=Matrix.Diagonal((hw / hh, 1.0, bt2 / hh, 1.0)), u=24, v=12)
    for s in (-1, 1):
        bm_box(bm, wl, bh2 * 0.62, bt2,
               m=T(s * (hh / 2 + wl / 2 - 1.5), 0, 0)
               @ Matrix.Rotation(s * radians(8), 4, 'Z'), r=1.2)
    ob = make_obj("GTR_Cover_Print_Bow", bm, COLS["Body"], M["Pink"],
                  origin=(bx, by, -bt2 / 2), smooth=40.0)
    # вмятины у центра крыльев
    for s in (-1, 1):
        cut = cutter_cyl("GTR_Cut", COLS["Body"], 2.2, 10.0,
                         m=T(bx + s * (hh / 2 + 3.5), by, 0))
        apply_bool(ob, cut)


# ----------------------------------------------------------------------------
#  Гнездо Jack PJ-669 (4 детали + шурупы планки)
# ----------------------------------------------------------------------------
def build_jack(px, py, nx, ny):
    c = CONFIG
    zw = c["jack_z"]
    out = Vector((nx, ny, 0.0))              # наружная нормаль торца
    ang = atan2(out.y, out.x)
    F = T(px, py, zw) @ Matrix.Rotation(ang, 4, 'Z')
    pw, pd, pht = c["jack_plate"]
    # планка: дуга по торцу (выпуклость 1.5 мм), толщина вдоль нормали
    bm = bmesh.new()
    rings = []
    for k in range(5):
        yy = -pw / 2 + pw * k / 4
        x0 = 0.5 + 1.5 * cos(pi * yy / pw)
        ring = [V(x0, yy, -pd / 2), V(x0 + pht, yy, -pd / 2),
                V(x0 + pht, yy, pd / 2), V(x0, yy, pd / 2)]
        rings.append(ring)
    loft(bm, rings, closed_loop=True, closed_path=False, caps=True)
    make_obj("GTR_Jack_Plate", bm, COLS["Body"], M["BlackChrome"], frame=F, smooth=30.0)
    # корпус PJ-669
    bw, bd, bh = c["jack_body"]
    bm = bmesh.new()
    bm_box(bm, bd, bw, bh, r=2.0)
    make_obj("GTR_Jack_PJ669_Body", bm, COLS["Body"], M["Socket"], frame=F, smooth=30.0)
    # латунные контакты с подпаянными проводами
    bm = bmesh.new()
    bm_box(bm, 1.0, 12.0, 2.0, m=T(-bd / 2 + 3.0, 3.0, 2.0))
    bm_box(bm, 1.0, 10.0, 2.0, m=T(-bd / 2 + 3.0, -3.0, -2.0))
    bm_tube(bm, [V(-bd / 2 + 4.0, 3.0, 2.0), V(-bd / 2 - 8.0, 5.0, 3.0),
                 V(-bd / 2 - 18.0, 7.0, 1.0)], 0.6)
    bm_tube(bm, [V(-bd / 2 + 4.0, -3.0, -2.0), V(-bd / 2 - 8.0, -5.0, -3.0),
                 V(-bd / 2 - 18.0, -7.0, -1.0)], 0.6)
    make_obj("GTR_Jack_PJ669_Contacts", bm, COLS["Body"], M["Brass"], frame=F, smooth=None)
    # наружная резьбовая втулка + гайка с шайбой
    bm = bmesh.new()
    bm_cyl(bm, 3.2, pht + 8.0, m=Matrix.Rotation(radians(90), 4, 'Y'), seg=16)
    hex_nut(bm, 4.5, 2.5, m=T(pht + 2.0, 0, 0) @ Matrix.Rotation(radians(90), 4, 'Y'),
            washer_r=6.0, washer_h=1.0)
    make_obj("GTR_Jack_PJ669_Nut", bm, COLS["Body"], M["Chrome"], frame=F, smooth=None)
    # 2 шурупа планки: ось вдоль нормали торца
    for i, sy in enumerate((-pw / 2 + 4.0, pw / 2 - 4.0), start=1):
        phillips_screw(f"GTR_Jack_Plate_Screw_{i}", COLS["Body"], M["Chrome"],
                       (0, 0, 0), 1.6, 1.0, 1.0, 5.0,
                       frame=F @ T(pht + 0.5, sy, 0)
                       @ Matrix.Rotation(radians(90), 4, 'Y'))


# ----------------------------------------------------------------------------
#  Электроника: экран, ручки WH148, потенциометры RK097, энкодер EC11, жгуты
# ----------------------------------------------------------------------------
def build_screen():
    c = CONFIG
    h = c["body_thick"]
    sx, sy = c["screen_pos"]
    emp = make_empty("GTR_Screen_Empty", COLS["Electronics"], loc=(sx, sy, h))
    bw, bd, bh = c["bezel"]
    gw, gd, gt = c["glass"]
    pw, pd, pt = c["pcb"]
    bm = bmesh.new()
    bm_box(bm, bw, bd, bh, m=T(0, 0, bh / 2), r=2.0)
    bezel = make_obj("GTR_Screen_Bezel", bm, COLS["Electronics"], M["BlackMatte"],
                     parent=emp, smooth=30.0)
    cut = cutter_box("GTR_Cut", COLS["Electronics"], gw, gd, bh * 3,
                     m=T(sx, sy, h + bh / 2))
    apply_bool(bezel, cut)
    bm = bmesh.new()
    bm_box(bm, gw - 0.4, gd - 0.4, gt, m=T(0, 0, -gt / 2 - 0.2))
    make_obj("GTR_Screen_Glass", bm, COLS["Electronics"], M["Screen"],
             parent=emp, smooth=None)
    bm = bmesh.new()
    bm_box(bm, pw, pd, pt, m=T(0, 0, -9.0 - pt / 2))
    bm_tube(bm, [V(pw / 2 - 4.0, 0.0, -9.0),
                 V(60.0 - sx, -10.0 - sy, 28.0 - h),
                 V(96.0 - sx, 6.0 - sy, 30.0 - h)], 1.0)
    make_obj("GTR_Screen_PCB", bm, COLS["Electronics"], M["PCB"], parent=emp, smooth=None)
    for i, (mx, my) in enumerate(((-bw / 2 + 4, -bd / 2 + 4), (bw / 2 - 4, -bd / 2 + 4),
                                  (-bw / 2 + 4, bd / 2 - 4), (bw / 2 - 4, bd / 2 - 4)), start=1):
        phillips_screw(f"GTR_Screen_Screw_{i}", COLS["Electronics"], M["Chrome"],
                       (sx + mx, sy + my, h + bh + 0.2), 1.5, 0.9, 0.9, 2.0)


def build_knobs():
    c = CONFIG
    h = c["body_thick"]
    kw, kh = c["knob"]
    for i, ((kx, ky), turn) in enumerate(zip(c["knob_pos"], c["knob_turn"]), start=1):
        emp = make_empty(f"GTR_Ctrl_{i}_Empty", COLS["Electronics"], loc=(kx, ky, h))
        emp.rotation_euler = (0, 0, radians(turn))
        # ручка WH148: 36-гранник даёт вертикальное рифление
        bm = bmesh.new()
        bm_cyl(bm, kw / 2, kh, m=T(0, 0, kh / 2), seg=c["knob_teeth"], r2=kw / 2 * 0.9)
        bm_cyl(bm, kw / 2 * 0.9, 1.5, m=T(0, 0, kh + 0.75), seg=c["knob_teeth"])
        make_obj(f"GTR_Knob_WH148_{i}", bm, COLS["Electronics"], M["Anodized"],
                 parent=emp, smooth=None)
        bm = bmesh.new()
        bm_box(bm, 1.2, 7.0, 1.0, m=T(0, 4.5, kh + 1.0))
        make_obj(f"GTR_Knob_Pointer_{i}", bm, COLS["Electronics"], M["Neon"],
                 parent=emp, smooth=None)


def build_pots():
    c = CONFIG
    pw, pd, ph = c["pot"]
    for i, (kx, ky) in enumerate(c["knob_pos"][:2], start=1):
        bm = bmesh.new()
        bm_box(bm, pw, pd, ph, m=T(0, 0, 14.0), r=0.8)
        bm_cyl(bm, c["pot_bush_r"], 25.0, m=T(0, 0, 32.5), seg=16)
        bm_cyl(bm, c["pot_bush_r"] + 1.2, 2.0, m=T(0, 0, 44.0), seg=6)
        for px in (-3.0, 0.0, 3.0):        # 3 основных вывода с проводами
            bm_box(bm, 0.8, 0.8, 5.0, m=T(px, pd / 2 - 1.0, 9.0))
            bm_tube(bm, [V(px, pd / 2 - 1.0, 7.0), V(px * 2.0, pd / 2 + 6.0, 6.0),
                         V(px * 3.0, pd / 2 + 14.0, 6.0)], 0.5)
        for px in (-2.0, 2.0):             # 2 вывода выключателя
            bm_box(bm, 0.8, 0.8, 5.0, m=T(px, -pd / 2 + 1.0, 9.0))
        make_obj(f"GTR_Pot_RK097_{i}", bm, COLS["Electronics"], M["PotGreen"],
                 origin=(kx, ky, 0.0), smooth=None)


def build_encoder():
    c = CONFIG
    pw, pd, pt = c["enc_pcb"]
    bw, bd, bh = c["enc_body"]
    kx, ky = c["knob_pos"][2]
    bm = bmesh.new()
    bm_box(bm, pw, pd, pt, m=T(0, 0, 12.0), r=0.6)
    for mx, my in ((-pw / 2 + 3, -pd / 2 + 3), (pw / 2 - 3, pd / 2 - 3)):
        bm_box(bm, 1.6, 0.8, 0.6, m=T(mx, my, 12.0 + pt / 2 + 0.3))   # SMD-резисторы
    for j in range(5):                                                 # пин-хедер
        bm_box(bm, 0.7, 0.7, 4.0, m=T(-6.0 + j * 3.0, pd / 2 - 2.0, 8.5))
    enc = make_obj("GTR_Enc_EC11_PCB", bm, COLS["Electronics"], M["PCB"],
                   origin=(kx, ky, 0.0), smooth=None)
    for mx, my in ((-pw / 2 + 3, -pd / 2 + 3), (pw / 2 - 3, pd / 2 - 3)):
        cut = cutter_cyl("GTR_Cut", COLS["Electronics"], 1.2, pt * 3,
                         m=T(kx + mx, ky + my, 12.0))
        apply_bool(enc, cut)
    bm = bmesh.new()
    bm_box(bm, bw, bd, bh, m=T(0, 0, 15.0), r=1.0)
    bm_cyl(bm, 2.5, 2.0, m=T(0, 0, 19.0), seg=16)                     # тактовая кнопка
    make_obj("GTR_Enc_EC11_Body", bm, COLS["Electronics"], M["EncBlue"],
             origin=(kx, ky, 0.0), smooth=30.0)


def build_wiring():
    """4 внутренних жгута: от датчиков, экрана и гнезда к платам"""
    paths = [
        ("GTR_Internal_Wiring_01", [V(0, 42, 44), V(30, 40, 30), V(70, 20, 28), V(96, 6, 26)]),
        ("GTR_Internal_Wiring_02", [V(0, 145, 44), V(40, 110, 30), V(80, 40, 28), V(96, 6, 26)]),
        ("GTR_Internal_Wiring_03", [V(-105, 45, 38), V(-60, 30, 32), V(40, 15, 30), V(96, 6, 28)]),
        ("GTR_Internal_Wiring_04", [V(120, -60, 20), V(110, -30, 24), V(100, 0, 26)]),
    ]
    for name, pts in paths:
        bm = bmesh.new()
        bm_tube(bm, pts, 1.2)
        make_obj(name, bm, COLS["Electronics"], M["PVC"], smooth=60.0)


# ----------------------------------------------------------------------------
#  Гриф (болченый), накладка, порожек, феррулы
# ----------------------------------------------------------------------------
def neck_depth(y):
    c = CONFIG
    y1, y12 = fret_y(1), fret_y(12)
    if y >= y1:
        return c["neck_depth_1"]
    if y <= y12:
        return c["neck_depth_12"]
    t = (y1 - y) / (y1 - y12)
    return c["neck_depth_1"] + (c["neck_depth_12"] - c["neck_depth_1"]) * t


def build_neck():
    c = CONFIG
    zb = c["fb_z_bottom"]
    n = 20
    # пятка в кармане
    pw, py0, py1, pz = c["neck_pocket"]
    bm = bmesh.new()
    bm_box(bm, pw - 0.6, py1 - py0, zb - pz,
           m=T(0, (py0 + py1) / 2, (pz + zb) / 2))
    make_obj("GTR_Neck", bm, COLS["Neck"], M["Neck"], smooth=30.0)
    # стержень грифа с профилем C
    ymid = (py1 + c["nut_y"]) / 2
    ys = sorted(set([py1, fret_y(24), fret_y(12), fret_y(1), c["nut_y"],
                     fret_y(18), fret_y(6), py1 + 20.0]))
    rings = []
    for y in ys:
        w, d = fb_width(y) - 4.0, neck_depth(y)
        ring = []
        for k in range(n + 1):
            a = pi * k / n
            ring.append(V((w / 2) * cos(a), y - ymid, -d * sin(a)))
        rings.append(ring)
    bm = bmesh.new()
    loft(bm, rings, closed_loop=True, closed_path=False, caps=True)
    make_obj("GTR_Neck_Shaft", bm, COLS["Neck"], M["Neck"],
             origin=(0, ymid, zb), smooth=50.0)

    # накладка
    r = c["fb_radius"]
    zc = c["fb_z_top"] + r
    fb_y1 = c["nut_y"] - 6.0
    ymid = (c["fb_y0"] + fb_y1) / 2
    ys = sorted(set([c["fb_y0"], fret_y(24), fret_y(12), fret_y(1), fb_y1] +
                    [c["fb_y0"] + i * (fb_y1 - c["fb_y0"]) / 10 for i in range(11)]))
    rings = []
    for y in ys:
        w = fb_width(y)
        ring = []
        for k in range(n + 1):
            x = (w / 2) * cos(pi * k / n)
            ring.append(V(x, y - ymid, zc - sqrt(r * r - x * x) - zb))
        ring.append(V(-w / 2, y - ymid, 0))
        ring.append(V(w / 2, y - ymid, 0))
        rings.append(ring)
    bm = bmesh.new()
    loft(bm, rings, closed_loop=True, closed_path=False, caps=True)
    make_obj("GTR_Fretboard", bm, COLS["Neck"], M["Fretboard"],
             origin=(0, ymid, zb), smooth=40.0)

    # порожек с 6 пропилами
    nx = c["nut"][0]
    y0, y1 = c["nut_y"], c["nut_y"] + c["nut"][1]
    z0, z1 = zb, c["nut_z_top"]
    bm = bmesh.new()
    bm_box(bm, nx, y1 - y0, z1 - z0, r=0.6)
    nut = make_obj("GTR_Nut", bm, COLS["Neck"], M["Nut"],
                   origin=(0, (y0 + y1) / 2, (z0 + z1) / 2), smooth=30.0)
    for i in range(6):
        x = string_x_nut(i)
        rr = string_radius(i) + c["nut_slot_extra"]
        cut = cutter_cyl("GTR_Cut", COLS["Neck"], rr, (y1 - y0) * 3,
                         m=T(x, (y0 + y1) / 2, c["string_nut_z"])
                         @ Matrix.Rotation(radians(90), 4, 'X'))
        apply_bool(nut, cut)

    # 4 болта грифа через феррулы на спинке
    for i, (bx, by) in enumerate(c["bolt_pos"], start=1):
        bm = bmesh.new()
        bm_cyl(bm, 4.5, 2.2, m=T(0, 0, -1.1), seg=24)                # феррула
        bm_cyl(bm, 3.0, 2.0, m=T(0, 0, -2.2), seg=6)                 # головка
        bm_cyl(bm, 1.8, 34.0, m=T(0, 0, 15.0), seg=12)               # стержень вверх
        bolt = make_obj(f"GTR_Neck_Bolt_{i:02d}", bm, COLS["Neck"], M["Chrome"],
                        origin=(bx, by, 0.0), smooth=None)
        cbm = bmesh.new()
        bm_box(cbm, 6.4, 1.0, 1.2, m=T(0, 0, -2.6))
        bm_box(cbm, 1.0, 6.4, 1.2, m=T(0, 0, -2.6))
        apply_bool(bolt, cutter_mesh("GTR_Cut", COLS["Neck"], cbm,
                                     origin=(bx, by, 0.0)))


# ----------------------------------------------------------------------------
#  Лады и инлеи (включая боковые маркеры)
# ----------------------------------------------------------------------------
def build_frets():
    c = CONFIG
    r = c["fb_radius"]
    zc = c["fb_z_top"] + r
    hw, hh = c["fret_w"] / 2, c["fret_h"]
    tw, th = c["fret_tang_w"] / 2, c["fret_tang_h"]
    prof = [(-tw, -th), (tw, -th), (tw, 0.0), (hw, 0.0)]
    for k in range(1, 9):
        a = pi * k / 8
        prof.append((hw * cos(a), hh * sin(a)))
    prof.append((-tw, 0.0))
    for n in range(1, c["fret_count"] + 1):
        y = fret_y(n)
        length = fb_width(y) - 2 * c["fret_end_gap"]
        segs = 12
        rings = []
        for s in range(segs + 1):
            base = -length / 2 + length * s / segs
            taper = 0.94 if s in (0, segs) else 1.0     # фаска торцов
            ring = []
            for u, hgt in prof:
                uu = base * taper + u * taper
                th2 = uu / r
                ring.append(V((r + hgt) * sin(th2), 0,
                              zc - (r + hgt) * cos(th2) - c["fb_z_top"]))
            rings.append(ring)
        bm = bmesh.new()
        loft(bm, rings, closed_loop=True, closed_path=False, caps=True)
        make_obj(f"GTR_Fret_{n:02d}", bm, COLS["Frets"], M["Nickel"],
                 origin=(0, y, c["fb_z_top"]), smooth=40.0)


def build_inlays():
    c = CONFIG
    items = []
    for n in c["inlay_single"]:
        items.append((f"GTR_Inlay_{n:02d}", n, 0.0))
    for n in c["inlay_double"]:
        items.append((f"GTR_Inlay_{n:02d}a", n, -c["inlay_dx"]))
        items.append((f"GTR_Inlay_{n:02d}b", n, c["inlay_dx"]))
    for name, n, x in items:
        y = (fret_y(n) + fret_y(n + 1)) / 2
        z = fb_top(x)
        bm = bmesh.new()
        bm_cyl(bm, c["inlay_r"], c["inlay_h"], seg=24)
        make_obj(name, bm, COLS["Inlays"], M["Neon"],
                 origin=(x, y, z - c["inlay_h"] / 2 + 0.15), smooth=None)
    # боковые маркеры на левом ребре накладки (-X)
    for n in c["side_frets"]:
        y = (fret_y(n) + fret_y(n + 1)) / 2
        w = fb_width(y)
        bm = bmesh.new()
        bm_cyl(bm, c["inlay_side_r"], 2.6, seg=16,
               m=Matrix.Rotation(radians(90), 4, 'Y'))
        make_obj(f"GTR_Inlay_Side_{n:02d}", bm, COLS["Inlays"], M["Neon"],
                 origin=(-w / 2, y, 55.0), smooth=None)


# ----------------------------------------------------------------------------
#  Голова «корона» и колки-«бантики» (6 деталей на сборку)
# ----------------------------------------------------------------------------
def head_matrix():
    c = CONFIG
    p = Vector((0, c["nut_y"] * MM, c["fb_z_bottom"] * MM))
    return Matrix.Translation(p) @ Matrix.Rotation(radians(-c["hs_tilt"]), 4, 'X')


def build_headstock():
    global HS
    c = CONFIG
    HS = head_matrix()
    z0 = c["hs_face_z"] - c["hs_thick"]
    sharp = tip_indices(c["hs_outline"], c["hs_tips"])
    bm = extrude_outline(c["hs_outline"], sharp, z0, c["hs_face_z"],
                         bevel=c["hs_bevel"], seg=8, bevel_seg=3)
    hs = make_obj("GTR_Headstock", bm, COLS["Headstock"], M["Ash"],
                  frame=HS, smooth=40.0)
    for sx in (-1, 1):
        for py in c["tuner_posts_y"]:
            cut = cutter_cyl("GTR_Cut", COLS["Headstock"], c["post_r"] + 0.2,
                             c["hs_thick"] * 3,
                             m=HS @ T(sx * c["tuner_post_x"], py,
                                      (z0 + c["hs_face_z"]) / 2))
            apply_bool(hs, cut)
    # треугольно-колоколообразная крышка анкера
    tw, tl, tt = c["truss_cover"]
    bm = bmesh.new()
    prof = [(-tw / 2, -tl / 2), (tw / 2, -tl / 2), (tw / 4, tl / 2), (-tw / 4, tl / 2)]
    rings = [[V(px, py, -tt / 2) for px, py in prof],
             [V(px * 0.85, py * 0.9, tt / 2) for px, py in prof]]
    loft(bm, rings, closed_loop=True, closed_path=False, caps=True)
    bevel_bm(bm, 1.0, 2)
    make_obj("GTR_TrussCover", bm, COLS["Headstock"], M["BlackChrome"],
             origin=(0, c["truss_cover_y"], c["hs_face_z"] + tt / 2),
             frame=HS, smooth=30.0)
    for i, sx in enumerate((-1, 1), start=1):
        phillips_screw(f"GTR_TrussCover_Screw_{i}", COLS["Headstock"], M["Chrome"],
                       (0, 0, 0), 1.2, 0.8, 0.8, 2.0,
                       frame=HS @ T(sx * 6.0, c["truss_cover_y"] - 14.0,
                                    c["hs_face_z"] + tt))
    # неоновая окантовка «короны»: пластина по контуру минус уменьшенный контур
    sc_in = 0.82
    inner = [(x * sc_in, y * sc_in) for x, y in c["hs_outline"]]
    inner_tips = [(x * sc_in, y * sc_in) for x, y in c["hs_tips"]]
    bm = extrude_outline(c["hs_outline"], tip_indices(c["hs_outline"], c["hs_tips"]),
                         c["hs_face_z"] + 0.05, c["hs_face_z"] + 1.05)
    trim = make_obj("GTR_Headstock_Trim", bm, COLS["Headstock"], M["Neon"],
                    frame=HS, smooth=40.0)
    bm = extrude_outline(inner, tip_indices(inner, inner_tips),
                         c["hs_face_z"] - 1.0, c["hs_face_z"] + 2.0)
    apply_bool(trim, cutter_mesh("GTR_Cut", COLS["Headstock"], bm, frame=HS))
    # струнодержатель за порожком с двумя микровинтами
    bm = bmesh.new()
    bm_box(bm, 30.0, 5.0, 2.5, m=T(0, 12.0, c["hs_face_z"] + 1.25), r=1.0)
    make_obj("GTR_String_Retainer", bm, COLS["Headstock"], M["BlackChrome"],
             frame=HS, smooth=30.0)
    for i, sx in enumerate((-1, 1), start=1):
        phillips_screw(f"GTR_Retainer_Screw_{i}", COLS["Headstock"], M["Chrome"],
                       (0, 0, 0), 1.1, 0.8, 0.8, 2.0,
                       frame=HS @ T(sx * 11.0, 12.0, c["hs_face_z"] + 2.5))


def bm_bow_wing(bm, s, hub_x, c):
    """объёмное крыло бантика: z центрируется на housing_z"""
    ww, wl, wh = c["bow_wing"]
    hub_y = c["bow_hub"][1]
    hz = c["housing_z"]
    y0 = s * (hub_y / 2 - 1.0)
    y1 = s * (hub_y / 2 + wl)
    rings = []
    steps = 6
    for i in range(steps + 1):
        t = i / steps
        y = y0 + (y1 - y0) * t
        h = wh / 2 * (1.0 - 0.22 * t)
        rings.append([V(hub_x - ww / 2, y, hz - h), V(hub_x + ww / 2, y, hz - h),
                      V(hub_x + ww / 2, y, hz + h), V(hub_x - ww / 2, y, hz + h)])
    loft(bm, rings, closed_loop=True, closed_path=False, caps=True)


def build_tuners():
    c = CONFIG
    hx, pr, ph = c["tuner_post_x"], c["post_r"], c["post_h"]
    hw, hd, hh = c["housing"]
    hz = c["housing_z"]
    back = c["hs_face_z"] - c["hs_thick"]
    for side, tag in ((-1, "L"), (1, "R")):
        for i, py in enumerate(c["tuner_posts_y"]):
            base = f"GTR_Tuner_{tag}{i + 1}"
            emp = make_empty(base + "_Empty", COLS["Tuners"],
                             loc=(side * hx, py, c["hs_face_z"]), frame=HS)
            # 1. шток со сквозным отверстием под струну
            bm = bmesh.new()
            bm_cyl(bm, pr, ph - back, m=T(0, 0, (ph + back) / 2), seg=20, r2=pr * 0.8)
            post = make_obj(base + "_Post", bm, COLS["Tuners"], M["Chrome"],
                            parent=emp, smooth=None)
            si = (2 - i) if side < 0 else (3 + (2 - i))
            hole_r = string_radius(si) + 0.15
            cut = cutter_cyl("GTR_Cut", COLS["Tuners"], hole_r, pr * 3,
                             m=HS @ T(side * hx, py, c["hs_face_z"] + c["post_hole_z"])
                             @ Matrix.Rotation(radians(90), 4, 'Y'))
            apply_bool(post, cut)
            # 2. шестигранная втулка с шайбой
            bm = bmesh.new()
            hex_nut(bm, c["bushing_r"], c["bushing_h"],
                    m=T(0, 0, c["bushing_h"] / 2), washer_r=c["bushing_r"] + 1.5,
                    washer_h=0.8)
            make_obj(base + "_Bushing", bm, COLS["Tuners"], M["Chrome"],
                     parent=emp, smooth=None)
            # 3. корпус редуктора
            bm = bmesh.new()
            bm_box(bm, hw, hd, hh, m=T(0, 0, hz), r=2.5)
            make_obj(base + "_Housing", bm, COLS["Tuners"], M["BlackChrome"],
                     parent=emp, smooth=30.0)
            # 4. приводной вал
            bm = bmesh.new()
            bm_cyl(bm, c["shaft_r"], c["shaft_len"],
                   m=T(side * (hw / 2 + c["shaft_len"] / 2 - 1.0), 0, hz)
                   @ Matrix.Rotation(radians(90), 4, 'Y'), seg=16)
            make_obj(base + "_Shaft", bm, COLS["Tuners"], M["Chrome"],
                     parent=emp, smooth=None)
            # 5. ушковый винт
            bm = bmesh.new()
            bm_cyl(bm, 1.1, 6.0, m=T(side * 2.0, -hd / 2 - 2.0, hz + 2.0)
                   @ Matrix.Rotation(radians(90), 4, 'X'), seg=12)
            bm_cyl(bm, 1.8, 1.5, m=T(side * 2.0, -hd / 2 - 5.0, hz + 2.0)
                   @ Matrix.Rotation(radians(90), 4, 'X'), seg=16)
            make_obj(base + "_Screw", bm, COLS["Tuners"], M["Chrome"],
                     parent=emp, smooth=None)
            # 6. наконечник-«бантик»
            hub_x = side * (hw / 2 + c["shaft_len"] + 2.5)
            bm = bmesh.new()
            hw2, hh2, hz2 = c["bow_hub"]
            bm_sphere(bm, hz2 / 2, m=T(hub_x, 0, hz)
                      @ Matrix.Diagonal((hw2 / hz2, hh2 / hz2, 1.0, 1.0)), u=24, v=12)
            for s in (-1, 1):
                bm_bow_wing(bm, s, hub_x, c)
            make_obj(base + "_BowButton", bm, COLS["Tuners"], M["Pearl"],
                     parent=emp, smooth=40.0)


# ----------------------------------------------------------------------------
#  Бридж Hardtail
# ----------------------------------------------------------------------------
def build_bridge():
    c = CONFIG
    h = c["body_thick"]
    bw, bl, bh = c["bridge_base"]
    bm = bmesh.new()
    bm_box(bm, bw, bl, bh, m=T(0, 0, bh / 2), r=1.0)
    make_obj("GTR_Bridge_Base", bm, COLS["Bridge"], M["BlackChrome"], smooth=30.0)
    for i, (rx, ry) in enumerate(c["bridge_screw_rel"], start=1):
        phillips_screw(f"GTR_Bridge_Screw_{i:02d}", COLS["Bridge"], M["Chrome"],
                       (rx, ry, h), 2.2, 1.2, 1.4, 3.0)
    sw, sd, sh = c["saddle"]
    top = c["saddle_top_z"]
    for i in range(6):
        x = string_x_bridge(i)
        r = string_radius(i)
        comp = c["saddle_comp"][i]
        z0 = bh
        zr = z0 + c["saddle_riser_h"]
        z1 = top - h
        bm = bmesh.new()
        bm_box(bm, sw * 0.8, sd * 0.75, zr - z0, m=T(0, comp, (z0 + zr) / 2), r=0.8)
        bm_box(bm, sw, sd, z1 - zr, m=T(0, comp, (zr + z1) / 2), r=0.8)
        saddle = make_obj(f"GTR_Saddle_{i + 1}", bm, COLS["Bridge"], M["Brass"],
                          origin=(x, 0, h), smooth=30.0)
        # продольная канавка под струну
        cut = cutter_cyl("GTR_Cut", COLS["Bridge"], r + 0.25, sw * 2.5,
                         m=T(x, comp, top - r * 0.4)
                         @ Matrix.Rotation(radians(90), 4, 'Y'))
        apply_bool(saddle, cut)
        # интонационный винт со спиральной пружиной
        bm = bmesh.new()
        bm_cyl(bm, c["saddle_screw_r"], 11.0, m=Matrix.Rotation(radians(90), 4, 'X'), seg=12)
        bm_cyl(bm, 2.4, 1.4, m=T(0, -5.5, 0) @ Matrix.Rotation(radians(90), 4, 'X'), seg=16)
        bm_helix(bm, V(0, -4.0, 0), V(0, -12.0, 0), c["spring_r"],
                 c["spring_wire_r"], c["spring_turns"], axis='Y')
        make_obj(f"GTR_SaddleScrew_{i + 1}", bm, COLS["Bridge"], M["Spring"],
                 origin=(x, -13.5, h + 1.5), smooth=None)


# ----------------------------------------------------------------------------
#  Хамбакеры HBC 52 (25 отдельных деталей на сборку)
# ----------------------------------------------------------------------------
def build_humbucker(tag, py):
    c = CONFIG
    emp = make_empty(f"GTR_PU_{tag}_Empty", COLS["Pickups"], loc=(0, py, c["body_thick"]))
    rw, rd, rh = c["pu_ring"]
    hole_w, hole_d = c["pu_ring_hole"]
    bw, bd, bth = c["pu_base"]
    bob_w, bob_d, bob_h = c["pu_bobbin"]
    pole_r, pole_h = c["pu_pole_r"], c["pu_pole_h"]
    pitch = c["pu_pole_span"] / 5.0

    # рамка с окном
    bm = bmesh.new()
    bm_box(bm, rw, rd, rh, m=T(0, 0, rh / 2), r=1.5)
    ring = make_obj(f"GTR_PU_{tag}_Ring", bm, COLS["Pickups"], M["BlackChrome"],
                    parent=emp, smooth=30.0)
    cut = cutter_box("GTR_Cut", COLS["Pickups"], hole_w, hole_d, rh * 3,
                     m=T(0, py, c["body_thick"] + rh / 2))
    apply_bool(ring, cut)
    for i, (sx, sy) in enumerate(c["pu_ring_screws"], start=1):
        phillips_screw(f"GTR_PU_{tag}_RingScrew_{i:02d}", COLS["Pickups"], M["Chrome"],
                       (sx, py + sy, c["body_thick"] + rh + 0.1), 1.6, 0.9, 1.0, 3.0)
    for i, (sx, sy) in enumerate(c["pu_height_screws"], start=1):
        phillips_screw(f"GTR_PU_{tag}_HeightScrew_{i}", COLS["Pickups"], M["Chrome"],
                       (sx, py + sy, c["body_thick"] + rh + 0.1), 1.6, 1.4, 1.2, 5.0)

    # основание из нейзильбера с ушками и L-ножками
    bm = bmesh.new()
    bm_box(bm, bw, bd, bth, m=T(0, 0, bth / 2 + rh))
    ear = (c["pu_ear_span"] - bw) / 2
    for s in (-1, 1):
        bm_box(bm, ear + 3.0, 10.0, bth,
               m=T(s * (bw / 2 + ear / 2 - 1.0), 0, bth / 2 + rh))
        bm_box(bm, 6.0, 8.0, 4.0, m=T(s * (bw / 2 + ear / 2 - 3.0), 0, rh - 2.0))
    base_ob = make_obj(f"GTR_PU_{tag}_Base_CuNi", bm, COLS["Pickups"],
                       M["NickelSilver"], parent=emp, smooth=30.0)
    for s in (-1, 1):
        cut = cutter_cyl("GTR_Cut", COLS["Pickups"], 1.6, bth * 4,
                         m=T(s * (c["pu_ear_span"] / 2 - 1.0), py,
                             c["body_thick"] + rh + bth))
        apply_bool(base_ob, cut)

    # 2 катушки (открытый стиль) + 2 блока медной обмотки
    fl_t = 1.5
    for k, dy in ((1, 5.5), (2, -5.5)):
        bm = bmesh.new()
        bm_box(bm, bob_w, bob_d, fl_t, m=T(0, dy, rh + bth + bob_h - fl_t / 2), r=0.6)
        bm_box(bm, bob_w, bob_d, fl_t, m=T(0, dy, rh + bth + fl_t / 2), r=0.6)
        bm_box(bm, bob_w - 4.0, bob_d - 4.0, bob_h - fl_t * 2,
               m=T(0, dy, rh + bth + bob_h / 2))
        make_obj(f"GTR_PU_{tag}_Bobbin_{k}", bm, COLS["Pickups"], M["Bobbin"],
                 parent=emp, smooth=30.0)
        bm = bmesh.new()
        bm_box(bm, bob_w - 6.0, bob_d - 5.0, bob_h - fl_t * 2 - 0.6,
               m=T(0, dy, rh + bth + bob_h / 2), r=0.4)
        make_obj(f"GTR_PU_{tag}_Winding_{k}", bm, COLS["Pickups"], M["Copper"],
                 parent=emp, smooth=30.0)

    # 12 стальных полюсов: шаг 10.4, размах 52.0
    k = 0
    for row in (-1, 1):
        for col in range(6):
            k += 1
            bm = bmesh.new()
            bm_cyl(bm, pole_r, pole_h, m=T(0, 0, pole_h / 2), seg=20)
            make_obj(f"GTR_PU_{tag}_Pole_{k:02d}", bm, COLS["Pickups"], M["Chrome"],
                     origin=((col - 2.5) * pitch, row * c["pole_row_dy"], rh + bth - 0.5),
                     parent=emp, smooth=30.0)

    # 4-жильный кабель: чёрная оболочка + 4 цветных провода
    bm = bmesh.new()
    bm_tube(bm, [V(0, py + 8.0, c["body_thick"] - 4.0),
                 V(0, py + 18.0, c["body_thick"] - 12.0),
                 V(20.0, py + 30.0, c["body_thick"] - 16.0),
                 V(60.0, py + 26.0, c["body_thick"] - 18.0)], c["pu_cable_r"])
    for w, offs in enumerate((-1.2, -0.4, 0.4, 1.2)):
        bm_tube(bm, [V(58.0, py + 26.0 + offs, c["body_thick"] - 18.0),
                     V(75.0, py + 22.0 + offs, c["body_thick"] - 18.0),
                     V(90.0, py + 14.0 + offs, c["body_thick"] - 18.0)],
                c["pu_wire_r"])
    make_obj(f"GTR_PU_{tag}_Cable_4C", bm, COLS["Pickups"], M["PVC"], smooth=60.0)


# ----------------------------------------------------------------------------
#  Струны: седло -> порожек -> 2.5 витка на пост колка
# ----------------------------------------------------------------------------
def build_strings():
    c = CONFIG
    top = c["saddle_top_z"]
    for i in range(6):
        rad = c["strings"][i][2]
        r = rad / 2.0
        xb, xn = string_x_bridge(i), string_x_nut(i)
        if i < 3:
            side, idx = -1, 2 - i
        else:
            side, idx = 1, 2 - (i - 3)
        py = c["tuner_posts_y"][idx]
        comp = c["saddle_comp"][i]
        tail = V(0, -9.0, 3.0 - top)                          # выход из втулки бриджа
        saddle = V(0.0, comp, 0.0)                            # перегиб на седле
        nut_pt = V(xn - xb, c["nut_y"], c["string_nut_z"] - top)
        post_w = HS @ V(side * c["tuner_post_x"], py, c["hs_face_z"] + c["post_h"])
        hole_w = HS @ V(side * c["tuner_post_x"], py, c["hs_face_z"] + c["post_hole_z"])
        post = post_w - V(xb, 0, top)
        hole = hole_w - V(xb, 0, top)
        pts = [tail, saddle, nut_pt]
        u_v = (post - hole).normalized()
        tmp = Vector((0, 0, 1)) if abs(u_v.z) < 0.9 else Vector((1, 0, 0))
        e1 = u_v.cross(tmp).normalized()
        e2 = u_v.cross(e1).normalized()
        helix_r = (c["post_r"] + r * 0.9) * MM
        turns = c["string_wraps"]
        steps = int(turns * 12)
        for k in range(steps + 1):
            t = k / steps
            a = 2 * pi * turns * t
            cc = hole.lerp(post, t) + (e1 * cos(a) + e2 * sin(a)) * helix_r
            pts.append(cc)
        pts.append(hole - u_v * (2.0 * MM))                   # в отверстие штока
        cu = bpy.data.curves.new(f"GTR_String_{i + 1}", 'CURVE')
        cu.dimensions = '3D'
        cu.fill_mode = 'FULL'
        cu.bevel_depth = r * MM
        cu.bevel_resolution = 3
        cu.use_fill_caps = True
        sp = cu.splines.new('POLY')
        sp.points.add(len(pts) - 1)
        for p, co in zip(sp.points, pts):
            p.co = (co.x, co.y, co.z, 1.0)
        ob = curve_to_mesh(f"GTR_String_{i + 1}", cu, COLS["Strings"],
                           M["StringWound"] if i < c["wound_count"] else M["String"],
                           V(xb, 0, top))
        ob.parent = ROOT


# ----------------------------------------------------------------------------
#  Стрэплоки
# ----------------------------------------------------------------------------
def build_straps():
    for i, (sx, sy) in enumerate(CONFIG["strap_pos"], start=1):
        strap_lock(f"GTR_Strap_{i}", COLS["Body"], (sx, sy, CONFIG["body_thick"]))


# ----------------------------------------------------------------------------
#  Превью: 2 камеры с TRACK_TO, 4 источника света, композитор, world
# ----------------------------------------------------------------------------
def compositor_tree(sc):
    """дерево композитора: scene.node_tree (до 4.3) или
    scene.compositing_node_group (4.4+); None если API недоступен"""
    try:
        sc.use_nodes = True
        return sc.node_tree
    except AttributeError:
        pass
    ng = getattr(sc, "compositing_node_group", None)
    if ng is None:
        ng = bpy.data.node_groups.new("GTR_Composite", 'CompositorNodeTree')
        sc.compositing_node_group = ng
    return ng


def setup_compositor(sc):
    nt = compositor_tree(sc)
    if nt is None:
        return
    nt.nodes.clear()
    rl = nt.nodes.new('CompositorNodeRLayers')
    glare = nt.nodes.new('CompositorNodeGlare')
    try:
        glare.glare_type = 'BLOOM'
    except TypeError:
        glare.glare_type = 'FOG_GLOW'
    glare.threshold = 1.0
    glare.size = 7
    glare.mix = -0.2
    nt.links.new(rl.outputs["Image"], glare.inputs["Image"])
    if getattr(sc, "compositing_node_group", None) is nt:
        # новый API (4.4+): терминал — Group Output, а интерфейс группы
        # обязан содержать выходной сокет, иначе нода остаётся без входов
        try:
            already = any(getattr(sk, "name", "") == "Image"
                          and getattr(sk, "in_out", "") == 'OUTPUT'
                          for sk in nt.interface.items_tree)
            if not already:
                nt.interface.new_socket("Image", in_out='OUTPUT',
                                        socket_type='NodeSocketColor')
        except Exception:
            pass
        out_nd = nt.nodes.new('NodeGroupOutput')
        try:
            nt.links.new(glare.outputs["Image"], out_nd.inputs["Image"])
        except (KeyError, IndexError, RuntimeError):
            nt.links.new(glare.outputs["Image"], out_nd.inputs[0])
    else:
        # старый API (<=4.3): терминал — Composite
        comp = nt.nodes.new('CompositorNodeComposite')
        nt.links.new(glare.outputs["Image"], comp.inputs["Image"])


def build_preview():
    sc = bpy.context.scene
    tgt = make_empty("GTR_Cam_Target", COLS["Electronics"], loc=(0.0, 0.38, 0.03))
    tgt2 = make_empty("GTR_Cam_Target_Back", COLS["Electronics"], loc=(0.0, 0.25, 0.0))
    # лицевая камера (активная)
    cam = bpy.data.cameras.new("GTR_Camera_Front")
    cam.lens = 32
    cam.clip_start = 0.01
    cam.clip_end = 100
    ob = bpy.data.objects.new("GTR_Camera_Front", cam)
    ob.location = (0.65, -0.45, 1.55)
    con = ob.constraints.new('TRACK_TO')
    con.target = tgt
    con.track_axis = 'TRACK_NEGATIVE_Z'
    con.up_axis = 'UP_Y'
    sc.collection.objects.link(ob)
    sc.camera = ob
    # тыльная камера
    cam2 = bpy.data.cameras.new("GTR_Camera_Back")
    cam2.lens = 32
    cam2.clip_start = 0.01
    cam2.clip_end = 100
    ob2 = bpy.data.objects.new("GTR_Camera_Back", cam2)
    ob2.location = (0.45, -0.35, -1.25)
    con2 = ob2.constraints.new('TRACK_TO')
    con2.target = tgt2
    con2.track_axis = 'TRACK_NEGATIVE_Z'
    con2.up_axis = 'UP_Y'
    sc.collection.objects.link(ob2)

    # свет: ключевой, контровой циан, розовый заполняющий, нижняя подсветка
    lights = [
        ("GTR_Light_Key", 600, 1.6, (0.65, 0.35, 1.55), (0xE0, 0xF2, 0xFE), tgt),
        ("GTR_Light_Rim", 350, 0.9, (-0.9, 1.25, 0.55), (0x00, 0xF5, 0xD4), tgt),
        ("GTR_Light_Fill", 250, 1.1, (-1.5, -0.3, 0.9), (0xF4, 0x72, 0xB6), tgt),
        ("GTR_Light_Under", 350, 1.2, (0.2, 0.4, -0.9), (0xE0, 0xF2, 0xFE), tgt2),
    ]
    for name, energy, size, loc, rgb, trgt in lights:
        lt = bpy.data.lights.new(name, 'AREA')
        lt.energy = energy
        lt.size = size
        lt.color = (rgb[0] / 255, rgb[1] / 255, rgb[2] / 255)
        lo = bpy.data.objects.new(name, lt)
        lo.location = loc
        con = lo.constraints.new('TRACK_TO')
        con.target = trgt
        con.track_axis = 'TRACK_NEGATIVE_Z'
        con.up_axis = 'UP_Y'
        sc.collection.objects.link(lo)

    # фон мира
    w = sc.world if sc.world is not None else bpy.data.worlds.new("GTR_World")
    w.use_nodes = True
    nt_w = w.node_tree
    bg = next((nd for nd in nt_w.nodes if nd.type == 'BACKGROUND'), None)
    if bg is None:
        bg = nt_w.nodes.new("ShaderNodeBackground")
        out_w = next((nd for nd in nt_w.nodes if nd.type == 'OUTPUT_WORLD'), None)
        if out_w is None:
            out_w = nt_w.nodes.new("ShaderNodeOutputWorld")
        nt_w.links.new(bg.outputs[0], out_w.inputs[0])
    bg.inputs[0].default_value = (*hex2lin(CONFIG["col"]["world"]), 1.0)
    bg.inputs[1].default_value = 1.0
    sc.world = w

    # рендер: EEVEE Next с fallback + bloom в композиторе
    try:
        sc.render.engine = 'BLENDER_EEVEE_NEXT'
    except TypeError:
        sc.render.engine = 'BLENDER_EEVEE'
    sc.render.resolution_x = 1920
    sc.render.resolution_y = 1080
    try:
        setup_compositor(sc)
    except Exception:
        pass                       # без bloom модель собирается дальше
    try:
        sc.view_settings.view_transform = 'AgX'
        sc.view_settings.look = 'AgX - Medium High Contrast'
    except TypeError:
        pass


# ----------------------------------------------------------------------------
#  Отчёт
# ----------------------------------------------------------------------------
def report():
    total = 0
    meshes = 0
    print("\n=== GTR_: отчёт о сборке ===")
    for key in COL_ORDER:
        cnt = len(COLS[key].objects)
        meshes += sum(1 for o in COLS[key].objects if o.type == 'MESH')
        print(f"  COL_{key:<12} {cnt:>3} объектов")
        total += cnt
    print(f"  Всего объектов: {total}, из них мешей: {meshes}")
    print(f"  Мензура: {CONFIG['scale'] * MM:.4f} м, лад 24 на Y = {fret_y(24) * MM:.4f} м")
    length = (CONFIG['nut_y'] + 190.0 - (-165.0)) * MM
    print(f"  Общая длина: ~{length:.3f} м")


# ----------------------------------------------------------------------------
#  Точка входа
# ----------------------------------------------------------------------------
def main():
    cleanup()
    build_materials()
    build_scene()
    body, jack_geo = build_body()
    build_cover()
    build_jack(*jack_geo)
    build_screen()
    build_knobs()
    build_pots()
    build_encoder()
    build_wiring()
    build_neck()
    build_frets()
    build_inlays()
    build_headstock()
    build_tuners()
    build_bridge()
    build_humbucker("Neck", CONFIG["pickup_y"]["Neck"])
    build_humbucker("Bridge", CONFIG["pickup_y"]["Bridge"])
    build_straps()
    build_strings()
    report()
    build_preview()


main()
