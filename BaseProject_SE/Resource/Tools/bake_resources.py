"""Bake authored GLB meshes/materials/skin clips to the existing quarter-view renderer.
Run with Python 3 + numpy + Pillow. Does not start or build the game.
"""
import argparse, io, json, math, struct, hashlib
from pathlib import Path
import numpy as np
from PIL import Image

parser=argparse.ArgumentParser()
parser.add_argument('--source',type=Path,required=True)
parser.add_argument('--output',type=Path,required=True)
args=parser.parse_args();args.output.mkdir(parents=True,exist_ok=True)
SIZE=192; SS=2; ANCHOR=np.array([96,144])*SS
records=[];atlas=Image.new('RGBA',(4096,2048));manifest={'format':1,'source':'Resource/Blender GLB','assets':{}}

def matrix(t,r,s):
 x,y,z,w=r;r=np.array([[1-2*(y*y+z*z),2*(x*y-z*w),2*(x*z+y*w)], [2*(x*y+z*w),1-2*(x*x+z*z),2*(y*z-x*w)],[2*(x*z-y*w),2*(y*z+x*w),1-2*(x*x+y*y)]])
 m=np.eye(4);m[:3,:3]=r@np.diag(s);m[:3,3]=t;return m

class Glb:
 def __init__(self,name):
  self.path=next(args.source.rglob(name+'.glb'));b=self.path.read_bytes();n=struct.unpack_from('<I',b,12)[0];self.g=json.loads(b[20:20+n]);self.bin=b[28+n:];self.data={};self.images=[]
  for im in self.g.get('images',[]):
   v=self.g['bufferViews'][im['bufferView']];off=v.get('byteOffset',0);self.images.append(np.asarray(Image.open(io.BytesIO(self.bin[off:off+v['byteLength']])).convert('RGBA'),dtype=np.float64)/255)
  for image in self.images:
   image[...,:3]=np.where(image[...,:3]<=.04045,image[...,:3]/12.92,((image[...,:3]+.055)/1.055)**2.4)
  self.anim={a['name']:a for a in self.g.get('animations',[])}
  self.parent={child:i for i,n in enumerate(self.g['nodes']) for child in n.get('children',[])}
 def accessor(self,i):
  if i in self.data:return self.data[i]
  a=self.g['accessors'][i];v=self.g['bufferViews'][a['bufferView']];dtype={5126:'<f4',5125:'<u4',5123:'<u2',5121:'u1'}[a['componentType']];n={'SCALAR':1,'VEC2':2,'VEC3':3,'VEC4':4,'MAT4':16}[a['type']];step=np.dtype(dtype).itemsize
  result=np.ndarray((a['count'],n),dtype=dtype,buffer=self.bin,offset=v.get('byteOffset',0)+a.get('byteOffset',0),strides=(v.get('byteStride',n*step),step)).astype(np.float64)
  if a.get('normalized') and a['componentType']!=5126:result/=np.iinfo(np.dtype(dtype)).max
  self.data[i]=result;return result
 def geometry(self,select,clip,phase):
  trs=[[np.array(n.get('translation',[0,0,0]),float),np.array(n.get('rotation',[0,0,0,1]),float),np.array(n.get('scale',[1,1,1]),float)] for n in self.g['nodes']]
  action=next((a for key,a in self.anim.items() if key.endswith('_'+clip)),None)
  if action:
   duration=max(float(self.accessor(s['input'])[-1,0]) for s in action['samplers']);time=phase*duration
   for channel in action['channels']:
    sampler=action['samplers'][channel['sampler']];times=self.accessor(sampler['input'])[:,0];values=self.accessor(sampler['output']);j=max(0,min(len(times)-1,int(np.searchsorted(times,time,side='right')-1)));k=min(j+1,len(times)-1)
    factor=0 if sampler.get('interpolation')=='STEP' or times[k]==times[j] else (time-times[j])/(times[k]-times[j]);a=values[j];b=values[k];path=channel['target']['path']
    if path=='rotation':
     dot=np.dot(a,b)
     if dot<0:b=-b;dot=-dot
     if dot<.9995:
      theta=math.acos(np.clip(dot,-1,1));value=(math.sin((1-factor)*theta)*a+math.sin(factor*theta)*b)/math.sin(theta)
     else:value=a*(1-factor)+b*factor
     value/=np.linalg.norm(value)
    else:value=a*(1-factor)+b*factor
    if path in ('translation','rotation','scale'):trs[channel['target']['node']][('translation','rotation','scale').index(path)]=value
  worlds={}
  def world(i):
   if i not in worlds:
    n=self.g['nodes'][i];local=np.array(n['matrix']).reshape(4,4).T if 'matrix'in n else matrix(*trs[i]);worlds[i]=world(self.parent[i])@local if i in self.parent else local
   return worlds[i]
  parts=[]
  for i,node in enumerate(self.g['nodes']):
   if 'mesh' not in node or not select(node['name']):continue
   for prim in self.g['meshes'][node['mesh']]['primitives']:
    at=prim['attributes'];pos=self.accessor(at['POSITION']);v=np.column_stack([pos,np.ones(len(pos))]);m=world(i)
    if 'skin'in node and 'JOINTS_0'in at:
     skin=self.g['skins'][node['skin']];inverse=self.accessor(skin['inverseBindMatrices']).reshape(-1,4,4).transpose(0,2,1);matrices=np.stack([world(j)@inverse[k] for k,j in enumerate(skin['joints'])]);joints=self.accessor(at['JOINTS_0']).astype(int);weights=self.accessor(at['WEIGHTS_0']);v=np.einsum('vk,vkij,vj->vi',weights,matrices[joints],v)
    else:v=v@m.T
    uv=self.accessor(at['TEXCOORD_0']) if 'TEXCOORD_0'in at else np.zeros((len(pos),2));tri=self.accessor(prim['indices']).astype(int).ravel().reshape(-1,3)
    mat=self.g['materials'][prim.get('material',0)].get('pbrMetallicRoughness',{});factor=np.array(mat.get('baseColorFactor',[1,1,1,1]));texture=self.images[self.g['textures'][mat['baseColorTexture']['index']]['source']] if 'baseColorTexture'in mat else None
    parts.append((v[:,:3],uv,tri,factor,texture))
  return parts

