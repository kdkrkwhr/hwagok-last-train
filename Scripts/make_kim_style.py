"""Derive Kim's night-runner mesh from the credited, prepared M01 glTF.

Assemble the material from continuous design masks in bind-pose coordinates.
The original rig, bone weights, UV topology and sole plane remain unchanged.
Usage: python make_kim_style.py prepared-M01.glb KimNightFit.glb
"""
import io
import json
import struct
import sys
from pathlib import Path

import numpy as np
from PIL import Image

U32 = struct.Struct("<I")


def read(path):
    blob = Path(path).read_bytes()
    magic, version, total = struct.unpack_from("<4sII", blob)
    if (magic, version, total) != (b"glTF", 2, len(blob)):
        raise ValueError("Expected a glTF 2 binary")
    size, kind = struct.unpack_from("<I4s", blob, 12)
    if kind != b"JSON":
        raise ValueError("Missing JSON")
    meta = json.loads(blob[20:20+size])
    binary_size, kind = struct.unpack_from("<I4s", blob, 20+size)
    if kind != b"BIN\0":
        raise ValueError("Missing mesh buffer")
    return meta, bytearray(blob[28+size:28+size+binary_size])


def assign(meta, buf, i):
    a = meta["accessors"][i]
    if a.get("sparse"):
        raise ValueError("Unexpected sparse input")
    v = meta["bufferViews"][a["bufferView"]]
    types = {5126: "<f4", 5125: "<u4", 5123: "<u2", 5121: "u1"}
    dims = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}
    d = np.dtype(types[a["componentType"]])
    n = dims[a["type"]]
    return np.ndarray((a["count"], n), d, buffer=buf,
                      offset=v.get("byteOffset", 0)+a.get("byteOffset", 0),
                      strides=(v.get("byteStride", n*d.itemsize), d.itemsize))


def smooth(a, b, values):
    x = np.clip((values-a)/(b-a), 0., 1.)
    return x*x*(3-2*x)


def atlas(pos, uv, triangles, n):
    fields = np.zeros((n,n,3), dtype=np.float32)
    covered = np.zeros((n,n), dtype=bool)
    uv = uv*n-.5
    for tri in triangles:
        a,b,c = uv[tri]
        u,v = b-a,c-a
        det = u[0]*v[1]-u[1]*v[0]
        if abs(det)<1e-6:
            continue
        x0,y0 = np.maximum(0,np.floor([min(a[0],b[0],c[0]),min(a[1],b[1],c[1])])).astype(int)
        x1,y1 = np.minimum(n-1,np.ceil([max(a[0],b[0],c[0]),max(a[1],b[1],c[1])])).astype(int)
        yy,xx = np.ogrid[y0:y1+1,x0:x1+1]
        px,py = xx-a[0],yy-a[1]
        s,t = (px*v[1]-py*v[0])/det,(u[0]*py-u[1]*px)/det
        keep = (s>=-0.004)&(t>=-0.004)&(s+t<=1.004)
        campos = fields[y0:y1+1,x0:x1+1]
        p,q,r = pos[tri]
        campos[keep] = p + s[keep,None]*(q-p) + t[keep,None]*(r-p)
        covered[y0:y1+1,x0:x1+1] |= keep
    if np.count_nonzero(covered)<.15*n*n:
        raise ValueError("The source surface mapping is not usable")
    return fields,covered


def paint(rgb, fields, mask):
    x,y,z = np.moveaxis(fields,-1,0)
    ax = np.abs(x)
    l = rgb @ np.array([.2126,.7152,.0722],np.float32)
    l = np.clip((l-35)/200,0,1)
    # Build a charcoal tech jacket with an off-center zip and a dull purple signifier.
    jacket_y = smooth(.895,.924,y)*(1-smooth(1.487,1.523,y))
    body = 1-smooth(.188,.247,ax)
    sleeve = smooth(.171,.225,ax)*smooth(.939,.965,y)*(1-smooth(1.40,1.478,y))
    jacket = np.maximum(jacket_y*body,sleeve)
    skin_bias=smooth(.048,.103,(rgb[...,0]-rgb[...,2])/255.)
    jacket *= 1-smooth(1.462,1.509,y)*skin_bias*.96
    cuff=smooth(.24,.29,ax)*(1-smooth(.020,.034,np.abs(y-.960)))
    shoulder = smooth(1.35,1.44,y)*smooth(.10,.165,ax)
    front = smooth(.055,.12,z)
    inner = (1-smooth(.043,.055,np.abs(x-(.013+.028*(y-1.1)))))*smooth(1.13,1.26,y)*front
    zipline = (1-smooth(.002,.005,np.abs(x-.035-.055*(y-1.22))))*front*smooth(.98,1.04,y)*(1-smooth(1.39,1.42,y))
    emblem = (1-smooth(.017,.024,np.abs(x+.090)))*(1-smooth(.005,.010,np.abs(y-1.31)))*front
    bands = (1-smooth(.006,.013,np.abs(y-(1.260+.09*(ax-.18)))))*smooth(.16,.19,ax)*(1-smooth(.27,.3,ax))
    jeans = smooth(.117,.154,y)*(1-smooth(.99,1.064,y))*(1-smooth(.21,.255,ax))
    boots=1-smooth(.158,.208,y)
    grain=(np.sin((x*1811+y*119)*2)*np.cos((z*1503+y*1007)*2))*.95

    def shade(base,spread):
        return np.asarray(base,dtype=np.float32) + l[...,None]*np.asarray(spread,dtype=np.float32) + grain[...,None]
    def mix(a,b,m):
        return a+(b-a)*np.clip(m,0,1)[...,None]
    coat=shade((12,17,26),(47,52,64))
    coat=mix(coat,shade((18,24,33),(52,62,69)),shoulder*.8)
    coat=mix(coat,shade((44,48,51),(58,57,55)),inner*.92)
    coat=mix(coat,shade((82,82,93),(54,67,70)),zipline*.9)
    coat=mix(coat,shade((51,35,88),(64,49,90)),np.maximum(emblem,bands*.70))
    coat=mix(coat,shade((21,24,38),(30,38,49)),cuff*.8)
    result=mix(rgb,shade((18,22,30),(59,64,76)),jeans)
    result=mix(result,shade((8,12,18),(35,42,47)),boots)
    result=mix(result,coat,jacket)

    # Keep the original complexion detail and bring back warm midtones without tinting the whites of the eyes.
    exposed=(1-np.clip(jacket+jeans+boots,0,1))*smooth(.05,.11,(rgb[...,0]-rgb[...,2])/255.)*smooth(.27,.48,l)
    result=mix(result,rgb*np.array([.91,.80,.73])+np.array([6,4,3]),exposed*.70)
    hair_sky=smooth(1.63,1.76,y)*(1-smooth(.26,.44,l))
    result=mix(result,shade((10,12,19),(46,49,60)),hair_sky*.68)
    result=np.clip(result,0,255).astype(np.uint8)
    for _ in range(5):
        nm=mask.copy()
        nr=result.copy()
        for axis,step in [(0,1),(0,-1),(1,1),(1,-1)]:
            m=np.roll(mask,step,axis=axis)
            choose=(~nm)&m
            nr[choose]=np.roll(result,step,axis=axis)[choose]
            nm|=m
        result,mask=nr,nm
    return result


