---
제목: "플레이어 스킬 구조"
부제목: "Q 적중 연계, R 적중 충전형 게이지, W·E 조합 입력의 실행 계약"
최근수정일: 2026-12-05
최근수정자: "Kwon-Nahoo-Man"
관련문서:
  - "[[Features/Combat/Combat-System/document|Maverick 전투 시스템]]"
  - "[[Features/Hit-Stat-HitReaction/document|Hit, Stat, HitReaction]]"
  - "[[Features/Input-to-Action/document|입력에서 Action 실행까지]]"
  - "[[Features/Resource-Recovery/document|기본 재화 회복과 소비]]"
  - "[[Features/Combat/Weapon-Skill-Selection/document|패시브·QWER 통합 스킬 선택]]"
---

# 플레이어 스킬 구조

## 재화 비용과 적중 회복

- `HpCost`: 소비 후 HP 최소 1 보장, 비용 부족 시 실행 차단
- `MpRecoveryPerHit`: 현재 공격의 유효 적중당 MP 회복, 기본값 2·행별 조정
- 행동 중 스태미나 회복 차단과 비용 판정 세부 기준: [[Features/Resource-Recovery/document|기본 재화 회복과 소비]]

## 스킬 슬롯과 조합 입력

| 논리 스킬 | 입력 태그 | 입력 인덱스 | `SkillMap` 키 | 키보드·마우스 | 게임패드 |
|---|---|---:|---|---|---|
| Q (Tempo) | `Action.Input.Skill.Q` | `Skill0` | `EMVSkillSlot::QSkill` | 우클릭 | LB 탭 |
| R (Ultimate) | `Action.Input.Skill.R` | `Skill1` | `EMVSkillSlot::RSkill` | R | LB+Y / LT+RT |
| W (Spatial) | `Action.Input.Skill.W` | `Skill2` | `EMVSkillSlot::WSkill` | Shift+우클릭 | LB+RB / RT |
| E (Reactive) | `Action.Input.Skill.E` | `Skill3` | `EMVSkillSlot::ESkill` | Shift+좌클릭 | Y / LT 탭 |

- 매핑 원본: `IMC_DefaultLocomotion`. 락온 Q·R3, 아이템 사용 F·1·X, 무기 변경 Tab·십자키 좌우
- 게임패드 LB·LT 탭: `UMVPlayerGamepadSkillInput`(`IA_GamepadSkillQTap`·`IA_GamepadSkillETap`)이 해제 시 0.4초 이내이고 누르는 동안 다른 공격·스킬 입력 시작이 없으면 Q·E 제출
- RT 단독 `IA_SkillW`, Y 단독 `IA_SkillE`, 키보드 Shift+우클릭(`IA_SkillW`)·Shift+좌클릭(`IA_SkillE`)도 같은 객체가 제출. 키보드 두 매핑은 `IA_SkillModifier` Chord 트리거라 Shift를 누른 동안 같은 키의 `IA_LightAttack`·`IA_SkillQ`는 Chord Blocker로 막힘. LB+Y·LT+RT는 `IA_SkillR`의 Chord 트리거, LB+RB는 BP Modifier 분기
- 미구현: 아이템 슬롯 선택(CapsLock·휠·십자키 상하), 아이템 핫키 2~4, Tab+휠 무기 선택

- `Action.Combat.Skill.W`·`Action.Combat.Skill.E`: WeaponComponent의 현재 스타일 W·E 장착 Row 사용
- `Skill0`~`Skill3`은 입력 전달용 인덱스이며, 런타임 엔트리는 `EMVSkillSlot`으로 식별
- `IA_SkillModifier`: `Started`에서 활성화, `Completed`·`Canceled`에서 해제
- 좌클릭: 누름 시 Light·Charge 경로 결정. Shift+좌클릭은 위 Chord 매핑으로 E
- 우클릭: 누름 시 Q 1회 제출. Shift+우클릭은 위 Chord 매핑으로 W. 키보드 Q 바인딩 해제
- 게임패드: RB로 Light·Charge, LB 누른 채 RB는 W
- 미등록·미지원 스킬 입력: 즉시 소비하여 무기 교체나 Action 종료 후 지연 실행 차단
- 플레이어 사망 시작: Modifier 상태, 좌클릭 유지 경로, Action 입력 버퍼 초기화
- QWER 전투 HUD는 선택 행의 그림과 실제 사용 키 표시(W·E는 `IA_SkillW`·`IA_SkillE` 매핑에서 Shift 조합까지 읽음), Ability·애니메이션·비용·쿨다운 데이터 조정은 별도 범위

## Q 스킬 적중 연계

### 단계 전진

```mermaid
flowchart TD
    Q1["Q1 사용"] --> Q1Hit{"AttackInstanceId가 일치하는 적중"}
    Q1Hit -->|적중| Q2["Q2 단계 활성화"]
    Q1Hit -->|미적중| Q1Retry["입력 창 안에서 Q1 재시도"]
    Q2 --> Q2Hit{"AttackInstanceId가 일치하는 적중"}
    Q2Hit -->|적중| Q3["Q3 단계 활성화"]
    Q2Hit -->|미적중| Q2Retry["고정 입력 창 안에서 Q2 재시도"]
    Q3 --> Q3Use["Q3 사용 즉시 체인 완료"]
    Q3Use --> Q1Reset["Q1 초기화"]
    Q1Retry --> Q1Hit
    Q2Retry --> Q2Hit
```

