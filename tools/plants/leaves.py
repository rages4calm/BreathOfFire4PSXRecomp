# The leaves of the new plants, modelled from nothing: blender -b --factory-startup -P leaves.py -- OUTDIR
# Twelve kinds, six of each, seen from above, tip to the right. First picture: which way each dot faces (red across, green up, blue to the eye).
# Second: how light it is by itself (ribs, veins, rims). Nothing of any game is in here.
import bpy,math,random,sys
import numpy as np
from mathutils import Vector,Quaternion
OUT=sys.argv[sys.argv.index('--')+1]+'/'; CELL=(2.0,1.2); PX=96; N=6
bpy.ops.wm.read_factory_settings(use_empty=True); s=bpy.context.scene; s.world=bpy.data.worlds.new('w'); random.seed(7)
R=random.uniform; V=[];F=[];L=[]                          # places, faces, lightness
def grid(P,l,nu,nv):
    b=len(V)
    for p,q in zip(P,l): V.append(p); L.append(q)
    for i in range(nu-1):
        for j in range(nv-1): a=b+i*nv+j; F.append((a,a+1,a+nv+1,a+nv))
def leaf(at,way,size,wide,shape=.72,lift=0.,fold=.30,droop=.35,twist=0.,veins=7,notch=0.,wave=.0,hue=1.):
    """one leaf: a sheet along its rib, folded there, bent down at the tip"""
    nu,nv=33,13; P=[];l=[]; along=Vector((math.cos(way),math.sin(way),0)); side=Vector((-math.sin(way),math.cos(way),0)); ph=R(0,6)
    for i in range(nu):
        t=i/(nu-1); w=wide*max(0.,math.sin(math.pi*min(1,t**shape*.985+.012)))**.85*(1-.22*t); z=lift*t-droop*t*t*.6
        for j in range(nv):
            u=2*j/(nv-1)-1; a=abs(u); y=w*u; x=t-notch*(1-a)*max(0,1-t*6)*.12+ (.10*notch*a*max(0,1-t*5))
            h=z+fold*a*w*1.3-fold*.9*a*a*w+wave*math.sin(t*17+ph+u*2)*w*a+twist*u*w*t
            vein=math.sin((t*1.15-a*.22)*veins*2*math.pi); q=1.0-.16*max(0,1-abs(vein)*3.2)*(1-a)**.3+.05*vein
            q*=1.22-.32*min(1,a*9) if a<.11 else 1.0; q*=(1-.18*max(0,a-.82)/.18)*(.86+.22*t)
            P.append(at+(along*x+side*y+Vector((0,0,h)))*size); l.append(q*hue)
    grid(P,l,nu,nv)
def rod(pts,r0,r1,tone=.8):
    nv=7
    P=[];l=[]
    for i,p in enumerate(pts):
        d=(pts[min(len(pts)-1,i+1)]-pts[max(0,i-1)]).normalized(); sd=Vector((-d.y,d.x,0)); sd=sd.normalized() if sd.length>.01 else Vector((0,1,0)); r=r0+(r1-r0)*i/(len(pts)-1)
        for j in range(nv): u=2*j/(nv-1)-1; P.append(p+sd*r*u+Vector((0,0,r*math.sqrt(max(0,1-u*u))))); l.append(tone*(1-.25*abs(u)))
    grid(P,l,len(pts),nv)
def bend(p,way,length,curve,n=12,drop=.15):
    o=[p.copy()]; w=way
    for i in range(n-1): w+=curve/(n-1); p=p+Vector((math.cos(w),math.sin(w),-drop*i/(n-1)))*length/(n-1); o.append(p.copy())
    return o
def maple(at,way,size,pts=5):
    c=at; 
    for k in range(pts):
        g=way+(k-(pts-1)/2)*[0,0,0,1.0,.85,.72,.62,.56][pts]; m=1-abs(k-(pts-1)/2)*.17; leaf(c+Vector((0,0,.004*k)),g,size*m*R(.9,1.05),.24,shape=.80,lift=.06,fold=.28,droop=.25,veins=5,hue=R(.94,1.06))
