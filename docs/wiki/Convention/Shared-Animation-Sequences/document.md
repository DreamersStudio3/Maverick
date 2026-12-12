---
제목: "애님 시퀀스 공유 경로"
부제목: "애님 시퀀스·몽타주와 이동 사운드의 배치 기준"
최근수정일: 2026-12-12
최근수정자: "Claude"
관련문서:
  - "[[Convention/Content-Folder-Structure/document|Content 폴더 구조]]"
  - "[[Features/Player-Animation/document|플레이어 애니메이션 교체]]"
---

# 애님 시퀀스 공유 경로

| 자산 | 배치 |
| --- | --- |
| 플레이어·NPC 애님 시퀀스 | `Shared/Animations/PC/<기능>/`, `Shared/Animations/NPC/<분류>/<캐릭터>/` |
| 플레이어 무기 시퀀스 | `Shared/Weapons/<무기>/Animations/` |
| 애님 몽타주 | 공격·회피·피격 등 소유 도메인의 기존 경로 |
| 플레이어 이동 사운드 | `Shared/Sound/Locomotion/` |

- 첫 사용처가 하나여도 게임용 시퀀스는 공유 경로에 배치. 추가 도메인의 몽타주가 같은 시퀀스를 직접 참조
- 스탠스 번호·동작별 하위 분류 유지. ABP·블렌드 스페이스·스탠스 데이터는 기존 도메인에서 관리
- 미사용 외부 원천은 기존 `External/Library/`에 보관

## 노티파이 배치

| 노티파이 | 위치 |
| --- | --- |
| 판정 창·회전·회피/입력 창·스탯 회복 정지·감속 등 게임 로직 | 몽타주 |
| 사운드·Niagara·트레일 등 연출 | 애님 시퀀스 |
| 몽타주 섹션 경계에 묶인 연출(`MVAnimNotifyState_SectionBoundSound`) | 몽타주(예외) |

- 몽타주 세그먼트가 시퀀스 노티파이를 그대로 발동
- 같은 시퀀스를 쓰는 몽타주마다 연출이 달라야 하면 시퀀스를 용도별로 복제
