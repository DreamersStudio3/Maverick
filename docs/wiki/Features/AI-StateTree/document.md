---
제목: AI StateTree
부제목: StateTree 감지·판단·Action 실행 경계
최근수정일: 2026-12-03
최근수정자: Codex
관련문서:
  - "[[Architecture/document|Maverick Architecture]]"
  - "[[Features/Duelist-Chain-Pull/document|Duelist 돌진 사슬 스킬]]"
  - "[[Features/Duelist-Resonance/document|Duelist 공명 폭주]]"
  - "[[Features/Boss-Intro/document|보스 등장 연출]]"
---

# AI StateTree

## 플레이어 애니메이션 마네퀸 보스

- 에셋 위치: `/Game/Characters/NPC/Boss/MannequinBoss`, 배치 맵: `/Game/Characters/NPC/Enemy/Level/MannequinBossLevel`
- `BP_MannequinBoss`는 `AMVEnemy`를 상속한 `AMVMannequinBoss` 기반, Manny 메시·플레이어 `ABP_Base`와 한손검 레이어 사용
- `UMVMannequinLocomotionComponent`가 애니메이션 초기화·교체 시 `ABP_PlayerOneHand` 연결, `WalkDistance=1000cm` 초과 대상은 걷기, 이내는 달리기 요청; 공격 사거리 안에서는 StateTree의 대시·공격이 우선
- 플레이어 `DA_LocomotionStance_081`의 전후좌우 걷기·달리기 재사용, 속도는 CharacterBase·StatComponent 기준; Windows UE 5.8 PIE에서 걷기 200cm/s·달리기 500cm/s와 발 본 자세 변화 확인
- `WalkDistance=0`은 원거리 걷기 비활성화, 기존 BP는 `Scripts/Editor/ConfigureMannequinWalkDistance.py`로 1000cm 적용 가능
- `AMVMannequinBossController`가 시야와 1200cm 거리로 플레이어 인지, 1800cm 초과 시 해제, 전용 StateTree는 Chase → ApproachDash 또는 Attack → Chase 반복, 선택된 회피는 Evasion → Chase
- `FMVMannequinChaseTask`가 추적 시작 시 대시 확률 추첨, 생성 초기값 `ApproachChance=50%`·방향 가중치 왼/오른/앞 `30/30/40`, 두 구간 이동은 기존 접근 컴포넌트 담당
- 추적·대시·공격 선택의 기준은 `Approach.AttackRange` 하나, 기본 220cm; 수평 거리와 CharacterMovement의 허용 높이 차로 판정, 별도 Task 공격 거리 제거
- 범위 밖에서만 이동 입력, 진입 시 입력·잔여 속도 정리 후 Chase 성공 전환; ApproachDash 조건을 먼저 검사하고 확률 미선택·재사용 대기·경로 불가·캡슐 접촉이면 Attack 즉시 선택
- 마네퀸은 `bUseAttackRangeForDash=true`, `DashStartDistance` 미사용·편집 항목 숨김; 다른 보스의 기존 거리 방식은 기본 false로 유지, 기존 BP·트리는 `-CombatRangeOnly`로 갱신
- 마네퀸 접근 대시는 `bUseAnimationRootMotion=true`, 몽타주의 루트 이동을 CharacterMovement가 캡슐에 적용, `MoveToForce` 미사용; 기존 다른 보스의 거리 기반 방식은 설정으로 유지
- 이동량은 애니메이션 기준, `DashPlayRate=1`은 각 Step 1초·약 2.9m, 두 구간 완료 후 공격; 기존 `SideDistance`·`ForwardDistance`·`Duration`은 애니메이션 방식에서 미사용·편집 항목 숨김
- 대시 중 방향 보정 없이 시작 방향 유지, 플레이어 캡슐 접촉 시 조기 종료 후 공격, 대시 완료 후에는 대상이 범위를 벗어나도 후속 공격 실행
- 루트 이동 경로를 0.05초 간격으로 추출해 벽·발밑 검사, 접근 대상 접촉은 사전 취소 사유에서 제외하되 실제 캡슐 충돌 유지
- 대시 동작은 플레이어 `AM_1H_Step_F/L/R`의 보스 전용 복사본 사용, `Approach / Animation`에서 전방·좌·우 몽타주 지정
- 마네퀸 보스는 `Approach.DashMaterial=None`으로 원래 머티리얼 유지, 전용 발광 머티리얼 제거; 재생성 코드도 발광 머티리얼 생성·연결 제외, 기존 다른 보스 설정은 공용 컴포넌트에서 유지
- 두 번째 구간은 전방 몽타주 재시작, 재생 중 `RootMotionFromMontagesOnly` 사용, 종료·중단 시 이전 모드와 잔여 속도 정리
- 왼쪽 첫 구간은 추출한 루트 이동량 95%에서 전방 스텝으로 조기 연결, 남은 마무리 자세 대기 제외; 오른쪽·전방 첫 구간과 후방 회피의 종료 기준 유지
- 마지막 전방 대시→공격은 몽타주 활성 종료 기준 유지, 별도 대기 타이머 없음; 1.5배속·30fps 표본에서 관측 이동 95% 완료→공격 약 0.13초, 마지막 대시 관측→공격 1프레임 이내
- 스킬 몽타주 BlendIn 0.25초와 효과 알림 시점을 상태 전환과 구분, W 사슬은 시작 후 0.35초 알림·약 0.367초에 투사체 관측; 블렌드와 알림은 서로 겹치는 구간
- 플레이어 전용 무적·입력 차단 알림 제거, 대시 종료·중단 시 대시 몽타주만 정리, `-DashAnimationOnly`로 BP 연결과 몽타주 3개만 갱신
- 전용 공격 테이블은 기본 공격 2개·SkillQ·SkillW 순환, 몽타주는 플레이어 애니메이션·Q 박스 판정과 W 사슬은 기존 Ability 재사용
- 보스 전용 `Attack1/2`·`SkillQ/W` 몽타주의 `TargetRotation` 트랙에 `ANS_RotateActor` 적용, `InterpSpeed=5`로 `AttackTarget` 방향 추적, 기존 피해·스킬 알림 유지
- 회전 구간은 몽타주 시작부터 종료 0.02초 전까지, 공격 몽타주 재생성 후 `Scripts/Editor/ConfigureMannequinAttackRotation.py`로 재적용, 중복 추가 방지와 명시적 패키지 저장 사용
- `UMVMannequinDodgeChanceComponent`가 대상 플레이어의 공격·스킬 시작 구독, 몽타주·시퀀스에 기존 공격 예고 Notify가 있으면 해당 경로 사용, 없는 공격만 기존 Enemy 공격 알림으로 연결
- 기본 회피 확률 20%·플레이어에게 유효 피해를 받을 때마다 +10%·100% 확정 선택, 회피 몽타주 시작 시 20% 초기화; 사망·그로기·공중·중단 불가 액션·회피 중에는 선택 제외
- Chase·ApproachDash·Attack의 공격 알림이 Evasion으로 높은 우선순위 전환, 기존 `FMVEnemyDodgeActionTask`와 `FMVDuelistWaitForEvasion`이 몽타주·후방 이동 종료 대기
- `DT_MannequinBossDodge.BackStep`은 후방 Step 복사본·재생 속도 1배·루트 이동 약 2.9m/1초, 무적 구간만 보존하고 플레이어 입력·회복 알림 제외; 확률 규칙과 Evasion 전환 유지
- `Scripts/Editor/ConfigureMannequinDashRootMotion.py`로 기존 BP·회피 테이블에 애니메이션 방식을 적용, 플레이어 원본 시퀀스는 읽기만 수행
- 별도 `UMVMannequinAttackRangeComponent`가 같은 `AttackRange`로 보스 발밑 원 표시, 노랑은 범위 밖·초록은 대상 진입·빨강은 공격/스킬 실행 중, 실제 피해 판정 범위와 구분
- 표시 설정은 `BP_MannequinBoss → AttackRangeDisplay`, `ShowAttackRange`는 공격 원·`ShowWalkRange`는 하늘색 걷기 경계 원을 독립 제어; 보스별 선 묶음을 매 틱 교체하고 표시 해제·등록 해제 시 해당 보스의 선만 제거
- 걷기 원 반경은 `BossLocomotion.WalkDistance` 직접 참조, 원 밖은 걷기·원 안에서 공격 사거리 밖은 달리기, 값 변경 즉시 반영·0이면 걷기 원 생략: [두 경계 표시](attachments/boss-walk-range.png)
- Windows UE 5.8 고정 30fps PIE의 7개 행동 사례에서 진입 후 1프레임 내 전환 확인, 220cm 원 3색과 숨김 화면 확인: [사거리 표시](attachments/boss-attack-range.png)
- Windows UE 5.8 화면 렌더링 PIE에서 세 방향 대시·일반 접근·기본 공격과 Q/W 자동 선택·HUD 커서 열기/닫기 확인, 피해량 0 로그는 기본 공격력 1과 방어력 차감 구성으로 별도 조정 필요
- 검증 범위·미관측 항목·기존 UI 초기화 오류: [마네퀸 보스 검증](attachments/mannequin-boss-validation.json), 입력 회귀 검사 `Maverick.Cinematics.BossIntro` 성공
- `MVMannequinBoss` Commandlet은 전용 에셋 재생성 도구, 기존 플레이어·Duelist 원본 에셋은 변경하지 않음

