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

검 Attack은 몸통과 어깨가 먼저 회전하는 전방 베기다. 5프레임에 오른쪽 뒤로 준비하고, 9프레임부터 검을 내보내 13프레임에 정면을 베며, 17–23프레임에 몸 반대편까지 지나간 뒤 37프레임에 대기 자세로 돌아온다. 검 타격 창 표식은 10–17프레임, Hit_Peak은 13프레임이다. 창 Attack의 기존 표식은 14–24프레임, 최대 전개 19프레임이다. 위치·방향·루트 회전은 게임에서 처리하며 root는 제자리를 유지한다.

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

검 공격은 manifest의 bake_frames(1, 5, 9, 13, 17, 23, 30, 37)를 사용한다. 준비·타격·마무리 자세를 직접 샘플링하고 AnimationLayout.h의 CombatAttackSamplePhases에 기록한다. 렌더러는 이 비균등 샘플 시각을 사용하며, 검 Hit_Peak 자세가 실제 타격보다 먼저 표시되지 않게 한다. PlayerProgress는 원본 Hit_Peak을 게임 시간 0.16초에 맞추고, 0.56초 동안 준비 → 가속 베기 → 마무리 → 회수를 재생한다.

원본 수정부터 다시 생성하려면 저장소 루트에서 다음 순서로 실행한다. Blender 경로는 설치 위치에 맞춘다. 아래 작업은 리소스 생성이며 게임 빌드나 실행이 아니다.

```powershell
& E:\Blender\blender.exe --background --python Resource/Tools/author_sword_attack.py
python Resource/Tools/bake_resources.py --source Resource/Blender --output Resource/Baked --only-sword
python Resource/Tools/preview_sword_attack.py
```

`--only-sword`는 기존 아틀라스에서 검 외 소스 해시와 프레임 배치를 확인한 뒤 검 캐릭터 그룹만 다시 그린다. 검 이외 소스가 바뀐 경우에는 전체 베이크를 요구한다. 기존 스프라이트 ID는 유지하며 아틀라스 바이너리·PNG·manifest·헤더의 식별자를 함께 갱신한다.

최신 검 공격 미리보기는 `Previews/Sword_Attack_Baked.png`(네 방향 8자세)와 `Previews/Sword_Attack_Baked.gif`(게임 재생 곡선 기준)다. 이전 `Sword_Attack_0..3.png`와 `Combat_MotionSheet.png`는 최초 제작 당시 참고 이미지다. `sword_attack_report.json`은 이번 원본의 루트 고정·시작/끝 자세 일치 및 칼 방향 샘플 기록이며, 기존 `validation_report.json`은 최초 리소스 검사 기록이다. 게임 빌드·실행 검증은 포함하지 않는다.

