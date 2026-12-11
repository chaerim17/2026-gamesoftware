"""Fortress chest states and optional record, in the same axis as the fortress."""
import json
import math


def bake_fortress_rewards(c):
    args, manifest = c['args'], c['manifest']
    meta = json.loads((args.source/'FortressRewards/placement.json').read_text(encoding='utf-8-sig'))
    first = len(c['records'])
    names, tiles = [], []
    c['SIZE'] = 128
    c['ANCHOR'] = c['np'].array([64, 96])*c['SS']

    def free_tile():
        for y in range(0,c['ATLAS_H']-127,128):
            for x in range(0,c['ATLAS_W']-127,128):
                if any(x<rx+rw and x+128>rx and y<ry+rh and y+128>ry
                       for rx,ry,rw,rh,*_ in c['records']):
                    continue
                tiles.append((x,y))
                return x,y
        raise ValueError('No free reward tile; existing sprites must be preserved')

    for source in [meta['closed_glb'][:-4],meta['open_glb'][:-4],'Bandit_Leader_Record']:
        name='Reward'+source
        c['bake'](name,source,lambda n: True,1,[(None,0)],
                  [math.pi+meta['placement']['yaw_rad']],fixed_origin=[0,0,0],
                  tile_origin=free_tile(),tile_columns=1)
        names.append(name)
    def floats(values):
        return ','.join(f'{v:.8f}f' for v in values)
    def point(name,values):
        x,y,_=values
        return 'constexpr Point '+name+'={'+floats([-x,y])+'};'
    px,py,_=meta['placement']['position']
    cx,cy,_=meta['collision']['center']
    yaw=meta['placement']['yaw_rad'];co,si=math.cos(yaw),math.sin(yaw)
    w,d,_=meta['collision']['dimensions']
    header=['#pragma once','namespace FortressRewardResources','{',
            'constexpr unsigned First[]={'+','.join(str(manifest['assets'][n]['first']) for n in names)+'};',
            'constexpr float Scales[]={'+floats([manifest['assets'][n]['render_scale'] for n in names])+'};',
            'struct Point {float x,y;};',point('Chest',meta['placement']['position']),
            point('Inspect',meta['placement']['interact_world_position']),
            point('Approach',meta['placement']['approach_world_position']),
            # The optional separate book is placed by the game beside the chest, not inside it.
            point('Record',[px+2,py,0]),
            point('RecordInspect',[px+2,meta['placement']['interact_world_position'][1],0]),
            'struct Box {float x,y,hx,hy,angle;};',
            'constexpr Box Body={'+floats([-(px+co*cx-si*cy),py+si*cx+co*cy,w/2,d/2,yaw+math.pi])+'};','}']
    (args.output/'FortressRewardLayout.h').write_text('\n'.join(header)+'\n',encoding='utf-8')
    manifest['fortress_rewards']={'first':first,'assets':names,'tiles':tiles}
    c['SIZE']=192
    c['ANCHOR']=c['np'].array([96,144])*c['SS']