### 보스 설정 통합 창

- 진입: 편집기 `Tools → 마네퀸 보스 설정`, 콘솔 `MV.BossTuning`; 현재 대상은 `BP_MannequinBoss`
- 기본값 편집과 `기본값 저장`으로 BP·변경된 보스 공격/회피 표·인지 Config 저장, 검색은 속성 이름 기준; Unreal 단위 표시가 m/s이면 `200 cm/s`처럼 단위 포함 입력 가능

| 묶음 | 주요 조절 항목 | 원본 |
|---|---|---|
| 기본 스탯 | 걷기·달리기·질주 속도, 공격력, 최대 체력 | `StatTuning` |
| 이동·대시 | 걷기 경계, 공격 사거리, 접근 확률, 재생 속도, 재사용 대기, 방향 가중치 | `BossLocomotion`·`Approach` |
| 선회·회피 | 거리·시간·확률, 회피 기본값·피격 증가량·인지 범위 | `StrafeMovement`·`DodgeChance` |
| 표시·인지 | 범위 원 표시·색·두께, 인지·해제 거리 | `AttackRangeDisplay`·Controller Config |
| 공격 행 | 공격별 배율·쿨다운·몽타주·재생 속도, 후방 회피 행 | 보스 전용 DataTable |

- 기존 컴포넌트 속성 직접 편집, 공격 행은 편집 버퍼 확정 전에 원본 테이블을 트랜잭션에 기록; 창 상단 되돌리기·다시 실행 제공
- `UMVMannequinStatTuningComponent`는 저작 수치 원본, 공용 `StatComponent`는 실제 수치·이벤트 소유; 스탯 표 로드 후 공개 Setter로 적용하고 재로드 구독은 EndPlay에서 해제, 최대 체력 변경 시 현재 체력 비율 유지
- 전환 전 PIE 실측 기준 유지: 속도 200/500/750cm/s, 공격력 1, 최대 체력 100000; 플레이어 공용 스탯 표·공용 Stat 구현 변경 없음
- 후방 회피 행의 몽타주 변경 저장 시 `DodgeChance.EvasionMontage`도 같은 자산으로 연결, 회피 확률 초기화와 루트 모션 감시의 참조 일치
- 인지 거리는 `Config/DefaultGame.ini`의 `MVMannequinBossController` 설정, 마네퀸 인스턴스 공통; 다른 보스 Controller 설정과 분리
- `실행 중 보스`는 PIE의 첫 마네퀸에 임시 적용, 저장·편집기 Undo 불가·플레이 종료 시 복구; PIE 중 기본값 편집·저장·되돌리기 잠금
- 범위 표시 최적화: 단위원 65개 점 재사용, 위치·반경·색·두께 동일 시 선 재작성 생략; 표시 해제·등록 해제 시 해당 보스 선만 제거
- Windows UE 5.8 고정 30fps PIE에서 정지 60프레임 선 재작성 0회·범위 표시 6개·선회 9개 사례와 스탯/회피 수치 적용 검증; 전체 프로젝트 FPS 향상·다른 맵·패키징 미측정/미실행
- 실제 검색 화면: [통합 설정 창](attachments/mannequin-tuning-panel.png), 저장·재로드와 검증 범위: [조절·최적화 검증](attachments/mannequin-tuning-validation.json)