KIND=['broad','long','round','maple','fern','needle','blade','heart','twig','flower','palm','three']
def make(kind,at):
    a=at+Vector((-.82,0,0))
    if kind=='broad': leaf(a,R(-.05,.05),1.62,R(.27,.33),lift=R(.0,.2),droop=R(.2,.55),twist=R(-.35,.35),fold=R(.25,.45),veins=7,wave=.05)
    elif kind=='long': leaf(a,R(-.05,.05),1.64,R(.13,.17),shape=.62,lift=R(.0,.2),droop=R(.2,.5),twist=R(-.5,.5),fold=.5,veins=9)
    elif kind=='round': leaf(a+Vector((.18,0,0)),0,1.25,R(.42,.48),shape=.80,lift=R(0,.15),droop=R(.2,.4),twist=R(-.2,.2),fold=.22,veins=5,wave=.05)
    elif kind=='heart': leaf(a+Vector((.18,0,0)),0,1.32,R(.40,.45),shape=.55,lift=R(0,.15),droop=R(.25,.45),twist=R(-.2,.2),fold=.30,veins=5,notch=1.)
    elif kind=='maple': rod([a,a+Vector((.62,0,.02))],.018,.014,.7); maple(a+Vector((.62,0,0)),R(-.08,.08),1.02,random.choice((5,5,7)))
    elif kind in('fern','palm'):
        pal=kind=='palm'; sp=bend(a,R(-.06,.06),1.62,R(-.18,.18),16,.2); rod(sp,.020,.007,.92); m=11 if pal else 17
        for i in range(1,m+1):
            t=i/(m+1); p=sp[min(15,int(t*15))].lerp(sp[min(15,int(t*15)+1)],t*15-int(t*15)); way=math.atan2(sp[-1].y-a.y,sp[-1].x-a.x); ln=(.62 if pal else .46)*math.sin(math.pi*min(1,t*.86+.13))**.8+.05
            for sd in(-1,1): leaf(p+Vector((0,0,.004*i)),way+sd*((.62 if pal else 1.02)-.25*t)+R(-.05,.05),ln*R(.92,1.06),.115 if pal else .135,shape=.7,lift=.10,fold=.45,droop=.45,veins=3,hue=R(.92,1.07))
        leaf(sp[-2],math.atan2(sp[-1].y-sp[-2].y,sp[-1].x-sp[-2].x),.20,.16,veins=2)
    elif kind=='needle':
        sp=bend(a,R(-.05,.05),1.42,R(-.15,.15),12,.15); rod(sp,.026,.012,.62)
        for i in range(62):
            t=(i+.5)/62; p=sp[min(10,int(t*11))].lerp(sp[min(11,int(t*11)+1)],t*11-int(t*11)); sd=1 if i%2 else -1; g=sd*R(.38,.80); leaf(p+Vector((0,0,.002*i)),g,R(.26,.36)*(1-.25*t),.055,shape=.9,lift=R(-.1,.4),fold=.4,droop=.1,veins=1,hue=R(.82,1.12))
    elif kind=='blade': leaf(a,R(-.05,.05),1.66,R(.050,.070),shape=.42,lift=.1,droop=R(.1,.5),twist=R(-.6,.6),fold=.8,veins=1); 
    elif kind=='twig':
        sp=bend(a,R(-.15,.15),1.55,R(-.3,.3),10,.05); rod(sp,.040,.012,.9)
        for i,sd in((3,1),(5,-1),(7,1)): sp2=bend(sp[i],sd*R(.5,.8),R(.45,.65)*(1-i*.05),-sd*.3,6,.02); rod(sp2,.022,.008,.95)
    elif kind=='flower':
        c=at; n=random.choice((5,5,6)); g=R(0,6)
        for k in range(n): leaf(c+Vector((0,0,.003*k)),g+k*6.283/n,.50,.36,shape=.95,lift=.30,fold=.15,droop=.5,veins=3,hue=1.05)
        rod([c+Vector((-.09,0,.12)),c+Vector((0,0,.15)),c+Vector((.09,0,.12))],.09,.09,1.35)
    elif kind=='three':
        rod([a,a+Vector((.55,0,.02))],.018,.014,.7); c=a+Vector((.5,0,0))
        for g,z in((-.95,.0),(.95,.004),(0,.012)): leaf(c+Vector((0,0,z)),g+R(-.1,.1),R(.92,1.05)*(1 if g==0 else .82),.30,lift=.08,droop=.35,fold=.35,twist=R(-.2,.2),veins=5,hue=R(.95,1.05))
