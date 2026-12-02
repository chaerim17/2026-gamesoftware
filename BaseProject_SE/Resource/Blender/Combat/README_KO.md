# 검·창 전투 리소스
현재 Resource/Blender/Characters/Humanoid_TribalWarrior.blend의 스켈레톤·본 이름·계층·바인드 행렬을 그대로 사용했다. 원본 캐릭터 파일은 변경하지 않았고 Combat에 완성 캐릭터 변형본을 제공한다.

| 파일 | 용도 |
|---|---|
| Player_Sword.blend / .glb | 검을 든 전체 캐릭터. Sword_* 클립 사용 |
| Player_Spear.blend / .glb | 양손창을 든 전체 캐릭터. Spear_* 클립 사용 |
| Sword_Weapon.blend / .glb | 원점이 주 그립인 별도 검 모델 |
| Spear_Weapon.blend / .glb | 원점이 뒤쪽 주 그립인 별도 창 모델 |
| Weapon_Ground_Pickups.blend / .glb | 동일 메시를 바닥에 놓은 획득용 예시 |
| Icons/Sword_256.png, Icons/Spear_256.png | 실제 모델을 렌더한 256×256 투명 PNG |
| combat_manifest.json | 클립, 그립, 부착 행렬, 바인드 구조 |
| validation_report.json | 본 구조·제자리 루트·루프·재임포트 검사 |
| Previews/Combat_MotionSheet.png | 무기별 전체 캐릭터 동작 비교 |

## 클립
30fps. 두 변형 파일에 동일한 8개 Action이 보존된다. 검 파일은 Sword_*, 창 파일은 Spear_*만 선택해서 변환한다. 한 변형의 무기와 다른 변형의 클립을 조합하지 않는다.

| 접미어 | 프레임 | 반복 |
|---|---|---|
| Idle | 1–61 | 반복 |
| Walk | 1–31 | 반복 |
| Run | 1–21 | 반복 |
| Attack | 1–37 | 단발 |

검 Attack은 전방 수평 베기, 창 Attack은 찌른 뒤 회수다. 타격 창 표식은 14–24프레임, 최대 전개는 19프레임이다. 이 표식은 실제 판정 구현이 아니다. 위치·방향·루트 회전은 게임에서 처리한다. 모든 클립의 root 위치·회전은 기준 포즈로 고정했으며 골반·사지의 보행 동작만 움직인다.

## 부착 좌표
단위 m. 아래 수치는 Blender 원본 좌표 기준이다. 파일의 weapon object 원점은 그립이고 로컬 +Y는 날끝 방향, +Z는 날 넓은 면의 법선이다.

- 주 손: hand.R. 무기 주 그립 = (0,0,0).
- 손 본 → 무기 부착: 이동 (0,0.055,0), 회전 XYZ (0,0,0), 스케일 (1,1,1).
- 열벡터 규약: M_weapon_world = M_character_world × M_hand.R_pose × Translation(0,0.055,0).
- 창 보조 그립: 무기 로컬 (0,0.38,0). 두 손의 중심 간격 0.38m.
- 왼손의 잡는 중심: M_hand.L_pose × (0,0.055,0,1). 오른손 부착 행렬로 계산한 보조 그립에 일치하도록 각 프레임에 구워두었다.
- 검 전체 길이 약 0.97m, 창 전체 길이 약 2.18m. 손 기준 앞으로 뻗는 길이가 다른 모델이다. 게임의 실제 공격 거리 수치는 별도로 정한다.

행렬은 combat_manifest.json에 행 배열로 기록했으며 위 식은 열벡터 곱셈이다. 행벡터 엔진은 전치·곱셈 순서를 맞춰야 한다. GLB는 Y-up으로 변환되므로 원본의 로컬 +Y 날 방향은 GLB 모델 좌표 -Z에 해당한다. GLB를 직접 해석하면 파일의 노드·스킨·inverseBindMatrices를 우선 사용하고, Blender 수치를 변환 없이 덧붙이지 않는다.

## 현재 GLB → 쿼터뷰 변환 흐름
정적 무기 파일만 변환하지 말고 Player_Sword.glb와 Player_Spear.glb를 각각 로드하여 해당 접두어의 전체 캐릭터 애니메이션을 샘플링한다. 무기는 별도 메시 노드이지만 hand.R에 스킨되어 있어 캐릭터와 함께 움직인다. 다른 무기로 바꾸어 변환할 때는 해당 변형본을 선택한다.

게임 코드, GLB 변환기와 스프라이트 시트는 수정하거나 재생성하지 않았다. 실제 게임 화면 반영은 별도 연결 작업이다. 장비 교체 전용 클립은 포함하지 않았으며 초기에는 즉시 변형본을 교체하는 방식을 사용한다.