def draw(parts,origin,angle,scale,tint=(1,1,1)):
 n=SIZE*SS;image=np.zeros((n,n,4),np.float64);depth=np.full((n,n),-1e20);c,s=math.cos(angle),math.sin(angle);rot=np.array([[c,0,s],[0,1,0],[-s,0,c]])
 for vertices,uv,tri,factor,texture in parts:
  v=(vertices-origin)@rot.T*scale
  projected=np.column_stack([(v[:,0]-v[:,2])*28,(v[:,0]+v[:,2])*15-v[:,1]*40])*SS+ANCHOR
  z=v[:,0]+v[:,2]+v[:,1]*.75
  for indices in tri:
   p=projected[indices];x0=max(0,int(np.floor(p[:,0].min())));x1=min(n-1,int(np.ceil(p[:,0].max())));y0=max(0,int(np.floor(p[:,1].min())));y1=min(n-1,int(np.ceil(p[:,1].max())))
   if x1<x0 or y1<y0:continue
   den=(p[1,1]-p[2,1])*(p[0,0]-p[2,0])+(p[2,0]-p[1,0])*(p[0,1]-p[2,1])
   if abs(den)<1e-7:continue
   yy,xx=np.mgrid[y0:y1+1,x0:x1+1];xx=xx+.5;yy=yy+.5
   a=((p[1,1]-p[2,1])*(xx-p[2,0])+(p[2,0]-p[1,0])*(yy-p[2,1]))/den;b=((p[2,1]-p[0,1])*(xx-p[2,0])+(p[0,0]-p[2,0])*(yy-p[2,1]))/den;d=1-a-b
   zz=a*z[indices[0]]+b*z[indices[1]]+d*z[indices[2]];mask=(a>=0)&(b>=0)&(d>=0)&(zz>depth[y0:y1+1,x0:x1+1])
   if not mask.any():continue
   normal=np.cross(v[indices[1]]-v[indices[0]],v[indices[2]]-v[indices[0]]);normal/=max(np.linalg.norm(normal),1e-8);light=.48+.52*max(0,np.dot(normal,np.array([-.35,.82,.45])))
   color=np.ones((*mask.shape,4))*factor
   if texture is not None:
    tex=a[...,None]*uv[indices[0]]+b[...,None]*uv[indices[1]]+d[...,None]*uv[indices[2]];tx=(np.mod(tex[...,0],1)*(texture.shape[1]-1)).astype(int);ty=(np.mod(tex[...,1],1)*(texture.shape[0]-1)).astype(int);color*=texture[ty,tx]
   color[...,:3]*=light*np.array(tint);mask &= color[...,3]>.05
   image[y0:y1+1,x0:x1+1][mask]=color[mask];depth[y0:y1+1,x0:x1+1][mask]=zz[mask]
 image[...,:3]=np.where(image[...,:3]<=.0031308,image[...,:3]*12.92,1.055*np.maximum(image[...,:3],0)**(1/2.4)-.055)
 return Image.fromarray(np.uint8(np.clip(image,0,1)*255)).resize((SIZE,SIZE),Image.Resampling.LANCZOS)

