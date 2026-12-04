# 마을 확장 리소스 18종

공통 8종과 마을별 추가 시설 10종. 각 이름의 .blend와 .glb를 제공한다. Blender 단위는 미터, Z-up. GLB는 Y-up으로 변환된다. 게임 코드·배치·이미지 변환 설정은 변경하지 않았다.

## 파일과 독립 부품

| 파일명 | 리소스 | 부품 |
|---|---|---|
|Village_Palisade_Kit|방어용 높은 목책|Base, High_Straight, High_Corner, High_End, High_Broken|
|Village_Entrance_Gate|마을 출입문|Base, Gate_Posts, Gate_Lintel, Gate_Leaf_Left, Gate_Leaf_Right|
|Village_Guard_Shelter|보초 대기소|Base, Shelter_Frame, Guard_Chair, Equipment_Pegs|
|Village_Guard_Equipment|경비 장비|Base, Guard_Spear, Guard_Shield, Guard_Helmet, Guard_Leather_Vest|
|Village_Storage_Shed|생활 창고|Base, Open_Shed_Structure, Firewood, Grain_Storage, Tool_Rack|
|Village_Livestock_Pen_Kit|가축 우리 시설|Base, Pen_Straight, Pen_Short, Pen_Gate_Posts, Pen_Gate_Leaf, Feeding_Trough, Water_Trough|
|Village_Daily_Props_Kit|생활 마당 소품|Base, Laundry_Rack, Water_Jar_Stand, Firewood_Stack, Cart_Wheel, Woven_Basket|
|Village_Communal_Table|공동 식사 자리|Base, Long_Dining_Table, Long_Bench_-0.84, Long_Bench_0.84, Bowl_0, Cup_0, Bowl_1, Cup_1, Bowl_2, Cup_2, Bowl_3, Cup_3, Shared_Jug|
|Home_House_Frame|고향 건축 중인 골조|Base, Timber_House_Frame, Foundation_Stones, New_Timber_Stack|
|Home_Repair_Scaffolding|고향 수리용 비계|Base, Scaffold_Frame, Access_Ladder|
|Camp_Family_Tent|캠프 가족 천막|Base, Family_Canvas, Sleeping_Mat_-0.55, Sleeping_Mat_0.55, Family_Basket|
|Camp_Shared_Sleeping_Awning|캠프 공동 잠자리|Base, Shared_Shelter, Shared_Bed_-1.45, Shared_Bed_0, Shared_Bed_1.45, Belongings|
|Market_Inn|교역마을 숙소|Base, Inn_Structure, Inn_Roof, Inn_Porch, Inn_Door, Inn_Windows, Inn_Sign, Inn_Entry_Bench|
|Market_Trading_Scale_Counter|교역마을 저울과 거래대|Base, Trading_Counter, Beam_Scale, Trading_Weights, Trade_Basket|
|Settlement_Communal_Well|정착지 공동 우물|Base, Well_Stone_Ring, Well_Windlass, Well_Bucket, Well_Water|
|Settlement_Livestock_Barn|정착지 작은 헛간|Base, Small_Barn_Structure, Barn_Feeding, Hay_Storage, Barn_Half_Gate|
|Valley_Grain_Drying_Rack|계곡 곡물 건조대|Base, Grain_Drying_Frame, Winnowing_Tray|
|Valley_Communal_Hall|계곡 공동 회관|Base, Hall_Foundation, Hall_Frame, Hall_Roof, Hall_Entrance, Hall_Interior_Table, Hall_Bench_-0.8, Hall_Bench_0.8|

## 조합과 기준점

각 파일 최상위 *_Root는 월드 (0,0,0)이다. 아래 모듈 Empty와 자식 메시가 한 부품이며, 전시용 배치 좌표가 들어 있다. 개별 부품을 사용하려면 모듈과 자식을 함께 복제·이동한다. 목책은 높이 약 2.6m이며 낮은 생활 울타리와 구분된다. 직선·모서리·끝·파손을 이어 배치할 수 있다.

## 경첩

출입문의 Gate_Leaf_Left와 Gate_Leaf_Right는 경첩 위치가 원점이다. 문짝 메시도 해당 모듈 원점에 맞춰 하나로 합쳤다. Blender 로컬 Z축 회전으로 개폐한다. 왼쪽 -100도, 오른쪽 +100도를 시작 기준으로 사용할 수 있다. GLB에서는 좌표 변환으로 로컬 Y축이 된다. 우리·헛간·숙소 문짝도 같은 방식이다. 개폐 애니메이션은 포함하지 않았다.

## 경비 장비 크기와 장착

Humanoid_TribalWarrior의 1.82m 기준 포즈 치수에 맞췄다. 캐릭터는 -Y를 바라보며 Z-up이다. 창은 약 2.38m, 방패는 약 0.57×0.72m, 투구 외곽은 약 0.284×0.264m다. 창·방패·투구·조끼는 각각 독립 모듈이다. 전시 좌표를 제거한 뒤 아래 기준으로 배치한다.

| 모듈 | 기준 | 사용 |
|---|---|---|
| Guard_Spear | 로컬 (0,0,0)이 잡는 지점; +Z가 창끝 | hand.R에 게임 장착 보정 적용 |
| Guard_Shield | 로컬 (0,0,0)이 뒤쪽 손잡이 중앙; -Y가 앞면 | hand.L에 게임 장착 보정 적용 |
| Guard_Helmet | 아래 테두리 중앙 원점 | 기준 포즈 월드 (0,0,1.62), head 본 머리점에서 Z +0.04m |
| Guard_Leather_Vest | 캐릭터 기준 포즈 좌표 그대로 | 모듈 전시 이동 X=1.2m를 제거하고 leather_jerkin 슬롯과 교체 |

조끼는 정적 메시이며 본 가중치·스켈레탈 애니메이션을 추가하지 않았다. 애니메이션 캐릭터에 입히려면 기존 torso 의상 가중치를 전이해야 한다. 창·방패의 실제 손바닥 방향 보정은 게임의 본 행렬에 맞춰 설정한다. 투구를 쓸 때 기존 머리장식·큰 머리카락 메시를 숨기는 것을 권장한다.

## 시설

창고와 헛간은 앞면이 열린 구조다. 식탁·양쪽 긴 의자·그릇·컵은 별도 모듈이며 소품 키트도 빨랫대·항아리 받침·장작더미·바퀴·바구니로 나뉜다. 동물은 포함하지 않았다. 물통과 우물의 Water_Surface 메시를 구조물과 분리했다. 불꽃·연기·발광은 없다. 숙소는 외관용이며 전체 실내를 제작하지 않았다. 공동 회관에는 내부 식탁과 벤치가 있다.

## 확인

validation_report.json에 원본/GLB 메시 수, 경첩 원점과 축 회전, 물 표면 분리, 기존 캐릭터 본 위치 참조를 기록했다. GLB 전체 18종을 Blender로 다시 불러와 구조를 검사했다. 충돌체·내비게이션·게임 내 배치와 렌더 결과는 별도로 적용·확인해야 한다.