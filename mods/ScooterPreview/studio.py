"""Turn local geometry into small, shaded model previews. No textures required."""
import ctypes as c
import sys,struct,json,pathlib,re,math,zlib
import numpy as np
from pathlib import Path
lib=c.CDLL(str(Path(__file__).resolve().with_name('studio.dll')))
lib.render.argtypes=[c.c_int,c.c_int,c.c_void_p,c.c_int,c.c_void_p,c.c_void_p,c.c_void_p,c.c_void_p]
lib.render.restype=None
def png(path,p):
    def chunk(kind,data):
        return struct.pack('>I',len(data))+kind+data+struct.pack('>I',zlib.crc32(kind+data))
    shape=struct.pack('>IIBBBBB',p.shape[1],p.shape[0],8,6,0,0,0)
    path.write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',shape)+chunk(b'IDAT',zlib.compress(b''.join(b'\0'+row.tobytes() for row in p),5))+chunk(b'IEND',b''))
def wheel(m,parts,bike):
    xyz=m.get('centre') or m['pivot']
    x,y,z=xyz[0],xyz[2],-xyz[1]
    rad=m.get('radius') or (.314 if bike else .348)
    half=m.get('half_width') or (.064 if bike else .110)
    # Solid tyre on a turned rim, with a hub, brake disc and spoke faces.
    angles=np.linspace(0,2*math.pi,45)
    def ring(t,r):
        return np.column_stack((np.full(45,x+t*half),y+np.sin(angles)*r*rad,z+np.cos(angles)*r*rad))
    def join(a,b,mat,step=1):
        i=np.arange(0,44,step)
        j=i+1
        p=np.concatenate((np.stack([a[i],b[i],a[j]],1),np.stack([a[j],b[i],b[j]],1)))
        parts.append((p,np.zeros_like(p),mat))
    for side in (-1,1):
        def r(t,w):return ring(t*side,w)
        end=.84 if bike else .69
        join(r(0,1),r(.79,.972),2)
        join(r(.79,.972),r(.98,.88),2)
        join(r(.98,.88),r(1,end),2)
        join(r(1,end),r(1,end-.05),3)
        join(r(1,end-.05),r(.7,end-.05),6)
        join(r(.72,end-.05),r(.72,0),8)
        join(r(.78,.47),r(.78,.18),7)
        join(r(.97,end-.05),r(.87,.15),3,4)
        join(r(.99,.21),r(.99,0),7)
        join(r(1,.12),r(1,0),6)
def render(file,out,debug=False):
    parts=[]
    with file.open('rb') as f:
        meta=json.loads(f.readline())
        while line:=f.readline():
            name,n,t=line.decode().split()
            a=np.frombuffer(f.read(int(n)*24),'<f4').reshape(-1,6)
            tri=np.frombuffer(f.read(int(t)*4),'<u4').reshape(-1,3)
            mat=6
            if name in ('4aa38282','476ac73a','697bdce1','3f30e16e','e0166a30','f25d4644'):mat=0
            elif name in ('fa9cc069','4917c9a9'):mat=1
            elif name in ('389206d1','31212453','c53bc240','03b27476','0e371966'):mat=5
            elif name in ('99ad6fc9','b994d670','42ac0460'):mat=2
            elif name in ('c5cdbdd2','570fcace'):mat=3
            elif name=='a60379a6':mat=8
            parts.append((a[:,:3][tri],a[:,3:][tri],mat))
    if not parts:raise ValueError('empty mesh')
    mounts=[m for m in meta['wheel_mounts'] if re.match('^wheel_[lr][fmr][0-9]*(_inr)?$',m['bone'])]
    if debug:print(mounts[:2])
    for m in mounts:wheel(m,parts,len(mounts)==2)
    pts=np.ascontiguousarray(np.concatenate([p[0] for p in parts]),dtype='f')
    normals=np.ascontiguousarray(np.concatenate([p[1] for p in parts]),dtype='f')
    mats=np.concatenate([np.full(len(p[0]),p[2],np.uint8) for p in parts])
    x,y,z=pts.reshape(-1,3).T
    h=x*.622+z*.783;v=-y*.963+(x*.783-z*.622)*.269
    box=np.array([h.min(),h.max(),v.min(),v.max(),y.min(),y.max()],dtype='f')
    if not np.isfinite(box).all() or box[1]<=box[0] or box[3]<=box[2] or box[5]<=box[4]:raise ValueError('bounds')
    if debug:print(len(mats),box)
    w,h=432,224
    frame=np.zeros((h*2,w*2,4),np.uint8)
    lib.render(w*2,h*2,frame.ctypes.data,len(mats),pts.ctypes.data,normals.ctypes.data,mats.ctypes.data,box.ctypes.data)
    pixels=frame.reshape(h,2,w,2,4).sum((1,3),dtype='uint16')
    aa=np.maximum(1,pixels[:,:,3:]//255)
    pixels[:,:,:3]//=aa
    pixels[:,:,3]//=4
    png(out,pixels.astype('uint8'))
if __name__=='__main__':
    render(Path(sys.argv[1]),Path(sys.argv[2]),True)
