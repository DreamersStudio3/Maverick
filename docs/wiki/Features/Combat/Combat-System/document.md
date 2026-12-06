---
제목: "Maverick 전투 시스템"
부제목: "현재 공격 실행 흐름과 공격·스킬 구성"
최근수정일: 2026-11-30
최근수정자: "Kwon-Nahoo-Man"
관련문서:
  - "[[Architecture/document|Maverick Architecture]]"
  - "[[Features/Input-to-Action/document|입력에서 Action 실행까지]]"
  - "[[Features/Hit-Stat-HitReaction/document|Hit, Stat, HitReaction]]"
  - "[[Features/Combat/Skill/document|플레이어 스킬 구조]]"
  - "[[Features/Combat/Ranged-Projectile/document|원거리 발사체와 자동 유도 대상 선택]]"
  - "[[Features/Combat/Weapon-Swap/document|플레이어 무기 교체]]"
  - "[[Features/Combat/Box-Damage-Ability/document|박스 범위 피해 Ability]]"
  - "[[Features/Combat/Combat-Feedback/document|전투 피드백]]"
---

# Maverick 전투 시스템

## Combat 소스 분류

| 폴더 | 책임 |
|---|---|
| Common | Ability 기반·박스 피해·적중 해석·발사체 실행 추적 |
| Weapon | 무기 반격·원형·부채꼴 판정 |
| Projectile | 발사체 이동·충돌·표적 선택 |
| Boss | Duelist·ElectricEelMan·TutorialBoss 전용 전투 |
| Passive | 무기 패시브 Ability와 상태 효과 수명 연결 |
| Feedback | 타격 확정 기반 카메라 셰이크·히트스탑 |

- Combat/Tests의 자동화 시험 13개와 전용 friend 선언 제거
- 클래스 이름과 /Script/Maverick 참조 경로 보존, include 경로만 새 소스 위치로 갱신
- Passive의 MVStatusEffectPassiveAbility는 무기 패시브 Blueprint의 부모 타입으로 사용

## 전투 흐름

```mermaid
flowchart TD
    Input["공격 입력"] --> Manager["UMVInputManagerComponent<br/>입력 배분"]
    Manager --> Combat["UMVCombatComponent<br/>공격 입력 규칙·런타임 상태"]
    Combat --> Weapon["UMVWeaponComponent<br/>현재 스타일 공격·장착 Skill Row"]
    Weapon --> Gate{"액션 시작 가능"}
    Gate -->|아니오| Buffer["입력 버퍼 유지"]
    Gate -->|예| Action["UMVActionComponent<br/>Montage 실행"]
    Action --> Notify["Ability Notify<br/>비용 차감·공격 구간 활성화"]
    Notify --> Hit["Ability 구현·충돌 판정<br/>Hit Resolve 요청"]
    Hit --> Resolver["UMVHitResolverSubsystem<br/>피해·그로기·피격 결과 계산"]
    Resolver --> Damaged["AMVCharacterBase::OnHitResolved<br/>OnDamaged 브로드캐스트"]
    Resolver --> Feedback["UMVCombatFeedbackSubsystem<br/>카메라 셰이크·히트스탑"]
    Damaged --> Stat["UMVStatComponent<br/>HP·Groggy·Death"]
    Damaged --> Reaction["UMVHitReaction<br/>피격 표현·행동 취소"]
    Action --> End["Montage 종료<br/>체인·쿨다운 갱신"]
```

## 플레이어 기본 공격

무기 교체·스타일별 공격 선택·듀얼 소드 손별 판정: [[Features/Combat/Weapon-Swap/document|플레이어 무기 교체]]

| 분류 | 현재 동작 |
|---|---|
| Light | Charge 확정 전 좌클릭 해제 시 실행, Charge 사용 불가 시 누름 즉시 실행 |
| Charge | 좌클릭 누름에 `LeadIn` 시작, 유지 시간이 기준에 도달하면 공격 섹션 1회 확정 |
| Sprint Light | 전력질주 조건 충족 시 누름 즉시 실행 |
| Dodge Light | 회피 후속 조건 충족 시 누름 즉시 실행, 전력질주보다 우선 |

