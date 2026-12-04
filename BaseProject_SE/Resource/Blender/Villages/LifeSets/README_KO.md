# 마을 생활 리소스 30세트

각 항목을 같은 이름의 .blend와 .glb로 제공한다. 기존 리소스와 같은 미터 단위, Blender Z-up / -Y 전방이다. GLB는 Y-up이다. 현대 장비 없이 목재·돌·흙·천·가죽·철로 구성했다.

## 세트와 부품

모듈은 최상위 *_Root 아래의 이름 있는 Empty와 자식 메시다. 모듈과 자식을 함께 복제하면 소품·지붕·기둥·문·창문·울타리·짐을 독립 배치할 수 있다. 한 모듈 안의 세부 메시도 개별 오브젝트로 분리되어 있다. 사용하지 않는 기본 Base Empty는 무시해도 된다. 지붕을 옮길 때 해당 Posts 모듈도 함께 조정한다. 전체 건물의 지붕과 기둥은 서로 다른 모듈이다.

| 세트 | 이름 | 모듈 수 | NPC 지점 | 배치도 |
|---|---|---:|---:|---|
| Home_Rebuild_Yard | 고향 재건 작업장 | 4 | 5 | [평면 배치](Plans/Home_Rebuild_Yard.png) |
| Home_Repair_House_Kit | 고향 수리 단계별 집 | 21 | 7 | [평면 배치](Plans/Home_Repair_House_Kit.png) |
| Home_Hunters_Yard | 고향 사냥꾼 마당 | 4 | 5 | [평면 배치](Plans/Home_Hunters_Yard.png) |
| Home_Domestic_Courtyard | 고향 가족 생활 마당 | 8 | 7 | [평면 배치](Plans/Home_Domestic_Courtyard.png) |
| Home_Memory_Square | 고향 추모 광장 | 5 | 4 | [평면 배치](Plans/Home_Memory_Square.png) |
| Home_Plot_Boundary_Kit | 고향 주거 경계 | 5 | 4 | [평면 배치](Plans/Home_Plot_Boundary_Kit.png) |
| Camp_Triage_Station | 캠프 환자 분류소 | 4 | 5 | [평면 배치](Plans/Camp_Triage_Station.png) |
| Camp_Ration_Queue_Kit | 캠프 배급 대기줄 | 4 | 5 | [평면 배치](Plans/Camp_Ration_Queue_Kit.png) |
| Camp_Communal_Hearth | 캠프 공동 화덕 | 4 | 5 | [평면 배치](Plans/Camp_Communal_Hearth.png) |
| Camp_Missing_Persons_Board | 캠프 가족 전언판 | 3 | 4 | [평면 배치](Plans/Camp_Missing_Persons_Board.png) |
| Camp_Refugee_Belongings | 캠프 피난민 생활 짐 | 4 | 4 | [평면 배치](Plans/Camp_Refugee_Belongings.png) |
| Camp_Tent_Partition_Kit | 캠프 천막 구획 | 4 | 4 | [평면 배치](Plans/Camp_Tent_Partition_Kit.png) |
| Market_Arcade_Kit | 교역마을 연속 차양 | 7 | 4 | [평면 배치](Plans/Market_Arcade_Kit.png) |
| Market_Goods_Display | 교역마을 상품 진열 | 8 | 7 | [평면 배치](Plans/Market_Goods_Display.png) |
| Market_Smith_Courtyard | 교역마을 대장간 마당 | 5 | 5 | [평면 배치](Plans/Market_Smith_Courtyard.png) |
| Market_Caravan_Loading | 교역마을 수레 하역장 | 7 | 4 | [평면 배치](Plans/Market_Caravan_Loading.png) |
| Market_Inn_Courtyard | 교역마을 여관 마당 | 7 | 6 | [평면 배치](Plans/Market_Inn_Courtyard.png) |
| Market_Shopfront_Kit | 교역마을 상점 전면 | 6 | 4 | [평면 배치](Plans/Market_Shopfront_Kit.png) |
| Settlement_Allotment_Kit | 정착지 가족 텃밭 | 7 | 5 | [평면 배치](Plans/Settlement_Allotment_Kit.png) |
| Settlement_Water_Workyard | 정착지 물 작업장 | 5 | 5 | [평면 배치](Plans/Settlement_Water_Workyard.png) |
| Settlement_Leather_Yard | 정착지 무두질 마당 | 4 | 5 | [평면 배치](Plans/Settlement_Leather_Yard.png) |
| Settlement_Family_Plots | 정착지 가족 주거 구획 | 7 | 4 | [평면 배치](Plans/Settlement_Family_Plots.png) |
| Settlement_Watch_Yard | 정착지 경비 훈련 마당 | 5 | 6 | [평면 배치](Plans/Settlement_Watch_Yard.png) |
| Settlement_House_Extensions | 정착지 주택 증축 | 16 | 5 | [평면 배치](Plans/Settlement_House_Extensions.png) |
| Valley_Threshing_Yard | 계곡 타작 마당 | 5 | 5 | [평면 배치](Plans/Valley_Threshing_Yard.png) |
| Valley_Grain_Mill | 계곡 제분 마당 | 5 | 6 | [평면 배치](Plans/Valley_Grain_Mill.png) |
| Valley_Terrace_Edges | 계곡 경작지 돌축대 | 4 | 6 | [평면 배치](Plans/Valley_Terrace_Edges.png) |
| Valley_First_Fire_Shrine | 계곡 첫 불 제단 | 5 | 4 | [평면 배치](Plans/Valley_First_Fire_Shrine.png) |
| Valley_Stone_Courtyard | 계곡 돌 생활 마당 | 6 | 5 | [평면 배치](Plans/Valley_Stone_Courtyard.png) |
| Valley_House_Extensions | 계곡 주택 증축 | 8 | 5 | [평면 배치](Plans/Valley_House_Extensions.png) |

