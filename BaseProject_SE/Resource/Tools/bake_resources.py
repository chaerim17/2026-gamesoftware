"""Bake authored GLB meshes/materials/skin clips to the existing quarter-view renderer.
Run with Python 3 + numpy + Pillow. Does not start or build the game.
"""
import argparse, io, json, math, struct, hashlib
from pathlib import Path
import numpy as np
from PIL import Image
from atlas_codec import MAGIC, RAW_MAGIC, encode_pixels, decode_pixels

parser=argparse.ArgumentParser()
parser.add_argument('--source',type=Path,required=True)
parser.add_argument('--output',type=Path,required=True)
parser.add_argument('--reuse-base',action='store_true',help='Reuse validated base atlas frames; rebake story props only')
parser.add_argument('--only-sword',action='store_true',help='Rebake sword sprites and timing; preserve validated existing sprite groups')
args=parser.parse_args();args.output.mkdir(parents=True,exist_ok=True)
if args.only_sword:args.reuse_base=True
ATLAS_W=8192; ATLAS_H=8192
SIZE=192; SS=2; ANCHOR=np.array([96,144])*SS
records=[];atlas=Image.new('RGBA',(ATLAS_W,ATLAS_H));manifest={'format':3,'source':'Resource/Blender GLB','assets':{}}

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
  action=None if clip is None else next((a for key,a in self.anim.items() if key==clip or key.endswith('_'+clip)),None)
  if clip is not None and action is None: raise RuntimeError(f'Missing clip {clip} in {self.path.name}')
  if action:
   duration=max(float(self.accessor(s['input'])[-1,0]) for s in action['samplers']);begin=min(float(self.accessor(s['input'])[0,0]) for s in action['samplers']);time=begin+phase*(duration-begin)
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
  self.worlds={i:world(i).copy() for i in range(len(self.g['nodes']))}
  return parts


class GuardGlb(Glb):
 def __init__(self):
  super().__init__('Player_Spear')
  self.bones={n['name']:i for i,n in enumerate(self.g['nodes'])}
  Glb.geometry(self,lambda n:n=='Body_Torso',None,0)
  self.bind={k:v.copy() for k,v in self.worlds.items()}
  self.reference=Glb.geometry(self,lambda n:n=='Body_Torso',None,0)
  self.gear=Glb('Village_Guard_Equipment');self.gearparts=[]
  for module,bone in [('Guard_Spear','hand.R'),('Guard_Shield','hand.L'),('Guard_Helmet','head'),('Guard_Leather_Vest','chest')]:
   root=next(i for i,n in enumerate(self.gear.g['nodes']) if n.get('name')==module);chosen=set()
   def descend(i):
    chosen.add(self.gear.g['nodes'][i]['name'])
    for child in self.gear.g['nodes'][i].get('children',[]):descend(child)
   descend(root);origin=np.array(self.gear.g['nodes'][root].get('translation',[0,0,0]))
   for v,uv,tri,factor,tex in self.gear.geometry(lambda n:n in chosen,None,0):
    v=v-origin
    if module!='Guard_Leather_Vest':v=v+self.bind[self.bones[bone]][:3,3]+([0,.04,0] if module=='Guard_Helmet' else [0,0,0])
    self.gearparts.append((module,bone,v,uv,tri,factor,tex))
 def geometry(self,select,clip,phase):
  parts=Glb.geometry(self,lambda n:select(n) and n!='Spear_Weapon' and n!='Leather_Jerkin' and not n.startswith(('Hair_','Jerkin_Lace')),clip,phase)
  pose={k:v.copy() for k,v in self.worlds.items()}
  torso=Glb.geometry(self,lambda n:n=='Body_Torso',clip,phase)
  reference=np.concatenate([p[0] for p in self.reference]);delta=np.concatenate([p[0] for p in torso])-reference
  for module,bone,v,uv,tri,factor,tex in self.gearparts:
   if module=='Guard_Leather_Vest':
    distance=np.linalg.norm(v[:,None,:]-reference[None,:,:],axis=2);nearest=np.argsort(distance,axis=1)[:,:3];weight=1/np.maximum(np.take_along_axis(distance,nearest,axis=1),.001);weight/=weight.sum(axis=1,keepdims=True);posed=v+(delta[nearest]*weight[:,:,None]).sum(axis=1)
   else:
    transform=pose[self.bones[bone]]@np.linalg.inv(self.bind[self.bones[bone]]);posed=(np.column_stack([v,np.ones(len(v))])@transform.T)[:,:3]
   parts.append((posed,uv,tri,factor,tex))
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

