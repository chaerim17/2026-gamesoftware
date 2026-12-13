"""Bake humanoid locomotion sheets while preserving supplied player/human PNGs."""
import copy
import json
import math
import runpy
import sys
from pathlib import Path
import numpy as np
from PIL import Image

only_missing='--only-missing' in sys.argv
ROOT=Path(__file__).resolve().parents[2]
OUT=ROOT/'Resource/Baked/PlayerDiagonals'
tool=Path(__file__).with_name('bake_resources.py')
sys.argv=[str(tool),'--source',str(ROOT/'Resource/Blender'),'--output',str(OUT)]
c={'__name__':'npc_diagonal_rasterizer'}
exec(compile(tool.read_text(encoding='utf-8-sig').split('\nhuman=')[0],str(tool),'exec'),c)
metadata=json.loads((ROOT/'Resource/Baked/manifest.json').read_text(encoding='utf-8-sig'))
manifest=json.loads((OUT/'manifest.json').read_text(encoding='utf-8-sig'))
community=json.loads((ROOT/'Resource/Blender/RefugeeCommunity/characters_manifest.json').read_text(encoding='utf-8-sig'))
specs=[('VillageGuard',c['GuardGlb'](),'Spear_Walk')]
specs += [('CommunityActor'+str(i),c['Glb'](item['id']),item['clips'][1]['name']) for i,item in enumerate(community)]
specs += [('InjuredSurvivor',c['Glb']('Injured_Survivor'),'SURV_Injured_Limp')]
# Remnants share the original humanoid rig but have no walk clip. Copy compatible
# bone channels in memory; retain their original mesh, equipment and source GLB.
def remnant_walk(source, donor, clip):
    model=c['Glb'](source)
    donor=c['Glb'](donor)
    bones={n['name']:i for i,n in enumerate(model.g['nodes'])}
    action=copy.deepcopy(donor.anim[clip])
    for channel in action['channels']:
        node=donor.g['nodes'][channel['target']['node']]
        target=bones[node['name']]
        for prop,default in [('translation',[0,0,0]),('rotation',[0,0,0,1]),('scale',[1,1,1])]:
            assert np.allclose(node.get(prop,default),model.g['nodes'][target].get(prop,default)),(source,node['name'],prop)
        channel['target']['node']=target
    accessors={}
    for sampler in action['samplers']:
        for prop in ('input','output'):
            original=sampler[prop]
            if original not in accessors:
                index=-len(accessors)-1
                accessors[original]=index
                model.data[index]=donor.accessor(original).copy()
            sampler[prop]=accessors[original]
    model.anim['Unified_Walk']=action
    return model

specs += [('SurveyResident',c['Glb']('Settlement_Survey_Resident'),'COMM_Walk'),
          ('BanditWalk',c['Glb']('Common_Bandit'),'BANDIT_Walk'),
          ('BanditRun',c['Glb']('Common_Bandit'),'BANDIT_Run'),
          ('LeaderWalk',c['Glb']('Bandit_Leader'),'LEADER_Walk'),
          ('LeaderRun',c['Glb']('Bandit_Leader'),'LEADER_Run')]
for name,source,donor,clip in [('CheckpointWarrior','Remnant_Toll_Warrior','Player_Sword','Sword_Walk'),
                                ('CheckpointSentry','Remnant_Sentry','Player_Spear','Spear_Walk')]:
    model=remnant_walk(source,donor,clip)
    specs += [(name+'Walk',model,'Unified_Walk'),(name+'Cardinal',model,'Unified_Walk')]

specs += [('ConvoyTransportWalk',c['Glb']('Stretcher_Transport_Walk'),'STRETCHER_Transport_Walk'),
          ('ConvoyElderWalk',c['Glb']('Refugee_Elder_Travel'),'ELDER_Slow_Walk'),
          ('ConvoyInjuredWalk',c['Glb']('Refugee_Injured_Travel'),'SURV_Injured_Limp')]

for key,model,clip in specs:
    if only_missing and key in manifest['assets'] and all((OUT/v['file']).exists() for v in manifest['assets'][key]['sheets'].values()):
        continue
    metadata_key={'BanditWalk':'BanditActorFront','BanditRun':'BanditActorFront','LeaderWalk':'Leader0Clip1','LeaderRun':'Leader0Clip2'}.get(key,key)
    if key.startswith('Checkpoint'): metadata_key=key.replace('Walk','').replace('Cardinal','')
    item=metadata['assets'][metadata_key]
    origin=np.array(item['origin'])
    poses=[model.geometry(lambda n:True,clip,i/8) for i in range(8)]
    entry={'source':item['source'],'clip':clip,
           'origin':origin.tolist(),'render_scale':item['render_scale'],'sheets':{}}
    if key.startswith('Checkpoint'): entry['animation_source']='Player_Sword/Sword_Walk' if 'Warrior' in key else 'Player_Spear/Spear_Walk'
    for name,angle in [('SW',0),('SE',math.pi/2),('NE',math.pi),('NW',3*math.pi/2)]:
        if key.endswith('Cardinal'): angle=[math.pi/4,-math.pi/4,3*math.pi/4,5*math.pi/4][['SW','SE','NE','NW'].index(name)]
        sheet=Image.new('RGBA',(1536,192))
        for i,pose in enumerate(poses):
            frame=c['draw'](pose,origin,angle,item['render_scale'])
            box=frame.getbbox()
            assert box and box[0]>1 and box[1]>1 and box[2]<191 and box[3]<191,(key,name,i,box)
            sheet.paste(frame,(i*192,0))
        filename=key+'_Walk_'+name+'.png'
        sheet.save(OUT/filename)
        entry['sheets'][name]={'file':filename,'yaw_radians':angle}
    manifest['assets'][key]=entry
    print('NPC_DIAGONAL',key,flush=True)
(OUT/'manifest.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
runpy.run_path(str(Path(__file__).with_name('pack_player_diagonals.py')),run_name='__main__')
