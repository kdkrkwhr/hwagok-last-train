"""Build the Night Shift costume and sculpt from the credited prepared M01 rig."""
import io
import json
from pathlib import Path
import struct
import sys

import numpy as np
from PIL import Image

from make_kim_style import assign, atlas, read, smooth


def profile(coords, original):
    x, y, z = coords.T
    ax = abs(x)
    warm = (original[:, 0]-original[:, 2])/255.
    lum = original.mean(1)/255.
    # Three broad ridges sweep from the right temple up toward the left crown.
    lane = x + .32*z + .39*(y-1.68)
    sweep = (.61 + .23*np.cos((lane+.011)*57.))
    crown = smooth(1.645,1.735,y)
    hair = np.maximum(smooth(1.684,1.746,y), smooth(1.60,1.681,y)*(1-smooth(.20,.43,lum))*
                      (1-smooth(.07,.17,warm))*.64)
    lifted = crown*(.024+.012*sweep)*(.90+.10*(1-smooth(.006,.08,x)))
    torso = (1-smooth(.173,.248,ax))*smooth(.882,.974,y)*(1-smooth(1.437,1.493,y))
    sleeves = smooth(.16,.213,ax)*smooth(.942,1.02,y)*(1-smooth(1.45,1.50,y))
    hem = (1-smooth(.010,.035,abs(y-.96)))*(1-smooth(.147,.215,ax))
    face = smooth(1.525,1.572,y)*(1-smooth(1.645,1.691,y))*smooth(.02,.052,z)
    cheek = face*smooth(.027,.053,ax)
    seam = (1-smooth(.007,.016,abs(ax-(.107+.12*(y-1.16))))) * smooth(1.04,1.12,y)*(1-smooth(1.36,1.43,y))
    leg = smooth(.225,.36,y)*(1-smooth(.825,.913,y))*(1-smooth(.19,.24,ax))
    return hair, sweep, lifted, torso, sleeves, hem, face, cheek, seam, leg


def sculpt(p, orig):
    x,y,z = p.T
    hair,sweep,lift,torso,sleeves,hem,face,cheek,seam,leg = profile(p, orig)
    out = p.astype('float64', copy=True)
    out[:,0] += -lift*.37 - .008*np.tanh(x*37)*cheek + np.tanh(x*15)*(.020*torso+.008*sleeves+.007*leg)
    out[:,1] += lift + .011*torso*(1-smooth(1.38,1.46,y))*smooth(1.22,1.37,y) - .009*face*(1-smooth(1.562,1.608,y))
    out[:,2] += np.tanh((z+.027)*24)*(.032*torso+.010*sleeves+.012*hem+.004*leg)
    out[:,2] += .007*seam*torso*smooth(.018,.08,z) + .004*hair*(sweep-.45)
    out[:,2] -= .007*face*(1-smooth(.012,.034,abs(x)))*(1-smooth(.018,.043,abs(y-1.617)))
    return out.astype('<f4')


def normals(positions, source_normals, triangles):
    # Weld duplicate UV seam vertices before averaging area-weighted normals.
    _, ids = np.unique(np.round(positions,5), axis=0, return_inverse=True)
    accum = np.zeros((int(ids.max())+1,3))
    a,b,c = positions[triangles].transpose(1,0,2)
    n = np.cross(b-a,c-a)
    for i in range(3):
        np.add.at(accum, ids[triangles[:,i]], n)
    n = accum[ids]
    length = np.linalg.norm(n, axis=1)
    ok = length > 1e-9
    n[ok] /= length[ok,None]
    n[~ok] = source_normals[~ok]
    sign = np.sum(n*source_normals, axis=1) < 0
    n[sign] *= -1
    return n