def bake(name,source,select,scale,frames,angles,tint=(1,1,1),max_width=None,body_anchor=False,fixed_origin=None,modules=None,rotations=None,asset_override=None,tile_origin=None,tile_columns=None):
 # Density tiles may occupy transparent margins of old sword tiles; regenerate after the sword changes.
 if args.only_sword and name!='PlayerSword' and not name.startswith(('Density','Trade','Outskirts','CaveEntranceDetail')):
  item=previous['assets'][name]
  if item['first']!=len(records) or item['count']!=len(frames)*len(angles):
   raise RuntimeError('Sprite layout changed; run a full bake: '+name)
  records.extend(struct.unpack_from('<IIIIffff',raw,24+i*32) for i in range(item['first'],item['first']+item['count']))
  manifest['assets'][name]=item
  return
 asset=asset_override or Glb(source)
 for node in asset.g['nodes']:
  if node.get('name') in (rotations or {}):
   angle=math.radians(rotations[node['name']])/2
   # Authored hinge nodes have identity rotation; opening is a bake pose, not a GLB edit.
   assert 'rotation' not in node and 'matrix' not in node
   node['rotation']=[0,math.sin(angle),0,math.cos(angle)]
 if modules:
  roots=[i for i,n in enumerate(asset.g['nodes']) if n.get('name') in modules]
  if len(roots)!=len(modules):raise RuntimeError('Missing village module: '+source+' '+str(modules))
  chosen=set()
  def descend(i):
   chosen.add(asset.g['nodes'][i].get('name',''))
   for child in asset.g['nodes'][i].get('children',[]):descend(child)
  for root in roots:descend(root)
  select=lambda n:n in chosen
  def node_world(i):
   n=asset.g['nodes'][i];local=np.array(n['matrix']).reshape(4,4).T if 'matrix' in n else matrix(n.get('translation',[0,0,0]),n.get('rotation',[0,0,0,1]),n.get('scale',[1,1,1]))
   return node_world(asset.parent[i])@local if i in asset.parent else local
  fixed_origin=node_world(roots[0])[:3,3]
 reference=asset.geometry((lambda n:select(n) and not n.endswith('_Weapon')) if body_anchor else select,frames[0][0],0);allv=np.concatenate([x[0] for x in reference]);origin=(allv.min(axis=0)+allv.max(axis=0))*.5;origin[1]=allv[:,1].min();origin=np.array(fixed_origin,float) if fixed_origin is not None else origin;start=len(records)
 poses={(clip,phase):asset.geometry(select,clip,phase) for clip,phase in frames}
 fit=1.0
 for angle in angles:
  c,s=math.cos(angle),math.sin(angle);rot=np.array([[c,0,s],[0,1,0],[-s,0,c]])
  for parts in poses.values():
   verts=np.concatenate([part[0] for part in parts]);v=(verts-origin)@rot.T*scale
   xy=np.column_stack([(v[:,0]-v[:,2])*28,(v[:,0]+v[:,2])*15-v[:,1]*40])
   if max_width is not None:fit=min(fit,max_width/max(float(np.ptp(xy[:,0])),1e-6))
   for axis,anchor in [(0,SIZE/2),(1,SIZE*.75)]:
    lo,hi=xy[:,axis].min(),xy[:,axis].max()
    if lo<0:fit=min(fit,(anchor-(8 if fixed_origin is not None else 4))/(-lo))
    if hi>0:fit=min(fit,(SIZE-anchor-(8 if fixed_origin is not None else 4))/hi)
 scale*=fit
 for angle in angles:
  for clip,phase in frames:
   im=draw(poses[(clip,phase)],origin,angle,scale,tint);box=im.getbbox()
   if not box:raise RuntimeError('Empty mesh projection: '+name)
   if box[0]<2 or box[1]<2 or box[2]>SIZE-2 or box[3]>SIZE-2:raise RuntimeError('Clipped projection: '+name+' '+str(box))
   if tile_origin is None:x,y=(len(records)%21)*SIZE,(len(records)//21)*SIZE
   else:
    index=len(records)-start;columns=tile_columns or ATLAS_W//SIZE;x=tile_origin[0]+index%columns*SIZE;y=tile_origin[1]+index//columns*SIZE
   atlas.paste(im,(x,y));left,top,right,bottom=box
   records.append((x+left,y+top,right-left,bottom-top,float(left-SIZE/2),float(top-SIZE*.75),float(right-left),float(bottom-top)))
 im.save(args.output/(name+'-preview.png'))
 manifest['assets'][name]={'first':start,'count':len(records)-start,'source':str(asset.path.relative_to(args.source)), 'render_scale':scale, 'bounds':[(allv.min(axis=0)-origin).tolist(),(allv.max(axis=0)-origin).tolist()], 'frames':[{'clip':c,'phase':f} for c,f in frames], 'origin':origin.tolist()}
 print(name,start,len(records)-start,flush=True)

human=[('Idle',i/2) for i in range(2)]+[('Walk',i/8) for i in range(8)]+[('Attack',i/4) for i in range(4)]+[('Run',i/4) for i in range(4)]
animal=human[:14]
if args.reuse_base:
 previous=json.loads((args.output/'manifest.json').read_text(encoding='utf-8'))
 base_assets={name:item for name,item in previous['assets'].items() if item['first']<177}
 for item in base_assets.values():
  source=item['source']
  if hashlib.sha256((args.source/source).read_bytes()).hexdigest()!=previous['sha256'][source]:
   raise RuntimeError('Base source changed; run a full bake: '+source)
 raw=(args.output/'world-atlas.bin').read_bytes()
 magic,w,h,count,_=struct.unpack_from('<IIIIQ',raw)
 if magic not in (RAW_MAGIC,MAGIC) or w!=ATLAS_W or h not in (2048,4096,6144,7680,8192,ATLAS_H) or count<177 or len(raw)<24+count*32:
  raise RuntimeError('Invalid base atlas; run a full bake')
 records.extend(struct.unpack_from('<IIIIffff',raw,24+i*32) for i in range(177))
 pixel_data=raw[24+count*32:]
 if magic==MAGIC:pixel_data=decode_pixels(pixel_data,w*h)
 if len(pixel_data)!=w*h*4:raise RuntimeError('Invalid atlas pixel length')
 atlas.paste(Image.frombytes('RGBA',(w,h),pixel_data),(0,0))
 manifest['assets'].update(base_assets)
 if args.only_sword:
  allowed={'Combat/Player_Sword.glb','Combat/combat_manifest.json','Combat/sword_attack_report.json'}
  for source,digest in previous['sha256'].items():
   if source.replace('\\','/') not in allowed and hashlib.sha256((args.source/source).read_bytes()).hexdigest()!=digest:
    raise RuntimeError('Unrelated source changed; run a full bake: '+source)
else:
 bake('human','Humanoid_TribalWarrior',lambda n:True,1,human,[math.pi/4,-math.pi/4,3*math.pi/4,5*math.pi/4])
 for name,source in [('cat','Feline_Wildcat'),('canine','Canine_WildDog'),('deer','Cervid_ForestDeer')]:bake(name,source,lambda n:True,1,animal,[3*math.pi/4,-math.pi/4])
 bake('tree','Nature_Wilderness_Kit',lambda n:n.startswith(('Tree_','Canopy_','Crown_Twig_','Visible_Root_')),1,[('Wind_Gentle',i/4) for i in range(4)],[0])
 for i in range(4):bake('rock'+str(i),'Nature_Wilderness_Kit',lambda n,i=i:n=='Rock_'+str(i),1,[('Idle',0)],[0])
 bake('chest','Props_Hearth_Travel',lambda n:n.startswith(('Chest_','Lid_','Forged_Chest_')),1,[('Idle',0)],[0])
 for i,tint in enumerate([(1,1,1),(1.05,.92,.78),(.82,.95,.82),(.88,.9,1)]):bake('shelter'+str(i),'Dwelling_Timber_Thatch',lambda n:not n.startswith(('Warning','Roof_Rib')), .5,[('Idle',0)],[0],tint)
 bake('table','Props_Hearth_Travel',lambda n:n.startswith('Table_'),1,[('Idle',0)],[0])
 bake('stool','Props_Hearth_Travel',lambda n:n.startswith('Stool_'),1,[('Idle',0)],[0])
 for i in range(4):bake('grass'+str(i),'Nature_Wilderness_Kit',lambda n:n.startswith('Grass_'),1,[('Wind_Gentle',i/4)],[0])
 bake('tent','Camp_Tent_Cloth',lambda n:True,.45,[('Idle',0)],[0])
 bake('hearth','Props_Hearth_Travel',lambda n:n.startswith('Hearth_') and not n.startswith('Hearth_Flame_'),1,[('Idle',0)],[0])
assert len(records)==177
story_props=[
 ('StoryHearth','Story_Extinguished_Hearth',64),
 ('StoryBaggage','Story_Abandoned_Baggage',64),
 ('StoryMarker','Story_Message_Marker',64),
 ('StorySatchel','Story_Messenger_Satchel',64),
 ('StorySupplies','Story_Supply_Bundle',64),
 ('StoryCampsite','Story_Abandoned_Campsite',80),
 ('StoryBrazier','Story_Ember_Brazier',64),
 ('StoryBurnedHouse','Story_Burned_House',112),
 ('StoryFenceCart','Story_Broken_Fence_Cart',64),
 ('StoryTent','Story_Refugee_Tent',112),
]
for name,source,width in story_props:
 angle=math.pi/4 if name=='StoryTent' else 0
 bake(name,source,lambda n:True,1,[('Idle',0)],[angle],max_width=width)
assert len(records)==177+len(story_props)
combat=json.loads((args.source/'Combat/combat_manifest.json').read_text(encoding='utf-8-sig'))
combat_names=[]
combat_inputs=[args.source/'Combat/combat_manifest.json']+[args.source/'Combat'/('Player_'+w+'.glb') for w in ('Sword','Spear')]+list((args.source/'Combat/Icons').glob('*.png'))
reuse_combat=args.reuse_base and all(previous.get('sha256',{}).get(str(f.relative_to(args.source)))==hashlib.sha256(f.read_bytes()).hexdigest() for f in combat_inputs)
def reuse_sprite_group(name):
 if not reuse_combat or name not in previous['assets']:return False
 item=previous['assets'][name]
 if item['first']!=len(records):return False
 records.extend(struct.unpack_from('<IIIIffff',raw,24+i*32) for i in range(item['first'],item['first']+item['count']))
 manifest['assets'][name]=item
 print(name,'cached',item['count'],flush=True)
 return True
for weapon in ('Sword','Spear'):
 attack=next(c for c in combat['clips'] if c['name']==weapon+'_Attack')
 attack_phases=[(f-attack['frames'][0])/(attack['frames'][1]-attack['frames'][0]) for f in attack['bake_frames']] if 'bake_frames' in attack else [i/7 for i in range(8)]
 if len(attack_phases)!=8 or attack_phases[0]!=0 or attack_phases[-1]!=1 or any(a>=b for a,b in zip(attack_phases,attack_phases[1:])):raise RuntimeError('Expected eight ordered attack samples including endpoints')
 frames=[(weapon+'_Idle',i/2) for i in range(2)]+[(weapon+'_Walk',i/8) for i in range(8)]+[(weapon+'_Attack',p) for p in attack_phases]+[(weapon+'_Run',i/4) for i in range(4)]
 name='Player'+weapon;combat_names.append(name)
 if not reuse_sprite_group(name):
  bake(name,'Player_'+weapon,lambda n:True,1,frames,[math.pi/4,-math.pi/4,3*math.pi/4,5*math.pi/4],body_anchor=True)
 name='Icon'+weapon;combat_names.append(name)
 if reuse_sprite_group(name):continue
 icon=Image.open(args.source/'Combat/Icons'/(weapon+'_256.png')).convert('RGBA').resize((SIZE,SIZE),Image.Resampling.LANCZOS)
 x,y=(len(records)%21)*SIZE,(len(records)//21)*SIZE;atlas.paste(icon,(x,y));records.append((x,y,SIZE,SIZE,0.,0.,float(SIZE),float(SIZE)))
 manifest['assets'][name]={'first':len(records)-1,'count':1,'source':'Combat/Icons/'+weapon+'_256.png'}
for weapon in ('Sword','Spear'):
 name='Ground'+weapon;combat_names.append(name)
 bake(name,'Weapon_Ground_Pickups',lambda n,w=weapon:n==w+'_Weapon',1,[(None,0)],[0],max_width=72)
tower_meta=json.loads((args.source/'Watchtower/watchtower_manifest.json').read_text(encoding='utf-8-sig'))
bake('Watchtower','Watchtower_Ruined',lambda n:True,1,[(None,0)],[0],fixed_origin=[0,0,0])
combat_names.append('Watchtower')
bake('ClimbPlayer','Climb_Player',lambda n:True,1,[('HUM_Ladder_Climb',i/8) for i in range(8)],[0],fixed_origin=[0,0,0])
combat_names.append('ClimbPlayer')
village_assets=json.loads((Path(__file__).parent/'village_assets.json').read_text(encoding='utf-8'))
for item in village_assets:
 if item.get('life') or item.get('lifePart'):continue
 bake(item['name'],item['source'],lambda n:True,1,[(None,0)],[math.radians(a) for a in item['angles']],fixed_origin=[0,0,0],modules=item['modules'],rotations=item.get('rotations'))
guard_frames=[('Spear_Idle',i/2) for i in range(2)]+[('Spear_Walk',i/8) for i in range(8)]+[('Spear_Attack',i/7) for i in range(8)]+[('Spear_Run',i/4) for i in range(4)]
bake('VillageGuard','Player_Spear',lambda n:True,1,guard_frames,[math.pi/4,-math.pi/4,3*math.pi/4,5*math.pi/4],fixed_origin=[0,0,0],asset_override=GuardGlb())
combat_names.append('VillageGuard')
life_colliders=[];life_anchors=[];life_sets=[];life_drawings=[]
for item in village_assets:
 if not item.get('life'):continue
 bake(item['name'],item['source'],lambda n:True,1,[(None,0)],[math.radians(a) for a in item['angles']],fixed_origin=[0,0,0],modules=item['modules'],rotations=item.get('rotations'))
 asset=Glb(item['source']);origin=np.array(manifest['assets'][item['name']]['origin']);chosen=set()
 for node in asset.g['nodes']:
  if node.get('name') in item.get('rotations',{}):
   angle=math.radians(item['rotations'][node['name']])/2;node['rotation']=[0,math.sin(angle),0,math.cos(angle)]
 def descend_life(i):
  chosen.add(asset.g['nodes'][i].get('name',''))
  for child in asset.g['nodes'][i].get('children',[]):descend_life(child)
 for i,node in enumerate(asset.g['nodes']):
  if node.get('name') in item['modules']:descend_life(i)
 first_c=len(life_colliders);first_a=len(life_anchors);first_d=len(life_drawings)
 for vertices,uv,tri,factor,tex in asset.geometry(lambda n:n in chosen,None,0):
  lo=vertices.min(axis=0)-origin;hi=vertices.max(axis=0)-origin
  if lo[1]<.65 and hi[1]>.18:
   life_colliders.append([(lo[0]+hi[0])/2,(lo[2]+hi[2])/2,(hi[0]-lo[0])/2,(hi[2]-lo[2])/2])
 bounds=manifest['assets'][item['name']]['bounds']
 for i,node in enumerate(asset.g['nodes']):
  extras=node.get('extras',{})
  if not extras.get('npc_anchor') or extras.get('activity')=='sit':continue
  point=asset.worlds[i][:3,3]-origin
  if point[0]<bounds[0][0]-1.5 or point[0]>bounds[1][0]+1.5 or point[2]<bounds[0][2]-1.5 or point[2]>bounds[1][2]+1.5:continue
  life_anchors.append((point[0],point[2],extras.get('activity','entrance')))
 for part in village_assets:
  if not part.get('lifePart') or part['source']!=item['source']:continue
  root=next(i for i,n in enumerate(asset.g['nodes']) if n.get('name')==part['modules'][0])
  if asset.g['nodes'][root]['name'] not in chosen:continue
  position=asset.worlds[root][:3,3]-origin
  life_drawings.append((village_assets.index(part),position[0],position[2],position[1]))
 life_sets.append((village_assets.index(item),first_c,len(life_colliders)-first_c,first_a,len(life_anchors)-first_a,first_d,len(life_drawings)-first_d))
for item in village_assets:
 if item.get('lifePart'):
  bake(item['name'],item['source'],lambda n:True,1,[(None,0)],[0],fixed_origin=[0,0,0],modules=item['modules'],rotations=item.get('rotations'))
life_header='#pragma once\n// Generated from LifeSets GLB modules and NPC anchors.\nnamespace VillageLifeLayout {\nstruct Collision { float x,y,halfX,halfY; };\nstruct Anchor { float x,y; const char* activity; };\nstruct Drawing { unsigned asset; float x,y,height; };\nstruct Set { unsigned asset,firstCollision,collisionCount,firstAnchor,anchorCount,firstDrawing,drawingCount; };\n'
life_header+='constexpr Collision Collisions[]={'+','.join('{'+','.join(f'{float(n):.8f}f' for n in row)+'}' for row in life_colliders)+'};\n'
life_header+='constexpr Anchor Anchors[]={'+','.join('{'+f'{float(x):.8f}f,{float(y):.8f}f,'+json.dumps(activity)+'}' for x,y,activity in life_anchors)+'};\n'
life_header+='constexpr Drawing Drawings[]={'+','.join('{'+f'{asset},{float(x):.8f}f,{float(y):.8f}f,{float(height):.8f}f'+'}' for asset,x,y,height in life_drawings)+'};\n'
life_header+='constexpr Set Sets[]={'+','.join('{'+','.join(str(n) for n in row)+'}' for row in life_sets)+'};\n}\n'
(args.output/'VillageLifeLayout.h').write_text(life_header,encoding='utf-8')
assert len(records)<=21*(7680//SIZE)
survivor_meta=json.loads((args.source/'Survivor/animation_manifest.json').read_text(encoding='utf-8-sig'))
survivor_clips={c['name']:c for c in survivor_meta['clips']}
survivor_frames=[('SURV_Injured_Idle',i/4) for i in range(4)]+[('SURV_Injured_Limp',i/8) for i in range(8)]+[('SURV_Recovery_Idle',i/4) for i in range(4)]
SIZE=128;ANCHOR=np.array([64,96])*SS
bake('InjuredSurvivor','Injured_Survivor',lambda n:True,1,survivor_frames,[math.pi/4,-math.pi/4,3*math.pi/4,5*math.pi/4],fixed_origin=[0,0,0],tile_origin=(0,7680),tile_columns=32)
from checkpoint_assets import bake_checkpoint
bake_checkpoint(globals())
from community_assets import bake_community
bake_community(globals())
from survey_assets import bake_survey
bake_survey(globals())
from preparation_assets import bake_preparation
bake_preparation(globals())
from council_assets import bake_council
bake_council(globals())
from convoy_assets import bake_convoy
bake_convoy(globals())
from finale_assets import bake_finale
bake_finale(globals())
from settled_assets import bake_settled
bake_settled(globals())
from wildlife_assets import bake_wildlife
bake_wildlife(globals())
from border_post_assets import bake_border_post
bake_border_post(globals())
from bandit_camp_assets import bake_bandit_camp
bake_bandit_camp(globals())
from patrol_route_assets import bake_patrol_routes
bake_patrol_routes(globals())
from fortress_assets import bake_fortress
bake_fortress(globals())
from leader_assets import bake_leader
bake_leader(globals())
from fortress_reward_assets import bake_fortress_rewards
bake_fortress_rewards(globals())
from village_density_assets import bake_village_density
bake_village_density(globals())
from trade_route_assets import bake_trade_route
bake_trade_route(globals())
from outskirts_assets import bake_outskirts
bake_outskirts(globals())
from cave_entrance_assets import bake_cave_entrance
bake_cave_entrance(globals())
SIZE=192;ANCHOR=np.array([96,144])*SS
combat_names.append('InjuredSurvivor')
assert all(r[0]+r[2]<=ATLAS_W and r[1]+r[3]<=ATLAS_H for r in records)
input_files=list(args.source.rglob('*.glb'))+list((args.source/'Combat').glob('*.json'))+list((args.source/'Combat/Icons').glob('*.png'))+list((args.source/'Watchtower').glob('*.json'))+list((args.source/'Villages').rglob('*.json'))+list((args.source/'Survivor').glob('*.json'))+list((args.source/'Checkpoint').glob('*.json'))+list((args.source/'RefugeeCommunity').glob('*.json'))+list((args.source/'TrailEncounter').glob('*.json'))+list((args.source/'SettlementSurvey').glob('*.json'))+list((args.source/'DeparturePreparation').glob('*.json'))+list((args.source/'SettlementCouncil').glob('*.json'))+list((args.source/'ConvoyArrival').glob('*.json'))+list((args.source/'SettlementFire').glob('*.json'))+list((args.source/'SettledLife').glob('*.json'))+list((args.source/'WildlifeCave').glob('*.json'))+list((args.source/'WildlifeCave').glob('*.csv'))+list((args.source/'RuinedBorderPost').glob('*.json'))+list((args.source/'BanditCamp').glob('*.json'))+list((args.source/'BanditCamp').glob('*.csv'))+list((args.source/'PatrolRouteProps').glob('*.json'))+list((args.source/'RuinedFortress').glob('*.json'))
input_files+=list((args.source/'BanditLeader').glob('*.json'))+list((args.source/'BanditLeader').glob('*.csv'))
input_files+=list((args.source/'FortressRewards').glob('*.json'))
input_files+=list((args.source/'VillageDensity').glob('*.json'))
input_files+=list((args.source/'TradeRoute').rglob('*.json'))+list((args.source/'TradeRoute').rglob('*.csv'))
input_files+=list((args.source/'VillageOutskirts').rglob('*.json'))
source_hashes={str(f.relative_to(args.source)):hashlib.sha256(f.read_bytes()).hexdigest() for f in input_files}
fingerprint=hashlib.sha256((json.dumps(source_hashes,sort_keys=True)+Path(__file__).read_text(encoding='utf-8-sig')+(Path(__file__).parent/'village_assets.json').read_text(encoding='utf-8')+(Path(__file__).parent/'atlas_codec.py').read_text(encoding='utf-8')+(Path(__file__).parent/'checkpoint_assets.py').read_text(encoding='utf-8')+(Path(__file__).parent/'community_assets.py').read_text(encoding='utf-8')+(Path(__file__).parent/'survey_assets.py').read_text(encoding='utf-8')+(Path(__file__).parent/'preparation_assets.py').read_text(encoding='utf-8')+(Path(__file__).parent/'council_assets.py').read_text(encoding='utf-8')+(Path(__file__).parent/'convoy_assets.py').read_text(encoding='utf-8')+(Path(__file__).parent/'finale_assets.py').read_text(encoding='utf-8')+(Path(__file__).parent/'settled_assets.py').read_text(encoding='utf-8')+(Path(__file__).parent/'wildlife_assets.py').read_text(encoding='utf-8')+(Path(__file__).parent/'border_post_assets.py').read_text(encoding='utf-8')+(Path(__file__).parent/'bandit_camp_assets.py').read_text(encoding='utf-8')+(Path(__file__).parent/'patrol_route_assets.py').read_text(encoding='utf-8')+(Path(__file__).parent/'fortress_assets.py').read_text(encoding='utf-8')+(Path(__file__).parent/'leader_assets.py').read_text(encoding='utf-8')+(Path(__file__).parent/'fortress_reward_assets.py').read_text(encoding='utf-8')+(Path(__file__).parent/'village_density_assets.py').read_text(encoding='utf-8')+(Path(__file__).parent/'trade_route_assets.py').read_text(encoding='utf-8')+(Path(__file__).parent/'outskirts_assets.py').read_text(encoding='utf-8')+(Path(__file__).parent/'cave_entrance_assets.py').read_text(encoding='utf-8')+(Path(__file__).parent/'bear_appearance_assets.py').read_text(encoding='utf-8')).encode()).hexdigest()
identity=int(fingerprint[:16],16)
meta=json.loads((args.source/'Metadata/animation_manifest.json').read_text(encoding='utf-8-sig'))
ids=['Humanoid_TribalWarrior','Feline_Wildcat','Canine_WildDog','Cervid_ForestDeer']
walk=[];run=[];idle=[]
for asset_id in ids:
 item=next(a for a in meta['assets'] if a['id']==asset_id)
 clips={c['name'].split('_',1)[1]:c for c in item['clips']}
 walk.append(clips['Walk']['duration_seconds']*clips['Walk']['speed_mps'])
 run.append(clips['Run']['duration_seconds']*clips['Run']['speed_mps'])
 idle.append(clips['Idle']['duration_seconds'])
manifest['animation']={'walk_stride_metres':walk,'run_stride_metres':run,'idle_seconds':idle}
manifest['fingerprint']=fingerprint
header='#pragma once\n#include <cstdint>\nnamespace ResourceAnimation\n{\n'
header+=f'constexpr unsigned AtlasWidth={ATLAS_W}, AtlasHeight={ATLAS_H};\n'
header+=f'constexpr std::uint32_t Magic=0x33544152, Count={len(records)}, FingerprintLow=0x{identity&0xffffffff:08x}u, FingerprintHigh=0x{identity>>32:08x}u;\n'
header+=f'constexpr const char* BuildId="{fingerprint[:16]}";\n'
for name,values in [('WalkStride',walk),('RunStride',run),('IdleSeconds',idle)]:
 header+='constexpr float '+name+'[]={'+','.join(f'{v:.8f}f' for v in values)+'};\n'
for name,source,width in story_props:
 header+=f'constexpr unsigned {name}={manifest["assets"][name]["first"]};\n'
for name in combat_names:
 header+=f'constexpr unsigned {name}={manifest["assets"][name]["first"]};\n'
for prefix,clip_suffix in [('CombatIdleSeconds','Idle'),('CombatWalkStride','Walk'),('CombatRunStride','Run'),('CombatAttackSeconds','Attack')]:
 values=[]
 for weapon in ('Sword','Spear'):
  clip=next(c for c in combat['clips'] if c['name']==weapon+'_'+clip_suffix)
  value=clip['duration_seconds']
  if 'Stride' in prefix:value*=clip['speed_mps']
  values.append(value)
 header+='constexpr float '+prefix+'[]={'+','.join(f'{v:.8f}f' for v in values)+'};\n'
header+='constexpr float CombatHitSeconds[]={'+','.join(f"{(next(e['frame'] for e in next(c for c in combat['clips'] if c['name']==weapon+'_Attack')['events'] if e['name']=='Hit_Peak')-1)/30:.8f}f" for weapon in ('Sword','Spear'))+'};\n'
header+='constexpr float CombatAttackSamplePhases[][8]={'+','.join('{'+','.join(f"{sample['phase']:.8f}f" for sample in manifest['assets']['Player'+weapon]['frames'] if sample['clip']==weapon+'_Attack')+'}' for weapon in ('Sword','Spear'))+'};\n'
header+=f'constexpr float VillageGuardScale={manifest["assets"]["VillageGuard"]["render_scale"]:.8f}f;\n'
header+=f'constexpr float SurvivorScale={manifest["assets"]["InjuredSurvivor"]["render_scale"]:.8f}f;\n'
header+=f'constexpr float SurvivorIdleSeconds={survivor_clips["SURV_Injured_Idle"]["duration_seconds"]:.8f}f, SurvivorRecoverySeconds={survivor_clips["SURV_Recovery_Idle"]["duration_seconds"]:.8f}f;\n'
header+=f'constexpr float SurvivorWalkStride={survivor_clips["SURV_Injured_Limp"]["duration_seconds"]*survivor_clips["SURV_Injured_Limp"]["speed_mps"]:.8f}f;\n'
header+=f'constexpr float WatchtowerScale={manifest["assets"]["Watchtower"]["render_scale"]:.8f}f, ClimbScale={manifest["assets"]["ClimbPlayer"]["render_scale"]:.8f}f;\n'
header+=f'constexpr float WatchtowerDeckHeight={tower_meta["deck_top_m"]*40:.8f}f, ClimbSeconds={tower_meta["climb_clip"]["duration_seconds"]:.8f}f, ClimbPixelsPerSecond={tower_meta["climb_clip"]["speed_mps"]*40:.8f}f;\n'
header+=f'constexpr float WatchtowerEntranceX={tower_meta["climb_placement"]["character_world_x"]:.8f}f, WatchtowerEntranceY={-tower_meta["climb_placement"]["character_world_y"]:.8f}f;\n'
header+=f'constexpr float WatchtowerRopeX={tower_meta["descent_rope"]["top"][0]:.8f}f, WatchtowerRopeY={-tower_meta["descent_rope"]["top"][1]:.8f}f, WatchtowerRopeHeight={tower_meta["descent_rope"]["top"][2]*40:.8f}f;\n'
for label,values in [
 ('VillageFirst',[manifest['assets'][v['name']]['first'] for v in village_assets]),
 ('VillageFrames',[len(v['angles']) for v in village_assets])]:
 header+='constexpr unsigned '+label+'[]={'+','.join(str(v) for v in values)+'};\n'
for label,values in [('VillageScales',[manifest['assets'][v['name']]['render_scale'] for v in village_assets]),
 ('VillageHalfX',[max(abs(manifest['assets'][v['name']]['bounds'][0][0]),abs(manifest['assets'][v['name']]['bounds'][1][0])) for v in village_assets]),
 ('VillageHalfY',[max(abs(manifest['assets'][v['name']]['bounds'][0][2]),abs(manifest['assets'][v['name']]['bounds'][1][2])) for v in village_assets]),
 ('VillageMinX',[manifest['assets'][v['name']]['bounds'][0][0] for v in village_assets]),
 ('VillageMaxX',[manifest['assets'][v['name']]['bounds'][1][0] for v in village_assets]),
 ('VillageMinY',[manifest['assets'][v['name']]['bounds'][0][2] for v in village_assets]),
 ('VillageMaxY',[manifest['assets'][v['name']]['bounds'][1][2] for v in village_assets])]:
 header+='constexpr float '+label+'[]={'+','.join(f'{v:.8f}f' for v in values)+'};\n'
header+='}\n' 
with (args.output/'world-atlas.bin.tmp').open('wb') as f:
 f.write(struct.pack('<IIIIQ',MAGIC,ATLAS_W,ATLAS_H,len(records),identity))
 for record in records:f.write(struct.pack('<IIIIffff',*record))
 f.write(encode_pixels(atlas.tobytes()))
(args.output/'world-atlas.bin.tmp').replace(args.output/'world-atlas.bin')
(args.output/'AnimationLayout.h').write_text(header,encoding='utf-8')
atlas.save(args.output/'world-atlas.png')
terrain=Image.new('RGBA',(1024,128))
for i,name in enumerate(['grass','soil','stone','wood','thatch','bark','cloth_sand','leather']):terrain.paste(Image.open(args.source/'Textures'/(name+'_basecolor.png')).convert('RGBA').resize((128,128)),(i*128,0))
(args.output/'terrain.rgba').write_bytes(terrain.tobytes())
manifest['sha256']=source_hashes
(args.output/'manifest.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf-8')
print('BAKE_COMPLETE',len(records),flush=True)
