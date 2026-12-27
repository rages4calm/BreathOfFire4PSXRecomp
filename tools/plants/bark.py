# The bark of the new plants, second step: light and shade on the height map from bark_height.py. blender -b --factory-startup -P bark.py -- OUTDIR
import bpy,sys,numpy as np
OUT=sys.argv[sys.argv.index('--')+1]+'/'; h=np.load(OUT+'height.npy'); n=512; q=h[::2,::2]
bpy.ops.wm.read_factory_settings(use_empty=True); s=bpy.context.scene; w=bpy.data.worlds.new('w'); s.world=w; w.use_nodes=True; w.node_tree.nodes['Background'].inputs[0].default_value=(1,1,1,1); w.node_tree.nodes['Background'].inputs[1].default_value=.55
# one and a half times around, so that light and shade join too
m=n+n//2; g=np.pad(q,((n//4,n//4),(n//4,n//4)),mode='wrap'); y,x=np.mgrid[0:m,0:m]; V=np.stack([(x-n//4)/n,(n//4-y)/n,g*.055],-1).reshape(-1,3); a=(y[:-1,:-1]*m+x[:-1,:-1]).ravel(); F=np.stack([a,a+m,a+m+1,a+1],-1)
me=bpy.data.meshes.new('b'); me.from_pydata(V.tolist(),[],F.tolist()); me.shade_smooth(); o=bpy.data.objects.new('b',me); bpy.context.collection.objects.link(o)
t=bpy.data.materials.new('m'); t.use_nodes=True; t.node_tree.nodes['Principled BSDF'].inputs['Base Color'].default_value=(.6,.6,.6,1); t.node_tree.nodes['Principled BSDF'].inputs['Roughness'].default_value=.85; me.materials.append(t)
l=bpy.data.lights.new('s','SUN'); l.energy=2.6; l.angle=.12; lo=bpy.data.objects.new('s',l); lo.rotation_euler=(-.35,-.85,0); bpy.context.collection.objects.link(lo)
c=bpy.data.cameras.new('c'); c.type='ORTHO'; c.ortho_scale=1; co=bpy.data.objects.new('c',c); co.location=(.5,-.5,3); bpy.context.collection.objects.link(co); s.camera=co
s.render.engine='CYCLES'; p=bpy.context.preferences.addons['cycles'].preferences; p.compute_device_type='OPTIX'; p.get_devices(); [setattr(d,'use',d.type=='OPTIX') for d in p.devices]; s.cycles.device='GPU'; s.cycles.samples=128; s.cycles.use_denoising=False
s.render.resolution_x=s.render.resolution_y=512; s.view_settings.view_transform='Raw'; s.render.image_settings.color_mode='BW'; s.render.filepath=OUT+'bark.png'; bpy.ops.render.render(write_still=True)
