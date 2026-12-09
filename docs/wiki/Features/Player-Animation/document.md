---
제목: "플레이어 애니메이션 교체"
부제목: "기본 로코모션 레이어와 액션 몽타주의 편집 위치"
최근수정일: 2026-12-09
최근수정자: "No-Jyun"
관련문서:
  - "[[Architecture/document|Maverick Architecture]]"
---

# 플레이어 애니메이션 교체

## 기본 구성

- 메인 애니메이션 클래스: `PC/Locomotion/ABP_Base`
- 공통 레이어: `PC/Locomotion/ABP_PlayerAnimLayerBase`, `MainABP`와 Cast 대상은 `ABP_Base`
- 장비별 레이어: `ABP_PlayerOneHand`, `ABP_PlayerDualWield`, `ABP_PlayerMage`, `ABP_PlayerHammer`. 위치 `PC/Weapon/<무기>/`
- `BP_ThirdPersonCharacter.ApplyWeaponAnimationLayer`의 맨손·양손은 공통 레이어, 나머지 4개 장비 분기는 대응하는 레이어 사용
- 기존 레이어와 테스트 메인 ABP 삭제, 공통 인터페이스 `ALI_PlayerAnimLayer` 유지
- Mage·Hammer의 무기별 자식 설정은 유지, 공통 상태 갱신은 BloodBorne 부모 레이어 사용

## 재생 구조

```mermaid
flowchart LR
    A[ABP_Base: 상태 전환·최종 합성] --> B[Linked Anim Layer]
    B --> C[장비별 BloodBorne 레이어]
    C --> D[ABP_PlayerAnimLayerBase: 상태별 포즈]
    E[DT_Dodge_Player: Montage] --> F[액션 몽타주 / Slot]
    D --> F
    F --> G[최종 메시 포즈]
```

- `ABP_Base`: 로코모션 상태 머신, Linked Anim Layer 호출, Slot과 가산 포즈 합성
- `ABP_PlayerAnimLayerBase`: 공통 `AnimLayer_*` 구현과 시퀀스 선택
- `ABP_PlayerOneHand`, `ABP_PlayerDualWield`: 부모 레이어를 상속하는 장비별 설정
- 자식 Class Defaults에 지정된 값은 부모 기본값보다 우선

## 모션 편집 위치

로코모션 모션은 스탠스 데이터 에셋에서만 수정. 레이어 슬롯은 Private 런타임 변수

| 동작 | 에셋·위치 | 교체 대상 |
|---|---|---|
| 대기 | 레이어 `LocomotionStance`가 가리키는 `PC/Locomotion/Stance/<번호>/DA_LocomotionStance_<번호>`(무기 전용 스탠스는 `PC/Weapon/<무기>/`) | `IdleAnimation`, `bUseOriginalIdlePose` |
| 걷기·달리기 | 같은 에셋 | `WalkCycle`, `RunCycle`의 F/FR/R/BR/B/BL/L/FL |
| 질주·질주 정지·달리기 정지 | 같은 에셋 | `SprintCycle`, `SprintStopAnimation`, `RunStopCycle` |
| 낙하·에임 오프셋 | 같은 에셋 | `FallStartAnimation`, `FallLoopAnimation`, `FallBasePose`, `AimOffset` |
| 질주 반전 | 같은 에셋 | `SprintPivotAnimation` |
| 회피 | 같은 에셋의 `Dodge` 슬롯 → `DT_Dodge_Player` 행 | 행의 `Montage`·비용·중단 규칙 |
| 제자리 회전 | `ABP_PlayerAnimLayerBase` → `AnimLayer_Idle` → `Idle State` → `TurnInPlace_1/2` | 방향별 Select의 시퀀스 |
| 일반 정지 | 같은 레이어 → `AnimLayer_Stop` → `Stop State` → `NormalStop` | Sequence Player의 Sequence |
| 착지 | 같은 레이어 → `AnimLayer_FullBodyAdditive` → `FullBodyAdditive` → `Land` | 가산 착지 Sequence Player |

