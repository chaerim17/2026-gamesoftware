# 플레이어·NPC 대각선 걷기 스프라이트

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
