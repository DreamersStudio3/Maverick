---
제목: "아트록스 임시 스킬셋"
부제목: "대검 Tempo의 아트록스 사운드 연결과 후보 스킬셋 삭제 기록"
최근수정일: 2026-12-11
최근수정자: "Claude"
관련문서:
  - "[[Features/Combat/Skill/document|플레이어 스킬 구조]]"
  - "[[Features/Combat/Combat-System/document|Maverick 전투 시스템]]"
  - "[[Features/Combat/Status-Effect-System/document|상태 효과 시스템]]"
  - "[[Features/Combat/Weapon-Passives/document|무기 패시브]]"
  - "[[Features/Combat/Weapon-Skill-Selection/document|패시브·QWER 통합 스킬 선택]]"
  - "[[Features/Combat/GreatSword-Variants/document|대검 두 종]]"
---

# 아트록스 임시 스킬셋

## 현재 대검 Tempo

`Player_ColossalSword`·`Player_GreatSword`의 `SkillQ`, `SkillQ2`, `SkillQ3`가 `UMVTempoAbility`를 사용한다. 각 애니메이션 시퀀스의 **Tempo Impact** 노티파이 스테이트가 기존 판정 구간을 열고 해당 단계의 `SC_Tempo*_Impact`를 재생한다. 시전음은 별도 PlaySound 노티파이에 있다.

| 영역 | 적 캐릭터 (`AMVEnemy` 파생) | 파괴 가능한 오브젝트 |
|---|---|---|
| 전방 60° 부채꼴, 반경 600 cm | Normal Enemy | Normal NonEnemy |
| 전방 400~600 cm, 폭 260 cm 직사각형 | SweetSpot Enemy | SweetSpot NonEnemy |

- 시전 방향: 액션 시작 시 Yaw 고정(`bLockCastTransform`). 락온 중에는 첫 Tempo Impact 전까지 `LockOnAimTurnRate`(기본 720°/s)로 대상 쪽 등속 회전 후 고정. 회전은 SpringArm보다 먼저 도는 `UMVCombatComponent::TickComponent`에서 적용(타이머에서 돌리면 카메라가 한 프레임 따라 돌아 떨림)
- 두 영역에 걸치면 끝단 우선. 한 판정 구간에서 대상당 한 번. 끝단의 캐릭터는 Airborne, 일반은 Flinch를 요청한다.
- 파괴물은 쿼리 충돌과 피해 수신을 사용한다. Destructible 충돌 채널·액터 태그, Geometry Collection 또는 AnyDamage 수신 오브젝트가 대상이다.
- 구간이 정상 종료될 때까지 적중이 없으면 Miss. 판정 도중 취소하면 Miss를 생략한다. 시퀀스 단독 미리보기에서는 기본 Miss 분기를 들을 수 있다.
- 큐의 정수 파라미터 `TempoImpact`는 Miss(0), Normal NonEnemy(1), Normal Enemy(2), SweetSpot NonEnemy(3), SweetSpot Enemy(4) 순서다. 각 적중 분기는 변형 8개 중 하나를 재생한다.
- 원본 기본 스킨 뱅크의 `Q*_OnHit_miss`는 해당 단 시전음 정지와 두 개의 재생 액션을 함께 호출한다. Tempo의 Miss는 단별 주음(Q1 SFX139, Q2 SFX061, Q3 SFX121)에 공통 보조 변형 하나를 음량 0.35로 섞는다.

## 사운드 위치

- Tempo가 쓰는 아트록스 Q 사운드 129개: `Content/Shared/Weapons/GreatSword/Sound/Tempo/` (`SC_Tempo*_Impact`, 단계·사건별 `SW_Aatrox_*`)
- 몽타주: `Content/PC/Weapon/ColossalSword/Ability/AM_ColossalSword_Skill_Tempo1~3`, Greatsword는 복제본 `PC/Weapon/GreatSword/Ability/Skill/AM_GreatSword_Skill_Tempo1~3`(몽타주 `RateScale` 1.25)

## 삭제 기록

- 2026-12-07: 전용 C++ 삭제 후 부모 클래스를 잃은 아트록스 후보 스킬셋 정리. 참조자 0 확인 후 Ability BP 7개·투사체·패시브 BP, 상태 효과 DA 2개, `Player_GreatSword_Aatrox` 표, 시험 몽타주 5개·전용 시퀀스 3개, 미사용 사운드 200개 삭제
- 복구·재구성이 필요하면 커밋 이력에서 해당 자산 복원