### 마네퀸 전용 선회 이동

- `UMVMannequinStrafeComponent`가 선회 방향·거리 보정·주시·재사용 대기 소유, `FMVMannequinStrafeTask`는 상태 수명만 연결; 기존 공용 `MVStrafeMoveTask`와 플레이어 코드 유지
- 설정 위치: `BP_MannequinBoss → StrafeMovement`, `Chance=50%`, `MinDistance=300cm`, `MaxDistance=600cm`, `DesiredDistance=400cm`, `MinDuration=1초`, `MaxDuration=2초`, `Cooldown=3초`, `ClockwiseChance=50%`
- 접선 방향 이동과 목표 반경 보정 조합, 현재 `AttackTarget`을 AI 주시 대상으로 지정; 선회 중 기존 걷기 속도·플레이어 방향별 이동 애니메이션 재사용, 종료 시 입력·회전·주시 복구
- 기존 `MVDuelistDash::HasPath`의 캡슐·발밑 검사 재사용, 양쪽 경로가 막히면 진입 제외; 실행 중 진행 방향이 막히면 한 번 반전하고 이후 막힘에는 종료
- 확률 미선택과 선회 종료 시 재사용 대기 적용, 공격 범위 안은 진입 제외; 완료·범위 이탈 후 Chase의 기존 대시·공격 판단 재개
- `MVMannequinBoss -StrafeOnly`는 해당 BP와 StateTree만 저장, 기존 접근 확률·대시 재생 속도·공격 범위 보존

```mermaid
stateDiagram-v2
    Chase --> Strafe: 거리·확률·경로·재사용 조건
    Strafe --> Chase: 시간 종료·공격 범위 진입·원거리 이탈·경로 차단
    Strafe --> Evasion: 기존 공격 인지·회피 선택 이벤트 / 높은 우선순위
    Evasion --> Chase
```

- Windows UE 5.8 고정 30fps `MannequinBossLevel` PIE에서 9개 기본 사례와 장애물 반전·양쪽 차단·명시적 중단 복구·후방 회피 중단 통과, 선회 속도 200cm/s·주시 각도 오차 최대 약 1.1도; 다른 맵·패키징 미실행: [선회 검증](attachments/mannequin-strafe-validation.json)

## 실행 흐름

```mermaid
flowchart TD
    StateTree["StateTree 에셋"] --> Sensing["FMVGlobalSensingTask"]
    Sensing --> Context["FMVAICombatContext"]
    Context --> Decision["FMVCombatDecisionCondition"]
    Decision --> Tasks["Attack / Movement / Strafe<br/>HitReaction / Death Task"]
    Tasks --> Action["ActionComponent"]
    Tasks --> Cooldown["Action Cooldown"]
```

## 문맥과 실행 경계

- `FMVGlobalSensingTask`: 거리, 각도, LOS, 전투 영역, 이동 경로, 실행 상태, Cooldown 갱신
- Condition: 공유 문맥 판정
- 상태 우선순위·Property Binding: StateTree 에셋 순서 소유
- 공격 경로 A: `EnemyCombatAction -> Enemy -> CombatComponent -> ActionComponent`
- 공격 경로 B: `SelectAndExecuteAttack -> ActionComponent`
- `AMVAIController` AIPerception `TargetActor`: Controller 감지 경로
- GlobalSensing 현재 플레이어 탐색: 별도 타깃 탐색 경로
- StateTree Component 조립·배치: Blueprint 책임
- 탐색 순서: Controller BrainComponent → 기타 Controller Component → Pawn Component
- 보스 등장 대기: `AMVBossIntroTrigger`의 자동 AI 정지와 K/L 수동 활성화 허용, 실제 재생 구간만 `bBossIntroBlocked` 적용; 자연 종료 시 `SetBossCombatEnabled(true, PlayerPawn)`으로 대상 연결·전투 시작, 기존 관람 기록과 무관하게 새 플레이에서 재생
- 명시적 AI 제어 요청의 `OnBossCombatControlRequested`로 수동 공격 시험 해제, K는 기존 대상 유지·AI 시작, L은 플레이어 대상 지정·AI 시작; [[Features/Boss-Intro/document|보스 등장 연출]]·[[Features/Boss-Attack-Test/document|보스 공격 시험 UI]] 참조

## 보스 트리 초기화 실패 복구

- 증상: K·L 활성화 후에도 `IsRunning=false`, `The State Tree schema is not ready to run` 오류
- 확인된 원인: 상위 트리의 Search·Attack 연결 대상이 실행 가능한 컴파일 상태를 갖추지 못해 상위 트리 컴파일 실패
- 복구 순서: `ST_Search_Default` → 보스별 `ST_*Boss_Attack` → 보스별 `ST_*BossAIStateTree` 컴파일·저장
- Eelman 상위 트리의 Attack 연결 대상: `ST_EelmanBoss_Attack`, Duelist 공격 트리 연결 제거
- Windows UE 5.8 PIE 검증: K 입력 후 두 보스 스플라인 이동·속도 180cm/s, L 입력 후 플레이어 대상 지정·이동 확인
- 검증 범위: 현재 `BaseBossTestLevel` 배치 인스턴스와 K·L 입력, 패트롤·추적 전환 / 모든 맵과 전체 공격 패턴은 미검증
- 측정 자료: [보스 이동 복구 검증](attachments/boss-movement-recovery-validation.json)

