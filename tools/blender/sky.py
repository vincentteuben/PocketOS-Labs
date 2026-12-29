"""The evening sky of HELLYARD: clouds with a real thickness, lit by a low sun. sky.py <width> <samples> <out.npy>"""
import sys, math, time
import bpy, numpy as np
W, S, OUT = (int(sys.argv[1]), int(sys.argv[2]), sys.argv[3]) if __name__ == "__main__" else (0, 0, "")
THRESHOLD, WHERE, BODY, SEED = [float(v) for v in sys.argv[4:8]] if __name__ == "__main__" else [0] * 4
LOW, TOP = -.12, 1.45                     # As Canvas::SKY_LOW and SKY_TOP.
H = round(W / math.tau * (TOP - LOW)); MORE = W // 24 # Extra columns on both ends, to blend them.
SUN = np.array([-.72, .56, .46]); SUN /= np.linalg.norm(SUN)

def hexa(v): return np.array([(v >> 16 & 255) / 255, (v >> 8 & 255) / 255, (v & 255) / 255])
def ease(t): t = np.clip(t, 0, 1); return t * t * (3 - 2 * t)
def mix(a, b, t): return a + (b - a) * t[..., None]
def sky_light(way):                       # The same colours as sky_light() in canvas.cpp, which lights the yard.
    up = np.clip(way[..., 2], 0, 1)
    c = mix(hexa(0xf08a5c), hexa(0xa0446a), ease(up * 3.6)); c = mix(c, hexa(0x46306e), ease(up * 2.2 - .25)); c = mix(c, hexa(0x221c4c), ease(up * 1.5 - .45))
    flat = SUN[:2] / np.linalg.norm(SUN[:2]); at = way[..., :2] / np.maximum(1e-6, np.linalg.norm(way[..., :2], axis=-1, keepdims=True))
    toward = np.clip(at @ flat * .5 + .5, 0, 1)
    c = c * (.62 + .48 * toward)[..., None]
    return c + np.array([1.1, .55, .16]) * (toward ** 7 * (1 - up) ** 3.5)[..., None]

