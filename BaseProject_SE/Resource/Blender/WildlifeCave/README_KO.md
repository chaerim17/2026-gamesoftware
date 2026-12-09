# 야생 동물과 곰 보스 동굴

미터 단위, Blender Z 위·-Y 전방. 기존 프로젝트의 석재·흙·목재·직물·철·뼈 재질을 사용했다. 게임 코드와 실제 맵 배치는 변경하지 않았다. 쿼터뷰 변환용 GLB와 편집용 .blend를 함께 제공한다.

## 동물

| 파일 기본 이름 | 포함 동작 |
| --- | --- |
| Wild_Boar | Idle, Walk, Run, Warning, Charge_Prepare, Charge, Charge_Recover, Hit, Death, Forage, Sniff |
| Wild_Bear | Idle, Walk, Run, Warning, Swipe_Prepare, Swipe_Strike, Swipe_Recover, Hit, Death, Rear, Rest |
| Bear_Boss | Idle, Walk, Run, Warning, Roar, Swipe/Charge/Slam 각각 Prepare·타격·Recover, Hit, Death |
| Forest_Deer_Expanded | 기존 CER_* 동작 유지, CER_Graze·CER_Alert·CER_Hit·CER_Death 추가 |

각 파일의 GLB는 스킨 메시와 해당 동물의 모든 클립을 포함한다. 사슴 원본 Creatures/Cervid_ForestDeer 파일은 변경하지 않았다. 확장 파일에 기존 모델과 동작을 포함했다. 토끼는 이번 제작에서 제외했다.

일반 곰과 곰 보스는 본 이름·부모·기준 포즈가 정확히 같다. 보스는 확대 변환을 쓰지 않고 넓은 어깨·등의 혹·회색 갈기·흉터·넓은 발과 공격 구성으로 구분한다. `Wild_Bear`와 `Bear_Boss`의 오브젝트 스케일은 동일하다. 스켈레톤 ID 문자열보다 bone 구조를 기준으로 리타기팅한다.

루트는 발 아래 지면 중앙이며 Foot_Origin Empty가 있다. 새 보행·달리기·돌진은 root 본을 이동시키지 않는 제자리 반복이다. 죽음도 root는 고정하고 몸을 옆으로 쓰러뜨린다. 죽음 클립 마지막 자세를 유지하고 반복하지 않는다. 사슴에 원래 있던 회전·점프의 루트 동작은 유지했다.

### 이동과 클립 전환

30fps 기준 새 동물의 Walk는 1~37프레임, 1.2초, 약 0.769m/s. Run은 1~19프레임, 0.6초, 약 3.254m/s. Charge는 1~13프레임, 0.4초, 약 4.881m/s다. 이는 접지 구간의 발 이동 거리로 계산한 권장 게임 이동 속도다. 사슴은 기존 CER_Walk/Run 속도를 JSON에 보존했다.

Walk/Run/Charge는 프레임 1과 마지막이 같은 반복 경계다. 반복 재생 시 마지막 중복 샘플을 한 번만 처리한다. Walk↔Run은 같은 정규화 위상에서 0.12~0.20초 블렌딩하는 것을 시작값으로 권장한다. 공격 준비→타격→회복 및 대기 복귀는 0.08~0.15초 정도의 짧은 전환을 사용하고 발 접점과 실제 게임 타이밍을 확인한다. 서로 다른 공격의 첫 프레임이 동일하다고 가정하지 않는다.

### 공격 타이밍

`wildlife_manifest.json`과 `attack_timing.csv`에 각 클립의 프레임·초, 준비/타격/회복 이벤트를 기록한다. 타격 판정은 게임에서 처리한다. GLB 표준 이벤트 트랙에 의존하지 않고 JSON/CSV를 읽는다.

| 공격 | 준비 | 타격 클립 | 회복 |
| --- | --- | --- | --- |
| 멧돼지·보스 돌진 | Charge_Prepare 1~31, 1.0초 | Charge 1~13, 0.4초 반복. 1~13 타격 활성 | Charge_Recover 1~31, 1.0초 |
| 곰·보스 앞발 휘두르기 | Swipe_Prepare 1~25, 0.8초 | Swipe_Strike 1~19, 0.6초. 5~15 타격 활성 | Swipe_Recover 1~31, 1.0초 |
| 보스 양발 내려찍기 | Slam_Prepare 1~37, 1.2초 | Slam_Strike 1~25, 0.8초. 5~21 타격 활성 | Slam_Recover 1~37, 1.2초 |

돌진은 게임이 거리·시간·충돌 조건에 따라 반복 횟수를 정하고 회복으로 전환한다. 루트 전진이나 자동 피해 판정은 들어 있지 않다. 휘두르기와 내려찍기는 한 번 재생한다. 각 프레임의 시간은 (frame-1)/30초다. 준비·회복 클립을 연결한 전역 시간은 CSV에 함께 제공한다. 블렌딩 시간을 추가하면 이벤트 시간도 게임 재생 정책에 맞춰 조정한다.

### 몸통 충돌