## StateTree 계약

### Spline 패트롤

| 구성 | 책임 / 설정 |
|---|---|
| `/Game/Characters/NPC/BaseBoss/Patrol/BP_PatrolPath` | Actor Blueprint의 `PatrolSpline`, 레벨에서 곡선점 편집 |
| `AMVEnemy.PatrolPath` | 레벨에 배치한 경로 Actor 참조, 보스 Details → `AI / Patrol`에서 지정 |
| `FMVAIPatrolTask` | Spline 연속 추종·순찰 속도/회전 설정 적용과 복구 |
| `ST_Search_Default` → `Patrol` | 기존 `AI Patrol` Task 유지, 랜덤 목적지 이동은 Spline 추종으로 대체 |

- `BaseBossTestLevel`의 `Duelist_PatrolPath`와 `BP_Duelist` 연결, 기본 8개 곡선점의 닫힌 경로 예제
- `PatrolSpline` 점 선택·이동으로 경로 편집, `Closed Loop` 활성 시 순환·비활성 시 양 끝 왕복
- 기본 Task 값: `PatrolSpeed = 180cm/s`, `LookAheadDistance = 120cm`, `TurnRate = 180°/s`, 열린 끝 방향 전환 거리 `AcceptanceRadius = 75cm`
- 실제 발 위치의 최근접 Spline 거리에서 앞선 목표점 계산, `AddMovementInput` 사용; 지점 통과·순환 중 `Running` 유지
- 순찰 상태는 StateTree 실행 상태, 설정 복구 여부는 이벤트 구독 핸들로 관리; 목표점은 Tick 내부 지역 계산
- `LookAheadDistance`의 실제 적용 범위는 1cm부터 전체 길이의 1/4까지, 큰 값은 급커브의 경로 이탈 증가 가능
- `AMVCharacterBase.OnLocomotionSettingsUpdated`: 공통 이동·회전 설정 갱신 이후의 연결 지점, 속도·회전 정책은 Patrol Task 소유
- Task의 약한 이벤트 구독으로 매 갱신 뒤 순찰 설정 적용, 이동·회전 비활성 상태의 잠금 보존; 대상 발견·실패·Exit에서 구독 해제와 기존 설정 복구
- 유효한 `AMVAIController.TargetActor` 발견 시 순찰 종료·`Succeeded` 반환, 후속 Chase 선택은 기존 StateTree 전이 책임
- 경로 참조·Spline 부재와 10cm 미만 경로는 `Failed`, 경로 Actor에 Spline 하나 배치 필요
- CharacterMovement의 충돌·중력 사용, NavMesh 자동 우회는 미포함; 경로를 장애물과 겹치지 않도록 배치

2026-11-03 / Codex / Windows / Unreal Engine 5.8.3 실제 실행 검증

- 일반 `MaverickEditor Win64 Development` 빌드 통과, XGE 라이선스 비활성·기존 `UButton::IsFocusable` 직접 접근 폐기 예정 경고 포함; 현재 Windows Editor 컴파일·링크 확인
- 기존 `Maverick.Cinematics.BossIntro` 회귀 자동 검사 통과, 격리 월드의 게임 화면 부재 경고 2건 포함; 실제 화면 표현의 증거 범위 제외
- 실제 `BaseBossTestLevel` PIE: 약 2,815cm 닫힌 경로 1회 순환, 준비 구간 이후 약 180cm/s 유지·순환 이음새 정지 없음 확인
- 해당 평지 예제의 준비 구간 이후 경로 오차 최대 약 7.45cm, 급커브·임의 지형의 동일 오차 보장 제외
- 공개 전투 제어 함수로 대상 지정 후 순찰 종료·기존 이동/회전 설정 복구 확인, 자동 시야 감지 자체의 회귀 검증 제외
- 열린 경로 끝에서 진행 거리 감소로 왕복 확인, 순찰 중단 이후에도 기존 설정 유지로 이벤트 구독 정리 확인
- PIE 종료 후 편집용 닫힌 경로·8개 곡선점 보존, 시험 슬롯 정리·사용자 저장 파일 SHA256와 수정 시각 복원·Python 원격 실행 설정 복구
- 검증 범위: 현재 Windows Editor의 단일 보스·평지 예제, 패키징·네트워크 실행 미실행; 동적 장애물 자동 우회는 설계상 미지원

검증 요약: [spline-patrol-validation.json](attachments/spline-patrol-validation.json)
원본 주행 관측·빌드·회귀 검사·백업: `Saved/SplinePatrol/`, Git 제외

2026-11-04 / Codex / Windows / Unreal Engine 5.8.3 정리 검증

- 참조 없는 `bPatrolling`·목표점 저장 필드 제거, 적용 여부 Boolean은 구독 핸들로 통합; 순찰 기능·경로 에셋 유지
- 일반 빌드와 두 관련 StateTree 컴파일 통과, XGE 라이선스 비활성 경고 포함; 실제 PIE의 순환·왕복·대상 지정 후 설정 복구 확인
- 제작용 Python 스크립트 20개·이번 검증 보조 스크립트 7개·오래된 프로세스 번호 파일 1개를 보관본 생성 후 정리, 최종 관측·로그·백업 유지
- 사용자 맵 파일 바이트·Spline 형상·저장 파일 바이트와 수정 시각 보존 확인, 패키징·네트워크·자동 시야 감지 자체의 실행 검증 제외