| 단계 | `ChainAdvancePolicy` | 전진 조건 |
|---|---|---|
| Q1 | `OnHitConfirmed` | 현재 공격 실행의 적중 확인 후 Q2 활성화 |
| Q2 | `OnHitConfirmed` | 현재 공격 실행의 적중 확인 후 Q3 활성화 |
| Q3 | `Immediate` | 사용 성공 시 적중 여부와 무관하게 체인 완료·Q1 초기화 |

- 적중 확인 필터: 공격자, 현재 Ability, 활성 상태, `AttackInstanceId`, 현재 Row 정책, 단계별 중복 처리 여부
- `OnHitConfirmed` 재시도: 동일 단계 유지와 다음 단계 전진 지연
- 기본 정책 `Immediate`: 기존 기본 공격·단일 스킬·일반 연계 동작 유지

### 체인 시간 기준

| 상태 | 의미 | 갱신 기준 |
|---|---|---|
| `InputWindowCloseTime` | 현재 단계를 성공시킬 수 있는 전체 마감 | 단계 진입 시 설정, `OnHitConfirmed` 재시도로 연장 금지 |
| `LastStageActivationTime` | 직전 시도 후 `InterStageCooldown` 계산 기준 | 각 Ability 종료 시 갱신 |

- 입력 판정 순서: `InterStageCooldown` 확인 후 입력 창 만료·체인 초기화 확인
- 입력 창 만료가 쿨다운보다 빠른 경우: 남은 쿨다운 종료까지 입력 차단 후 Q1 재시작
- Q1·Q2 재시도: 전체 마감 유지와 시도별 쿨다운 재시작의 동시 적용

### HUD

- 메인 슬롯은 현재 선택 행과 그 연계 행의 `Icon` 사용, 누락은 공통 대체 그림으로 표시하며 단계 순서 유지
- 미완성 선택은 아이콘·`준비 중` 표시, 실행 불가 상태를 대기시간이나 미충전 R 게이지로 표시하지 않음

| 표시 | 기준 |
|---|---|
| 메인 슬롯 단계 | 입력 창 유효 시 현재 단계, 만료 시 Q1 |
| 메인 슬롯 쿨다운 | `bChainActive` 동안 현재 단계의 `InterStageCooldown` |
| 작은 체인 타이머 | 입력 창 유효·현재 단계 인덱스 1 이상 |
| 작은 타이머 아이콘 | 현재 단계의 직전 단계 아이콘 |

- Q2 사용 가능 상태: 작은 타이머에 Q1 아이콘
- Q3 사용 가능 상태: 작은 타이머에 Q2 아이콘
- 입력 창 만료 후 쿨다운 잔존: 작은 타이머 숨김, Q1 메인 아이콘에 남은 쿨다운 표시

### 지연 적중 수명 계약

- `OnHitConfirmed` 체인 전진은 Ability 활성 상태에서 수신한 적중만 허용
- 이동형 Q2 ShockWave: 최대 트레이스 도달 시점까지 Ability NotifyState 활성 구간 유지
- Ability 종료가 트레이스 종료보다 빠른 경우: 대미지는 적용되지만 체인 적중 확인은 거절
- ShockWave 속도·최대 거리·트레이스 수명 변경 시 Ability NotifyState 종료 시점 동반 검토

## R 스킬 적중 충전

기존 쿨다운 중심의 R 실행 조건을 적중 충전형 게이지로 교체
게이지 완충 전 R 입력은 실행 없이 소비하며, 완충 상태에서만 Ability 시작 허용

```mermaid
flowchart LR
    Hit["기본 공격·스킬 적중"] --> Valid{"현재 공격의 적 적중"}
    Valid -->|유효·R 제외| Gain["행별 배율로 게이지 적립"]
    Valid -->|무효| Reject["적립 제외"]
    Gain --> Full{"게이지 완충"}
    Full -->|미완충| Consume["R 입력 소비"]
    Full -->|완충| Try["R 실행 시도"]
    Try -->|성공| Reset["게이지 초기화"]
    Try -->|실패| Keep["게이지 유지"]
```

### 충전 기준

| 구분 | `RSkillGaugeGainMultiplier` | 기준 |
|---|---:|---|
| 일반 적중 | `1.0` | 기본 적립량 적용 |
| 다단 히트 적중 | `0.5` | 기본 공격 대비 절반 적립 |
| R 스킬 적중 | `0.0` | R 자체 재충전 차단 |

- 적립 대상: 현재 Ability와 `AttackInstanceId`가 일치하는 적 캐릭터 적중
- 적립량: 기본 적립량과 공격 데이터 행의 배율 조합
- 최대 게이지 초과분: 최대값으로 제한
- 공격 데이터에 배율이 없던 기존 행: 기본값 `1.0` 적용

### 상태 유지와 초기화

| 상황 | 게이지 처리 |
|---|---|
| R 실행 성공 | 즉시 초기화 |
| R 실행 실패 | 현재 값 유지 |
| 플레이어 사망 시작 | 초기화 |
| 무기 교체 | 현재 값 유지 |
| R 미지원 무기 장착 | 현재 값 유지, R 입력 소비 |

- 게이지 완충 여부를 `TrySkill`에서도 재검사하여 직접 호출 경로의 우회 실행 차단
- R의 데이터 테이블 쿨다운을 `0`으로 두고 게이지를 단일 재사용 조건으로 운용

### HUD

- R 슬롯 오버레이: 남은 쿨다운 대신 미충전 게이지 비율 표시
- 슬롯 투명도: 충전 여부와 분리하고 현재 장비의 R 지원 여부만 반영
- 무기 교체 후 복귀: 유지된 게이지 비율을 동일한 슬롯에 재표시
