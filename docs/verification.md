# 실행 및 검증

[1챕터 배포 전 체크](release-checklist.md)

- 프로젝트: Unreal Engine 5.8, Windows, C++.
- 오프닝 테스트: NPC 15명과 김씨가 기다리는 전용 승강장, 도착한 열차 문 열림, 23:58 표시, 마당으로 제어 이전 및 이동 확인. 건너뛰기 입력도 별도로 검증했습니다.
- 독립 플레이 시작 테스트: 마당 시작, 주인공 김씨 한 명, 사람형 모델과 역할별 소품을 갖춘 NPC 15명, NPC 머리 위 이름표, 여성 NPC 5명의 일상복과 지정된 NPC의 실루엣 차이, 가까운 NPC 대화, 책방 대화 후 이동·시점 복구, 카메라 복원.
- 화곡역 테스트: 승강장 진입 후 전투, 전리품 획득 및 재방문.
- 화곡역 간판이 보이는 입구, NPC 대화 네 장과 외형 캡처 두 장, 전투 한 장은 에셋을 갖춘 로컬 프로젝트에서 캡처했습니다. 공개 저장소만으로 위 테스트를 실행할 수는 없습니다.

## 1챕터 완료 검증

에셋이 있는 Windows 프로젝트에서 Unreal을 게임 모드로 실행합니다. 세 퍼즐부터 수첩 반환 전 잠금, 오답 신호, 재입장, 직접 탑승 및 엔딩까지 연결합니다. 테스트 폰을 상호작용 지점으로 이동시켜 실제 F 입력 핸들러를 호출하며, 수동 전 구간 플레이나 패키징을 대신하지는 않습니다.

```text
UnrealEditor.exe BeforeTheRainScene.uproject /Game/RainBookshopDialogue -game -RainRpgQA -RainSearchQA -RainTrackZeroQA
```

이 챕터의 퍼즐 진행은 게임을 종료할 때 저장되지 않습니다.

`-RainTrackArtQA`를 위 명령에 추가하면 장식 인스턴스의 등록 및 충돌 제외 상태와 승강장 이동로를 확인합니다. `-RainChapterShot`은 승강장과 탑승 후 객실 장면을 캡처합니다. 승강장·열차 장식은 엔진 기본 메시로 표현해 별도 다운로드가 필요하지 않습니다.

`-RainRpgQA -RainMetroEntranceQA -RainFeatureCapture`로 현대식 역 입구와 기존 진입 안내·NPC 대화를 확인합니다. 입구의 모양은 런타임에서 바꾸며 출입구의 기존 상호작용과 한옥 마당은 유지합니다.

## 캐릭터 비율 확인

- `-RainRpgQA -RainProportionQA -RainFeatureCapture`: NPC 15명의 조정된 비율, 체격별 차이, 대화 및 화면 렌더링을 확인합니다.
- `-RainAvatarQA=male`와 `-RainAvatarQA=female`: 선택 화면에서 두 외형을 전환한 뒤 동일한 외형으로 오프닝과 마당 이동이 이어지는지 확인합니다.

## 캐릭터 동작 확인

- `-RainRpgQA -RainNpcMotionQA`: 마당 NPC가 대화 상대 쪽으로 돌아보고, 상대가 멀어지면 원래 각도로 돌아오는지 확인합니다. 기존 애니메이션이 있는 NPC는 대기 중에도 멈춰 있지 않은지 별도로 점검합니다. 관절이 없는 모델은 방향만 조정합니다.
- `-RainAvatarQA=male -RainMaleArmsQA`: 남자 외형의 대기 손 위치와 외형 전환, 오프닝, 마당 이동 및 다리 동작을 확인합니다.

## 제외한 자료

로컬 저장/설정, 에디터 캐시, 패키징 결과, 원본 맵·Blueprint·모델·음원 등을 제외했습니다. NPC의 게임 내 이름은 하나의 목록을 사용하며 실행 옵션에 따라 바뀌지 않습니다.

## 1챕터 회귀 점검

- `-RainOpeningQA` / `-RainOpeningSkipQA`: 15명 등장, 시간 역행 연출과 건너뛰기 후 같은 플레이 흐름.
- `-RainRpgQA -RainMenuCapture`: 실제 Escape 입력으로 메뉴를 열고, 열린 동안 월드 시각이 멈춘 뒤 다시 Escape로 같은 캐릭터와 시간이 재개되는지 확인합니다.
- `-RainRpgQA -RainSearchQA -RainTrackZeroQA -RainTrackArtQA -RainChapterShot`: 단서, 오답, 문의 잠금·재진입, 승차와 객차 충돌을 확인합니다.
- `-RainRpgJourneyQA`: 선택 전투의 경비 둘·보스·보상·복귀·재입장 경로를 확인합니다.