각 동물의 `_Collision.glb`에는 메시와 분리된 단순 몸통 박스가 있다. .blend에서는 COLLISION_* 이름으로 와이어 표시·렌더 숨김 상태다. 위치·크기는 wildlife_manifest/deer_manifest의 body_collision에 기록했다. 머리·뿔·공격 범위를 포함하는 정밀 판정이 아니라 서 있는 몸통의 충돌 프록시다. 쓰러진 상태나 공격 판정에는 별도 게임 판정 또는 포즈에 맞춘 갱신을 사용한다.

## 동굴과 흔적

| 파일 기본 이름 | 구성 |
| --- | --- |
| Bear_Cave_Entrance | 야외 바위 아치, 주변 절벽 조각, 어두운 내부 측면·상부 |
| Bear_Cave_Interior_Kit | 분리된 바닥, 직선·모서리·곡선 벽, 천장, 바위 기둥 |
| Bear_Cave_Entry_Corridor | 약 4.4×6m 진입 통로, 별도 양쪽 벽·천장·바닥 |
| Bear_Cave_Boss_Props | 잠자리, 긁힌 바위, 뼈, 나뭇가지 잔해 |
| Bear_Cave_Reward_Cache | 낡은 보관함, 닫힘/열림 상태, 보급품 |
| Boar_Habitat_Traces | 파헤친 흙, 진흙 목욕 자리, 갈라진 발굽 흔적 |
| Bear_Habitat_Traces | 긁힌 나무, 큰 발자국, 눌린 풀, 걸린 털 |
| Cave_Approach_Warnings | 동물 뼈, 오래된 사냥꾼 가방, 찢겨 걸린 천 |
| Bear_Cave_Encounter | 진입 통로 → 12×12m 보스 방을 조립한 작은 레이아웃 |

모든 기본 이름의 .blend·.glb를 제공한다. 보상함 `_Prepared.glb`가 열린 상태다. 교체 모듈의 원점·회전·크기는 같고 실제 뚜껑 메시의 자세만 다르다. 보상함 내용은 예시이며 실제 보상은 게임에서 정한다.

벽·천장·바닥과 소품은 이름 있는 모듈 Empty 아래에 분리했다. 쿼터뷰에는 `Bear_Cave_Encounter_Cutaway.glb`를 사용하면 된다. 천장과 앞쪽 방 벽을 제외한 파일이다. .blend에서도 해당 그룹은 숨긴 채 저장했고 언제든 다시 켤 수 있다. 기본 Encounter.glb에는 천장과 앞벽까지 들어 있다. 카메라 방향에 따라 측벽도 추가로 숨길 수 있다.

보스 방 중앙 x=-4~4m, y=-4.5~4.5m의 8×9m 영역은 소품·벽 충돌 없이 비워 두었다. 잠자리·바위·뼈는 가장자리다. 보상함 자체는 별도 파일이며 Reward_Position에 배치한다. 이 레이아웃의 보스와 보상함은 Empty만 있고 자동 생성하지 않는다.

Encounter 기준 위치(Blender 좌표):

| Empty | 위치(m) |
| --- | --- |
| Entrance | (0,-14,0) |
| Transition_Inside | (0,-10,0) |
| Exit_Retreat | (0,-15,0) |
| Boss_Spawn | (0,3,0) |
| Boss_Wait | (0,3.5,0) |
| Player_Wait | (0,-5,0) |
| Reward_Position | (4.7,4.7,0) |

출구는 들어온 통로로 되돌아가는 철수 경로다. 별도 막다른 일방통행이나 숨겨진 탈출구는 없다. 경로 표식은 연결 기준이며 내비게이션 메시나 통과 트리거를 생성하지 않는다.

각 환경 세트 `_Collision.glb`는 COL_* 단순 형상과 마커만 내보낸 파일이다. 바닥과 벽은 박스, 곡선 벽은 여러 박스로 근사한다. 발자국·진흙·뼈 같은 통행 가능한 작은 흔적에는 막는 충돌을 만들지 않았으므로 일부 Collision 파일은 Empty만 있다. 천장을 숨기는 것과 천장 충돌을 제거하는 것은 별개이므로 게임의 충돌 정책에 맞게 선택한다. 시각 메시 GLB에는 충돌 메시를 섞지 않았다.

## 미리보기·검증

Previews/Animals.jpg, Environment.jpg, Cave_Layout.jpg와 각 동물 동작 GIF를 제공한다. GIF는 검토용 반복 이미지다. Death 등의 실제 액션은 반복하지 않는다.

`validation_report.json`은 곰 리그 일치, 반복 경계, 제자리 루트, 사지 접점, 죽음의 지면 접촉, 보상함 원점, 중앙 전투 공간과 GLB 재가져오기 검증이다. 실제 게임에서의 쿼터뷰 변환·충돌 엔진 적용·전투 밸런스 검증은 별도다.

제작 스크립트: Resource/_work/build_wildlife_combat.py, extend_forest_deer.py, build_bear_cave.py. 검증: validate_wildlife_cave.py. 패키징: package_wildlife_cave.py.
