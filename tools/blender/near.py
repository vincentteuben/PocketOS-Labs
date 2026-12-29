"""The refinery just over the wall, all around, on a clear ground. near.py <width> <samples> <out.npy> [near|far]"""
import sys, math, time
import bpy, numpy as np
from mathutils import Vector
from works import Works
W, S, OUT, WHICH = int(sys.argv[1]), int(sys.argv[2]), sys.argv[3], sys.argv[4]
LOW, TOP = -.11, .80                       # Tangent of how far up: the cylinder of the layer. EYE is where it is exact.
EYE, SUN = 2.2, (-.72, .56, .46)
bpy.ops.wm.read_factory_settings(use_empty=True); s = bpy.context.scene; w = Works(3 if WHICH == "near" else 8)
if WHICH == "near":
    # The big things stand where they stood in shapes.cpp; the burning chimneys have to, for their flames.
    w.chimney(-34, 33, 34, 2.2, True); w.chimney(38, 30, 28, 1.8, True); w.chimney(27, -41, 38, 2.4); w.chimney(-40, -28, 25, 1.7, True); w.chimney(-46, 4, 31, 2)
    w.column(-28, 34, 19, 1.7); w.column(-23.5, 38, 23, 1.4); w.column(31, 36, 17, 1.8); w.column(30, -33, 21, 1.6); w.column(35, -34, 16, 2); w.column(-31, -35, 18, 1.5); w.column(-20, 41, 16, 1.2); w.column(43, 2, 20, 1.5)
    w.tank(4, 42, 8, 9.5); w.tank(21, 46, 7, 8); w.tank(-6, -43, 8.5, 9); w.tank(-44, 17, 7, 10); w.tank(45, -9, 8, 9)
    w.sphere(42, 15, 5); w.sphere(-11, 44, 4.4); w.sphere(12, -40, 5); w.sphere(-41, -12, 4.6)
    w.rack((-34, -37), (34, -37), 6.4); w.rack((-36, 37), (36, 37), 6.4); w.rack((38, -34), (38, 34), 6.8); w.rack((-38, -34), (-38, 34), 6.8)
    w.frame(-34, 44, 12, 7, 4, turn=.5); w.frame(33, -44, 13, 7, 5, turn=.7); w.frame(-20, -45, 14, 7, 3); w.frame(47, 24, 7, 12, 3); w.frame(13, 50, 10, 7, 4); w.frame(-49, -4, 7, 10, 3)
    pass
else:
    r = w.r; w.far = True
    for i in range(230):
        a = r.random() * math.tau; d = 105 + 400 * r.random() ** .75; x, y = d * math.sin(a), d * math.cos(a); k = r.random()
        big = 1 + d / 420
        if k < .24: w.column(x, y, (22 + 26 * r.random()) * big, (1.5 + 1.6 * r.random()) * big)
        elif k < .36: w.chimney(x, y, (40 + 40 * r.random()) * big, (2 + 1.6 * r.random()) * big)
        elif k < .52: w.tank(x, y, 9 + 7 * r.random(), 9 + 5 * r.random())
        elif k < .62: w.sphere(x, y, 7 + 4 * r.random())
        elif k < .84: w.frame(x, y, 16 + 14 * r.random(), 10 + 6 * r.random(), 4 + int(6 * r.random()), turn=r.random() * 3)
        else: w.lattice(x, y, 5, (34 + 40 * r.random()) * big, top=r.choice(("red", "white")))
    for i in range(10): a = i * math.tau / 10; q = lambda t, d: (d * math.sin(t), d * math.cos(t)); w.rack(q(a, 92), q(a + .55, 104), 9, rows=2, width=6)
w.build(s)
print("lamps", len(w.lights), "faces", sum(len(f) for v, f in w.parts.values()))
# Real lamps close to some of the glowing balls, to light what is around them.
cols = dict(sodium=(1, .42, .08), white=(1, .82, .6), cyan=(.25, .85, 1), red=(1, .07, .03))
some = w.lights if len(w.lights) < 260 else w.r.sample(w.lights, 260)
for i, (at, kind, size) in enumerate(some):
    la = bpy.data.lights.new(f"p{i}", "POINT"); la.energy = (170 if WHICH == "near" else 1300) * (.6 if kind == "red" else 1); la.color = cols[kind]; la.shadow_soft_size = .3
    o = bpy.data.objects.new(f"p{i}", la); d = Vector((-at.x, -at.y, 0)).normalized(); o.location = at + d * .5 + Vector((0, 0, .1)); s.collection.objects.link(o)
