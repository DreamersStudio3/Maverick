---
제목: "대검 두 종: Colossal Sword·Greatsword"
부제목: "몽타주를 복제한 두 무기 종류와 재생 속도 분리"
최근수정일: 2026-12-11
최근수정자: "Claude"
관련문서:
  - "[[Features/Combat/Weapon-Skill-Tree/document|무기 종류별 스킬 트리]]"
  - "[[Features/Combat/Weapon-Swap/document|플레이어 무기 교체]]"
  - "[[Features/Combat/Aatrox-Skillset/document|아트록스 임시 스킬셋]]"
---

# 대검 두 종: Colossal Sword·Greatsword

## 구성

| 항목 | Colossal Sword | Greatsword |
|---|---|---|
| `DT_Weapons_Player` 행 | `ColossalSword_TestColossalSword` | `GreatSword_TestGreatSword` |
| 아이템 태그 | `Item.Weapon.ColossalSword.TestColossalSword` | `Item.Weapon.GreatSword.TestGreatSword` |
| 무기 종류 태그 | `Weapon.Type.ColossalSword` | `Weapon.Type.GreatSword` |
| 스킬맵 | `PC/Weapon/ColossalSword/DA_SkillMap_ColossalSword` | `PC/Weapon/GreatSword/DA_SkillMap_GreatSword` |
| 스킬 표 | `PC/Weapon/ColossalSword/Table/Player_ColossalSword` | `PC/Weapon/GreatSword/Table/Player_GreatSword` |
| 몽타주 | `PC/Weapon/ColossalSword/Ability/AM_ColossalSword_*` 14개 | `PC/Weapon/GreatSword/Ability/` 아래 `Default/BasicAttack/` 평타 8개, `Passive/BasicAttack/` 패시브 스탠스 평타 8개, `Skill/` 공용 스킬 6개 |
| 몽타주 `RateScale` | 1.0 | 1.25 |
| 메쉬 | `Shared/Weapons/GreatSword/ColossalSword/Mesh/SM_WP_P1_ColossalSword` | `Shared/Weapons/GreatSword/Greatsword/Mesh/SM_WP_P1_Greatsword` |

- 공유: 애님 시퀀스(`Shared/Weapons/GreatSword/Animations/`), 사운드(`Shared/Weapons/GreatSword/Sound/`), `BP_WeaponSkill*`
- 애님 레이어: 둘 다 `ABP_PlayerColossalSword`, 무기 행 `AnimLayerClass`로 지정
- 스탠스: Colossal Sword Default `081`, Greatsword Default `001`·Passive `002`(`PC/Weapon/<무기>/Stance/DA_WeaponStance_*`). 패시브 전환은 패시브 '죽음의 검'이 `UMVWeaponComponent::SetActiveStance(Weapon.Stance.Passive)`로 호출. Passive 스탠스는 `Passive_*` 평타 행을 사용
- 해금·장착 상태는 무기 종류 태그별이므로 두 무기가 따로 보유

## 재생 속도

- Greatsword 배속은 복제 몽타주 `AM_GreatSword_*`의 `RateScale` 1.25로 결정, 스킬 표 행 `PlayRate`는 Colossal Sword와 같은 원본 값
- 실제 재생 속도 = 행 `PlayRate` × 공격속도 배수(`bUseAttackSpeed`) × 몽타주 `RateScale`
- 몽타주 노티파이·섹션은 무기별 복제본이라 각각 따로 수정. 애님 시퀀스 수정은 두 무기 모두 영향
- Tempo의 회피·탈출 창은 몽타주 위치 기준이라 배속과 무관하게 같은 구간 유지. 단 `EscapeWindowLeadTime`은 몽타주 시간 단위라 실제 시간으로는 짧아짐

## 메쉬

- 원본 `BuildScale3D` 0.75, Greatsword는 X·Y 0.5625(원본의 0.75배)·Z 0.703125(세로 길이만 추가 1.25배)로 재빌드
- 소켓 `Trace_Start`·`Trace_End`·`Trace_Left`·`Trace_Right`는 최종 메쉬 공간 좌표라 위치를 X·Y 0.75배, Z 0.9375배(0.75×1.25)로 별도 보정
- 무기 판정 반경 `TraceRadius`는 두 행 모두 20 cm

## 검증

- PIE(`BaseBossTestLevel`): Greatsword 평타 실측 1.249배(몽타주 `RateScale` 1.25), Colossal Sword 평타·Q 1.0, 장착 메쉬·스킬 표 연결 확인