레이어별 스탠스: 베이스·DualWield `001`, OneHand 비교 후보 `004`(기존 `081` 보존), Mage·Hammer·GreatSword 전용 `DA_LocomotionStance_Mage/Hammer/GreatSword`
`ABP_Base → BaseLayer → Locomotion States → Stop`은 Linked Anim Layer의 `AnimLayer_Stop`으로 정지 자세 평가
현재 Cycle의 실제 재생은 `State_Cycle_Update`가 선택하는 `WalkCycle/RunCycle/SprintCycle`이며 BlendSpace 기본값만 바꿔서는 교체되지 않음

## 정지 동작 선택

- 위치 `ABP_PlayerAnimLayerBase → AnimLayer_Stop → Stop State`의 `Pre-Stop` 전이
- 설정 `bUseGaitBasedStopSelection` 기본 꺼짐, `ABP_PlayerOneHand`만 켜짐
- 켜짐 상태는 `UMVAnimInstanceBase::SelectLayerStopRule`로 질주 정지 여부와 그 반대인 일반 정지 중 하나 선택
- `LastMovingGait`는 지상에서 이동 입력·가속과 속도가 있을 때 갱신, `bUseSprintStop`은 정지 시작 때 확정해 감속 중 유지
- 직전 질주이고 조준·옆걸음이 없으면 `SprintStop`, 나머지는 `NormalStop`
- 공중·액션 진입 및 애니메이션 인스턴스 초기화 때 기록 폐기, 기록이 없으면 일반 정지
- 꺼짐 상태는 기존 속도·조준·옆걸음 조건의 결과를 그대로 사용
- 정지에서 대기로 복귀하는 신호는 메인 ABP의 `enable_transition`, 기준은 한손검 0.49 초과·다른 레이어 0.5 초과
- 004의 `AS_GB_Stance004_SprintStop`은 0.90초까지 복귀 커브 0, 0.933초부터 1. 뼈 자세·루트 이동·길이 1초 유지

### 한손검 004 접지

발이 꺼지는 원인은 정지 동작 선택, 원본 높이, 자세 혼합, 최종 보간을 나누어 확인
발볼 뼈의 중심과 실제 발바닥 높이는 다르므로 Manny Simple의 발 정점과 뼈 가중치로 표면 높이 측정

| 확인한 원인 | 분리 방법 | 적용한 해결 방법 |
| --- | --- | --- |
| 달리기에서 질주 정지 선택, 정지 후 대기 복귀 신호 누락 | 속도·직전 이동 상태·선택된 클립·종료 커브를 함께 기록 | 직전 이동 상태로 정지 선택, 004 종료 커브와 한손검 전환 기준 보완 |
| 이동 원본의 디딤 높이와 정지·대기 기준 불일치 | 원본 시퀀스의 발 표면과 혼합 후 자세를 따로 비교 | 대기·걷기·달리기 9개 보정, `bUseOriginalIdlePose=False`로 004 대기 자세 통일 |
| 이동 기울임 보조가 보정한 하체 자세까지 변경 | 가산 기울임을 제외한 자세와 대조 | `bUseUpperBodyOnlyCycleLean` 기본 False, 한손검만 True로 `spine_01`부터 상체에만 적용 |
| 리그 내부에서는 정상이나 최종 메시에서 다시 침하 | 같은 프레임의 리그 출력과 최종 발 표면 비교 | `CR_1H_StopSurfaceGrounding`을 최종 `Inertialization` 뒤로 이동 |
| 정지 보정만으로는 락온 옆걸음의 이동 중 관통이 남음 | 실제 락온 상태의 옆·뒤 이동을 별도 재현 | 지상 Moving과 Stop에 같은 최소 관통 보정 적용 |

```mermaid
flowchart LR
    A[이동·정지 자세] --> B[상체·슬롯·가산 자세 합성]
    B --> C[Inertialization: 자세 전환 보간]
    C --> D[한손검 조건부 발 관통 보정]
    D --> E[최종 메시 자세]
```