if WHICH == "near": bpy.ops.mesh.primitive_circle_add(vertices=128, radius=75, fill_type="NGON")
else: bpy.ops.mesh.primitive_plane_add(size=2600)
bpy.context.object.data.materials.append(w.material("ground"))
# The same sky as the yard has, from the rendered panorama.
sky = np.load("sky.npy"); h0, w0 = sky.shape[:2]; k = max(1, w0 // 1024); sky = sky[::k, ::k]; h, wd = sky.shape[:2]
full = np.zeros((wd // 2, wd, 3), np.float32); lat = np.pi / 2 - (np.arange(wd // 2) + .5) / (wd // 2) * np.pi
for i, a in enumerate(lat): full[i] = sky[int(np.clip((1.45 - a) / 1.57 * h, 0, h - 1))] if a > -.03 else np.array([.03, .02, .03])
full = np.roll(full, wd // 2, 1)          # The middle looks along +y.
im = bpy.data.images.new("sky", wd, wd // 2, float_buffer=True); im.pixels.foreach_set(np.concatenate([full[::-1], np.ones((*full.shape[:2], 1), np.float32)], -1).astype(np.float32).ravel()); im.update()
s.world = bpy.data.worlds.new("w"); s.world.use_nodes = True; n, l = s.world.node_tree.nodes, s.world.node_tree.links
env = n.new("ShaderNodeTexEnvironment"); env.image = im; tc = n.new("ShaderNodeTexCoord"); mp = n.new("ShaderNodeMapping"); mp.inputs["Rotation"].default_value[2] = -math.pi / 2; mp.inputs["Scale"].default_value = (1, 1, 1)
l.new(tc.outputs["Generated"], mp.inputs[0]); l.new(mp.outputs[0], env.inputs[0]); l.new(env.outputs[0], n["Background"].inputs[0]); n["Background"].inputs[1].default_value = 1.0
lamp = bpy.data.lights.new("sun", "SUN"); lamp.energy = 9; lamp.color = (1, .47, .18); lamp.angle = .01; o = bpy.data.objects.new("sun", lamp); s.collection.objects.link(o); o.rotation_euler = Vector(SUN).to_track_quat("Z", "Y").to_euler()
cam = bpy.data.cameras.new("c"); co = bpy.data.objects.new("c", cam); s.collection.objects.link(co); s.camera = co; co.rotation_euler = (math.pi / 2, 0, 0); co.location = (0, 0, EYE); cam.type = "PANO"; cam.clip_end = 3000
p = cam if hasattr(cam, "panorama_type") else cam.cycles
if WHICH == "near":
    p.panorama_type = "CENTRAL_CYLINDRICAL"; p.central_cylindrical_range_u_min, p.central_cylindrical_range_u_max = -math.pi, math.pi; p.central_cylindrical_range_v_min, p.central_cylindrical_range_v_max = LOW, TOP; p.central_cylindrical_radius = 1
    H = round(W / math.tau * (TOP - LOW))
else:
    p.panorama_type = "EQUIRECTANGULAR"; p.latitude_min, p.latitude_max, p.longitude_min, p.longitude_max = -.12, 1.45, -math.pi, math.pi; H = round(W / math.tau * 1.57)
    s.render.use_border = s.render.use_crop_to_border = True; s.render.border_min_x, s.render.border_max_x, s.render.border_min_y, s.render.border_max_y = 0, 1, 0, .5
s.render.engine = "CYCLES"; c = s.cycles; c.device = "CPU"; c.samples = S; c.use_denoising = True; c.use_adaptive_sampling = True; c.adaptive_threshold = .02; c.max_bounces = 3; c.sample_clamp_indirect = 4; c.pixel_filter_type = "BLACKMAN_HARRIS"; c.filter_width = 1.2
s.render.film_transparent = True; s.render.resolution_x, s.render.resolution_y, s.render.resolution_percentage = W, H, 100
vl = s.view_layers[0]; vl.use_pass_z = True
s.render.image_settings.file_format = "OPEN_EXR"; s.render.image_settings.color_mode = "RGBA"; s.render.filepath = OUT + ".exr"; s.view_settings.view_transform = "Standard"
if WHICH == "far": # What is far away goes up in the haze: a thin fog as wide as the world.
    vl.use_pass_mist = True; s.world.mist_settings.start, s.world.mist_settings.depth = 80, 900
t = time.time(); bpy.ops.render.render(write_still=True); print("render", time.time() - t)
r = bpy.data.images.load(OUT + ".exr"); rw, rh = r.size; a = np.empty(rw * rh * 4, np.float32); r.pixels.foreach_get(a); a = a.reshape(rh, rw, 4)[::-1]
if rh < H: a = np.concatenate([np.zeros((H - rh, rw, 4), np.float32), a])
np.save(OUT, np.roll(a, W // 2, 1)); print(a.shape)
