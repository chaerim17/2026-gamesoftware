# 교역·정찰 길목 리소스

## 납품 구성

네 세트의 .blend/.glb와 Parts 폴더의 개별 모듈 GLB를 제공합니다.
기존 마을의 나무·낡은 철·천·가죽·돌 재질과 내장 텍스처를 사용했습니다.
1칸=1m, Blender +Z 위, 정면 -Y, 배율 1입니다. GLB는 표준 glTF Y 위로 변환됩니다.

| 세트 | 개별 모듈 |
|---|---|
| Trade_Cargo_State_Kit | Cargo_Platform_Empty/Light/Full, Cargo_Set_Down_Parcel |
| Route_Status_Props | Route_Barrier_Blocked/Cleared, Route_Sign_Fallen/Restored |
| Scout_Equipment_Kit | Scout_Small_Backpack, Scout_Short_Cloak, Scout_Scroll_Map, Scout_Report_Satchel |
| Roadside_Rest_Stop | Rest_Stop_Canopy, Rest_Stop_Cargo_Trestle, Rest_Stop_Bench, Rest_Stop_Cold_Hearth |

## 적재·길목 상태 교체

- 빈/적은/가득 찬 적재대는 모두 바닥 중심 원점이며 같은 위치·회전·크기로 교체합니다.
- 각 적재 상태 파일은 적재대 자체를 포함합니다. 적재대와 상태 모델을 중복 배치하지 마세요.
- 운송 꾸러미는 독립적으로 내려놓거나 획득할 수 있습니다.
- 목책은 길이 약 1.8m의 짧은 이동식 부품입니다. 길 전체를 막는 장벽이 아닙니다.
- Cleared는 원점을 유지한 채 목책 형상을 오른쪽 가장자리로 치웠습니다.
  3m 폭 길을 예시로 중앙 통행 공간을 남깁니다. 실제 차단/통과 판정은 게임에서 연결합니다.
- 쓰러진/복구된 표지판도 같은 원점으로 교체하며 글자 없이 방향 그림만 있습니다.
- 키트 전체 GLB는 상태 비교용 진열입니다. 실제 게임에는 Parts에서 한 상태만 선택하세요.

## 부착 장비

- 배낭·짧은 망토는 chest, 지도는 hand.L, 보고용 가방은 hand.R에 부착합니다.
- attachment_points.json은 기존 Humanoid_TribalWarrior의 실제 기준 포즈에서 계산한
  본 지역 변환행렬을 제공합니다. world = animated_bone_world × matrix_bone_local 입니다.
- 행렬은 Blender 좌표, 행 우선 저장입니다. GLB용으로 연결할 때 축 변환을 적용하세요.
- 각 장비 원점은 부착 기준이며, 지도·가방의 Grip_Point가 잡는 위치입니다.
- 망토는 짧은 고정형 액세서리입니다. 별도의 천 시뮬레이션·새 애니메이션은 없습니다.
- 새 캐릭터나 무기를 중복 포함하지 않습니다.
- Scout_Attachment_Review.blend는 기존 인물 위에 장비를 놓은 정적 검토용 파일이며,
  Previews/Scout_Attached_Front.png와 Scout_Attached_Back.png에서 부착 모습을 확인할 수 있습니다.

## 휴식 장소와 기준점

- 차양·짐 받침·벤치·꺼진 화덕은 독립 모듈입니다. 넓은 바닥판을 붙이지 않았습니다.
- 출입/대기/짐 전달은 세트의 Entrance/Wait_Point/Exit_Point/Handoff_Point를 사용합니다.
- 적재대에는 Inspect_Point/Load_Work_Point/Handoff_Point,
  꾸러미에는 Pickup_Point, 벤치에는 좌우 Sit_Point가 있습니다.
- 같은 역할의 마커 이름은 Blender에서 .001 등 접미사가 붙을 수 있으므로
  parts_catalog.json의 정확한 이름과 지역 좌표를 사용하세요.

## 충돌 및 적용

- 큰 짐·적재대·목책·표지 기둥·차양 기둥·짐 받침·벤치에는 개별 _Collision.glb를 제공합니다.
- 치운 목책은 이동한 형상과 동일하게 충돌도 옮겼습니다. 상태를 바꾸면 충돌 파일도 교체하세요.
- 꺼진 낮은 화덕, 쓰러진 표지판, 착용 장비에는 이동 차단 충돌을 넣지 않았습니다.
- Parts 충돌 파일은 해당 개별 부품과 같은 변환으로 배치합니다. 휴식 세트 전체에
  하나의 큰 충돌 상자를 씌우지 마세요.
- parts_catalog.json에 부품 크기·기준점·예시 좌표·충돌 경로가 있습니다.
- placement_examples.json에 상태 교체와 길 옆 휴식 자리 배치 예시를 기록했습니다.
- 이번 작업은 Blender/GLB 리소스 제작입니다. 게임 배치·상태 전환 코드·스프라이트 아틀라스는 변경하지 않았습니다.