- 원본 보정은 `pelvis`와 양쪽 `thigh/calf/foot` 트랙 사용. 다리 길이가 부족할 때만 골반을 낮추고, 발목의 수평 위치·회전과 루트·다른 뼈·재생 길이·프레임 수 보존
- 걷기는 디딤에 가까운 발을 기준으로 보정, 달리기는 낮은 디딤 구간만 보정해 공중 구간 유지
- 실시간 리그는 발 표면 대표점 34개로 관통량 계산. 두 뼈 IK(목표 발목 위치에 맞춰 허벅지·종아리 각도 계산)로 관통 때만 발목을 올리며, 공중 발을 내리거나 캡슐·메시 전체를 옮기지 않음
- `BlueprintUpdateAnimation`의 `bStopGroundingLayerActive`로 한손검 판별. 지상·비액션이며 Moving 또는 Stop 가중치가 있을 때만 적용, 다른 무기·공중·공격 자세 제외
- 시퀀스만 고친 뒤에도 최종 혼합을 재검사. 실제 발 표면·정지 초반·Idle 복귀를 함께 확인하고 입력 해제 시점과 실제 프레임 속도를 바꾸어 대조
- 정지 전용 추적 코드는 검증 후 제거. 시퀀스 모델 갱신 도구는 유지하며, 이전 `CR_1H_StopGrounding`은 현재 경로에서 제외한 비교용 에셋

검증 범위는 Windows·UE 5.9 Preview·TestMap의 Manny Simple 평지 이동·정지, 락온 옆·뒤 이동, 행동 연결과 소리 재생
실제 30·60fps 및 약 100fps 조건에서 검사했으며 고정 120fps는 미확인

현재 지면 기준은 메시 루트의 평면으로 경사 추적·발 회전 기능은 없음
경사 접지와 다른 스탠스의 종료 신호 누락은 별도 한계이며, 질주 정지의 웅크림 자세 키는 유지

### 에디터 시퀀스 모델 갱신

- `UMVAnimationSequenceEditLibrary::FinalizeAnimationFrameRate`는 Python에 없는 컨트롤러의 모델 갱신 알림을 연결
- 키와 프레임 속도 작성 뒤 재생 샘플링 정보를 동기화하며, 패키지 저장은 호출자가 수행
- 에디터 전용 편집 동작. 게임 실행 환경에서는 False 반환

## 제자리 회전 중단과 종료

- `ABP_PlayerAnimLayerBase.TurnInPlace_RotateActor`는 턴 진입 시 저장한 방향과 각도 차이에 `C_TurnInPlaceMap`을 적용해 캡슐 회전
- 액션 실행 중(`MainABP.bActionRunning`)에는 회전을 취소하고, 정상 재생 시 정규화 시간이 1에 도달한 프레임에 최종 회전 적용 후 종료
- `ResetTurnInPlace`는 회전 실행·진입 플래그와 두 누적 시간을 초기화. 턴 상태 이탈과 Idle 진입에서도 호출해 몽타주 종료 후 이전 방향 재적용 방지

## Cycle 방향 폴백

대각 슬롯은 선택 항목. 비워 두면 4방향 클립과 Orientation Warping으로 대체

- 선택: `State_Cycle_Update`·`State_Pivot_Update` → `UMVAnimInstanceBase::SelectLayerCycleSequence`
- 순서: 현재 8방향 슬롯 → `CycleCardinalDirection` 슬롯 → F 슬롯
- `CycleCardinalDirection`: FR/FL은 F, BR/BL은 B. 측면 경계 67.5°/112.5°, 히스테리시스 5°
- 하체 각도 보정: `AnimLayer_Cycle`의 Orientation Warping(Graph 모드), 입력 `GetLayerMovingDirection`
- Graph 모드는 시퀀스 루트 모션 방향 기준. Stance 시퀀스 포함 `bEnableRootMotion` 필요
- 최대 워핑각 72.5°, 노드의 `LocomotionAngleDeltaThreshold` 75° 미만 유지
- 방향 각도는 락온(`WantsToStrafe`)에서만 계산, 자유 이동은 항상 F

## 스탠스 무브셋

무기 레이어는 스탠스 데이터 하나만 지정. 레이어 슬롯·런타임 변수는 Private로 잠금

- 클래스: `/Game/PC/Locomotion/PDA_LocomotionStance`
- 에셋: Graceborne `DA_LocomotionStance_000~082` 21종(`WeaponStances/Graceborne-025-Stance-Motions.csv` 기준), 기존 모션 `_Mage`·`_Hammer`·`_GreatSword`
- 지정: 레이어 Class Defaults → `LocomotionStance`. 레이어 6종 모두 지정
- 적용: 레이어 `BlueprintInitializeAnimation`에서 레이어 변수로 복사