for k,kind in enumerate(KIND):
    for i in range(N): make(kind,Vector(((i+.5)*CELL[0],-(k+.5)*CELL[1],0)))
me=bpy.data.meshes.new('l'); me.from_pydata(V,[],F); me.update(); o=bpy.data.objects.new('l',me); bpy.context.collection.objects.link(o); me.shade_smooth(); at=me.attributes.new('q','FLOAT','POINT'); at.data.foreach_set('value',np.array(L,'f4'))
m=bpy.data.materials.new('m'); m.use_nodes=True; t=m.node_tree; t.nodes.clear(); new=lambda k,**q:[(n:=t.nodes.new('ShaderNode'+k)),[setattr(n,a,b) for a,b in q.items()]][0]
geo=new('NewGeometry'); em=new('Emission'); ou=new('OutputMaterial'); t.links.new(em.outputs[0],ou.inputs[0]); up=new('VectorMath',operation='MULTIPLY'); sz=new('SeparateXYZ'); t.links.new(geo.outputs['Normal'],sz.inputs[0]); sg=new('Math',operation='SIGN'); t.links.new(sz.outputs[2],sg.inputs[0]); fl=new('VectorMath',operation='SCALE'); t.links.new(geo.outputs['Normal'],fl.inputs[0]); t.links.new(sg.outputs[0],fl.inputs['Scale'])
hf=new('VectorMath',operation='MULTIPLY_ADD'); hf.inputs[1].default_value=(.5,.5,.5); hf.inputs[2].default_value=(.5,.5,.5); t.links.new(fl.outputs[0],hf.inputs[0]); t.links.new(hf.outputs[0],em.inputs[0]); me.materials.append(m)
W,H=N*CELL[0],len(KIND)*CELL[1]; cam=bpy.data.cameras.new('c'); cam.type='ORTHO'; cam.ortho_scale=max(W,H); co=bpy.data.objects.new('c',cam); co.location=(W/2,-H/2,5); bpy.context.collection.objects.link(co); s.camera=co
s.render.engine='CYCLES'; p=bpy.context.preferences.addons['cycles'].preferences; p.compute_device_type='OPTIX'; p.get_devices(); [setattr(d,'use',d.type=='OPTIX') for d in p.devices]; s.cycles.device='GPU'; s.cycles.samples=32; s.cycles.use_denoising=False
s.render.film_transparent=True; s.render.resolution_x=int(W*PX); s.render.resolution_y=int(H*PX); s.view_settings.view_transform='Raw'; s.render.image_settings.color_mode='RGBA'; s.cycles.pixel_filter_type='BOX'; s.cycles.filter_width=1.0
s.render.filepath=OUT+'face.png'; bpy.ops.render.render(write_still=True)
q=new('Attribute',attribute_name='q'); mu=new('Math',operation='MULTIPLY'); mu.inputs[1].default_value=.6; t.links.new(q.outputs['Fac'],mu.inputs[0]); t.links.new(mu.outputs[0],em.inputs[0]); s.render.filepath=OUT+'light.png'; bpy.ops.render.render(write_still=True)
