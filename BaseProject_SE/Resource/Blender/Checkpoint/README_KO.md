# 잔병 길목 리소스

기존 전사 스켈레톤·무기·방패·목재와 천 소품을 재사용하여 캐릭터 2종, 시설 3세트를 구성했다. 모든 항목은 같은 이름의 .blend/.glb다. 미터 단위, Blender Z-up/-Y 전방, GLB Y-up/+Z 전방. 게임 코드·레벨 배치·쿼터뷰 변환은 변경하지 않았다.

| 파일명 | 내용 |
|---|---|
| Remnant_Toll_Warrior | 한손검·방패, 찢어진 망토, 회수한 어깨 방어구와 무릎 보호구 |
| Remnant_Sentry | 창·방패, 철제 투구, 목 감싸개와 짧은 등 천 |
| Road_Checkpoint_Barricade | 좌측 목재 거부마·상자, 우측 짐수레·바퀴·짐·받침 |
| Remnant_Camp_Props | 기둥과 천막 외피, 침구, 꺼진 화덕, 솥, 보급품, 장비 거치대 |
| Checkpoint_Warning_Signs | 표지 기둥, 교차 창 그림, 깃대, 해진 깃발 |

## 바리케이드 배치

Barricade_Left*와 Barricade_Right* 모듈은 독립 배치할 수 있다. 각각의 Empty와 자식 메시를 함께 선택하여 움직인다. 세트 루트는 바닥 중앙 (0,0,0), 길은 로컬 Y축 방향이다. 기본 배치에서 X=-1.7~1.7m, Y=-3~3m의 통행 공간을 비웠으며 실제 경계 상자 기준 최소 간격은 3.799m다. 가운데를 가로지르는 가로대나 문짝은 없다. 좌우를 이동하면 통행 폭을 다시 확인한다. 넓은 바닥판은 포함하지 않았다.

Entrance_Approach → Talk_TollDemand → Exit_Passage 순서로 길목을 연결한다. Guard_Left/Guard_Right는 기본 경비 배치 지점이며 실제 캐릭터가 서면 동선을 차지한다. NPC의 통과 허용 시점과 옆으로 비키는 이동은 게임에서 처리한다. npc_anchors.json에 지점 위치가 있다.

## 애니메이션

두 캐릭터 파일 모두 아래 6종을 전체 메시·무기·방패와 함께 포함한다. 기존 Humanoid_TribalWarrior와 본 이름·계층·기준 포즈가 같다. 루트 전진 없이 제자리 동작이다.

| 클립 | 길이 | 루프 | 동작 |
|---|---:|---|---|
| REM_Guard_Idle | 2초 | 예 | 방패를 세우고 검/창을 준비 |
| REM_Threaten | 1.2초 | 아니오 | 무기와 방패를 조금 내밀어 위협 후 복귀 |
| REM_Negotiate | 2초 | 아니오 | 무기를 조금 낮추고 절제된 상체 제스처 후 복귀 |
| REM_Allow_Passage | 1.5초 | 아니오 | 무기를 옆으로 낮추고 통로를 허용 |
| REM_Passage_Idle | 2초 | 예 | 통행 허용 자세 유지 |
| REM_Return_To_Guard | 1.2초 | 아니오 | 허용 자세에서 경계 자세로 복귀 |

권장 연결: Guard_Idle → Threaten/Negotiate → Guard_Idle. 통과 승인 시 Guard_Idle → Allow_Passage → Passage_Idle → Return_To_Guard → Guard_Idle. 0.15~0.25초 블렌드로 연결하고 일회성 클립은 마지막 프레임에서 다음 상태로 넘어간다. Allow_Passage의 34프레임은 Passage_Granted 이벤트다. GLB 표준 애니메이션 이벤트가 아니므로 characters_manifest.json을 함께 사용한다. 경계 자세 복귀와 통행 허용의 경계 프레임이 일치하는지 검사했다.

GIF는 일회성 동작을 처음·끝 정지 구간과 함께 반복 표시하는 미리보기다. 실제 게임 클립은 반복하지 않는다. 캐릭터가 정말 길을 비키도록 걷는 동작이나 루트 이동은 포함하지 않았다.

## 검증

validation_report.json에 좌우 통행 폭, NPC 지점 보존, 캐릭터 기준 본 행렬, 루트 고정, 루프 경계, 지면 침투, 상태 전환 경계, 5종 GLB 재임포트를 기록했다. 캐릭터의 보행·전투 AI, 통행료 대화·판정, 충돌체와 실제 프로젝트 렌더링은 별도로 적용해야 한다.