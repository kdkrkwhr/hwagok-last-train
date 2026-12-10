# 화곡역 막차

Unreal Engine 5.8으로 만든 싱글 플레이 3인칭 액션 RPG 프로토타입. 책방 앞 마당에서 동네 사람들과 대화하고, 화곡역 승강장에 들어가 전투와 보상을 경험합니다. 실제 역의 구조를 재현한 게임은 아닙니다.

김씨와 15명의 이웃이 화곡역에서 막차를 기다립니다. 열차 문이 열린 뒤 안내판 시계가 23:59에서 23:58로 되감기고, 일행은 익숙한 역에서 낯선 세계로 떨어집니다. 오프닝 후 처음 도착하는 마당은 서로의 단서를 듣는 안전지대입니다. Space로 오프닝을 건너뛸 수 있습니다.

[![김씨가 화곡역 승강장에서 전투하는 장면](docs/images/combat-kim.png)](docs/images/combat-kim.png)

## 마당에서 갈라지는 두 경로

```mermaid
flowchart TD
    opening["외형 선택 · 막차 오프닝"] --> yard["마당 탐험 · NPC 대화"]
    yard --> quest["4번 출구의 단서"]
    quest --> loop["23:58의 반복 · 막차 수색"]
    loop --> track["0번 선로 · 1챕터 엔딩"]
    yard --> dungeon["선택 던전 · 승강장 전투"]
    dungeon --> journal["같은 세션의 처치·전리품 기록"]
    journal -->|재입장| dungeon
```

4번 출구의 단서, 시계, 막차 수색은 [RainExitFourQuest](Source/BeforeTheRainScene/RainExitFourQuest.h)가 관리합니다. 선택 던전의 적은 [RainStationEncounter](Source/BeforeTheRainScene/RainStationEncounter.h)에, 던전을 나갔다 돌아올 때 이어지는 전투 기록은 [RainEncounterJournal](Source/BeforeTheRainScene/RainEncounterJournal.h)에 있습니다.

<details>
<summary>오프닝·이웃 대화·메뉴 캡처 더 보기</summary>


| 열차 문이 열리는 순간 | 시간이 되감기는 순간 |
| --- | --- |
| ![막차가 도착한 화곡역 오프닝](docs/images/opening-last-train.png) | ![안내판이 23:58로 돌아간 오프닝](docs/images/opening-rewind.png) |

| 화곡역 입구 | 마당 · 막차와 책방 |
| --- | --- |
| ![화곡역 간판이 보이는 지하철 입구](docs/images/entrance-courtyard.png) | ![회피 타이밍을 알려주는 NPC](docs/images/npc-story-west.png) |

| 마당 · 기록과 길 안내 | 마당 · 자매와 동네 이웃 |
| --- | --- |
| ![동네의 이야기를 전하는 NPC](docs/images/npc-story-center.png) | ![자매와 동네 이웃의 대화](docs/images/npc-story-east.png) |

[화물표를 챙긴 하역 기사](docs/images/npc-story-workers.png) · [영수증 단서](docs/images/npc-story-notes.png) · [아이들이 그린 그림을 든 안내자](docs/images/npc-story-teacher.png)

[남자 김씨 외형 선택 화면](docs/images/kim-last-train.png) · [일시정지 화면](docs/images/pause-menu.png) · [막차 객차 화면](docs/images/chapter-one-ending.png)

</details>

## 플레이 흐름

- **주인공 김씨:** 시작 화면에서 남자·여자 외형을 3D로 미리 보고 고릅니다. 이름과 능력치, 조작, 이야기는 동일하며 플레이 중 파티 교체는 없습니다.
- **NPC 15명:** 가까운 NPC는 머리 위 이름표로 구분하고, F로 말을 걸 수 있습니다. 낯선 화물표, 사라진 출구, 아이들의 그림 등 15명이 각자의 시점에서 막차의 이상 현상을 이야기합니다. 단서는 대사로 제공됩니다. 인물별 색과 옷차림, 역할 소품으로 구분했습니다. [모델 출처](docs/model-credits.md)
- **3인칭 카메라:** 이동 방향은 시점 기준이며, 벽 때문에 카메라가 당겨졌다가 시야가 확보되면 서서히 돌아옵니다.
- **화곡역 입구:** 5호선 색을 모티프로 한 현대식 역 입구이며, 시간을 되감은 뒤의 한옥 마당과 외형으로 구분됩니다.
- **0번 선로:** 운행수첩을 돌려준 뒤 4번 통로의 ‘00’ 문을 엽니다. 승강장에서는 수첩과 시계가 가리키는 신호를 맞추고, 문이 열린 차량에 직접 탑승합니다.
- **던전 전투와 보상(선택):** 일반 적과 보스, 전리품 획득, 재입장 후 해당 플레이 세션의 상태 유지를 포함합니다.

| 조작 | 키 |
| --- | --- |
| 이동 / 시점 | WASD / 마우스 |
| 점프 / 회피 | Space / Shift |
| 기본 공격 / 스킬 | 좌클릭 / E 또는 우클릭 |
| 대화 / 출입구 | F |
| 메뉴 | Esc |

## 공개본과 실행 범위

이 저장소는 **소스 공개본**입니다. C++ 소스, 입력 및 대표 설정, 전투 데이터, 직접 제작한 간판 두 장, 실제 플레이 이미지를 담았습니다. 마당 NPC는 로컬과 공개판에서 같은 게임 내 이름을 사용합니다. 현실 직업을 기록한 별도 설정 파일은 포함하지 않습니다. Unreal 맵, Blueprint, 모델, 애니메이션 등 바이너리 에셋은 재배포 조건을 확인하기 전까지 제외했습니다. **이 저장소만 클론해서는 게임을 실행할 수 없습니다.**

별도로 권한이 있는 원본 프로젝트의 `Content/`가 있다면 같은 경로 구조로 배치하고, Unreal Engine 5.8 및 Visual Studio C++ Build Tools로 `BeforeTheRainScene.uproject`를 빌드하세요. Windows에서 `Play-RPG.cmd`로 플레이할 수 있습니다. 검증 범위와 공개 제외 항목은 [실행 및 검증 메모](docs/verification.md)에 정리했습니다.