| 필드 | 용도 |
|---|---|
| `IdleAnimation`, `WalkCycle`, `RunCycle`, `SprintCycle`, `SprintStopAnimation` | 기존 레이어 슬롯 대체 |
| `SprintPivotAnimation` | 질주 반전 몽타주, CSV 026250 |
| `RunStopCycle` | 달리기 정지 F/B/L/R. 현재 레이어 미사용, 선택 로직은 ABP에서 구현 예정 |
| `FallStartAnimation`, `FallLoopAnimation`, `FallBasePose` | 낙하, 낙하 중 오른팔 고정 자세 |
| `AimOffset`, `bUseOriginalIdlePose` | 에임 오프셋, Idle 원본 재생 여부 |
| `Dodge` | 회피 행 슬롯(C++ 기반 클래스 `UMVLocomotionStanceData`) |
| `LeftArmIdleLock`, `RightArmIdleLock` | 0~1, 해당 팔을 스탠스 Idle 자세로 고정 |

- 팔 고정: `AnimLayer_Cycle`·`AnimLayer_Stop`·`AnimLayer_Idle` 출력에서 clavicle 이하를 스탠스 Idle로 덮는 레이어드 블렌드 2단
- 팔 고정 기본값: 한손 전용·겸용 스탠스 오른팔, 양손 전용 양팔, 000은 없음
- 정지: `AnimLayer_Stop` Stop State 경로만 사용. `UMVAnimInstanceBase`는 값 계산만 담당하고 RunStop 선택 분기는 ABP 소관
- 081 오른어깨 거치: Idle·반전은 `_ShoulderCarry` 전용 시퀀스, 회피는 081 전용 행

### 스탠스 회피

```mermaid
flowchart LR
    A[회피 입력] --> B{누운 상태?}
    B -- 예 --> C[Chooser 탈출 회피]
    B -- 아니오 --> D{스탠스 슬롯?}
    D -- 있음 --> E[스탠스 행]
    D -- 없음 --> F[Chooser·장비 스타일 행]
    F -- 행 없음 --> G[맨손 BH 행]
```

- 기반 클래스: C++ `UMVLocomotionStanceData`의 `Dodge` 슬롯(Backstep, Roll, StepF/B/L/R). `PDA_LocomotionStance`의 부모
- 슬롯은 `DT_Dodge_Player` 행 참조. 몽타주·스태미너 비용·중단 규칙은 행이 소유
- 슬롯 선택: 이동 입력 없음 → Backstep, 락온·조준 → 방향 Step, 그 외 → Roll
- 현재 스탠스: 레이어 `BlueprintInitializeAnimation` → `AMVPlayerCharacter::SetLocomotionStance`, 스탠스 없는 레이어는 None
- 081 슬롯: `Dodge_P1_*_S081_*` 행. 공용 `1H` 행은 공용 `AM_GB_1H_*` 몽타주
- 행이 없는 장비(GreatSword·Mage·Hammer 등)는 같은 테이블의 맨손 행으로 대체
- Windows UE 5.8 PIE: 081 회피 3종, GreatSword 백스텝 대체, 누운 상태 탈출 회피 확인

### 한손검 004 이동·구르기 소리

- 스탠스 교체 시 소리 알림과 회피 슬롯의 승계도 함께 확인. 004 이동에는 081의 소리 알림이 없었고, 비어 있는 회피 슬롯으로 기본 구르기가 선택되어 소리 연결 누락
- 004의 걷기·달리기·질주·앞/뒤/왼쪽 일반 정지·질주 정지·제자리 회전에는 길이가 같은 081 시퀀스의 유효한 소리 알림과 시점 사용
- `Footstep_AnimNotify`는 플레이어에게 `BP_ThirdPersonCharacter.PlayFootstep` 호출. `FootstepAudio`의 `Walk` 큐에 캐릭터 `ShoeType`을 전달하며, 알림의 `Sound`는 플레이어가 아닌 메시의 경로에서 사용
- 현재 004의 회피 슬롯은 비어 있어 구르기는 기본 `Dodge_P1_Roll_1H_01 → AM_GB_1H_Roll` 선택
- 구르기 소리는 해당 몽타주에 배치. 081 구르기의 유효한 휘두름 소리 2개와 착지 발소리 1개 사용, 공용 구르기 원본 시퀀스에 중복 배치하지 않음
- 뼈 키·루트 이동·재생 길이·접지 그래프·무적 및 회복 전환 알림 보존
- 복구 확인은 알림 유무 → 실제 선택된 몽타주 → 발소리 호출 → 최종 오디오 출력 순서로 대조. 알림 배치만으로 소리 재생 성공을 판단하지 않음

