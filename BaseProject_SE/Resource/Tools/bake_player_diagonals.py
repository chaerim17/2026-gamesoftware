"""Render additional diagonal walking PNGs with the existing GLB rasterizer."""
import sys, json, math, runpy
from pathlib import Path
from PIL import Image, ImageDraw
import numpy as np

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'Resource/Baked/PlayerDiagonals'
OUT.mkdir(parents=True, exist_ok=True)
sys.argv = ['bake_resources.py', '--source', str(ROOT/'Resource/Blender'), '--output', str(OUT)]
namespace = {'__name__': 'diagonal_rasterizer'}
source = (Path(__file__).with_name('bake_resources.py')).read_text(encoding='utf-8-sig')
exec(compile(source.split('\nhuman=')[0], 'bake_resources.py', 'exec'), namespace)
Glb, draw = namespace['Glb'], namespace['draw']
manifest = json.loads((ROOT/'Resource/Baked/manifest.json').read_text(encoding='utf-8-sig'))
directions = [('SW',0), ('SE',math.pi/2), ('NE',math.pi), ('NW',3*math.pi/2)]
result = {'frame_size':[192,192], 'anchor':[96,144], 'frames':8,
          'loop':True, 'cycle_seconds':1.0, 'playback_fps':8,
          'direction_space':'screen: N=up, E=right', 'assets':{}}
overview = Image.new('RGB',(8*192,12*192),(48,53,57))
row=0
for key, model, clip in [('human','Humanoid_TribalWarrior','Walk'),
                          ('PlayerSword','Player_Sword','Sword_Walk'),
                          ('PlayerSpear','Player_Spear','Spear_Walk')]:
    asset = Glb(model)
    item = manifest['assets'][key]
    reference = asset.geometry(lambda n:not n.endswith('_Weapon') if key!='human' else True,
                               'Idle' if key=='human' else clip.split('_')[0]+'_Idle',0)
    verts=np.concatenate([p[0] for p in reference])
    origin=(verts.min(axis=0)+verts.max(axis=0))*.5
    origin[1]=verts[:,1].min()
    if item.get('origin') is not None: origin=np.array(item['origin'])
    poses=[asset.geometry(lambda n:True,clip,i/8) for i in range(8)]
    result['assets'][key]={'source':str(asset.path.relative_to(ROOT)), 'clip':clip,
                         'origin':origin.tolist(), 'render_scale':item['render_scale'], 'sheets':{}}
    for direction, angle in directions:
        sheet=Image.new('RGBA',(1536,192))
        for i,parts in enumerate(poses):
            frame=draw(parts,origin,angle,item['render_scale'])
            box=frame.getbbox()
            assert box and box[0]>1 and box[1]>1 and box[2]<191 and box[3]<191,(key,direction,i,box)
            sheet.paste(frame,(i*192,0))
            overview.paste(frame,(i*192,row*192),frame)
        filename=f'{key}_Walk_{direction}.png'
        sheet.save(OUT/filename)
        result['assets'][key]['sheets'][direction]={'file':filename,'yaw_radians':angle}
        ImageDraw.Draw(overview).text((4,row*192+4),f'{key} / {direction}',fill='white')
        row+=1
        print(filename,flush=True)
overview.save(OUT/'Preview.jpg',quality=92)
(OUT/'manifest.json').write_text(json.dumps(result,indent=2),encoding='utf-8')
(OUT/'README_KO.md').write_text('''# 플레이어·NPC 대각선 걷기 스프라이트

기존 Blender GLB의 제자리 보행을 기존 쿼터뷰 렌더러로 변환했습니다.
기본 인물·한손검·양손창 각각 NE/NW/SE/SW 네 방향을 제공합니다.
방향 이름은 화면 기준입니다(N 위, E 오른쪽). 월드 방향과 직접 같지 않습니다.

- 투명 RGBA PNG, 시트 1536×192, 프레임 192×192, 가로 8프레임.
- 발 기준점: 각 프레임 (96,144). 기존 캐릭터와 같은 크기와 투영.
- 보행 주기 1초, 재생 8fps, 반복. 중복되는 끝 프레임은 제외.
- 좌우 반전 없이 각 방향을 별도로 렌더링해 무기의 손을 유지합니다.
- 원본 모델·장비·애니메이션 및 기존 아틀라스는 수정하지 않았습니다.
- 검·창 플레이어와 마을 주민·보초·본대·생존자·안내 주민·잔병·산적·대장·행렬 운반조의 대각선 걷기에 연결되어 있습니다.
- NPC 전용 외형은 bake_npc_diagonals.py로 변환합니다. 방향별 PNG를
  pack_player_diagonals.py로 전용 player-diagonals.bin에 묶어 로드합니다.
- 일반 이동과 같은 실제 이동 거리 기반 보행 주기를 사용합니다.
- 기존 world-atlas.bin의 스프라이트 번호는 변경하지 않습니다.
- manifest.json에 원본, 렌더 배율, 기준점, 방향별 회전값을 기록했습니다.

캐시는 24개 그룹을 세 열로 배치합니다. 기존 월드 아틀라스는 그대로 유지합니다.

전체 재생성: python Resource/Tools/bake_player_diagonals.py
NPC만 재생성: python Resource/Tools/bake_npc_diagonals.py
PNG를 다시 렌더링하지 않고 패킹만: python Resource/Tools/pack_player_diagonals.py
''',encoding='utf-8')
runpy.run_path(str(Path(__file__).with_name('bake_npc_diagonals.py')), run_name='__main__')