정리 검증: [spline-patrol-cleanup-validation.json](attachments/spline-patrol-cleanup-validation.json)
원본 관측·복원용 스크립트 보관본: `Saved/SplinePatrolCleanup/`, Git 제외

### 공격 예고 이벤트

- `UMVAnimNotify_AttackNotice`: 전방 박스와 겹치는 `AMVEnemy`에 호출당 한 번 예고 전달, 게임 월드에서만 실행
- `AMVEnemy::ReceiveAttackNotice`: Controller Brain → Controller 컴포넌트 → Pawn 컴포넌트 순서의 첫 실행 중 StateTree에 전송
- 이벤트 태그: `AI.Event.AttackNotice`, 데이터: `FMVAIDodgeRequest`
- 전달 값: `ThreatActor`, `ThreatLocation`, `DistanceToThreat`, `AngleToThreat`; 각도는 적 로컬 전방 기준 부호 있는 도 단위
- `Direction`: 기본 `Back`, `ThreatActionType`: 미지정; 실제 회피 판단·방향 선택은 StateTree 책임
- 로그 `EventSent=1`: 이벤트 전달 경로 호출 완료; 전환 선택이나 회피 동작 성공의 증거와 구분
- 예고 박스 검출은 실제 피해 적중과 별도, 적의 충돌 쿼리 활성화 필요

### 상태 선택

- 상위 상태 우선 성립 시 하위 MoveToTarget·Strafe 차단
- 상태 순서와 후보 범위의 동시 설계
- `GlobalSensing.CombatContext`: Condition·Task 방향 Binding
- 공격 Task `LastAttackTag`: GlobalSensing 방향 Binding
- 공격 가능 범위: 후보별 거리·각도
- `CombatMaxDistance`: 이동 상태 분기 기준, 공격 사거리와 분리
- Focusing: 지속 부모 또는 이동 상태 소유
- 공격 중 강제 회전 제외 시 공격 상태 Focusing 미배치
- GlobalSensing과 Global Action Cooldown Task의 Cooldown Component Tick 단일 소유

### Duelist 접근 연결 트리

- 메인의 Alive.Approach는 ST_Duelist_Approach를 Linked Asset으로 실행한다. 내부 Chase·ApproachDash·DashFollowUp에서 이동과 돌진 후속타를 처리하고, 사거리 도달·후속타 완료 시 성공 반환한다. 대상 상실은 실패 반환하여 메인이 다음 행동을 선택한다. 기존 대상·거리 조회 컨텍스트와 바인딩을 보존한다.

- `ST_Duelist_Approach.Alive.Chase`: 기존 `STT_Chase`와 `FMVChaseDistanceAttackTask` 병렬 실행, `Any` 완료 판정과 기존 성공 → `Attack` 전이 사용
- 감시 대상: 소유 `AMVAIController.TargetActor`, 거리: Pawn·대상 원점 간 3차원 cm 거리
- Duelist는 현재 대상이 접근 컴포넌트의 공격 거리 이내일 때 추적을 완료한다. 기본값은 300cm다.
- 기존 `AI MoveTo` 도착 성공도 즉시 공격 전환 가능; 감시 성공 이후 공격 종류 선택·공격 사거리 검사는 기존 공격 트리 책임
- 공용 `STT_Chase` 수정 없이 Duelist 메인 AI에만 감시 Task 배치

### Duelist 방어 회피

- `Evasion`에서 `AM_Duelist_Evasion`을 시작하면 해당 재생 인스턴스의 루트 모션을 끄고, 공격 알림을 보낸 플레이어 반대 방향으로 기본 250cm를 0.30초간 이동한다. `DodgeChance`의 `Back Dash Distance`와 `Back Dash Duration`으로 조절한다. 캡슐 경로와 발밑 지면을 확인해 막힌 구간에서는 거리를 줄인다.
- 출력 로그에서 `LogDuelistDodgeChance`를 검색하면 공격 인지 시 확률과 선택 결과, 피격·회피 시작 시점의 확률 변화를 확인할 수 있다.
- 플레이어 공격 몽타주의 공격 알림이 Duelist를 감지하면 현재 확률로 기존 StateTree의 회피 이벤트를 보낸다. 최초 확률은 20%다.
- 플레이어에게 양수 피해를 받으면 한 타당 10%p씩 올라가고, 100%에서는 감지한 공격에 확정으로 회피 이벤트를 보낸다.
- 기존 회피 몽타주가 실제로 시작할 때 20%로 돌아간다. 플레이 중 BP_Duelist의 DodgeChance 컴포넌트에서 Current Dodge Chance를 확인할 수 있다.
- Windows 편집기 플레이에서 피해 이벤트 8회로 20~100% 증가를 확인했다. 100%에서 플레이어 약공격 `AM_1H_Yone_LA1`의 알림이 `Evasion` 전이를 일으켰고 회피 시작 후 20%가 됐다.

### Duelist 접근 대시