### 팔꿈치 리타겟 보정

- `RTG_C0000_to_Manny` 대상 포즈 `GroundedFeet_ElbowFix`: `lowerarm`·`hand` 회전 오프셋으로 원본 아래팔·손목 방향 일치
- 스탠스 시퀀스 310개에 아래팔·손 트랙만 재리타겟 반영, 메타데이터 `GraceborneArmRetargetPose`
- 공통 세트·무기 시퀀스도 같은 포즈로 아래팔·손목 회전 키 갱신. 기존 시퀀스 경로, 루트 모션, 노티파이, 수동 보정 레이어 유지
- Graceborne에는 블러드본식 팔 90° 거치 원본이 없음. 081 거치 각도는 시퀀스 직접 편집으로 확정

## 질주 반전

```mermaid
flowchart LR
    A[질주 중 가속·속도 반대: IsPivot] --> B[Pivot_1 진입: PivotCheck]
    B --> C[Pivot_Sprint: PivotCheck·IsPivot·!PlayOn]
    C --> D[Turn_026250 동적 몽타주]
    D --> E[UpdateSprintPivotMontage: 전방·입력 내적 ≥ 0.9]
    E --> F[루트 모션 차단, 0.2초 Inertialization 종료, 다음 애님 갱신부터 0.35초 질주 속도 램프]
    F --> G[몽타주 종료 시 PivotEnd로 잠금 해제]
```

- `IsPivot`은 질주 전용. 걷기·달리기 방향 전환은 Pivot 상태 없이 Cycle 관성 블렌드
- 2초 타이머 잠금 제거, 연속 반전마다 몽타주 재생
- 재생 조건의 `IsPivot`은 블렌드 아웃 직후 Pivot 재진입에 의한 중복 재생 방지
- 질주 속도 복귀는 다음 애님 갱신부터 0.35초 램프. 같은 프레임은 몽타주 루트 모션 속도가 덮어쓰고, 즉시 최고 속도는 캡슐이 앞으로 튀어나가 보임
- 재생 클립: `ABP_Base.SprintPivotAnimation`, 레이어 초기화 시 스탠스 값 전달, 기본 공통 026250
- Windows UE 5.8.4 PIE: 연속 질주 반전, 락온 Run A→D, W→S→S+D, L/R→대각 전환 확인
- 반전 중 스태미나: 소비 정지·자연 회복, 기준은 [[Features/Resource-Recovery/document|기본 재화 회복과 소비]]

## 질주 카메라 랙

- 목적: 질주 중 캐릭터를 화면 중앙에 고정하지 않고 진행 방향 앞쪽으로 밀어 속도감 확보
- 소유: `AMVPlayerCharacter`의 `UMVPlayerSprintCamera` 서브모듈, BP `SpringArm` 위치 랙만 조정
- 기본값: BeginPlay 시 SpringArm 랙 설정 캐시, 현재 BP 값은 랙 켜짐·속도 6·최대 거리 무제한
- 질주 가중치: Gait `Sprinting`·이동 입력 시 초당 3으로 증가, 해제 시 초당 1.5로 감소
- 적용: `CameraLagSpeed`는 기본값↔`SprintCameraLagSpeed`(3) 보간, 가중치 > 0이면 `CameraLagMaxDistance` 220
- 락온 중 기본값 유지, `bApplyWhileLockedOn`으로 전환. 회전 랙·ControlRotation 미변경
- 조정 위치: `BP_ThirdPersonCharacter` 기본값의 `SprintCamera` 항목

## 일반 포즈와 가산 포즈

### Fall Base Pose

공통 레이어의 `AnimLayer_Fall`에서 `FallBasePose`는 `RightArmBlend` 마스크로 오른팔에 덮어쓰는 고정 자세다. Sequence Evaluator가 첫 프레임을 사용하므로 AnimSequence를 지정한다. 낙하 전체 동작은 `FallStartAnimation`과 `FallLoopAnimation`이 담당한다.

