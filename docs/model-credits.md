# NPC 모델 출처

마당 NPC 외형은 아래 스케치팹 인물 모델 6종과 기존 프로젝트의 모듈형 캐릭터를 조합한 것입니다. 게임 이름표는 작품 속 허구 인물 이름이며 모델 제작자나 모델이 닮은 인물의 이름·신원을 나타내지 않습니다. 이 저장소에는 렌더링된 플레이 화면만 포함되어 있고 원본 3D 모델 바이너리는 배포하지 않습니다.

아래 모델은 기존 프로젝트 크레딧에 따라 [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)로 제공되었습니다. 프로젝트에서는 Unreal용 재질·크기·씬 배치를 조정하고 기존 애니메이션 또는 대기 자세를 사용했습니다. 이 버전은 캐릭터별 키와 체형을 조정하고, 기존 프로젝트의 모듈형 캐릭터 세 명에게 긴 바지, 니트 또는 후드, 닫힌 신발을 적용했습니다.

| 모델 | 제작자 | 원본 |
| --- | --- | --- |
| Standing Idle (1) | florah | [Sketchfab](https://sketchfab.com/3d-models/standing-idle-1-026bfd1b33dc42d8b047045a1b249814) |
| Gracy Lee | hong227 | [Sketchfab](https://sketchfab.com/3d-models/gracy-lee-5e0c47f7f7fe453bb4d3c8c7eba356e8) |
| Talk-japanese-man | ddd | [Sketchfab](https://sketchfab.com/3d-models/talk-japanese-man-d2b53829ea1749c9b4d0c2fceaf9fc41) |
| Dan – Enigmatic Watcher (High Quality Ver.) | Sam Naot / Wandering Note Project | [Sketchfab](https://sketchfab.com/3d-models/dan-enigmatic-watcher-high-quality-ver-e4c73e5f682b4ae5bf149dc37a78ce2d) |
| Eric Rigged 001 – Rigged 3D Business Man | Renderpeople | [Sketchfab](https://sketchfab.com/3d-models/eric-rigged-001-rigged-3d-business-man-a46bc9f67aaa415bb4f3241eef900e7f) |
| Asian Guy | thuberchs | [Sketchfab](https://sketchfab.com/3d-models/asian-guy-030fa3fd4bba4139969665b610fa451a) |

시작 화면의 남자 외형에는 ddd의 **Talk-japanese-man** 모델을 사용하며, 기존 플레이어 애니메이션을 적용하도록 골격 자세를 변환했습니다.

## 김씨 야간 외형

ddd의 [Talk-japanese-man](https://sketchfab.com/3d-models/talk-japanese-man-d2b53829ea1749c9b4d0c2fceaf9fc41) ([CC BY 4.0](https://creativecommons.org/licenses/by/4.0/))을 기반으로 머리 볼륨과 턱, 재킷과 바지 실루엣을 다듬고 소재를 다시 만들었습니다. 기존 스켈레톤, 스킨 가중치, UV를 유지합니다. 원본 NPC 모델과 여성 주인공은 변경하지 않습니다.

준비된 로컬 M01을 사용합니다. 모델 및 Unreal 바이너리는 공개 저장소에 올리지 않습니다.

1. NumPy와 Pillow가 설치된 환경에서 파생 모델을 생성하고 확인합니다.

   ```bash
   python Scripts/make_kim_nightshift.py <prepared-M01.glb> <project>/Saved/KimStyle/KimLastTrain.glb
   python Scripts/test_kim_nightshift.py <prepared-M01.glb> <project>/Saved/KimStyle/KimLastTrain.glb
   ```

2. UnrealEditor-Cmd로 프로젝트를 열고 `-run=pythonscript -script=<project>/Scripts/import_kim_nightshift.py -unattended`를 실행합니다.
3. 게임 모드에서 `-RainAvatarQA=male -RainMaleArmsQA -RainKimStyleQA`로 캐릭터 선택, 오프닝, 이동을 확인합니다. 새 에셋이 없는 환경에서는 기존 야간 외형 또는 원본 모델을 사용합니다.
