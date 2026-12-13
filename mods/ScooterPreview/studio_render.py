"""Optional local studio. Run with Blender in background mode, never inside Vodka."""
import bpy
import json
import math
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path
from mathutils import Vector


def render(model, output):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath=str(model), import_pack_images=False)
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = 8
    scene.cycles.max_bounces = 4
    scene.cycles.use_denoising = True
    scene.cycles.transparent_max_bounces = 8
    scene.render.threads_mode = "FIXED"
    scene.render.threads = 3
    scene.render.resolution_x, scene.render.resolution_y = 816, 423
    scene.render.resolution_percentage = 100
    scene.render.film_transparent = True
    scene.render.image_settings.file_format = 'PNG'
    scene.render.image_settings.color_mode = 'RGBA'
    scene.view_settings.view_transform = "AgX"
    scene.view_settings.look = "AgX - Medium High Contrast"
    scene.world = bpy.data.worlds.new("Pearl")
    scene.world.color = (0.58, 0.64, 0.76)
    scene.view_settings.exposure = 0.45
    bpy.context.view_layer.update()
    points = [ob.matrix_world @ v.co for ob in scene.objects
              if ob.type == 'MESH' and not ob.hide_render for v in ob.data.vertices]
    def limits(coords):
        lo = Vector(min(p[k] for p in coords) for k in range(3))
        hi = Vector(max(p[k] for p in coords) for k in range(3))
        return (lo+hi)/2, hi-lo
    center, ext = limits(points)
    radius = max(ext)
    bpy.ops.object.camera_add()
    cam = scene.camera = bpy.context.object
    cam.data.type = "ORTHO"
    view = Vector((-0.78, 0.62, 0.29)).normalized()
    rot = (-view).to_track_quat('-Z', 'Y')
    cam.rotation_euler = rot.to_euler()
    mid, bounds = limits([rot.inverted() @ (v-center) for v in points])
    cam.location = center + rot @ mid + view * radius * 3
    cam.data.ortho_scale = max(bounds.x, bounds.y * 816/423)*1.015
    for pos, color, strength, length, width in [
        ((-.4, .6, 1.1), (1, .96, .89), 35, 1.7, .30),
        ((.9, -.4, .7), (.6, .81, 1), 54, 1.45, .16),
        ((-.9, -.6, .28), (.79, .89, 1), 12, .9, .08),
        ((.3, 1.1, .45), (1, .92, .79), 15, .85, .25),
    ]:
        delta = Vector(pos)*radius
        bpy.ops.object.light_add(type="AREA", location=center+delta)
        light = bpy.context.object
        light.rotation_euler = (-delta).to_track_quat('-Z','Y').to_euler()
        light.data.shape = "RECTANGLE"
        light.data.size, light.data.size_y = length*radius, width*radius
        light.data.color = color
        light.data.energy = strength*radius*radius
    scene.render.filepath = str(output)
    bpy.ops.render.render(write_still=True)


def key(name):
    if re.fullmatch('[a-f0-9]{8}',name):
        return name
    value = 0
    for c in name.lower().encode():
        value = (value+c)*1025 & 0xffffffff
        value ^= value >> 6
    value = value*9 & 0xffffffff
    return f'{(value ^ (value >> 11))*32769 & 0xffffffff:08x}'


def build(root, job):
    settings = json.loads((root/'local.json').read_text(encoding="utf8"))
    data = Path(settings["data"])
    cache = job.parent
    if not re.fullmatch(r'[a-z0-9_]+-[0-9A-F]{8}-[0-9A-F]{16}\.fit', job.name):
        raise ValueError("Invalid preview key")
    model = job.name.split('-')[0]
    version, kit, primary, secondary, third, accent, *items = job.read_text().split()
    if version != 'v1' or not items or len(items)>1024 or not all(
            re.fullmatch('[0-9a-f]{8}',s) for s in [kit,primary,secondary,third,accent,*items]):
        raise ValueError("Invalid equipment list")
    info = json.loads((data/'models'/f'{model}.json').read_text(encoding="utf8"))
    v = info['vehicles'][0]
    names = json.loads((data/'models'/'wheels.json').read_text(encoding='utf8'))
    ids = set(items)
    def score(c):
        preset = {key(p) for p in c['parts']}
        return len(preset & ids), -len(preset ^ ids)
    base = max(v['configurations'], key=score)
    body = {m['name'] for m in v.get('mods', [])}
    if not (body & ids or score(base)[0] >= 3):
        raise ValueError("No verified vehicle part match")
    cfg = dict(base)
    # Supply the complete list, including switch keys for stock alternatives.
    # Avoid importing a donor car's decals if their source is uncertain.
    if {key(p) for p in cfg['parts']} != ids:
        cfg.pop('stickers',None)
        cfg.pop('wraps',None)
    cfg['parts'] = [names.get(i,i) for i in items]
    v['configurations'] = [cfg]
    print(f"Matched {len(body & ids)} model parts and {score(base)[0]} preset items")
    with tempfile.TemporaryDirectory(dir=cache) as scratch:
        temp=Path(scratch)
        info_file=temp/'car.json'
        info_file.write_text(json.dumps({'vehicles':[v]}),encoding='utf8')
        glb=temp/'car.glb'
        cmd=[settings['sixng'],'--game',settings['game'],'--work',str(data),'--quiet',
             'vehicle',model,'--data',str(info_file),'--config','0','--lod','1',
             '--lamps','day','--plate','none','-o',str(glb)]
        for arg, color in [('--paint',primary),('--paint2',secondary)]:
            if color!='ffffffff':
                cmd.extend([arg,color[-6:]])
        # SixNG accepts one override per type. Aero covers are accessories,
        # not replacements for the wheel they attach to. Keep all original
        # part IDs in the configuration even for mixed front/rear setups.
        for kind in ('rim','tyre'):
            candidates = [name for name in cfg['parts'] if name.startswith(kind+'_')
                          and not name.startswith(kind+'_aerocover_')]
            if candidates:
                cmd.extend(['--'+kind,candidates[0]])
        env=dict(os.environ,RAYON_NUM_THREADS="3")
        result=subprocess.run(cmd,cwd=temp,env=env,timeout=300,stdout=subprocess.PIPE,
                              stderr=subprocess.STDOUT,creationflags=subprocess.CREATE_NO_WINDOW)
        if result.returncode:
            raise RuntimeError(result.stdout[:360])
        report=json.loads(result.stdout)['result']
        wheels=report.get('wheels') or {}
        if (cfg.get('rim') or cfg.get('tyre')) and not wheels.get('models'):
            raise ValueError("Missing wheel geometry")
        render(glb,temp/'render.png')
        os.replace(temp/'render.png', job.with_suffix('.png'))
        job.with_suffix('.error').unlink(missing_ok=True)


if __name__ == "__main__":
    args = sys.argv[sys.argv.index("--")+1:]
    if len(args)==2:
        render(*map(Path,args))
    else:
        import traceback
        job = Path(args[0])
        try:
            build(Path(__file__).parent,job)
        except Exception:
            job.with_suffix('.error').write_text(traceback.format_exc(),encoding='utf8')
            raise
