---
제목: Maverick 아키텍처
부제목: 런타임 흐름과 도메인 책임 경계
최근수정일: 2026-12-07
최근수정자: "Claude"
관련문서:
  - "[[Features/Combat/Finisher/document|그로기 Finisher]]"
  - "[[Convention/Header-Documentation/document|C++ 헤더 책임 문서화]]"
  - "[[Convention/Content-Folder-Structure/document|Content 폴더 구조]]"
  - "[[Features/Combat/Combat-System/document|Maverick 전투 시스템]]"
  - "[[Features/Combat/Ranged-Projectile/document|원거리 발사체와 자동 유도 대상 선택]]"
  - "[[Features/Resource-Recovery/document|기본 재화 회복과 소비]]"
  - "[[Features/Progression/Level-Up/document|레벨업 프로토타입]]"
  - "[[Features/Boss-Intro/document|보스 등장 연출]]"
---

# Maverick 아키텍처

## 전체 흐름

```mermaid
flowchart TD
    Input["Enhanced Input / Blueprint"] --> InputManager["UMVInputManagerComponent"]
    StateTree["StateTree 에셋"] --> AITasks["AI Task / Condition / Evaluator"]
    InputManager --> Handlers["도메인 입력 처리기"]
    AITasks -->|SelectAndExecute| Action["UMVActionComponent"]
    AITasks -->|EnemyCombatAction| Combat["UMVCombatComponent"]
    Handlers --> Combat
    Handlers --> Weapon["UMVWeaponComponent<br/>퀵슬롯·장착 검증"]
    Weapon -->|공격·장착 Skill Row / ChangeWeapon| Combat
    Weapon --> WeaponVisual["무기 메시·장착 변경 이벤트<br/>무기 행 Anim Layer·스탠스"]
    Handlers --> PlayerDomains["Dodge / Consumable / Finisher"]
    Inventory["UMVInventoryComponent<br/>태그별 소유와 수량"] -->|소유 무기 확인| Weapon
    PlayerDomains -->|포션 수량 차감| Inventory
    Combat --> Action
    PlayerDomains --> Action
    Action --> Montage["Montage + AnimNotify"]
    Montage --> Ability["UMVAbilityBase / 도메인 상태"]
    Ability -. "공격 활성 구간" .-> HitSource["Collision / Blueprint"]
    HitSource -. "FMVHitResolveRequest" .-> HitResolver["UMVHitResolverSubsystem"]
    HitResolver -. "OnHitResolved / AttackInstanceId" .-> Combat
    HitResolver --> CharacterBridge["AMVCharacterBase::OnHitResolved"]
    CharacterBridge --> OnDamaged["OnDamaged delegate"]
    OnDamaged --> Stat["UMVStatComponent"]
    OnDamaged -. "Player 직접" .-> HitReaction["UMVHitReaction"]
    OnDamaged -. "Enemy 피격 방송" .-> EnemyDamaged["OnEnemyDamaged"]
    EnemyTask["MVHitReactionTask"] --> HitReaction
    Stat --> Death["UMVDeathComponent"]
    Death --> Respawn["UMVDeathRespawnFlow"]
    Respawn --> Transition["UMVFieldTransitionSubsystem"]
    Transition --> WorldState["UMVWorldStateSubsystem"]
    Weapon -->|가방과 장비 기록 갱신| WorldState
    Transition --> UI["UMVUISubsystem"]
    Tables["CSV / 직접 관리 DataTable"] --> TableManager["UMVTableManager"]
    TableManager --> RuntimeConsumers["Action / Stat / Death / HitReaction"]
```

## 디렉터리 책임

| 경로 | 책임과 주요 진입점 |
|---|---|
| `Character/` | Actor 조립과 플레이어·NPC 특화 브리지<br/>`AMVCharacterBase`, `AMVPlayerCharacter`, `AMVEnemy` |
| `Components/` | Input, Action, Combat, Stat, HitReaction, Death, Inventory, Weapon, Finisher 상태 소유 |
| `Combat/` | 공격 실행 객체와 월드 단위 적중 계산<br/>`UMVAbilityBase`, `UMVHitResolverSubsystem` |
| `AI/` | StateTree 공유 문맥, Evaluator, Condition, Task, Perception Controller |
| `Animation/` | AnimInstance와 Montage 구간을 도메인 API로 연결하는 Notify·NotifyState |
| `Cinematics/` | 진입 트리거·Level Sequence·플레이별 등장 연출·입력과 AI 복구 브리지<br/>`AMVBossIntroTrigger`, 관람 기록에 따른 생략·저장 연동 없음 |
| `System/` | 필드 전환, 사망 부활, 월드 상태, 저장, 퀘스트·성장 계산과 확정 |
| `UI/` | CommonUI Window Stack, HUD·Popup Overlay, Loading·Death·Interaction UI |
| `Public/Tables`, `Private/Tables` | Typed Row 계약, Editor 생성기, Runtime Manifest 조회 |
| `Public/Interface`, `Public/Struct`, `Public/Tags` | 도메인 간 계약과 공유 데이터 |
| `Plugins/LockOnTarget/` | 타깃 선택·보관·확장과 대상 컴포넌트<br/>Maverick 공개 API 경계 |

## 캐릭터 조립과 소유권

`AMVCharacterBase`: 공통 런타임 본체