- 대시 이동 중 몸은 현재 대상 쪽으로 초당 최대 360도 회전한다. 정렬을 기다리지 않고 공격을 시작하며 첫 0.15초 동안 같은 속도로 대상을 향해 회전한다. 속도는 `BP_Duelist`의 `ApproachDash → Turn Rate`에서 조절한다. 대상 없는 탐색 순찰의 회전은 `AI Patrol`이 담당한다.
- 대시 중에는 본체 메시의 각 머터리얼 슬롯에 발광 머터리얼을 적용하고, 종료·중단 시 기존 머터리얼을 복원한다. 기본 발광색은 주황색이며 `BP_Duelist`의 `ApproachDash → Dash Color`에서 조절한다.
- `ST_Duelist_Approach.Alive.Chase`에서 매 Tick `ApproachDash` 진입 검사, 실행·재사용 시각은 `BP_Duelist.ApproachDash` 컴포넌트 소유
- 초기 수치: 수평 거리 300cm 초과부터 530cm까지, 높이 차는 이동 컴포넌트의 최대 단차 이내. 지상·시야·행동 가능 상태와 캡슐 경로·발밑 지면 확인
- 시작 시 대상에서 230cm 떨어진 목표점을 고정하고 0.30초 동안 최대 300cm 전진, 시작 기준 재사용 간격 2초
- 캐릭터 이동 컴포넌트의 루트 모션 소스로 이동, 기존 Duelist 이동 혼합 애니메이션으로 표현. 방어 회피 토큰·스킬 행·피해 판정과 독립
- 같은 대상이 300cm 안에 보이거나 대시를 끝까지 마치면 `DashFollowUp`에서 `BasicAttack1`을 한 번 실행하며 몽타주의 루트 모션으로 전진한다. 대상 이탈로 헛스윙해도 공격 종료 후 `Chase`에서 거리를 다시 판단한다. 대상 교체·소실·돌진 중 그로기는 후속타를 취소한다.
- 편집기 플레이 직전에 이미 로드된 Duelist 트리의 실행 준비 상태를 확인한다. 필요할 때만 검색·공격 연결 트리부터 메인 트리 순으로 메모리에서 컴파일한다.
- `BaseBossTestLevel`에서 505cm 앞에 플레이어를 두고 검증했다. 루트 모션 복구 전 시험에서 첫 후속타는 296.1cm에서 시작했고, 대시 중 후퇴한 경우 879.9cm에서 후속타 한 번을 제자리에서 마친 뒤 추적으로 복귀했다.

### Duelist 공격 사거리

- 거리 밖에서는 추적하며 접근 대시 조건을 검사한다. 공격 선택과 실행 직전에 현재 대상을 다시 확인하며 사거리를 벗어나면 추적으로 돌아간다. SkillQ는 근거리 교대 후보로 유지한다.

### Duelist 기본 공격·스킬 교대

```mermaid
flowchart LR
    B1["BasicAttack1"] --> Q["SkillQ"] --> B2["BasicAttack2"] --> W["SkillW"] --> B1
```

- `BossAttack.Choices` 후보 배열: `BaseAttack1`, `AttackQ`, `BaseAttack2`, `AttackW`; 공격 이름과 연결 상태를 함께 유지하는 순서 편집
- `AMVAIController.NextBossAttackChoiceIndex`: Controller별 다음 후보 위치, 공격 트리 종료·재진입 중 보존, `OnPossess`에서 0으로 초기화
- 범위 안 선택 시 다음 위치 전진·배열 끝에서 0으로 순환, 유지 진입은 재선택·전진 제외
- 범위 밖에서 공격 트리 진입 시 순서 위치 보존, 범위 복귀 후 대기 중 후보부터 교대 재개
- 순서 전진 기준: 선택 Task 진입 시 후보 선택; 이후 실행 실패·공격 중단에 대한 순서 되돌리기 제외
- `AMVAIController` 소유자 필수, Controller 부재 또는 후보 없는 선택은 실패 반환; 공격 사거리·실행 종료는 하위 Task 책임

### 보스 공격 종료

- Duelist의 이전 `Resonance` 몽타주 분기 제거, `SkillW` 완료 전이는 공격 트리 성공 종료로 정리
- HP 50% 조건의 공명 폭주는 선택 Task의 우선 링크와 전용 `Resonanace` Task만 사용, 일반 공격마다 추가 몽타주 실행 경로 제거

- `ST_DuelistBoss_Attack.BossAttack.Resonanace`: 공명 폭주 전용 `FMVDuelistResonanceTask`, 실행·그로기 회복 감시와 종료 브리지
- HP 감소로 50% 이하 도달 시 다음 선택에서 `ResonanceState` 우선, 일반 교대 순서보다 높은 우선순위
- 수치·도약·실패 피해·화면 효과: `BP_Duelist.Resonance` 컴포넌트 책임, 채널링 파훼 계약은 [공명 폭주](../Duelist-Resonance/document.md) 참조

- `FMVBossExecuteAttackTask`: 양수 사거리 밖 공격 생략과 시작한 몽타주·액션 종료 모두 명시적 `RequestTransition(Succeeded)` 후 성공 반환
- 완료 판정 제외 Task의 성공 반환만으로 공격 트리 종료 보장 불가, 생략 시 후속 Tick 없는 경로까지 종료 요청 필요
- `ST_DuelistBoss_Attack.BasicAttack1`의 완료 판정 제외 설정에서 범위 생략 후 액션 없는 `Running` 재현, 명시적 성공 전이로 해소
- `ST_DuelistBossAIStateTree.Alive.Attack`: 연결 공격 트리 완료 후 `Chase` 복귀, 복귀 목적지는 에셋 전이 책임

### 적 대상 회전

- `AMVEnemy::GetTargetRotation`: `AttackTarget` 위치 기준 수평 Yaw 계산, 현재 Pitch·Roll 유지; 대상 부재·파괴·동일 수평 위치에서는 현재 회전 반환
- `STT_turnTarget.ContextActor`: `MVEnemy` 계열 적 Binding 필수, 유효한 적 변환 실패 시 `FinishTask(false)`
- Task Tick: `RInterpTo_Constant` 초당 720° 회전, 실행 구간은 활성 State 소유; `RotatingMovementComponent` 추가·Tick 토글 제거
- `ANS_RotateActor`: 적은 C++ 함수 직접 호출과 기존 `InterpSpeed` 보간, 그 외 Actor는 기존 `BPI_RotateActor` 경로 유지
- `BP_TutorialBoss`·`BP_NameLessPuppet`: 반환 서명이 충돌하는 회전 인터페이스와 구현 그래프 제거, `MVEnemy` 함수 상속; 플레이어 회전 인터페이스·공격 데이터 인터페이스 보존
- 기존 `ST_AIReaction`의 `BP_BaseBoss` 문맥은 `Character` 기반으로 새 Task 사용 대상 제외; 현재 Duelist 공격 트리에 회전 Task 신규 배치 제외

## 적 대상 회전 검증

