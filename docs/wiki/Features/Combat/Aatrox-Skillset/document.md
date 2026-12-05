---
제목: "아트록스 임시 스킬셋"
부제목: "대검 스타일의 패시브·Q1~Q3·W·E·R 후보와 아트록스 사운드 연결"
최근수정일: 2026-12-04
최근수정자: "Claude"
관련문서:
  - "[[Features/Combat/Skill/document|플레이어 스킬 구조]]"
  - "[[Features/Combat/Combat-System/document|Maverick 전투 시스템]]"
  - "[[Features/Combat/Status-Effect-System/document|상태 효과 시스템]]"
  - "[[Features/Combat/Weapon-Passives/document|무기 패시브]]"
  - "[[Features/Combat/Weapon-Skill-Selection/document|패시브·QWER 통합 스킬 선택]]"
---

# 아트록스 임시 스킬셋

## 현재 대검 Tempo

`Player_GreatSword`의 `SkillQ`, `SkillQ2`, `SkillQ3`가 `UMVTempoAbility`를 사용한다. 각 애니메이션 시퀀스의 **Tempo Impact** 노티파이 스테이트가 기존 판정 구간을 열고 해당 단계의 `SC_Tempo*_Impact`를 재생한다. 시전음은 별도 PlaySound 노티파이에 있다.

| 영역 | 적 캐릭터 (`AMVEnemy` 파생) | 파괴 가능한 오브젝트 |
|---|---|---|
| 전방 60° 부채꼴, 반경 600 cm | Normal Enemy | Normal NonEnemy |
| 전방 400~600 cm, 폭 260 cm 직사각형 | SweetSpot Enemy | SweetSpot NonEnemy |

- 두 영역에 걸치면 끝단 우선. 한 판정 구간에서 대상당 한 번. 끝단의 캐릭터는 Airborne, 일반은 Flinch를 요청한다.
- 파괴물은 쿼리 충돌과 피해 수신을 사용한다. Destructible 충돌 채널·액터 태그, Geometry Collection 또는 AnyDamage 수신 오브젝트가 대상이다.
- 구간이 정상 종료될 때까지 적중이 없으면 Miss. 판정 도중 취소하면 Miss를 생략한다. 시퀀스 단독 미리보기에서는 기본 Miss 분기를 들을 수 있다.
- 큐의 정수 파라미터 `TempoImpact`는 Miss(0), Normal NonEnemy(1), Normal Enemy(2), SweetSpot NonEnemy(3), SweetSpot Enemy(4) 순서다. 각 적중 분기는 변형 8개 중 하나를 재생한다.
- 원본 기본 스킨 뱅크의 `Q*_OnHit_miss`는 해당 단 시전음 정지와 두 개의 재생 액션을 함께 호출한다. Tempo의 Miss는 단별 주음(Q1 SFX139, Q2 SFX061, Q3 SFX121)에 공통 보조 변형 하나를 음량 0.35로 섞는다.

## 이전 시험 구현

> 아래는 전용 C++ 삭제 전의 별도 아트록스 후보 스킬셋 기록이다.

## 범위

- 원작 아트록스 키트를 기존 스킬 체인·R 게이지·상태 효과·패시브 슬롯 위에 임시 구성
- 대상 스타일: 대검. 기존 `Player_GreatSword` 행 유지, `PC_GreatSword` 스킬맵에 0포인트 후보로 추가
- 전투 사용: 휴식 거점 `스킬 선택`에서 대검의 패시브·Q·W·E·R 후보 적용
- 제외: 원작 수치 재현, 전용 이펙트·아이콘, R 부활·공포, W 둔화, 기본 공격 사운드

## 구성

