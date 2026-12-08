# 정착 협의 리소스 4세트

각 항목은 같은 이름의 .blend와 .glb다. 협의 기록에는 추가 _Prepared.glb를 제공한다. 미터 단위, Blender Z-up/-Y 전방, GLB Y-up/+Z 전방이며 기존 목재·돌·거친 천·밧줄 재질을 사용했다.

| 파일명 | 구성 |
|---|---|
| Main_Party_Discussion_Area | 깔개 2개·앉을 돌 2개·등받이 의자·중앙 지도 배치 Empty |
| Settlement_Candidate_Tokens | 계곡 그림 표식·갈림길 그림 표식·후보별 이동 가능한 돌과 빈 나무패 |
| Settlement_Negotiation_Records | 물·경작·거주·공동 작업별 빈 종이·기록 받침대·묶기 전/후 문서 묶음 |
| Temporary_Stay_Boundary_Kit | 경계 말뚝·연결 끈·접힌 깔개·짐 배치 돌과 나무패 |

## 논의 자리와 후보 비교

가운데 약 1.6×1.1m 공간은 비워 두었으며 Place_CentralMap에 기존 이동 계획 노선도 등을 놓을 수 있다. Sit_*는 깔개·돌·의자의 앉는 높이와 바라보는 방향을 표시한다. 캐릭터 루트와 좌판의 관계는 착석 애니메이션에 맞춰 보정한다. 논의 자리에는 별도의 지도나 넓은 공용 바닥을 포함하지 않았다.

계곡은 산과 물 그림, 갈림길은 갈라진 길 그림으로 구분한다. 글자는 넣지 않았다. Movable_Stone과 Wooden_Tally_Tile 모듈을 복제·이동하여 비교 자리에서 조건과 이동 부담을 표시할 수 있다. 이동 부담의 수치·점수나 후보의 우열은 모델에 고정하지 않았다.

## 기록과 상태 교체

Blank_Record_Water/Farming/Housing/Shared_Work는 각각 분리된 빈 기록지다. Text_* Empty는 글자를 붙일 표면으로, 로컬 가로 +X·세로 +Y·법선 +Z를 기준으로 한다. 종이 크기는 0.68×0.33m다. 실제 글자 출력은 게임에서 처리한다.

Document_Bundle_Unbound와 Document_Bundle_Bound는 같은 원점·회전·크기를 가진 독립 모듈이다. 원본은 묶기 전이 기본이고 Bound와 자식 메시를 숨겼다. 두 상태의 가시성을 함께 바꾸거나 Settlement_Negotiation_Records.glb를 _Prepared.glb로 같은 루트 위치에서 교체한다. 두 GLB를 동시에 겹쳐 표시하지 않는다. 개별 빈 기록지 4개는 공통으로 남으며 앞쪽 문서 묶음만 상태가 바뀐다.

## 임시 체류 범위

2.8×2.1m의 모서리 말뚝과 측면·뒤쪽 끈을 분리했다. 앞쪽은 2.8m 폭으로 열려 있어 출입할 수 있다. Place_Luggage는 짐을 내려놓을 기준점이며 Rest_Available은 접힌 깔개를 펼칠 기준이다. 이 범위는 배치 예시이며 수용 인원·거주 승인 여부·충돌 판정은 정하지 않았다.

## NPC 연결과 검증

세트마다 Inspect_*·Work_*·Handoff_*가 있으며 논의 자리에는 착석·지도 배치·대화, 임시 체류에는 출입·휴식·짐 배치 지점도 있다. npc_anchors.json과 GLB 노드에 포함했다. 소품을 이동할 때 모듈 Empty와 자식을 함께 선택한다.

validation_report.json에 원본 구조·유한 좌표·상태 동일 원점·기본 숨김 상태·5개 GLB 재임포트와 NPC 지점 보존을 기록했다. 기존 본대 인물·앉은 자세·이동 계획 지도·정착 조건 조사 소품과 조합하여 사용한다. 게임 등록·배치·NPC 동작 연결·쿼터뷰 변환은 아직 적용하지 않았다.