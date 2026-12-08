"""Generate the paper door, wayfinding panels and dusk sky used by the café courtyard."""
from pathlib import Path
import math
import numpy as np
from PIL import Image, ImageDraw, ImageFont

out = Path(__file__).resolve().parents[1] / "Art/TeaCourtyard"
out.mkdir(parents=True, exist_ok=True)
font = lambda size: ImageFont.truetype("C:/Windows/Fonts/malgunbd.ttf", size)
roman = lambda size: ImageFont.truetype("C:/Windows/Fonts/bahnschrift.ttf", size)
signs=[("T_YardCafe","비 오는 서가","BOOK CAFE", "#352b25","#ead5a0"),
       ("T_YardStation","화곡역 입구","HWAGOK STATION", "#1e363c","#bbe9d1")]
for name, title, sub, bg, fg in signs:
    im=Image.new("RGB",(1024,320),bg)
    d=ImageDraw.Draw(im)
    d.rounded_rectangle((9,9,1014,310),radius=10,outline=fg,width=3)
    d.text((512,111),title,font=font(94),anchor="mm",fill=fg)
    d.line((254,190,770,190),fill=fg,width=2)
    d.text((512,242),sub,font=roman(37),anchor="mm",fill=fg)
    im.save(out/(name+".png"))

rng=np.random.default_rng(813)
w,h=2048,1024
v=np.arange(h)/h
keys=[(0,[22,38,65]),(.32,[69,99,135]),(.51,[160,157,150]),(.64,[204,159,129]),(1,[28,49,60])]
sky=np.stack([np.interp(v,[x for x,c in keys],[c[i] for x,c in keys]) for i in range(3)],axis=-1)
sky=np.repeat(sky[:,None,:],w,axis=1)
phi=np.arange(w)*2*math.pi/w
cloud=np.cos(phi[None,:]*4+v[:,None]*11)+np.sin(phi[None,:]*8+v[:,None]*30)*.4
sky += (np.maximum(cloud,0)*np.exp(-((v[:,None]-.49)*9)**2))[:,:,None]*np.array([6,5,3])
for level,(baseline,base_color) in enumerate(((.522,[92,110,124]),(.55,[71,88,102]),(.574,[48,68,77]),(.60,[34,50,61]))):
    wave=sum(np.cos(phi*k+rng.uniform(-3,3))*(.023*3/k) for k in (3,5,8,13,19))
    ridge=baseline+wave
    sky[v[:,None]>ridge[None,:]]=base_color
Image.fromarray(np.uint8(np.clip(sky,0,255))).save(out/"T_YardTwilight.png")

# One contiguous ceramic canopy. The eaves lift at the corners and the tile ribs
# follow the curved slope. glTF uses metres and Y-up.
import json
import struct
positions=[]; indices=[]
nx, nz = 161, 35
for j in range(nz):
    z=-1.+2*j/(nz-1)
    for i in range(nx):
        x=-1.+2*i/(nx-1)
        eave=abs(z)
        tile=.032*(.5+.5*math.cos(i*2*math.pi/8))**2
        height=.62*(1-eave)**1.65+.23*abs(x)**4*(.32+.68*eave)+tile+.045*(1-eave)**16
        positions.append((x*(1.76+.17*eave),height,z*.98))
        if i and j:
            a=j*nx+i
            indices.extend((a-nx-1,a-1,a,a-nx-1,a,a-nx))
p=np.array(positions,dtype="<f4")
idx=np.array(indices,dtype="<u2")
norm=np.zeros_like(p)
faces=idx.reshape(-1,3)
cross=np.cross(p[faces[:,1]]-p[faces[:,0]],p[faces[:,2]]-p[faces[:,0]])
for i in range(3):
    np.add.at(norm,faces[:,i],cross)
norm/=np.maximum(np.linalg.norm(norm,axis=1)[:,None],1e-8)
raw=p.tobytes()+norm.tobytes()+idx.tobytes()
doc={"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0]}],"nodes":[{"mesh":0,"name":"Eaves"}],
     "meshes":[{"name":"Giwa","primitives":[{"attributes":{"POSITION":0,"NORMAL":1},"indices":2}]}],
     "buffers":[{"byteLength":len(raw)}],
     "bufferViews":[{"buffer":0,"byteOffset":o,"byteLength":l} for o,l in [(0,p.nbytes),(p.nbytes,norm.nbytes),(p.nbytes+norm.nbytes,idx.nbytes)]],
     "accessors":[{"bufferView":0,"componentType":5126,"count":len(p),"type":"VEC3","min":p.min(axis=0).tolist(),"max":p.max(axis=0).tolist()},
                  {"bufferView":1,"componentType":5126,"count":len(p),"type":"VEC3"},
                  {"bufferView":2,"componentType":5123,"count":len(idx),"type":"SCALAR"}]}
js=json.dumps(doc,separators=(",",":")).encode()
js+=b" "*(-len(js)%4); raw+=b"\x00"*(-len(raw)%4)
chunk=lambda tag,data:struct.pack("<I4s",len(data),tag)+data
packed=chunk(b"JSON",js)+chunk(b"BIN\x00",raw)
(out/"SM_GiwaCanopy.glb").write_bytes(struct.pack("<4sII",b"glTF",2,len(packed)+12)+packed)
