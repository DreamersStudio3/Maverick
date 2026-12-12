---
제목: "무기 종류별 스킬 트리"
부제목: "무기 동작 정의와 무기 종류별 스킬 진행·전투 동기화 계약"
최근수정일: 2026-12-10
최근수정자: "Claude"
관련문서:
  - "[[Features/Combat/Weapon-Skill-Selection/document|패시브·QWER 통합 스킬 선택 설계]]"
  - "[[Features/Combat/Skill/document|플레이어 스킬 구조]]"
  - "[[Features/Combat/Weapon-Swap/document|플레이어 무기 교체]]"
  - "[[Features/Combat/Combat-System/document|Maverick 전투 시스템]]"
---

# 무기 종류별 스킬 트리

## 핵심

- `UMVWeaponSkillMap`은 한 무기 종류(`WeaponType`, `Weapon.Type.*`)의 Skill 후보·기본 행 정적 정의를 소유
- Basic Attack(평타 세트)은 무기 스탠스 `UMVWeaponStanceData::BasicAttacks`가 소유하고 해금·장착 상태 없이 그대로 사용. 2026-12-10 스킬맵에서 이동
- 해금·장착 상태는 개별 무기가 아닌 무기 행 `WeaponTypeTag`별 공유. 같은 종류 태그의 무기는 스킬 진행을 함께 씀
- 2026-12-10 `EMVEquippedStyle` 열거형 삭제, 키를 `Weapon.Type` 태그로 전환. 맨손은 `Weapon.Type.BareHand`, TestSword는 `Weapon.Type.Whip`
- `SkillTreeStates`는 Skill 진행 상태만 관리하고 Basic Attack 상태는 저장하지 않음
- 스킬 포인트는 모든 무기 종류가 함께 사용하는 `UMVWeaponComponent` 소유 재화

## 데이터 소유권

```mermaid
flowchart LR
    Stance["현재 UMVWeaponStanceData"] -->|"Basic Attack 시작 Row 6종"| Weapon["UMVWeaponComponent"]
    Map["UMVWeaponSkillMap"] -->|"Skill 후보 정의"| Weapon
    State["SkillTreeStates"] -->|"해금·장착 상태"| Weapon
    Weapon -->|"현재 스탠스·무기 종류 Row 조회"| Combat["UMVCombatComponent"]
```

- Basic Attack은 Light, Roll Light, Directional Step Light, Backstep Light, Sprint Light, Charge Attack으로 구성
- `UMVCombatComponent`는 DataTable Row를 직접 선택하지 않고 `UMVWeaponComponent`에 현재 스탠스·무기 종류의 Row를 요청
- `SetActiveStance`로 스탠스가 바뀌면 평타 맵만 다시 구성(`UMVCombatComponent::RefreshBasicAttacks`), 장착 시에는 스탠스를 먼저 정한 뒤 전투 맵 갱신

## 초기화와 변경

```mermaid
flowchart TD
    Begin["BeginPlay"] --> Build["무기 종류별 SkillBlueprint·SkillTreeStates 구성"]
    Build --> Save{"유효한 SaveGame 로드 성공?"}
    Save -->|예| Restore["무기·퀵슬롯·스킬 상태·공유 포인트 복원"]
    Restore --> Loaded["복원 완료 후 저장된 무기 상태 적용"]
    Save -->|아니오| Unlock["RequiredPoints <= 0 스킬 자동 해금"]
    Unlock --> Empty{"슬롯이 비어 있는가"}
    Empty -->|예| Equip["순회상 최초 유효 스킬 장착"]
    Empty -->|아니오| Keep["기존 장착 유지"]
    Equip --> Default["기본 무기 또는 맨손 장착"]
    Keep --> Default
    Request["UnlockSkill"] --> Check{"Row·상태·포인트 검증"}
    Check -->|성공| Spend["해금 추가와 공유 포인트 차감"]
    Check -->|실패| Unchanged["포인트·해금 상태 유지"]
    WeaponChange["무기 종류 변경"] --> FullRefresh["Basic Attack 6종과 Passive·Q·R·W·E 전체 갱신"]
    StanceChange["스탠스 변경"] --> BasicRefresh["Basic Attack 6종만 갱신"]
    SkillEquip["현재 무기 종류 EquipSkill"] --> SlotRefresh["변경한 Skill 슬롯만 갱신"]
```

- 잘못된 무기 종류·Row, 중복 해금, 포인트 부족 요청은 상태 불변
- 동일 스킬 재장착은 전투 갱신 없이 성공하는 멱등 처리
- 비현재 스타일 장착 변경은 상태만 저장하고 해당 스타일로 무기를 바꿀 때 전체 전투 맵 갱신
- Basic Attack 또는 장착 Skill Row가 비어 있으면 해당 전투 항목도 비운 상태로 유지
- 기존 CombatComponent Chooser·Fallback API와 설정 제거
- 현재 SaveGame 경로는 `if (0)`으로 비활성화하고 복원 범위를 `Todo:`로 유지

## 공개 API

| API | 계약 |
|---|---|
| `GetWeaponSkillState` | 무기 종류별 `FMVSkillTreeState` 사본 조회, 부재 시 출력 초기화와 `false` 반환 |
| `GetSkillTree` | 무기 종류별 `UMVWeaponSkillMap` 조회, 부재 시 `nullptr`와 `false` 반환 |
| `GetBasicAttackRow` | 현재 스탠스에서 전투 액션에 대응하는 Basic Attack Row 조회 |
| `GetEquippedSkill` | 슬롯별 장착 맵 사본 조회, 빈 태그는 현재 장착 무기 종류 사용 |
| `GetEquippedSkillRow` | 스타일과 슬롯의 현재 장착 Skill Row 조회 |
| `UnlockSkill` | 검증 성공 시 `max(0, RequiredPoints)` 차감과 해금 상태 추가 |
| `EquipSkill` | 해금 Skill의 슬롯 상태 변경, 현재 스타일이면 해당 슬롯만 전투 갱신 |
| `UMVCombatComponent::RefreshSkillSlot` | Passive 또는 Q·R·W·E 한 슬롯만 다시 구성 |
| `GetSkillPoints` | 모든 스타일이 공유하는 현재 스킬 포인트 조회 |
| `AddSkillPoints` | 양수 포인트만 추가, `int32` 초과 요청 거부 |

## 남은 일

- 무기 종류별 스킬 상태·공유 포인트·무기 진행 상태 Save/Load 및 변경 이벤트