2026-10-07 / Codex / Windows / Unreal Engine 5.8.3 실제 실행

- 일반 `MaverickEditor Win64 Development` 빌드·새 Editor 프로세스의 C++ 함수 노드 등록 통과, 패키징·네트워크 실행 범위 제외
- Task·Notify·Duelist·TutorialBoss·TutorialBoss1·NameLessPuppet의 Blueprint 컴파일 통과, 연결 StateTree 2개 Editor 컴파일 통과; 기존 Character 문맥의 적 변환 성공 보장 범위 제외
- PIE의 실제 `BP_Duelist`에서 C++ 대상 계산·Task Tick·Notify Tick 직접 호출 11항목 통과: 대상 이동·부재·파괴·동일 수평 위치, Pitch·Roll 보존, 0.05초당 36° Task 회전과 45° Notify 회전
- 플레이어 호환 검증 범위: 대기 상태의 기존 인터페이스 반환과 Notify 결과 일치; 이동·타깃 고정·전체 몽타주 구간과 실제 StateTree 전이 실행 미검증
- 보조 관측 오류: Python 비노출 함수·Rotator 위치 인자·정적 컴포넌트 이동성·ContextActor 편집 제한을 반사 호출·명시적 필드·가동성 수정으로 보정 후 최종 11항목 통과
- `BP_Duelist` 디스크 해시 동일, 플레이어 Blueprint 미저장 상태 보존·디스크 저장 제외

검증 요약: [enemy-target-rotation-validation.json](attachments/enemy-target-rotation-validation.json)
원본 관측·수정 전 백업: `Saved/EnemyTargetRotation`, Git 제외

## Duelist 교대 공격 검증

2026-10-10 / Codex / Windows / Unreal Engine 5.8.3 실제 실행

- 최종 일반 `MaverickEditor Win64 Development` 빌드·새 Editor 프로세스 실행 통과, C++ 컴파일·링크와 Blueprint의 순서 기록 속성 등록 확인; 패키징·네트워크 실행 미실행
- 실제 배치 `BP_Duelist`의 메인 `ST_DuelistBossAIStateTree` PIE: 300cm에서 8개 액션을 교대 순서대로 실행, 각 몽타주·서로 다른 액션 ID·다음 후보 위치 확인
- 첫 7개 액션의 종료 후 추적·다음 공격 연결 확인, 8번째 SkillW 시작 후 범위 예외 시험을 위해 의도적 중단; 두 번째 SkillW의 자연 종료 검증 범위 제외
- 공격 트리 분리 시험: 800·3000cm에서 SkillQ 실행·다음 위치 0 보존, 이후 300cm에서 BasicAttack1 실행·다음 위치 1로 전진 확인
- 검증용 PIE에서만 이동·충돌 비활성화·메시 자세 갱신 강제 적용; 실제 이동·피해·시각 품질·복수 보스의 동시 실행 검증 범위 제외
- 초기 Live Coding 컴파일·패치 성공과 별개로 임시 구조체 유형 불일치·Blueprint 새 속성 미등록 관측, 미저장 에셋 없는 상태에서 일반 빌드·재시작으로 복구; `.voltbl` 도구 진단 근본 해결 범위 제외
- 관측 보조 스크립트의 숨겨진 EditorData 조회·읽기 전용 속성 쓰기 실패를 공식 EditorData 조회·초기값 읽기로 교체, 최종 관측 오류 없음
- 범위 외 오류: `ST_BaseAIStateTree.Search` 파라미터 바인딩·`CHT_Attack_Player` 속성 바인딩 누락; 두 에셋 수정 제외, 해당 바인딩 재연결·컴파일이 별도 복구 경로
- 저장 후 일반 Editor 재시작·MCP 조회에서 교대 후보 순서와 정식 구조체 경로 유지 확인, 임시 로컬 Python 실행 설정 비활성 복구·검증 관측 종료

검증 요약: [boss-alternating-attacks-validation.json](attachments/boss-alternating-attacks-validation.json)
원본 관측·에셋 백업: `Saved/BossAlternatingAttack`, Git 제외

## 이전 원거리 SkillQ 규칙 검증 기록

2026-10-09 / Codex / Windows / Unreal Engine 5.8.3 실제 실행

- 임시 에셋 설정 도구 제거 후 최종 `MaverickEditor Win64 Development` 일반 빌드 통과, C++ 컴파일·Editor 모듈 링크 확인; 패키징·네트워크 실행 미실행
- `ST_DuelistBoss_Attack`의 선택 후보·부모 `TryEnterState`·SkillQ 사거리 설정 저장과 StateTree 컴파일 통과; 다른 연결 트리의 전체 유효성 보장 범위 제외
- 실제 배치 `BP_Duelist` PIE의 컴포넌트에 공격 트리 직접 연결, 299·300cm에서 `ForcedRangeAttack=0`과 기본 공격 실행 확인
- 301·800·3000cm에서 `ForcedRangeAttack=1`, 후보 `AttackQ`, 행 `SkillQ`, `AM_Duelist_Q` 실행 확인; 최초 액션 관측은 진입 후 각각 약 0.0155·0.0153·0.0152초
- 거리 고정을 위한 PIE 이동·충돌 비활성화와 NullRHI 실행 사용; 선택·액션 시작 검증 범위, 메인 AI 전체 전이·몽타주 종료·피해·공격 이동·시각 품질 미검증
- 범위 외 에셋 오류 관측: `ST_BaseAIStateTree.Search`의 Boss·Boss AIController 파라미터 바인딩으로 컴파일·링크 실패, `CHT_Attack_Player`의 속성 바인딩 누락; 두 에셋 수정 제외, 각 에셋의 해당 바인딩 재연결·컴파일이 별도 복구 경로
- 자동 관측·PIE·검증용 Editor 종료 완료, 임시 C++ 설정 코드 제거; 사용자 DataTable·몽타주 저장 제외