현재 그래프는 `FallBasePose`가 `None`이면 `AS_GB_FallAndLand_004000_Root`를 사용한다. 따라서 기본 낙하 오른팔 자세를 유지하려면 `None`으로 두어도 된다.

- 일반 시퀀스: 전체 자세, 정상 뼈 스케일 1
- 가산 시퀀스: 기준 자세에 대한 차이, 변화 없는 뼈 스케일 차분 0
- 일반 시퀀스를 `Apply Additive` 또는 `Apply Mesh Space Additive`의 Additive 입력에 연결하면 스케일이 뼈 계층을 따라 누적
- BloodBorne 정지는 일반 시퀀스이므로 `Blend Poses by bool → Apply Additive.Base` 사용, 기존 기울기 보정만 Additive 입력 유지
- 회피 시작 시에도 하부 로코모션 포즈가 블렌딩되므로 정지 포즈 오류가 회피 중 나타날 수 있음

### 정지 후 Idle 복귀

- 현재 `ABP_Base → Locomotion States → Stop → Idle`은 `enable_transition` 사용. 한손검 기준 0.49 초과, 다른 레이어 0.5 초과
- 중첩된 정지 상태의 종료는 메인의 Relevant Anim Time Remaining만으로 판단하지 않고 시퀀스의 종료 커브로 전달
- 정지 모션을 교체할 때 새 시퀀스의 커브 이름·최종값·재생 배율 확인 필요. 과거 `LocomotionStopComplete`만 있는 클립은 현재 조건을 만족하지 않음
- 종료 신호가 없는 다른 스탠스의 걷기·질주는 현재 Stop이 유지될 수 있음. 이동 재입력 전이와 한손검 004 종료 보완은 별도 경로

## BloodBorne 테스트 세트

- 경로: 사용 시퀀스는 도메인 폴더(`PC/Locomotion/Animations`, `PC/Locomotion/Stance/<번호>/Animations`, `PC/Dodge/Animations/AdapterDodge`, `PC/Interaction/Animations/Heal`, `PC/Weapon/GreatSword/Animations/GraceBorne`), 미사용 원천은 `/Game/External/Library/GraceBorne`
- Idle 000000/000001: Manny 맨손 대기 `AS_Idle`의 발목·발볼 뼈 높이를 기준으로 무릎과 골반 조정, 뼈 스케일 유지
- `BaseBossTestLevel` 평지에서 대기 2개·걷기 20개의 프레임별 Manny 메시 최저점을 측정해 골반 높이 보정. 지지발의 목표 여유 높이 0.08 cm, 기존 루트 궤적 유지
- PIE 대기 발바닥 최저점 약 1.96 cm → 0.07–0.08 cm. 전방 걷기 정속 구간 최저점은 지면 기준 −0.11~+0.18 cm, 출발 블렌드에서 일시적인 발 침투 관측
- Idle 보정은 시퀀스 내부 키 수정이며 공통 스켈레톤·캐릭터 메시 스케일 변경 없음
- Graceborne 무기 1,098개와 이동·회피·회복 등 나머지 132개의 Manny 타깃 포즈는 `RTG_C0000_to_Manny`의 `GroundedFeet`. 기존 `Default Pose`에서 양쪽 발끝을 10° 올리고 골반을 1.5 cm 낮춘 설정
- 기본 이동 시퀀스 갱신 후 대각선 혼합과 Run FL 좌우 반전 재생성. Idle 2개의 접지, 잘라낸 기상 구간, 착지·회복 가산 기준과 편집된 회복 팔 동작 유지
- 무기 시퀀스에 이 보정을 다시 적용할 때는 골반·양쪽 발목·발볼 트랙을 갱신하고 기존 루트 모션과 손 트랙을 보존한다. [무기 모션 목록](../../../../Content/External/Library/GraceBorne/Weapons/README.md)
- Windows UE 5.8.4에서 정지와 회피 몽타주 전환 추적: 수정 전 손 스케일 최대 2048, 수정 후 약 1
- 입력 판정 전체가 아닌 하부 로코모션과 몽타주 합성 경로의 회귀 검증