- 무기별 `FMVWeaponBasicAttackMap`에 네 시작 Row 저장
- `ChargeCommitTime` 양수값 우선, 미지정 시 `DefaultChargeCommitTime` 0.5초 적용
- 조기 해제 시 Charge 행의 `EarlyReleaseStartSection`과 `EarlyReleaseBlendOutTime` 적용, Light 몽타주에 해당 섹션이 없으면 행의 기본 시작 위치 사용
- Light와 Charge는 다음 단계를 공유하며 공격 확정 시 한 번 전진. 해당 계열에 단계가 없으면 첫 행 사용
- Charge 준비·확정 시 전체 스태미나 비용 확인, 실제 비용은 공격 구간의 Ability Notify에서 차감

## 스킬 시스템

- 입력 인덱스: Q `Skill0`, R `Skill1`, W `Skill2`, E `Skill3`
- 런타임 맵 키: Q `QSkill`, R `RSkill`, W `WSkill`, E `ESkill`
- 입력: 우클릭 Q, Shift+좌클릭 W, Shift+우클릭 E
- 현재 무기 스타일과 슬롯을 기준으로 WeaponComponent의 장착 Row 조회
- 미등록·미지원 스킬 입력 즉시 소비로 Action 종료·무기 교체 후 지연 실행 차단
- `NextChainName`으로 단일 스킬과 연속 스킬 구성
- Chain 진행은 DataTable Row `FName`과 현재 단계 인덱스로 관리하며 런타임 맵 키와 분리
- `ChainAdvancePolicy`: Row별 `Immediate`·`OnHitConfirmed` 단계 전진 정책
- 주 쿨다운·단계 간격·입력 창으로 연속 단계 제어
- Ability Notify 최초 시작 시 비용 차감, 종료 시 체인·쿨다운 갱신
- HUD에 사용 가능 상태·연속 단계·입력 창·남은 쿨다운 투영
- Q 적중 연계·R 게이지·W/E 조합 입력 계약: [[Features/Combat/Skill/document|플레이어 스킬 구조]]

### 무기 스킬 4번 · 캐릭터 중심 원형 공격

- `BP_WeaponSkillCircle`의 Class Defaults → Settings → Circle에서 `Inner Radius`(기본 700 cm)와 `Outer Radius`(기본 1000 cm) 조정
- 대상 캡슐 중심까지의 수평 거리 기준. 내원 미만은 `Flinch`, 내원 경계부터 외원 경계까지는 `Airborne` 요청. 대상 중심의 높이 차는 시전자 캡슐 반높이 이하까지 포함
- `ANS_ActiveAbility` 시작 시 시전자 캡슐 위치·높이 고정. 즉시 1회 검사 후 0.05초마다 360도 검사. 구간 중 진입 포함, 재진입과 영역 간 이동을 합해 대상별 1회
- PIE 표시 기본 활성. 노란 원은 내원 경계, 청록 원통은 외원과 높이 범위. `WeaponSkillCircleTrace`에 요청 반응과 전달 결과 기록. `maverick.WeaponSkillCircle.DebugDraw 0`으로 표시·로그 해제

## Passive 스킬 생명주기

```mermaid
flowchart LR
    Request["Passive Row 적용 요청"] --> Clear["기존 Passive 종료·슬롯 비우기"]
    Clear --> Validate{"Row·Ability·비용·체인 검증"}
    Validate -->|실패| Vacant["Passive 공석"]
    Validate -->|성공| Create["UMVAbilityBase 생성·초기화"]
    Create --> Start["Execute_StartAbility"]
    Start -->|활성 실패| Vacant
    Start -->|활성 성공| Active["활성 Row·인스턴스 보관"]
    Active --> End["명시적 해제 또는 EndPlay"]
    End --> Clear
```

- `UMVCombatComponent`가 QWER 실행 상태와 분리된 Passive 단일 슬롯 소유
- 기존 `FMVSkillDataTableColumn`과 `UMVAbilityBase` 재사용
- Passive Row의 HP·Stamina·MP 비용과 `NextChainName` 기반 체인 사용 금지
- 동일 Row 재적용은 현재 인스턴스를 유지하고 성공 반환
- 교체 실패 시 이전 Passive 복구 없이 공석 유지
- 사망 시 유지, 현재 스타일의 Passive 장착 변경 시 해당 슬롯만 다시 적용