def cook(source, destination):
    meta,buf=read(source)
    prim=meta["meshes"][0]["primitives"][0]
    pos=assign(meta,buf,prim["attributes"]["POSITION"])
    uv=assign(meta,buf,prim["attributes"]["TEXCOORD_0"]).copy()
    triangles=assign(meta,buf,prim["indices"]).reshape(-1,3).copy()
    src_view=meta["bufferViews"][meta["images"][0]["bufferView"]]
    start=src_view["byteOffset"]
    picture=Image.open(io.BytesIO(buf[start:start+src_view["byteLength"]])).convert("RGB")
    n=2**int(np.floor(np.log2(min(*picture.size,2048))))
    u,mask=atlas(pos.copy(),uv,triangles,n)
    rgb=np.asarray(picture.resize((n,n),Image.Resampling.LANCZOS),dtype=np.float32)
    painted=paint(rgb,u,mask)
    x,y,z=pos.copy().T

    # A subtly tapered crown, cleaner jaw silhouette, and slightly roomier jacket.
    taper=smooth(1.605,1.71,y)*(1-smooth(1.743,1.78,y))*smooth(.046,.086,np.abs(x))
    jaw=smooth(1.50,1.548,y)*(1-smooth(1.58,1.63,y))*smooth(.008,.065,z)
    torso=smooth(.91,.99,y)*(1-smooth(1.44,1.508,y))*(1-smooth(.16,.24,np.abs(x)))
    pos[:,0]=x*(1-.10*taper-.045*jaw+.027*torso)
    pos[:,1]=y-.014*smooth(1.696,1.78,y)+.007*smooth(1.65,1.755,y)*np.tanh(x*14)
    pos[:,2]=z*(1-.035*taper+.042*torso)
    a=meta["accessors"][prim["attributes"]["POSITION"]]
    a["min"],a["max"]=pos.min(axis=0).tolist(),pos.max(axis=0).tolist()
    png=io.BytesIO()
    Image.fromarray(painted).save(png,format="PNG",compress_level=4)
    image=png.getvalue()
    while len(buf)%4: buf.append(0)
    i=len(meta["bufferViews"])
    meta["bufferViews"].append({"buffer":0,"byteOffset":len(buf),"byteLength":len(image)})
    meta["images"][0].update(name="T_KimNight_Albedo", mimeType="image/png", bufferView=i)
    buf.extend(image)
    while len(buf)%4: buf.append(0)
    meta["buffers"][0]["byteLength"]=len(buf)
    meta["meshes"][0]["name"]="KimNightFit"
    meta["nodes"][0]["name"]="KimNightFit"
    meta["materials"][0]["name"]="MI_KimNight"
    meta["materials"][0]["pbrMetallicRoughness"]["roughnessFactor"]=.83
    meta.pop("animations",None)
    encoded=json.dumps(meta,separators=(",",":")).encode()
    encoded+=b" "*(-len(encoded)%4)
    Path(destination).write_bytes(struct.pack("<4sII",b"glTF",2,28+len(encoded)+len(buf))+
                                  struct.pack("<I4s",len(encoded),b"JSON")+encoded+
                                  struct.pack("<I4s",len(buf),b"BIN\0")+buf)
    print(f"STYLE_VALID triangles={len(triangles)} resolution={n} coverage={mask.mean():.3f}")


if __name__=="__main__":
    cook(*sys.argv[1:])