## NPC 지점

모든 NPC 지점에는 npc_anchor=true, activity, clearance_radius_m 속성이 있다. .blend와 .glb 양쪽에 Empty/노드로 포함했다. 별도 npc_anchors.json은 세트 원점 기준 위치와 Blender Z축 회전값(라디안)을 제공한다. GLB 위치 변환은 (x,y,z) → (x,z,-y)다. 방향은 각 Empty의 로컬 -Y이며 GLB에서는 +Z에 해당한다.

- Work_*: 작업자가 서는 위치와 작업 방향.
- Sit_*: 의자 좌판 중앙의 높이. NPC의 발 위치가 아니므로 착석 애니메이션의 루트 보정이 필요하다.
- Entrance_*: 출입·접근 지점. Route_Alley_North는 세트 안쪽 연결 지점이다.
- Handoff_*: 짐 전달과 거래를 위한 동선 지점. NPC와 물건의 실제 애니메이션·손 위치는 게임에서 맞춘다.

Empty는 경로 연결용 기준점이다. 내비게이션 메시·NPC 동작·충돌 판정은 생성하지 않았다. 배치도의 번호는 npc_anchors.json 해당 세트의 배열 순서와 같다.

## 크기와 통행

일반 세트는 대체로 폭 약 5~6m, 큰 마당과 건물 조합은 약 6~8m 규모다. 모듈 사이 통행 공간은 X=-1.6~1.6m의 폭 3.2m로 예약했다. 통행 검사는 세트 기본 조합의 Y=-3.5~0.4m, 높이 0.1~2m 영역에서 수행했다. 출입문 앞은 폭 약 1m와 깊이 2m 접근 구역을 별도로 검사했다. 세트를 복제·회전·연결한 뒤에도 이 공간이 다른 건물에 막히지 않도록 배치해야 한다.

건물 3종은 반파 골조·임시 보강과 천 지붕·수리된 박공지붕과 현관으로 구조가 다르다. Home_Repair_House_Kit에는 세 외관이 나란히 들어 있다. 필요한 한 외관의 접두어 모듈만 선택해 사용한다. 문짝은 경첩 원점, 로컬 Z축 회전이다. 판매 창은 local X 경첩이며 내려 펼친 상태다. 문·창을 움직이는 애니메이션은 포함하지 않았다.

## 바닥과 표식

넓은 공용 사각 바닥은 모델에 붙이지 않았다. Floor_* 바닥·보행판·타작 바닥은 별도 모듈이며 삭제하거나 지형 위로 옮길 수 있다. 텃밭은 각 성장 단계의 흙·작물이 독립 모듈이다. 수면은 Water_Surface* 별도 메시다. 간판·전언 쪽지에는 읽을 수 있는 글씨 없이 업종·가족 그림만 넣었다. 화덕과 제단의 불꽃·연기 효과는 포함하지 않았다.

## 마을 동선 연결안

village_zone_connections.json에 요청한 구역 순서와 사용할 세트를 정리했다. 실제 월드 배치 좌표는 지정하지 않았으며, 기존 우물·헛간·회관과 연결할 항목도 기록했다.

### 고향 재건 마을

추모 광장 → 재건 작업장 → 주거 골목 → 사냥꾼 출입구

### 불씨 피난민 캠프

입구 배급소 → 공동 취사 마당 → 가족 천막 골목

치료소는 가족 골목과 떨어진 조용한 가장자리로 둔다.

### 길목 교역마을

서문 물류 마당 → 중앙 장터 → 대장간 골목 → 동문 여관

### 갈림길 정착지

공동 우물 광장 → 가족 집과 텃밭 골목 → 가죽 공방 → 헛간과 우리

경비 마당은 출입구 옆에 둔다.

### 첫 불의 계곡

회관 앞 공동 마당 → 첫 불 제단 → 석조 주거 골목 → 타작과 제분 마당 → 경작지

## 검증

validation_report.json에 30세트 원본/GLB 재임포트, 메시 수, NPC Empty 보존, 통행과 문 앞 접근 구역 검사를 기록했다. 평면 배치도의 사각형은 각 모듈 메시의 경계 상자이며, 공중 지붕도 함께 표시한다. 원본 모델을 수정·조합한 뒤에는 프로젝트 카메라에서 가림과 통행을 다시 확인해야 한다. 게임 코드·리소스 등록·게임 내 배치는 변경하지 않았다.