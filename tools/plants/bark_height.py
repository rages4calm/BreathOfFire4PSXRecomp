# The bark of the new plants, first step: a height map that repeats. Long ridges, split and joined, with cracks across.
# python bark_height.py OUTDIR   (needs numpy and opencv-python), then: blender -b --factory-startup -P bark.py -- OUTDIR
import sys
import numpy as np,cv2
OUT=sys.argv[1]+'/'
W,H=1024,1024; r=np.random.default_rng(5)
def noise(fx,fy,seed):
    q=np.random.default_rng(seed).uniform(-1,1,(fy,fx)).astype('f4'); q=np.pad(q,2,mode='wrap'); b=cv2.resize(q,((fx+4)*W//fx,(fy+4)*H//fy),interpolation=cv2.INTER_CUBIC); ox,oy=2*W//fx,2*H//fy; return b[oy:oy+H,ox:ox+W]
y,x=np.mgrid[0:H,0:W].astype('f4')
wx=x+46*noise(4,4,1)+20*noise(8,16,2)+7*noise(32,64,3); wy=y+30*noise(4,8,4)
# cells drawn long: distance to the nearest and second nearest of points in a grid that repeats
nx,ny=16,5; pts=np.stack([(np.repeat(np.arange(nx)[None],ny,0)+r.uniform(.1,.9,(ny,nx)))*W/nx,(np.repeat(np.arange(ny)[:,None],nx,1)+r.uniform(0,1,(ny,nx)))*H/ny],-1).reshape(-1,2)
d1=np.full((H,W),1e9,'f4'); d2=d1.copy(); idx=np.zeros((H,W),int)
for i,(px,py) in enumerate(pts):
    dx=np.abs((wx-px)%W); dx=np.minimum(dx,W-dx); dy=np.abs((wy-py)%H); dy=np.minimum(dy,H-dy); d=np.sqrt(dx*dx+(dy*.20)**2); m=d<d1; d2=np.where(m,d1,np.minimum(d2,d)); idx=np.where(m,i,idx); d1=np.where(m,d,d1)
e=d2-d1; plate=np.clip(e/26,0,1); plate=plate**.55; tall=r.uniform(.72,1,len(pts)).astype('f4')[idx]
fine=.5+.5*np.sin(wx*.16*2*np.pi/6.4+3*noise(16,8,7)+2.2*noise(8,32,8)); h=plate*tall*.78+.10*fine*plate+.10*noise(64,16,9)*plate+.05*noise(128,64,10)
h=(h-h.min())/(h.max()-h.min()); np.save(OUT+'height.npy',h)