## 방향별 이동 속도

- `Core/Movement/C_CharacterMoveSpeedMap`: 0~180도 배율 1, 원본 CSV는 같은 폴더의 `C_CharacterMoveSpeedMap.csv`
- `AMVCharacterBase.CalculateCharacterMovementSpeed`: 방향 각도의 절댓값으로 커브 평가, 현재 모든 방향에서 선택된 Gait 기본 속도 적용
- 플레이어 기본 속도: 걷기 200cm/s, 달리기 500cm/s, 질주 750cm/s
- 상태 효과 속도 배율·가속·충돌·질주 가능 여부는 별도 적용, Run 폴더의 AnimSequence 20개는 Rate Scale 1.15 적용
- 커브는 공통 CharacterBase 경로에서 사용하므로 같은 경로를 사용하는 캐릭터에도 방향 감속 제거 적용

## 기본 구성 검증

- Windows UE 5.8.4 PIE에서 8방향 달리기 최종 속도 500cm/s, 앞·뒤 대각선 걷기 200cm/s 확인
- 레이어 5종의 런타임 `MainABP`가 `ABP_Base` 인스턴스를 참조, 측정 중 손 뼈 스케일 1 유지
- 저장 에셋 재로드 후 메인·레이어 5종·캐릭터 컴파일 성공, 장비 분기 6개 및 삭제 클래스 참조 제거 확인
- 질주 속도 750cm/s는 기본값 확인, 이번 실행 검증은 달리기·걷기와 레이어 연결 범위

- Run 시퀀스 `Rate Scale`: 1.15, 대각선 혼합본 포함 20개에 적용, 걷기·질주 시퀀스는 기존 배율 유지
- `AS_GB_Run_FL_Blend_Root`: FR의 좌우 반전, Manny X축 반사·좌우 뼈 교환·기준 자세 회전 보정 적용
- FL 저장 에셋 재로드 후 25프레임의 루트·발·발끝 125표본에서 FR 반전 좌표 최대 오차 0.00016cm, 스케일 1 확인

## 회복 주사 모션 시안

- 경로: `ArtAssets/Animations/PC/Moveset/Test_BloodBorne/Heal`
- 원본: GRACEBORNE a0.2.5 `c0000_a00_hi.anibnd.dcx / a000_050210`, 왼쪽 허벅지 회복 모션
- 소스 스켈레톤 시퀀스: `ArtAssets/Mannequins/Rigs/Test_BloodBorne/SourceAnimations/Heal/A_C0000_a000_050210`

| 종류 | AnimSequence | AnimMontage |
|---|---|---|
| 왼쪽 허벅지 원본 | `AS_GB_Heal_Left_Root` | `AM_GB_Heal_Left` |
| 심장 변형 | `AS_GB_Heal_Heart_Root` | `AM_GB_Heal_Heart` |
| 두개골 변형 | `AS_GB_Heal_Skull_Root` | `AM_GB_Heal_Skull` |

- 공통 길이 3초, 30fps·91키, Rate Scale 1
- 변형: 왼팔 2본 IK와 손목 방향 편집, 10–80프레임 안에서 부드럽게 가중치 전환
- 몸통·하체와 시작·종료 자세 보존, 뼈 스케일 1과 팔 길이 유지
- `DT_Items_Consumable.HealingPotion.UseActionRow` → `DT_Props_P1.Items_HealingPotion` → `AM_GB_Heal_Left`
- UpperBody 슬롯으로 기존 이동 가능 동작 유지, 기존 UpperBodyAdditive 음용 포즈는 새 몽타주에서 사용하지 않음
- `ApplyHealingPotion` 알림은 주사 구간인 1초에 1회, `RecoveryEscapeWindow`는 기존 정규화 시작 시점을 유지한 1.668–3초
- 회복량·소지 수량·실패 액션·이동 및 중단 가능 설정 유지, 심장·두개골 몽타주는 게임플레이 미연결
- 소품·손가락 그립 미설정, 실제 주사기 기준 접촉은 검증 범위 밖

- Windows UE 5.8.4 PIE 483표본: `AM_GB_Heal_Left` 재생, 1초에 HP 30→60·수량 3→2, 이후 정상 액션 종료 확인
