"""Independent houses and catalog parts. No display kits or assembly duplicates."""
import json
import math


def bake_village_density(c):
    args,manifest,np=c['args'],c['manifest'],c['np']
    folder=args.source/'VillageDensity'
    catalog=json.loads((folder/'parts_catalog.json').read_text(encoding='utf-8-sig'))
    assets=[]
    for i,group in enumerate(catalog['sets']):
        if i<4:
            assets.append((group['set'],group['set']+'_Collision.glb',group['anchors']))
        else:
            assets.extend((p['name'],p['collision_file'],p['anchors']) for p in group['parts'])
    first=len(c['records']);names=[];tiles=[];ids=[];scales=[];bounds=[];boxes=[];spans=[];anchors=[]
    c['SIZE']=128;c['ANCHOR']=np.array([64,96])*c['SS']
    def free_tile():
        for y in range(0,c['ATLAS_H']-127,128):
            for x in range(0,c['ATLAS_W']-127,128):
                if any(x<rx+rw and x+128>rx and y<ry+rh and y+128>ry for rx,ry,rw,rh,*_ in c['records']):continue
                tiles.append((x,y));return x,y
        raise ValueError('No free village density tile')
    def collisions(source):
        if not source:return []
        model=c['Glb'](source[:-4].split('/')[-1]);model.g.setdefault('materials',[{}]);model.geometry(lambda n:True,None,0)
        result=[]
        for i,node in enumerate(model.g['nodes']):
            if 'mesh' not in node:continue
            matrix=model.worlds[i];angle=math.atan2(-matrix[2,0],matrix[0,0]);co,si=math.cos(angle),math.sin(angle)
            v=np.concatenate([model.accessor(p['attributes']['POSITION']) for p in model.g['meshes'][node['mesh']]['primitives']])
            v=(np.column_stack([v,np.ones(len(v))])@matrix.T)[:,:3]
            if v[:,1].min()>=1.6 or v[:,1].max()<=.15:continue
            u=co*v[:,0]-si*v[:,2];w=si*v[:,0]+co*v[:,2]
            uc=(u.min()+u.max())/2;wc=(w.min()+w.max())/2
            result.append([co*uc+si*wc,-si*uc+co*wc,(u.max()-u.min())/2,(w.max()-w.min())/2,angle])
        return result
    for asset,(source,collision,markers) in enumerate(assets):
        row=[];sizes=[];model=c['Glb'](source)
        parts=model.geometry(lambda n:True,None,0);v=np.concatenate([p[0] for p in parts])
        bounds.append([v[:,0].min(),v[:,2].min(),v[:,0].max(),v[:,2].max()])
        for direction in range(2):
            name=f'Density{asset}Direction{direction}'
            c['bake'](name,source,lambda n:True,1,[(None,0)],[direction*math.pi],
                      fixed_origin=[0,0,0],tile_origin=free_tile(),tile_columns=1,asset_override=model)
            names.append(name);row.append(manifest['assets'][name]['first']);sizes.append(manifest['assets'][name]['render_scale'])
        ids.append(row);scales.append(sizes)
        start=len(boxes);boxes.extend(collisions(collision));spans.append([start,len(boxes)-start])
        for name,value in markers.items():
            if name not in ['Entrance','Approach_Point','Work_Point','Harvest_Point']:continue
            point=value.get('position',value) if isinstance(value,dict) else value
            anchors.append([asset,name,point[0],-point[1]])
    def floats(values):return ','.join(f'{float(v):.8f}f' for v in values)
    header=['#pragma once','namespace VillageDensityResources','{','enum Asset {',
            ','.join(name for name,_,_ in assets)+',AssetCount};',
            'constexpr unsigned First[AssetCount][2]={'+','.join('{'+','.join(map(str,r))+'}' for r in ids)+'};',
            'constexpr float Scales[AssetCount][2]={'+','.join('{'+floats(r)+'}' for r in scales)+'};',
            'struct Bounds {float x0,y0,x1,y1;};',
            'constexpr Bounds Footprints[]={'+','.join('{'+floats(v)+'}' for v in bounds)+'};',
            'struct Box {float x,y,hx,hy,angle;};',
            'constexpr Box Collisions[]={'+','.join('{'+floats(v)+'}' for v in boxes)+'};',
            'struct Span {unsigned first,count;};',
            'constexpr Span Spans[]={'+','.join('{'+','.join(map(str,v))+'}' for v in spans)+'};',
            'struct Anchor {int asset;const char* activity;float x,y;};',
            'constexpr Anchor Anchors[]={'+','.join('{'+str(a)+',"'+n+'",'+floats([x,y])+'}' for a,n,x,y in anchors)+'};','}']
    (args.output/'VillageDensityLayout.h').write_text('\n'.join(header)+'\n',encoding='utf-8')
    manifest['village_density']={'first':first,'assets':names,'tiles':tiles,'sources':[a[0] for a in assets]}
    c['SIZE']=192;c['ANCHOR']=np.array([96,144])*c['SS']
