# 마을 리소스 20종

원본은 같은 이름의 .blend와 .glb다. 로우폴리 목재·천·흙벽·석재를 사용한다. 게임 코드, 배치 데이터, 변환기와 충돌체는 수정하지 않았다.

## 파일과 부품

| 이름 | 파일 | 분리 모듈 |
|---|---|---|
|고향 수리된 집|Home_Repaired_House|Base, House_Walls, Reused_Burned_Wall, Visible_Repair_Bracing, Door_Frame, Roof_Gable, Roof_Low_Shed, LeanTo_Addition|
|고향 목공 작업장|Home_Carpenter_Workshop|Base, Workshop_Shelter, Carpentry_Bench, Lumber_Trestles, Frame_Under_Repair|
|고향 폐허 벽 키트|Home_Ruin_Wall_Kit|Base, Collapsed_Wall, Standing_Door_Frame, Foundation_Stones|
|캠프 치료 천막|Camp_Clinic_Tent|Base, Wide_Clinic_Canvas, Clinic_Beds, Herb_Shelf, Bandage_Worktable|
|캠프 배급소|Camp_Distribution_Awning|Base, Distribution_Canopy, Serving_Counter, Grain_Sacks, Serving_Bowls|
|캠프 공동 취사장|Camp_Communal_Kitchen|Base, Kitchen_Canopy, Cold_Communal_Hearth, Cooking_Table, Firewood_Rack|
|교역 열린 대장간|Market_Open_Forge|Base, Forge_Open_Roof, Forge_Stone_Hearth, Anvil_Station, Quench_Tub, Tool_Hanging_Rack|
|교역 가판대 키트|Market_Stall_Kit|Base, Narrow_Counter, Wide_Counter, Wide_Canopy, Corner_Counter, Corner_Canopy|
|교역 수레 창고|Market_Caravan_Depot|Base, Depot_Frame, Depot_Roof, Loading_Deck, Storage_Shelves, Unloading_Crates|
|정착지 임시 주택|Settlement_Patchwork_House|Base, House_Walls, Patchwork_Siding, Door_Frame, Roof_Gable, Roof_Low_Shed, LeanTo_Addition|
|정착지 가죽 작업장|Settlement_Leather_Workshop|Base, Leather_Awning, Hide_Drying_Frame, Leather_Workbench, Sewing_Seat|
|정착지 낮은 초소|Settlement_Guard_Post|Base, Low_Guard_Platform, Guard_Shade, Waist_High_Back_Barrier, Weapon_Rack|
|계곡 돌·목재 주택|Valley_Stone_Timber_House|Base, House_Walls, Door_Frame, Roof_Gable, Roof_Low_Shed, LeanTo_Addition|
|계곡 씨앗 창고|Valley_Seed_Granary|Base, Raised_Granary_Base, Granary_Walls, Granary_Roof, Access_Steps, Seed_Storage_Jars|
|계곡 수로 키트|Valley_Water_Channel_Kit|Base, Straight, Curve, Branch_T_Main, Branch_T_Arm, Sluice|
|공통 목재 울타리|Village_Wood_Fence_Kit|Base, Straight, Short, Gate, Broken, Corner|
|공통 낮은 돌담|Village_Low_Stone_Wall_Kit|Base, Straight_Stone_Wall, Curved_Stone_Wall, Wall_End, Wall_Gap|
|공통 천 가림막|Village_Cloth_Partition_Kit|Base, Cloth_Partition, Laundry_Line, Connecting_Canopy|
|공통 작업대|Village_Workstation_Kit|Base, Herb_Workstation, Wood_Workstation, Grain_Workstation|
|공통 밭 모듈|Village_Field_Plot_Kit|Base, Empty_Plot, Young_Plot, Mature_Plot|

## 조합과 배치

각 파일 최상위 _Root는 원점 (0,0,0)이다. 아래의 Empty들은 독립 부품의 기준점이고 자식 메시를 묶는다. 키트 전체 배치는 부품을 함께 보기 위한 예시다. 실제 배치에서는 해당 Empty와 자식 메시를 함께 복제하고 이동·회전한다. Shift+D 등으로 메시만 따로 복제하면 기준점을 잃을 수 있다. 부품 속성에 module_name, variant, snap_grid_m=0.25를 기록했다. 자동 소켓 스냅을 구현한 것은 아니다.

## 주거 외형 A/B

Home_Repaired_House, Settlement_Patchwork_House, Valley_Stone_Timber_House는 공통 벽 + Roof_Gable(A), 또는 Roof_Low_Shed + LeanTo_Addition(B)로 구성한다. .blend는 A 외형이 기본이고 B 부품은 숨겨두었다. B를 보려면 Roof_Gable 아래 메시를 뷰포트/렌더에서 숨기고 Roof_Low_Shed와 LeanTo_Addition 아래 메시를 표시한다. Empty만 숨김 해제하지 말고 자식 메시도 함께 표시한다.

같은 .blend에서 두 외형을 편집한다. 기본 .glb는 A이며, 이미지 변환 단계에서 숨김 전환이 어려운 경우를 위해 추가 _Variant_B.glb도 제공한다.

## 열린 시설과 효과

목공 작업장·치료 천막·배급소·취사장·대장간·수레 창고는 입구를 개방했다. 물리 출입 여부는 충돌체 배치에서 결정한다. 공동 취사장과 대장간에는 불꽃·연기·발광을 넣지 않았다.

## 수로

Straight, Curve, Branch_T_Main/Branch_T_Arm, Sluice를 독립 그룹으로 나눴다. 분기는 Main과 Arm을 함께 사용한다. Water_Surface로 시작하는 메시가 물 표면이며 별도 오브젝트다. 구조물만 필요하면 해당 메시를 숨기거나 제외하여 내보낸다. 현재 물은 정적 재질이며 유동·유속·수위 애니메이션은 구현하지 않았다. 수문 판자는 별도 메시이며 개폐 애니메이션은 포함하지 않았다.

## 방향·단위

미터, Blender Z-up. GLB는 Y-up으로 변환된다. 건물의 정면 입구는 대체로 -Y다. 울타리·돌담은 로컬 +X, 직선 수로는 +Y로 뻗는다. 사각형 구획을 강제하지 않으며 직선/짧은 구간/모서리/틈을 돌려 이어 붙인다. 이음매와 실제 보행 폭은 게임 카메라와 충돌체 기준으로 최종 확인한다.

validation_report.json은 원점·모듈·물 표면 분리와 모든 GLB의 새 장면 재임포트 검사를 기록한다. 게임에서 사용하도록 연결하거나 실제 게임 화면을 확인한 결과는 아니다.