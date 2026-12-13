"""Bake guard, community and survivor walks while preserving supplied player/human sheets."""
import json
import math
import runpy
import sys
from pathlib import Path
import numpy as np
from PIL import Image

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
for key,model,clip in specs:
    item=metadata['assets'][key]
    origin=np.array(item['origin'])
    poses=[model.geometry(lambda n:True,clip,i/8) for i in range(8)]
    entry={'source':item['source'],'clip':clip,
           'origin':origin.tolist(),'render_scale':item['render_scale'],'sheets':{}}
    for name,angle in [('SW',0),('SE',math.pi/2),('NE',math.pi),('NW',3*math.pi/2)]:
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
