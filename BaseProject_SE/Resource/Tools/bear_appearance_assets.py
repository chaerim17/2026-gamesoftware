"""Derived bear appearance; authored GLB files and skin clips stay intact."""
def natural_bear(c, source):
    Glb = c['Glb']
    class NaturalBear(Glb):
        def __init__(self):
            super().__init__(source)
            for material in self.g.get('materials', []):
                if material.get('name') == 'MAT_wild_fur':
                    material.setdefault('pbrMetallicRoughness', {})['baseColorFactor'] = ([.065,.026,.011,1] if source=='Wild_Bear' else [.09,.06,.038,1])
                elif material.get('name') == 'MAT_wild_muzzle':
                    material.setdefault('pbrMetallicRoughness', {})['baseColorFactor'] = [.18,.105,.058,1]
            for node in self.g['nodes']:
                name=node.get('name','')
                if 'mesh' not in node or not (name.startswith(('Muscular_Leg_','Paw_')) or name=='Thick_Neck'):continue
                for primitive in self.g['meshes'][node['mesh']]['primitives']:
                    vertices=self.accessor(primitive['attributes']['POSITION'])
                    center=vertices.mean(axis=0)
                    for axis in (0,2): vertices[:,axis]=center[axis]+(vertices[:,axis]-center[axis])*1.15
        def geometry(self, select, clip, phase):
            return Glb.geometry(self,lambda n: select(n) and not n.startswith('Coarse_Fur_Tuft'),clip,phase)
    return NaturalBear()


def bake_bear_appearance(c):
    import math
    import re
    import numpy as np
    from cave_entrance_assets import bake_cave_entrance
    records = c['records']
    protected = list(records)
    changed = set()
    for species in (() if getattr(c['args'],'only_entrance',False) else (2,3)):
        name = 'Wildlife'+str(species)
        old = c['manifest']['assets'][name]
        first,count = old['first'],old['count']
        frame = records[first]
        x,y = int(round(frame[0]-frame[4]-64)),int(round(frame[1]-frame[5]-96))
        del records[first:]
        c['SIZE']=128;c['ANCHOR']=np.array([64,96])*c['SS']
        frames=[(f['clip'],f['phase']) for f in old['frames']]
        c['bake'](name,'Wild_Bear' if species==2 else 'Bear_Boss',lambda n:True,1,frames,[i*math.pi/2 for i in range(4)],fixed_origin=[0,0,0],tile_origin=(x,y),tile_columns=8,asset_override=natural_bear(c,'Wild_Bear' if species==2 else 'Bear_Boss'))
        if len(records)!=first+count:raise ValueError('Bear clip layout changed')
        records.extend(protected[first+count:])
        changed.update(range(first,first+count))
    old=c['manifest']['cave_entrance']
    first=old['first']
    if first+1!=len(records):raise ValueError('Later cache present; full bake required')
    for x,y,w,h in old['tiles']:c['atlas'].paste((0,0,0,0),(x,y,x+w,y+h))
    del records[first:]
    bake_cave_entrance(c)
    changed.add(first)
    if len(records)!=len(protected) or any(records[i]!=record for i,record in enumerate(protected) if i not in changed):
        raise ValueError('Unrelated sprite metadata changed')
    path=c['args'].output/'WildlifeLayout.h'
    text=path.read_text(encoding='utf-8')
    scales=[c['manifest']['assets']['Wildlife'+str(i)]['render_scale'] for i in range(4)]
    text=re.sub(r'constexpr float Scales\[\]=\{[^}]+\}', 'constexpr float Scales[]={'+','.join(f'{v:.8f}f' for v in scales)+'}',text)
    path.write_text(text,encoding='utf-8')
    c['manifest']['bear_appearance']={'first':len(records),'assets':[],'tiles':[]}
