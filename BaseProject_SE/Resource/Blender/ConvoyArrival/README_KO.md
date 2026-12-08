# 행렬 출발·휴식·도착과 들것 운반

기존 인물·소품을 재사용한 세트와 운반용 들것을 .blend/.glb로 제공한다. 기존 파일은 수정하지 않았다. 미터 단위, Blender Z-up/-Y 전방, GLB Y-up/+Z 전방이다.

## 환경 세트

| 파일 | 내용 |
|---|---|
| Departure_Muster_Markers | 집결 깃대·짐 위치 돌·빈 참가 확인판 |
| Convoy_Roadside_Rest | 기존 깔개·내려놓은 등짐·물주머니·치료 가방 |
| Temporary_Stay_Reception | 작은 받침대·빈 도착 명부·조건 문서·확인 나무패 |
| Arrival_Living_Layout | 도착 전에는 말린 침구와 묶인 짐, 도착 후에는 펼친 침구·베개·생활 도구·도구 바구니 |

각 세트에는 Entrance_*·Wait_*·Work_*·Place_Luggage_*가 있다. Rest_*는 추가 휴식 기준점, Text_*는 글자를 붙일 표면이다. 명부·확인판·문서에는 글자·숫자를 넣지 않았다. npc_anchors.json에 지점 위치가 있다. 모듈과 자식 메시를 함께 이동한다.

Arrival_Living_Layout.blend에는 before/prepared 모듈이 같은 원점·회전·크기로 들어 있다. prepared와 자식 메시를 기본으로 숨겼다. 게임에서는 기본 .glb와 _Prepared.glb를 같은 루트 변환에서 교체한다. 두 상태를 동시에 겹쳐 표시하지 않는다. reuse_manifest.json은 실제 가져온 기존 .blend와 소품 모듈을 기록한다. 넓은 공용 바닥은 없다.

## 들것 원본과 상태

Travel_Stretcher.blend는 빈/부상자 상태를 함께 담았다. Travel_Stretcher.glb는 빈 들것, Travel_Stretcher_Occupied.glb는 누운 부상자가 포함된 들것이다. Patient_Absent와 Patient_Present를 교체하며 두 모듈의 원점은 같다. 부상자는 기존 REF_Rest_Lying 첫 프레임을 정적 메시로 구운 것으로, 들것 위에서 별도 호흡 애니메이션을 재생하지 않는다.

지면에 놓은 들것의 루트는 바닥 중앙이다. 양쪽 목재 레일은 +Y/-Y로 뻗으며 앞은 -Y, 뒤는 +Y다. 손잡이 높이는 로컬 Z=0.18m이고 부상자 배치 루트는 (0,0,0.13)m다. 운반할 때 들것 루트를 Z=0.82m 올려 네 손잡이 높이가 1.0m가 되게 한다. 이 운반 높이에서 두 캐릭터의 발 루트는 지면 Z=0이다.

| 기준 Empty | 들것 로컬 위치(m) |
|---|---|
| Carrier_Root_Front | (0,-1.43,-0.82) |
| Carrier_Root_Rear | (0,1.43,-0.82) |
| Grip_Front_L / R | (+0.34 / -0.34,-1.18,0.18) |
| Grip_Rear_L / R | (+0.34 / -0.34,+1.18,0.18) |
| Patient_Root | (0,0,0.13) |

캐릭터 L은 -Y를 바라볼 때 +X 쪽이다. Grip_*는 hand.* 본의 로컬 (0,0.055,0)m에 맞췄다. Carrier_Root_*의 음수 Z는 들것을 들어 올렸을 때 운반자의 발이 지면에 놓이기 위한 상대 좌표다. 기본 루트가 다른 모델로 이 좌표를 임의로 바꾸면 손이 어긋날 수 있다.

## 운반 동작과 전체 조합

| 파일 | 역할 |
|---|---|
| Stretcher_Carrier_Front.blend/.glb | 기존 짐꾼의 앞쪽 양손 운반 대기·보행 |
| Stretcher_Carrier_Rear.blend/.glb | 기존 젊은 성인 구성원의 뒤쪽 양손 운반 대기·보행 |
| Stretcher_Transport.blend | 두 운반자와 부상자를 올린 들것의 전체 조합 |
| Stretcher_Transport_Idle.glb | 전체 조합의 운반 대기 |
| Stretcher_Transport_Walk.glb | 전체 조합의 운반 보행 |

개별 운반자에는 STRETCHER_Carry_Idle(2초)와 STRETCHER_Carry_Walk(40/30초, 약 1.333초) 루프가 들어 있다. 본 이름·계층·기준 포즈는 기존 캐릭터와 같다. 운반할 때 손에 간섭하지 않도록 등에 멘 큰 짐은 운반용 파일에서 제외했다. 짐꾼 등짐은 휴식·짐 소품으로 따로 배치한다.

모든 보행은 제자리 동작이다. 두 운반자의 보행 재생 시간을 동기화하고, 장면 전체를 기준 속도 0.5m/s로 이동시킨다. 루트 이동·길찾기·운반 상태 전환은 게임에서 처리한다. 대기↔보행은 두 인물에 같은 블렌드(약 0.2초)를 적용한다. 들것은 손에서 손으로 따로 종속시키지 말고 전체 운반 루트를 함께 이동시킨다.

전체 조합 GLB에는 선택한 한 동작과 두 인물의 스킨이 함께 있다. 현재 게임의 쿼터뷰 변환에는 이 전체 조합을 사용할 수 있다. .blend에서 직접 동작을 바꾸려면 두 운반자 모두 Idle 또는 Walk 액션을 선택한다. 제공 GIF는 운반 보행을 동기화한 전체 조합이다. 들것을 들어 올리거나 내려놓는 전환 동작은 포함하지 않았다.

## 선택 이동 부담 동작

Refugee_Elder_Travel.blend/.glb에는 기존 노인 외형으로 ELDER_Slow_Walk(약 1.667초, 기준 0.4m/s)와 ELDER_Rest_Idle(4초)을 넣었다. 기존 보행·대기를 느린 주기로 재생한 동작이며 스켈레톤과 원본 파일은 바꾸지 않았다.

Refugee_Injured_Travel.blend/.glb에는 기존 부상자 외형에 SURV_Injured_Idle·SURV_Injured_Limp(1.6초, 0.32m/s)를 연결했다. 기존 앉기·눕기 휴식과 대화·반응·경계 동작도 유지했다. 절뚝 동작은 기존 ../Survivor/Injured_Survivor에서 가져온 같은 스켈레톤의 클립이다.

## 검증·적용 범위

validation_report.json과 transport_validation_native.json에 상태 동일 원점, GLB 재임포트와 Empty 보존, 운반자 기준 본 행렬, 네 손과 손잡이의 매 프레임 접점, 루트 고정·루프 연결·발바닥 높이를 기록했다. 이동 속도와 재생 배율을 바꾸면 두 운반자에 같은 값을 적용해야 한다. 기존 불씨 담당자·식량/짐/치료 세트·경로 표식·협의 기록은 그대로 조합한다. 게임 내 등록·NPC 상태 전환·행렬 이동·충돌·쿼터뷰 변환은 아직 적용하지 않았다.