| 기본 서브오브젝트 | 책임 |
|---|---|
| `UMVStatComponent` | HP, Stamina, MP, Groggy와 피해·사망 판정의 권위 계층 |
| `UMVActionComponent` | 선택된 Action Row와 Montage 실행 |
| `UMVCombatComponent` | 공격·스킬 Ability 인스턴스, Chain, 쿨다운과 실행 상태 소유 |
| `UMVDeathComponent` | Actor 단위 사망 표현 |
| `UMVHitReaction` | Chooser 기반 피격·Additive, 착지·기상 표현 |
| `UMVInputManagerComponent` | 입력 Snapshot, 짧은 Buffer, 우선순위 처리기 배분 |
| `UMVInventoryComponent` | 아이템 태그별 소유·수량·보유 한도 관리, 가방과 HUD에 변경 알림 |
| `UMVWeaponComponent` | 교체 입력·퀵슬롯·장착 상태·무기 메시·적중 Snapshot·무기 종류별 공격·Skill Row 원천 |
| `UMotionWarpingComponent` | Action·Montage 공간 보정 |

### WeaponComponent 경계

- 퀵슬롯은 인벤토리가 보유한 무기 태그만 참조. NPC 기본 무기는 NPC에 지정한 무기 행 사용
- `CurrentWeaponState`: 장착 Row에서 복사한 전투·메시 상태, HitResolver의 Snapshot 원천
- `WeaponSkillMaps`: 에디터에서 구성하는 무기 종류별 `UMVWeaponSkillMap` 목록
- `SkillBlueprint`: `BeginPlay`에서 `WeaponSkillMaps`를 각 맵의 `WeaponType`(`Weapon.Type.*`) 태그로 색인
- `SkillTreeStates`: 무기 종류별 해금·장착 스킬 런타임 상태와 조회·변경 API 원천
- 맨손: 소유 목록과 퀵슬롯에 포함하지 않는 내부 장착 fallback

### 플레이어 가방과 저장

- 회복약 효과 적용 시 가방에서 1개 차감. HUD와 인벤토리에서 같은 수량 조회
- 휴식·부활 시 회복약만 기본 수량으로 복구
- 5버전 저장에 가방과 무기 진행 기록을 함께 반영. 4버전 무기 보유 기록은 가방으로 옮기고, 저장된 빈 가방은 그대로 복원

### 플레이어

- `AMVPlayerCharacter`: Dodge, Consumable, InteractionDetector, PlayerProgression 소유
- 플레이어 전용 Stamina·Lock-on 정책 추가
- 플레이어 HP 자동재생은 기본 비활성, `bEnableHPAutoRegen`으로 제어: [[Features/Resource-Recovery/document|기본 재화 회복과 소비]]
- `UMVPlayerProgression`: 성장 변경·기본 스탯 준비 알림을 구독해 현재 캐릭터에 전체 성장 보너스 적용, 종료 시 연결 해제
- 확정 투자·재화 원본은 `UMVWorldStateSubsystem`, 계산·확정은 `UMVProgressionSubsystem` 책임: [[Features/Progression/Level-Up/document|레벨업 프로토타입]]

### 적

- `AMVEnemy`: EnemyDodgeToken, Boss HUD, 필드 Reset 계약 소유
- 필드 Reset: Controller BrainComponent, 기타 Controller Component, Pawn Component의 StateTree Component 탐색·재시작
- 피격 경로: 직접 HitReaction 바인딩 대신 `OnEnemyDamaged` 방송
- `MVHitReactionTask` 실행 시 `UMVHitReaction::HandleHitEvent` 호출

## 핵심 런타임 흐름

- [[Features/Combat/Finisher/document|그로기 Finisher]]
- [[Features/Combat/Weapon-Swap/document|플레이어 무기 교체]]
- [[Features/Combat/Ranged-Projectile/document|원거리 발사체와 자동 유도 대상 선택]]

- [[Features/Input-to-Action/document|입력에서 Action 실행까지]]
- [[Features/Hit-Stat-HitReaction/document|Hit, Stat, HitReaction]]
- [[Features/Resource-Recovery/document|기본 재화 회복과 소비]]
- [[Features/Progression/Level-Up/document|레벨업 프로토타입]]
- [[Features/Death-and-Field-Transition/document|사망과 필드 전환]]
- [[Features/AI-StateTree/document|AI StateTree]]
- [[Features/Boss-Intro/document|보스 등장 연출]]
- [[Features/UI-and-CommonUI/document|UI와 CommonUI]]
- [[Features/Interaction-Flow/document|상호작용 흐름]]
- [[Features/Table-Data/document|테이블 데이터]]
- [[Features/LockOnTarget-Boundary/document|LockOnTarget 경계]]

## 책임 규칙

- `CharacterBase`: 공통 상태 연결과 엔진 수명주기 브리지
- 입력 정규화·Buffer: InputManager
- Action 선택: 도메인 컴포넌트
- Montage 실행: ActionComponent
- 최종 적중 계산: HitResolver
- 스킬 체인의 적중 확인과 단계 전진: CombatComponent
- 피해·사망 판정: Stat
- 피격·사망 표현: HitReaction·Death
- GameInstance·Engine 수명 상태의 Actor·Widget 저장 금지
- Blueprint: 입력, 조립, 이벤트 연결 경계
- 여러 타입의 관계와 이유: 위키
- 단일 타입의 로컬 계약: 헤더 문서 블록

## 갱신 조건

- Runtime·Editor 모듈 또는 플러그인 의존성 추가
- CharacterBase 구성 컴포넌트 또는 도메인 소유권 이동
- 입력, 적중, 사망, 필드 전환, AI, UI, 테이블 순서·권위 계층 변경
- Blueprint와 C++ 사이의 책임 경계 이동
- Graphify와 현재 문서의 구조 차이 확정