검증 요약: [boss-out-of-range-skill-q-validation.json](attachments/boss-out-of-range-skill-q-validation.json)
원본 관측·에셋 백업: `Saved/BossOutOfRangeSkillQ`, Git 제외

## Duelist 추적 전환 검증

2026-10-08 / Codex / Windows / Unreal Engine 5.8.3 실제 실행

- C++ Live Coding 컴파일·패치와 최종 Duelist StateTree Editor 컴파일·저장 통과; 사용자 미저장 에셋 보존을 위해 일반 Editor 빌드·재시작 미실행, 새 프로세스·패키징·네트워크 실행 미검증
- 최종 Live Coding의 `.voltbl` 메타데이터 진단과 별개로 패치 생성 성공 확인; 해당 도구 진단의 근본 해결은 검증 범위 제외
- 실제 배치 `BP_Duelist` PIE: Chase 진입 1.400초 → 거리 413.125cm·누적 1.000초에서 2.400초 동일 프레임 종료·공격 선택 확인, 이후 기존 도착 성공과 `BasicAttack1` 몽타주 실행 확인
- 초기화 분리 시험: 이동 Task만 임시 비활성화·PIE 충돌 비활성화, 200cm에서 기존 0.333초 초기화 후 800cm 새 누적 1.000초에 공격 선택; 최종 이동 Task 활성화·컴파일·저장 복구 완료
- 임시 C++ 추적 로그 제거 후 최종 컴파일·패치 통과; 자동 관측 종료와 PIE 종료 완료, 대상 변경·파괴의 실제 재현 및 모든 거리·공격 조합 검증 범위 제외

검증 요약: [duelist-chase-attack-validation.json](attachments/duelist-chase-attack-validation.json)
원본 관측·에셋 백업: `Saved/DuelistChaseAttack`, Git 제외

## 보스 공격 정지 수정 검증

2026-10-07 / Codex / Windows / Unreal Engine 5.8.3 실제 실행

- 임시 C++ 추적 로그로 실행 순서 확인 후 제거, 최종 변경은 범위 생략 분기의 성공 전이 1곳
- 배치된 `BP_Duelist`의 PIE 컴포넌트에 공격 트리만 연결한 350cm 시험: 수정 전 3.125초까지 액션 없는 `Running`, 수정 후 첫 관측 0.218초부터 `Succeeded`
- 공격 트리의 실행 결과는 `GetStateTreeRunStatus` 기준, 수정 후에도 참인 BrainComponent `IsRunning` 플래그와 구분
- 메인 AI 20초·61개 표본과 추적 로그: 사슬 공격·기본 공격·페이즈 동작 종료, 추적 복귀·다음 공격 연결 확인; 모든 공격·거리 조합의 무정지 보장 범위 제외
- 최초 관측 보조 스크립트의 보호 속성 `bAbilityActive` 조회 실패, 공개 상태값 관측으로 변경 후 61개 표본 수집 성공; 보조 스크립트 오류와 게임 동작 구분
- 최종 Windows Live Coding 컴파일·패치 통과, 사용자 DataTable 미저장 편집 보존을 위해 일반 Editor 빌드·프로세스 재시작 미실행; 새 프로세스 로딩·네트워크·패키징 보장 범위 제외
- 별도 에셋 결함: `DT_DuelistBossCombatAttack.SkillW`의 `AM_Duelist_SkillW` 누락으로 재생 실패 확인, 대체 공격 미지정으로 자동 교체·DataTable 저장 제외

검증 요약: [boss-attack-stall-validation.json](attachments/boss-attack-stall-validation.json)
원본 재현·관측 기록: `Saved/BossAttackStall`, Git 제외
- 접근 패턴은 왼쪽→앞 30, 오른쪽→앞 30, 앞→앞 40의 가중치로 안전한 후보에서 선택한다. Side Distance 기본 100cm, 첫 구간과 두 번째 구간은 Duration의 절반씩 사용하며 사거리 진입 시 후속타로 전환한다. 상세 위젯에 현재 패턴을 표시한다.
- 2026-11-30 Windows 편집기 플레이에서 각 가중치를 개별 고정해 좌측 약 105cm, 우측 약 105cm의 횡방향 이동과 정면 접근 및 세 패턴의 BasicAttack1 연결을 확인했다. 기본 가중치 추첨도 로그로 확인했다. 선택은 [DuelistApproach] 로그로 추적할 수 있다.

- 고정 거리 접근은 시작 시 보스→플레이어 수평 방향을 고정한다. 좌·우 패턴은 Side Distance만큼 옆으로, 이어 Forward Distance만큼 전진한다. 정면 패턴은 Forward Distance씩 두 번 전진한다. 사거리 진입으로 중간에 종료하지 않고 두 구간 후 후속타를 실행한다. 기본 두 거리는 각각 100cm다.
- Approach Chance 기본 50%는 Chase 새 진입 시 한 번 판정한다. 달리기 선택이면 이번 추적의 대시 진입을 금지하고 재진입 때 다시 판정한다. 0%는 달리기, 100%는 대시 선택이며 대시 경로·재사용 조건은 별도로 검사한다.
- 2026-11-30 Windows 편집기 플레이에서 Approach Chance 0%는 달리기, 100%는 대시를 선택했고 후속타 연결까지 확인했다. 시험 당시 BP 설정의 고정 거리로 오른쪽과 앞에 각각 약 300cm 이동한 뒤 BasicAttack1을 시작했다.
- 2026-11-30 Windows 편집기 플레이에서 연결 트리의 달리기→일반 공격, 대시→후속타→메인 Attack 복귀 및 플레이어 약공격의 Evasion 진입·회피 확률 초기화를 확인했다. 에셋 변환 명령은 두 StateTree 컴파일·저장을 완료했지만 별도 WBP_ItemAcquisitionFeedEntry의 ItemAmountText GUID ensure로 프로세스 종료 코드는 1이었다.