| 슬롯 | 행 | Ability | 몽타주 | 동작 |
|---|---|---|---|---|
| 패시브 | `Aatrox_Passive` | `BP_Passive_Aatrox_Deathbringer` | 없음 | 준비 시 다음 기본 공격 적중에 대상 최대 체력 5% 추가 피해·동일량 회복, 12초 쿨다운 |
| Q1 | `Aatrox_Q1` | `BP_Aatrox_Q1` | `AM_PC_GS_Aatrox_Q1` | 전방 60도 부채꼴 600 cm, 400 cm 이상 스윗스팟 |
| Q2 | `Aatrox_Q2` | `BP_Aatrox_Q2` | `AM_PC_GS_Aatrox_Q2` | Q1과 같은 판정, 피해 배율 1.5 |
| Q3 | `Aatrox_Q3` | `BP_Aatrox_Q3` | `AM_PC_GS_Aatrox_Q3` | 원형 550 cm, 380 cm 이상 바깥 고리 스윗스팟 |
| W | `Aatrox_W` | `BP_Aatrox_W` | `AM_PC_GS_Aatrox_W` | 정면 사슬 투사체, 1.5초 뒤 350 cm 안이면 2차 피해·적중 지점으로 끌기 |
| E | `Aatrox_E` | `BP_Aatrox_E` | `AM_PC_GS_Aatrox_E` | 마지막 이동 입력 방향 450 cm 돌진, 입력 없으면 정면 |
| R | `Aatrox_R` | `BP_Aatrox_R` | `AM_PC_GS_R` | 원형 공격 후 10초간 공격 피해 1.2배·이동속도 30% 증가 |

- 표: `Content/Table/Attack/Player/Player_GreatSword_Aatrox`
- Ability: `Content/Characters/Components/Combat/Abilities/Aatrox/`, 투사체 `Projectile/BP_Aatrox_WProjectile`
- 상태 효과: `Content/Miscellaneous/DataAsset/Aatrox/`
- 테스트 대검 `GreatSword_TestGreatSword.WeaponTypeTag`: 패시브 후보 조건으로 `Weapon.Type.GreatSword` 지정

## Q 3단 연계

- `ChainAdvancePolicy = Immediate`: 적중 여부와 무관하게 다음 단계 활성화
- 단계 간격 `InterStageCooldown` 0.5초, 입력 창 4초, 체인 종료 후 주 쿨다운 6초
- 스윗스팟: Row 피해 배율 × 1.7, `Airborne`. 안쪽은 Row 배율, `Flinch`
- 판정: `UMVWeaponSkillAreaWindow` 재사용. 시작 위치·방향 고정, 0.05초 간격, 대상별 1회

## 사운드

| 사건 | 재생 위치 |
|---|---|
| Q1~Q3·W 시전 | 복제 몽타주 `AnimNotify_PlaySound` |
| Q 일반·스윗스팟 적중 | 실행당 종류별 첫 적중 1회, 대상 위치 |
| Q 빗나감 | 적중 없이 Ability 종료 시 |
| W 발사·적중·사슬·끌기 | Ability 발사, 투사체 적중, 2차 판정 성공 |
| E 돌진 | Ability 시작, 18개 변형 무작위 |
| R 시작·종료 | Ability 시작, 버프 효과 제거 |
| 패시브 준비·강화 적중 | 쿨다운 종료, 강화 적중 |

- `FMVAatroxSoundSet`: `Variants` 무작위 1개, `LocalPlayerVariants`는 로컬 플레이어 시전자일 때 겹쳐 재생
- 원본: 다운로드 폴더 `Aatrox-SFX-Ordered`, 폴더 구조 그대로 `Content/ArtAssets/Sound/Aatrox/<분류>/<사건>/SW_Aatrox_<사건>_<번호>` 326개. 폴더 간 같은 SFX도 사건별로 따로 보유
- 시험 몽타주 Q1~Q3·W 시전음: 각 사건 폴더의 `_01` 에셋

## 현재 상태

- 전용 C++ 타입(`Source/Maverick/Combat/Aatrox/`) 삭제. 스킬 로직은 에디터 에셋 기반으로 재구성 예정
- 위 Ability·투사체 BP와 상태 효과 에셋은 부모 클래스가 없어져 재작성 전까지 동작하지 않음
- 몽타주·사운드 131개·표 행 구성은 재사용 가능