def paint(p, rgb):
    x,y,z = p.T
    ax = abs(x)
    hair,sweep,_,torso,sleeves,hem,face,_,_,leg = profile(p,rgb)
    light = np.clip((rgb.mean(1)-36.)/185.,0,1)
    nz = np.sin(y*1567.+x*1528.)*np.cos(z*1791.-x*1741.)*2.
    front = smooth(.022,.115,z)
    rear = 1-smooth(-.10,-.02,z)
    outer = np.maximum(torso,sleeves)
    cloth = np.clip(outer*1.28,0,1)
    clip = lambda t: np.clip(t,0,1)
    def mix(a,b,m):
        return a+(b-a)*clip(m)[:,None]
    def textile(base, shade):
        return np.asarray(base)+light[:,None]*np.asarray(shade)+nz[:,None]
    def stripe(location, r, blur):
        return 1-smooth(r,r+blur,abs(location))
    # Double-breasted pullover shape below the throat, loose storm jacket outside.
    coat = textile([22,28,34],[29,34,41])
    yoke = smooth(1.31,1.36,y)*(1-smooth(1.475,1.502,y))
    coat = mix(coat,textile([51,57,62],[37,40,43]),yoke*.83)
    opening = ((1-smooth(.056,.077,abs(x+.015+.13*(y-1.36))))*
              smooth(1.27,1.38,y)*front)
    coat = mix(coat,textile([119,112,96],[63,57,45]),opening*.75)
    zip = stripe(x-(.042-.11*(y-1.22)),.002,.003)*smooth(.99,1.06,y)*(1-smooth(1.325,1.40,y))*front
    coat = mix(coat,textile([91,72,51],[32,25,21]),zip)
    backstrip = stripe(y-(1.311+.12*x),.014,.006)*rear*(1-smooth(.115,.165,ax))
    coat = mix(coat,textile([112,81,44],[63,51,34]),backstrip)
    zip_pocket = stripe(y-(1.115-.55*(ax-.109)),.009,.004)*smooth(.085,.101,ax)*(1-smooth(.154,.165,ax))*front
    coat = mix(coat,textile([80,73,61],[71,65,51]),zip_pocket*.95)
    cuffs = stripe(y-.998,.019,.013)*smooth(.22,.28,ax)
    coat = mix(coat,textile([16,22,26],[15,17,20]),np.maximum(cuffs,hem*.95))
    pants = smooth(.12,.21,y)*(1-smooth(.884,.945,y))*(1-smooth(.185,.239,ax))
    result = mix(rgb,textile([25,28,34],[48,46,45]),pants)
    result = mix(result,textile([56,54,51],[40,38,36]),stripe(y-.018,.013,.008))
    result = mix(result,textile([24,27,29],[31,30,33]),smooth(.023,.043,y)*(1-smooth(.145,.185,y)))
    skin = smooth(.024,.09,(rgb[:,0]-rgb[:,2])/255.)
    exposed = smooth(.239,.30,ax)*(1-smooth(.924,.995,y))*skin
    result = mix(result,coat,cloth*(1-exposed))
    face_shape = face*smooth(.04,.14,(rgb[:,0]-rgb[:,2])/255.)
    result = mix(result,rgb*np.array([.98,.88,.83])+np.array([3,6,7]),face_shape*.57)
    result = mix(result,textile([17,14,15],[26,18,15])+sweep[:,None]*7,hair*.75)
    return np.clip(result,0,255).astype('uint8')


def cook(source, destination):
    meta, buf = read(source)
    prim = meta['meshes'][0]['primitives'][0]
    uv = assign(meta,buf,prim['attributes']['TEXCOORD_0']).copy()
    dst = assign(meta,buf,prim['attributes']['POSITION'])
    old = dst.copy()
    tris = assign(meta,buf,prim['indices']).reshape(-1,3).copy()
    view = meta['bufferViews'][meta['images'][0]['bufferView']]
    start = view.get('byteOffset',0)
    img = Image.open(io.BytesIO(buf[start:start+view['byteLength']])).convert('RGB')
    n = min(2048,img.width,img.height)
    rgb = np.asarray(img.resize((n,n),Image.Resampling.LANCZOS),dtype=np.float32)
    uvlog = np.clip(np.floor(uv*n).astype(int),0,n-1)
    dst[:] = sculpt(old,rgb[uvlog[:,1],uvlog[:,0]])
    glnorm = assign(meta,buf,prim['attributes']['NORMAL'])
    glnorm[:] = normals(dst,glnorm.copy(),tris)
    access = meta['accessors'][prim['attributes']['POSITION']]
    access['min'],access['max'] = dst.min(0).tolist(),dst.max(0).tolist()
    fields,mask = atlas(old,uv,tris,n)
    rgb[mask] = paint(fields[mask],rgb[mask])
    for _ in range(5):
        oldmask = mask.copy()
        for axis,delta in ((0,1),(0,-1),(1,1),(1,-1)):
            fill = ~mask & np.roll(oldmask,delta,axis=axis)
            rgb[fill] = np.roll(rgb,delta,axis=axis)[fill]
            mask |= fill
    png = io.BytesIO()
    Image.fromarray(rgb.astype('uint8')).save(png,format='PNG',compress_level=4)
    data = png.getvalue()
    buf.extend(bytes(-len(buf)%4))
    view_id = len(meta['bufferViews'])
    meta['bufferViews'].append(dict(buffer=0,byteOffset=len(buf),byteLength=len(data)))
    buf.extend(data)
    buf.extend(bytes(-len(buf)%4))
    meta['images'][0].update(name='T_KimLastTrain_Albedo',mimeType='image/png',bufferView=view_id)
    meta['buffers'][0]['byteLength']=len(buf)
    meta['meshes'][0]['name']=meta['nodes'][0]['name']='KimLastTrain'
    meta['materials'][0]['name']='MI_KimLastTrain'
    meta['materials'][0]['pbrMetallicRoughness']['roughnessFactor']=.94
    meta.pop('animations',None)
    doc=json.dumps(meta,separators=(',',':')).encode()
    doc+=b' '*(-len(doc)%4)
    Path(destination).write_bytes(struct.pack('<4sII',b'glTF',2,len(doc)+len(buf)+28)+
                                  struct.pack('<I4s',len(doc),b'JSON')+doc+
                                  struct.pack('<I4s',len(buf),b'BIN\0')+buf)
    print(f'NIGHT_SHIFT vertices={len(old)} triangles={len(tris)}')


if __name__=='__main__':
    cook(*sys.argv[1:])
