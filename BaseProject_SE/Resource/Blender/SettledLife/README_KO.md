# 정착 후 공동 생활 리소스

기존 프로젝트와 같은 미터 단위, Blender Z 위·-Y 전방. 석재·목재·철·가죽·직물의 기존 재질 체계를 사용한다. 소품은 독립 모듈이고 넓은 일체형 바닥은 붙이지 않았다. 게임 코드·장면·쿼터뷰 이미지 변환은 변경하지 않았다.

## 세트 구성

| 파일 기본 이름 | 내용 |
| --- | --- |
| Settled_Communal_Cooking | 기존 화덕 돌·재·장작을 재사용한 취사 자리, 솥, 식기, 식재료 바구니, 배식대, 긴 의자. 빈/배식된 그릇 교체 |
| Settled_Shared_Worklife | 수선 작업대, 헐거운/고정된 도구, 수선 전/봉합한 천, 나무망치, 도구 걸이, 의자 |
| Settled_Personal_Life | 기존 깔개·베개, 펼친 담요, 걸어둔 옷, 정리 전/후 개인 짐, 빗·개인 상자·컵 |
| Settled_Epilogue_Messages | 빈 편지, 묶은 전언, 작은 빈 기록판, 기록대·의자 |
| Settled_Optional_Memorial | 이름이 비어 있는 작은 추모석, 천 조각, 비어 있는 유품 받침 |

모두 같은 이름의 .blend와 .glb가 있다. 추모 세트는 실제 사망자가 있을 때만 배치한다. 사망 인물·이름·유품은 임의로 정하지 않았으며 자동으로 장면에 배치하지 않았다.

세 상태 세트(취사·공동 작업·개인 생활)는 기본 GLB가 작업 전, `_Prepared.glb`가 작업 후다. 두 상태의 각 모듈 원점·회전·크기는 동일하다. .blend에는 두 상태가 모두 있고 후 상태가 숨겨져 있다. `preparation_manifest.json`에 교체 쌍과 마커가 있다. 공통 가구를 유지하고 상태 모듈만 바꾸거나 GLB 전체를 같은 변환으로 교체한다.

모든 세트에 `Work_*`, `Handoff_*`, `Sit_*` Empty를 넣었다. Entrance/Inspect도 제공한다. 마커의 전방은 로컬 -Y이며 Sit은 앉는 면의 위치다. `Text_*`는 게임에서 글자를 붙일 표면 위치다. 편지·기록판·이름판 본문은 비워 두었다.

`reuse_manifest.json`은 화덕·깔개·베개의 출처를 기록한다. 원본 파일은 변경하지 않았으며 재사용한 메시·재질을 새 파일에 포함해 외부 파일 없이 열 수 있다. 불 효과는 기존 SettlementFire의 독립 FX를 사용한다. 이 취사 세트에 화덕과 FX를 중복 배치하지 않도록 주의한다.

## 기존 스켈레톤 동작

Community_Quartermaster의 본 이름·부모 관계·기준 포즈를 유지했다. 다른 같은 스켈레톤 구성원도 액션을 재사용할 수 있다. 각 `.blend`에는 네 스켈레탈 액션이 있고, 파일 이름의 동작에 맞는 도구와 참조 소품만 보이게 저장했다.

| 파일 기본 이름 | 액션 | 길이 | 반복 |
| --- | --- | --- | --- |
| Settled_Activity_Serve | LIFE_Serve — 국자로 뜨고 그릇 쪽으로 배식 | 91프레임, 3초 | 아니오 |
| Settled_Activity_Eat | LIFE_Eat — 앉아 그릇을 들고 숟가락으로 식사 | 91프레임, 3초 | 예 |
| Settled_Activity_Repair | LIFE_Repair — 생활 도구를 잡고 나무망치로 수선 | 91프레임, 3초 | 예 |
| Settled_Activity_Handoff | LIFE_Handoff — 두 손으로 물건 내밀고 회수 | 61프레임, 2초 | 아니오 |

각 이름의 .blend·.glb를 제공한다. GLB는 캐릭터 전체 동작, 손 도구와 필요한 참조 가구를 포함하는 동기화된 단일 클립이다. 스켈레탈 동작만 모은 `Settled_Life_Reusable_Actions.glb`에는 네 클립이 있다. 옷과 체형이 다른 인물은 접점과 관통을 추가 확인한다.

30fps 기준 이벤트:

| 액션 | 이벤트 | 프레임 | 시간 |
| --- | --- | --- | --- |
| Serve | Food_Serve | 46 | 1.500초 |
| Eat | Spoon_To_Mouth | 46 | 1.500초 |
| Repair | Tool_Tap | 16 / 46 / 76 | 0.500 / 1.500 / 2.500초 |
| Handoff | Handoff_Ready | 31 | 1.000초 |
| Handoff | Handoff_Window_End | 37 | 1.200초 |

이벤트는 .blend의 액션 마커와 `activity_manifest.json`에 기록했다. GLB 표준 이벤트에 의존하지 않고 게임에서 시간을 사용한다. 배식 양·그릇 상태 변경, 수선 완료 판정, 인벤토리 이전은 게임이 처리한다. 물건 건네기 미리보기에는 받는 사람이 없으므로 끝까지 주는 사람이 물건을 유지한다. 실제 교환 시 Handoff_Ready에서 받는 쪽으로 붙임 관계를 바꾼다.

### 부착·좌석 기준

캐릭터 루트와 root 본은 제자리다. 손바닥 기준은 각 hand.L/R 본 로컬 (0,0.055,0)m. 도구 Empty의 `attachment_bone`, `grip_local`과 액션으로 부착 기준을 확인할 수 있다.

- 국자·숟가락·나무망치는 오른손, 그릇은 왼손이다. 손 도구 +Y가 작업 끝 방향이다. 그릇은 손 접점을 따라 움직이되 수평을 유지한다.
- 건네는 짐은 두 손 사이에 놓는다. 최대 전달 위치는 인물 기준 (0,-0.48,1.11)m, 받는 사람의 대기 마커는 (0,-1.45,0)m다. 상대의 동작과 손 길이에 따라 간격을 조정한다.
- 식사 참조 의자의 앉는 면은 Z=0.485m다. Sit_Eat=(0,0.04,0.485)m이고 인물 루트는 (0,0,0)m다. 다른 의자에서는 의자 면과 골반 위치를 맞춘다.
- 수선 참조 작업대 상판은 Z 약 0.78m, 인물 전방 Y=-0.55m다. 다른 작업대에서는 Work 마커와 높이를 맞춘다.
- 포함된 참조 가구는 각 캐릭터 데모용이다. 실제 마을 세트와 함께 쓸 때 동일 가구를 중복 표시하지 않는다. GLB에서 Blender 축 수치를 직접 복사하기보다는 포함된 Empty를 사용한다.

## 검토 파일

`Previews/Overview.jpg`는 세트 구성, `Previews/States.jpg`는 작업 전후 비교다. LIFE_Serve/Eat/Repair/Handoff.gif는 검토용 반복 미리보기이며 원래 액션의 반복 여부는 위 표를 따른다. 검증 결과는 `validation_report.json`에 있다.

재생성: Resource/_work/build_settled_life_props.py, build_settled_life_actions.py. 검증: validate_settled_life.py. 미리보기 정리: package_settled_life.py.
