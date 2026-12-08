# 정착 조건 조사 리소스

소품 5세트와 애니메이션 주민 1종을 같은 이름의 .blend/.glb로 제공한다. 미터 단위, Blender Z-up/-Y 전방, GLB Y-up/+Z 전방. 게임 등록·배치·쿼터뷰 변환은 변경하지 않았다.

## 파일

| 파일명 | 분리한 구성 |
|---|---|
|Water_Source_Survey_Kit|Spring_Rock_Basin, Spring_Water_Surface, Spring_Trickle, Stone_Intake, Intake_Grate, Intake_Water, Water_Collection_Tub, Collection_Tub_Water, Broken_Channel_Left, Broken_Channel_Right, Channel_Rubble|
|Cultivation_Survey_Kit|Floor_Active_Field, Active_Field_Furrows, Active_Field_Crops, Floor_Fallow_Field, Fallow_Field_Furrows, Fallow_Weeds, Boundary_Stone_Kit, Farming_Tools|
|Housing_Occupancy_Kit|Occupied_Threshold, Occupied_Living_Items, Occupied_Blanket, Occupied_Clothes_Line, Available_Space_Posts, Available_Bedding, Available_Blanket, Occupied_Picture_Marker, Available_Picture_Marker|
|Settlement_Proposal_Records|Proposal_Desk, Record_Water, Record_Farming, Record_Housing, Record_Shared_Work, Tally_Tokens, Tied_Record_Rolls|
|Alternative_Settlement_Workyard|Timber_Repair_Station, Leather_Scraping_Station, Leather_Drying_Frame, Arrival_Supply_Shelf, Common_Work_Notice_Frame|
| Settlement_Survey_Resident | 기존 생활 담당자 외형과 스켈레톤, 대기·보행·대화 및 새 조사 동작 |

## 수원·경작·거주

샘의 돌 구조·물 표면, 취수구·거름망·물 표면, 물통·물 표면, 수로의 파손 부품과 잔해를 따로 옮길 수 있다. Water_Surface* 메시에는 separate_water_surface 속성이 있다. 수면을 숨겨 마른 상태를 연출할 수 있지만 물 흐름·유체 시뮬레이션은 없다.

활성 경작지는 작물과 유지된 고랑, 휴경지는 오래된 끊긴 고랑과 드문 마른 잡초로 구별한다. 두 땅 바닥은 독립 Floor_* 모듈이며 작물·고랑·경계석·농기구도 분리했다. 성장·수확 애니메이션이나 실제 농사 판정은 포함하지 않았다.

거주 표시 세트는 기존 집·천막 앞에 붙이는 생활 흔적과 상태 표식이다. 새 주택을 포함하지 않는다. 사용 중인 자리는 물항아리·바구니·빨래와 채워진 침상 그림으로, 여유 공간은 말린 깔개·여분 담요·빈 침상 그림과 경계 말뚝으로 나타낸다. 표식의 글씨는 비워 두었다. 침구를 펼칠 때는 깔개와 말뚝 위치를 함께 조정한다.

## 기록·공동 작업

Record_Water, Record_Farming, Record_Housing, Record_Shared_Work는 개별 종이 모듈이다. 물방울·작물·집·작업 도구 그림만 있고 본문은 새기지 않았다. settlement_records.json에 게임 UI에서 사용할 수 있는 제안 문구·조사 항목을 제공한다. 모든 항목은 조사 전 상태이며 실제 수량이나 확정 조건을 가정하지 않았다.

공동 작업터에는 목재 보수대·가죽 손질 받침·건조틀·보급 선반·작업 게시판이 있다. 빈 작업 걸이와 두 명의 대기 위치는 연출 기준이며 확정된 수용 인원 수치가 아니다. 수용 가능 인원·노동량·보상은 게임 규칙에서 지정한다.

## 주민 동작

기존 Community_Quartermaster를 재사용했다. Humanoid_TribalWarrior와 본 이름·계층·기준 포즈가 같다. 전체 캐릭터 메시와 애니메이션을 포함하고 별도의 도구는 들지 않는다.

| 클립 | 길이 | 반복 | 용도 |
|---|---:|---|---|
| COMM_Idle | 2초 | 예 | 기본 대기 |
| COMM_Walk | 1초 | 예 | 제자리 보행, 기준 0.6667m/s |
| COMM_Talk | 2.4초 | 아니오 | 기존 절제된 설명 제스처 |
| SURVEY_Inspect_Water | 3초 | 아니오 | 몸을 낮추고 물길 쪽을 살핀 후 일어서기 |
| SURVEY_Tend_Field | 4초 | 아니오 | 몸을 낮추고 작물을 살피고 손질한 뒤 일어서기 |
| SURVEY_Point_Location | 2.4초 | 아니오 | 왼팔로 +X 방향 장소를 가리킨 후 복귀 |

새 동작은 모두 같은 대기 자세로 시작·종료한다. 기본 대기 ↔ 조사/설명은 0.2~0.3초 블렌드를 권장한다. 작업을 계속하려면 한 동작이 끝난 뒤 게임에서 재생을 다시 시작한다. 루트 이동은 없으며 대상 위치에 맞춰 NPC 전체를 회전·배치한다. 손가락 본이나 실제 물·작물 접촉 판정은 추가하지 않았다. 미리보기 GIF는 처음과 끝을 잠시 정지하고 반복 표시하지만 새 동작은 실제 클립에서 반복하지 않는다.

## Empty·검증

Inspect_*는 조사 접근, Work_*는 작업, Handoff_*는 인계, Explain_*는 설명, Arrival_Wait_*는 대기, Entrance_*는 출입 지점이다. Available_Rest_Root는 여유 침구의 캐릭터 배치 기준이다. npc_anchors.json과 GLB 노드에 함께 포함했다. 최상위 *_Root는 (0,0,0)이고 아래 모듈 Empty와 자식 메시를 함께 복제·이동한다. 세트 배치는 부품 사용 예시이며 최종 마을 동선은 프로젝트에서 구성한다.

validation_report.json에 6종 GLB 재임포트, 메시 수·조사 Empty·물 표면 분리, 캐릭터 기준 본 행렬, 루트 고정·발바닥 침투, 조사 동작 시작/종료 일치를 기록했다. 게임 퀘스트·수원 상태·밭 사용 상태·수용 인원·NPC 상태 전환과 충돌체는 구현하지 않았다.