def bake(name,source,select,scale,frames,angles,tint=(1,1,1)):
 asset=Glb(source);reference=asset.geometry(select,'Idle',0);allv=np.concatenate([x[0] for x in reference]);origin=(allv.min(axis=0)+allv.max(axis=0))*.5;origin[1]=allv[:,1].min();start=len(records)
 for angle in angles:
  for clip,phase in frames:
   im=draw(asset.geometry(select,clip,phase),origin,angle,scale,tint);box=im.getbbox()
   if not box:raise RuntimeError('Empty mesh projection: '+name)
   if box[0]<2 or box[1]<2 or box[2]>SIZE-2 or box[3]>SIZE-2:raise RuntimeError('Clipped projection: '+name+' '+str(box))
   x,y=(len(records)%21)*SIZE,(len(records)//21)*SIZE;atlas.paste(im,(x,y));left,top,right,bottom=box
   records.append((x+left,y+top,right-left,bottom-top,float(left-96),float(top-144),float(right-left),float(bottom-top)))
 im.save(args.output/(name+'-preview.png'))
 manifest['assets'][name]={'first':start,'count':len(records)-start,'source':str(asset.path.relative_to(args.source))}
 print(name,start,len(records)-start,flush=True)

human=[('Idle',i/2) for i in range(2)]+[('Walk',i/8) for i in range(8)]+[('Attack',i/4) for i in range(4)]+[('Run',i/4) for i in range(4)]
animal=human[:14]
bake('human','Humanoid_Scavenger',lambda n:not any(x in n for x in ['Oxygen','OrangePatch','ChestPlate']),1,human,[math.pi/4,-math.pi/4,3*math.pi/4,5*math.pi/4])
for name,source in [('cat','Feline_Ashstalker'),('canine','Canine_Scraprunner'),('deer','Cervid_Dustgrazer')]:bake(name,source,lambda n:True,1,animal,[3*math.pi/4,-math.pi/4])
bake('tree','Nature_Ashland_Kit',lambda n:n.startswith('Tree_'),1,[('Wind_Gentle',i/4) for i in range(4)],[0])
for i in range(4):bake('rock'+str(i),'Nature_Ashland_Kit',lambda n,i=i:n=='Rock_'+str(i),1,[('Idle',0)],[0])
bake('chest','Props_Survival_Kit',lambda n:n.startswith(('Chest_','Lid_')),1,[('Idle',0)],[0])
for i,tint in enumerate([(1,1,1),(1.05,.92,.78),(.82,.95,.82),(.88,.9,1)]):bake('shelter'+str(i),'Shelter_Modular_Salvage',lambda n:not n.startswith(('Warning','Roof_Rib')), .5,[('Idle',0)],[0],tint)
bake('table','Props_Survival_Kit',lambda n:n.startswith('Table_'),1,[('Idle',0)],[0])
bake('stool','Props_Survival_Kit',lambda n:n.startswith('Stool_'),1,[('Idle',0)],[0])
for i in range(4):bake('grass'+str(i),'Nature_Ashland_Kit',lambda n:n.startswith('Grass_'),1,[('Wind_Gentle',i/4)],[0])
assert len(records)==175
with (args.output/'world-atlas.bin').open('wb') as f:
 f.write(struct.pack('<IIII',0x31544152,4096,2048,len(records)))
 for record in records:f.write(struct.pack('<IIIIffff',*record))
 f.write(atlas.tobytes())
atlas.save(args.output/'world-atlas.png')
terrain=Image.new('RGBA',(1024,128))
for i,name in enumerate(['grass','soil','stone','wood','leaf','bark','cloth_sand','leather']):terrain.paste(Image.open(args.source/'Textures'/(name+'_basecolor.png')).convert('RGBA').resize((128,128)),(i*128,0))
(args.output/'terrain.rgba').write_bytes(terrain.tobytes())
manifest['sha256']={str(f.relative_to(args.source)):hashlib.sha256(f.read_bytes()).hexdigest() for f in args.source.rglob('*.glb')}
(args.output/'manifest.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf-8')
print('BAKE_COMPLETE',len(records),flush=True)