if __name__ == "__main__":
    bpy.ops.wm.read_factory_settings(use_empty=True)
    s = bpy.context.scene
    # The gradient as light for everything. Paper colours become light by a power of 2.2.
    h, w = 256, 512
    lat = (np.arange(h) + .5) / h * math.pi - math.pi / 2; lon = (np.arange(w) + .5) / w * math.tau - math.pi
    way = np.stack([np.sin(lon)[None] * np.cos(lat)[:, None], np.cos(lon)[None] * np.cos(lat)[:, None], np.repeat(np.sin(lat)[:, None], w, 1)], -1)
    grad = np.clip(sky_light(way), 0, 4) ** 2.2
    im = bpy.data.images.new("grad", w, h, float_buffer=True)
    im.pixels.foreach_set(np.concatenate([grad, np.ones((h, w, 1))], -1).astype(np.float32).ravel()); im.update()
    s.world = bpy.data.worlds.new("w"); s.world.use_nodes = True
    n = s.world.node_tree.nodes; l = s.world.node_tree.links
    n.clear(); out = n.new("ShaderNodeOutputWorld"); bg = n.new("ShaderNodeBackground"); env = n.new("ShaderNodeTexEnvironment"); env.image = im
    # Blender's environment looks along +Y with its middle at... turned until the sun is right.
    tc = n.new("ShaderNodeTexCoord"); mp = n.new("ShaderNodeMapping"); mp.inputs["Rotation"].default_value[2] = -math.pi / 2
    l.new(tc.outputs["Generated"], mp.inputs[0]); l.new(mp.outputs[0], env.inputs[0]); l.new(env.outputs[0], bg.inputs[0])
    # What the clouds get from the sky is purple and weaker than what the eye sees of it, so that their far side is dark.
    sh = n.new("ShaderNodeBackground"); sh.inputs[0].default_value = (.23, .115, .36, 1); sh.inputs[1].default_value = .55
    lp = n.new("ShaderNodeLightPath"); ms = n.new("ShaderNodeMixShader"); l.new(lp.outputs["Is Camera Ray"], ms.inputs[0]); l.new(sh.outputs[0], ms.inputs[1]); l.new(bg.outputs[0], ms.inputs[2]); l.new(ms.outputs[0], out.inputs[0])
    lamp = bpy.data.lights.new("sun", "SUN"); lamp.energy = 11; lamp.color = (1, .43, .17); lamp.angle = .03
    o = bpy.data.objects.new("sun", lamp); s.collection.objects.link(o)
    from mathutils import Vector
    o.rotation_euler = Vector(SUN).to_track_quat("Z", "Y").to_euler()
    # The clouds: one flat box of kilometres (1 unit is 100 m), with noise as their density.
    bpy.ops.mesh.primitive_cube_add(size=1, location=(0, 0, 13)); box = bpy.context.object; box.scale = (260, 260, 12)
    m = bpy.data.materials.new("cloud"); m.use_nodes = True; box.data.materials.append(m)
    n = m.node_tree.nodes; l = m.node_tree.links; n.clear()
    out = n.new("ShaderNodeOutputMaterial"); vol = n.new("ShaderNodeVolumePrincipled"); geo = n.new("ShaderNodeNewGeometry")
    vol.inputs["Color"].default_value = (.93, .90, .95, 1); vol.inputs["Anisotropy"].default_value = .45
    def math_node(op, a, b=None, c=None, clamp=False):
        q = n.new("ShaderNodeMath"); q.operation = op; q.use_clamp = clamp
        for i, v in enumerate((a, b, c)):
            if v is None: continue
            if isinstance(v, (int, float)): q.inputs[i].default_value = v
            else: l.new(v, q.inputs[i])
        return q.outputs[0]
    def noise(scale, detail, rough, stretch, seed):
        mp = n.new("ShaderNodeMapping"); mp.inputs["Scale"].default_value = stretch; mp.inputs["Location"].default_value = (seed, seed * .7, 0); l.new(geo.outputs["Position"], mp.inputs[0])
        t = n.new("ShaderNodeTexNoise"); t.inputs["Scale"].default_value = scale; t.inputs["Detail"].default_value = detail; t.inputs["Roughness"].default_value = rough; l.new(mp.outputs[0], t.inputs["Vector"])
        return t.outputs[0]
    z = n.new("ShaderNodeSeparateXYZ"); l.new(geo.outputs["Position"], z.inputs[0]); z = z.outputs[2]
    where = noise(WHERE, 2, .5, (1, 1, .4), SEED)          # Where clouds are at all.
    body = noise(BODY, 8, .60, (1, 1, 1.25), 3.1)
    up = math_node("DIVIDE", math_node("SUBTRACT", z, 7), 12)      # 0 at the flat bottom, 1 at the top.
    # Open around the sun: the yard lies in full light.
    nm = n.new("ShaderNodeVectorMath"); nm.operation = "NORMALIZE"; l.new(geo.outputs["Position"], nm.inputs[0])
    dt = n.new("ShaderNodeVectorMath"); dt.operation = "DOT_PRODUCT"; l.new(nm.outputs[0], dt.inputs[0]); dt.inputs[1].default_value = SUN
    hole = math_node("MULTIPLY", math_node("MAXIMUM", math_node("SUBTRACT", dt.outputs["Value"], .80), 0), 1.6)
    round_ = math_node("MULTIPLY", math_node("SMOOTH_MIN", math_node("MULTIPLY", up, 9), 1, .3), math_node("SUBTRACT", 1, math_node("POWER", up, 1.4)))
    thick = math_node("SUBTRACT", math_node("ADD", math_node("MULTIPLY", where, 1.15), math_node("MULTIPLY", body, .85)), hole)
    d = math_node("MULTIPLY", math_node("SUBTRACT", math_node("ADD", thick, math_node("MULTIPLY", round_, .26)), THRESHOLD), 26, clamp=False)
    d = math_node("MINIMUM", math_node("MAXIMUM", d, 0), 2.6)
    l.new(d, vol.inputs["Density"]); l.new(vol.outputs[0], out.inputs["Volume"])
    cam = bpy.data.cameras.new("c"); co = bpy.data.objects.new("c", cam); s.collection.objects.link(co); s.camera = co
    co.rotation_euler = (math.pi / 2, 0, 0); co.location = (0, 0, .02); cam.type = "PANO"; cam.clip_end = 5000
    p = cam if hasattr(cam, "panorama_type") else cam.cycles
    p.panorama_type = "EQUIRECTANGULAR"; p.latitude_min = LOW; p.latitude_max = TOP; p.longitude_min = -math.pi * (1 + 2 * MORE / W); p.longitude_max = -p.longitude_min
    s.render.engine = "CYCLES"; c = s.cycles; c.device = "CPU"; c.samples = S; c.use_denoising = True; c.use_adaptive_sampling = True; c.adaptive_threshold = .03
    c.volume_bounces = 3; c.max_bounces = 4
    if hasattr(c, "volume_max_steps"): c.volume_max_steps = 256
    s.render.resolution_x, s.render.resolution_y, s.render.resolution_percentage = W + 2 * MORE, H, 100
    s.render.image_settings.file_format = "OPEN_EXR"; s.render.filepath = OUT + ".exr"; s.view_settings.view_transform = "Standard"
    t = time.time(); bpy.ops.render.render(write_still=True); print("render", time.time() - t)
    r = bpy.data.images.load(OUT + ".exr"); a = np.empty((W + 2 * MORE) * H * 4, np.float32); r.pixels.foreach_get(a)
    a = a.reshape(H, W + 2 * MORE, 4)[::-1, :, :3]
    b = a[:, MORE:MORE + W].copy(); t = np.linspace(0, .5, MORE)[None, :, None]
    b[:, -MORE:] = b[:, -MORE:] * (1 - t) + a[:, :MORE] * t; b[:, :MORE] = b[:, :MORE] * (1 - t[:, ::-1]) + a[:, -MORE:] * t[:, ::-1]
    np.save(OUT, np.roll(b, W // 2, 1))    # Row 0 is the top; column 0 looks along +z of the game.
