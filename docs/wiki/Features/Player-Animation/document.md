---
제목: "플레이어 애니메이션 교체"
부제목: "기본 로코모션 레이어와 액션 몽타주의 편집 위치"
최근수정일: 2026-12-12
최근수정자: "Claude"
관련문서:
  - "[[Architecture/document|Maverick Architecture]]"
---

# 플레이어 애니메이션 교체

## 기본 구성

- 메인 애니메이션 클래스: `PC/Locomotion/ABP_Base`
- 공통 레이어: `PC/Locomotion/ABP_PlayerAnimLayerBase`, `MainABP`와 Cast 대상은 `ABP_Base`
- 장비별 레이어: `ABP_PlayerOneHand`, `ABP_PlayerColossalSword`(GreatSword 공용). 위치 `PC/Weapon/<무기>/`
- 레이어 지정: 무기 행 `DT_Weapons_Player.AnimLayerClass`(맨손은 `BP_ThirdPersonCharacter` WeaponComponent의 `BareHandWeapon`). 장착 시 `UMVWeaponComponent`가 `Link Anim Class Layers` 호출
- 레이어 C++ 부모: `UMVPlayerAnimLayerInstance`(공통 레이어의 부모)
- 기존 레이어와 테스트 메인 ABP 삭제, 공통 인터페이스 `ALI_PlayerAnimLayer` 유지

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
- `ABP_PlayerOneHand`: 부모 레이어를 상속하는 장비별 설정
- 자식 Class Defaults에 지정된 값은 부모 기본값보다 우선

## 모션 편집 위치

로코모션 모션은 스탠스 데이터 에셋에서만 수정. 레이어 슬롯은 Private 런타임 변수

| 동작 | 에셋·위치 | 교체 대상 |
|---|---|---|
| 대기 | 현재 무기 스탠스가 가리키는 `PC/Locomotion/Stance/<번호>/DA_LocomotionStance_<번호>`(무기 전용 스탠스는 `PC/Weapon/<무기>/`) | `IdleAnimation`, `bUseOriginalIdlePose` |
| 걷기·달리기 | 같은 에셋 | `WalkCycle`, `RunCycle`의 F/FR/R/BR/B/BL/L/FL |
| 질주·질주 정지·달리기 정지 | 같은 에셋 | `SprintCycle`, `SprintStopAnimation`, `RunStopCycle` |
| 낙하·에임 오프셋 | 같은 에셋 | `FallStartAnimation`, `FallLoopAnimation`, `FallBasePose`, `AimOffset` |
| 질주 반전 | 같은 에셋 | `SprintPivotAnimation` |
| 회피 | 같은 에셋의 `Dodge` 슬롯 → `DT_Dodge_Player` 행 | 행의 `Montage`·비용·중단 규칙 |
| 제자리 회전 | `ABP_PlayerAnimLayerBase` → `AnimLayer_Idle` → `Idle State` → `TurnInPlace_1/2` | 방향별 Select의 시퀀스 |
| 일반 정지 | 같은 레이어 → `AnimLayer_Stop` → `Stop State` → `NormalStop` | Sequence Player의 Sequence |
| 착지 | 같은 레이어 → `AnimLayer_FullBodyAdditive` → `FullBodyAdditive` → `Land` | 가산 착지 Sequence Player |

무기별 Default 스탠스: 맨손·GreatSword `001`, OneHand(TestSword)·ColossalSword `081`. GreatSword Passive는 `002`
`ABP_Base`의 `BaseLayer → Locomotion States → Stop → Stop States`에도 정지 시퀀스 직접 참조가 남아 있어 공통 세트 교체 시 함께 확인
현재 Cycle의 실제 재생은 `State_Cycle_Update`가 선택하는 `WalkCycle/RunCycle/SprintCycle`이며 BlendSpace 기본값만 바꿔서는 교체되지 않음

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

스탠스는 두 층. 애니메이션 스탠스(번호, 몸 동작)를 무기 스탠스(무기+역할)가 참조. 레이어 슬롯·런타임 변수는 Private로 잠금

```mermaid
flowchart LR
    W[무기 행 Stances] -->|Weapon.Stance.Default·Passive| S[무기 스탠스 DA_WeaponStance_무기_역할]
    S --> L[애니메이션 스탠스 DA_LocomotionStance_번호]
    C[UMVWeaponComponent 현재 스탠스] --> S
    C -->|OnActiveStanceChanged| A[레이어 ApplyLocomotionStance]
```

- 무기 스탠스: C++ `UMVWeaponStanceData`, 에셋 `PC/Weapon/<무기>/Stance/DA_WeaponStance_<무기>_<역할>`, 필드 `LocomotionStance`(몸 동작)·`BasicAttacks`(평타 세트). GreatSword Passive는 현재 Default와 같은 평타 세트
- 무기 행 `Stances`: 역할 태그(`Weapon.Stance.Default`·`Weapon.Stance.Passive`) → 무기 스탠스. 장착 시 Default 적용
- 런타임 전환: `UMVWeaponComponent::SetActiveStance(역할 태그)`. 무기에 없는 역할이면 실패, 변경 시 `OnActiveStanceChanged` 발행
- 스탠스·레이어가 모두 빈 무기(적 기본 맨손 등)는 스탠스 없이 장착, 경고 없음

애니메이션 스탠스


- 클래스: `/Game/PC/Locomotion/PDA_LocomotionStance`
- 에셋: Graceborne `DA_LocomotionStance_000~082` 21종(`WeaponStances/Graceborne-025-Stance-Motions.csv` 기준)
- 지정: 무기 스탠스의 `LocomotionStance`. 레이어 Class Defaults의 `LocomotionStance`는 비움(적용 시 갱신되는 저장용)
- 적용: 레이어 초기화와 스탠스 변경 때 C++ 부모가 BP 이벤트 `ApplyLocomotionStance` 호출, 이벤트가 레이어 변수로 복사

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
- 발소리: 081 시퀀스의 `Footstep_AnimNotify`(트랙 `1`)와 `FootSync` 싱크 마커를 001·002 대응 시퀀스 16개에 복사. 001은 길이·발 궤적이 081과 같아 같은 시각, 002는 시퀀스 길이 비율로 환산
- 001 발소리는 베이스 레이어에도 적용

### 스탠스 회피

```mermaid
flowchart LR
    A[회피 입력] --> B{누운 상태?}
    B -- 예 --> C[Chooser 탈출 회피]
    B -- 아니오 --> D{스탠스 슬롯?}
    D -- 있음 --> E[스탠스 행]
    D -- 없음 --> F[Chooser S000 행]
    F -- 행 없음 --> G[이름 규칙 S000 행]
```

- 기반 클래스: C++ `UMVLocomotionStanceData`의 `Dodge` 슬롯(Backstep, Roll, StepF/B/L/R). `PDA_LocomotionStance`의 부모
- 슬롯은 `DT_Dodge_Player` 행 참조. 몽타주·스태미너 비용·중단 규칙은 행이 소유
- 슬롯 선택: 이동 입력 없음 → Backstep, 락온·조준 → 방향 Step, 그 외 → Roll
- 현재 스탠스: `UMVWeaponComponent` 현재 무기 스탠스의 애니메이션 스탠스. 스탠스 없는 무기는 None
- 행 이름: `Dodge_P1_<Backstep|Roll>_S<스탠스>_01`, `Dodge_P1_Step_S<스탠스>_<F|B|L|R>_01`. 행은 S000·S081 각 6개
- 몽타주: `PC/Dodge/Animations/Stance000/AM_GB_S000_*`, `Stance081/AM_GB_S081_*`
- 081 슬롯: S081 행. 슬롯이 빈 스탠스(001·002 등)·장비는 Chooser의 S000 행, Chooser 행이 없으면 코드 이름 규칙의 S000 행
- 탈출 회피: `Dodge_P1_Escape_<Prone|Supine>_<F|B|L|R>` 8행, Chooser `CHT_Dodge_Escape`가 `LyingFaceDirection`으로 자세 선택(Front → Prone, Back·Left·Right → Supine)
- Prone은 `AM_HR_P1_EscapeDodge_B_*`, Supine은 `AM_HR_P1_EscapeDodge_F_*` 몽타주
- Windows UE 5.8 PIE: 081 회피 3종, GreatSword 백스텝 대체, 누운 상태 탈출 회피 확인

### 팔꿈치 리타겟 보정

- `RTG_C0000_to_Manny` 대상 포즈 `GroundedFeet_ElbowFix`: `lowerarm`·`hand` 회전 오프셋으로 원본 아래팔·손목 방향 일치
- 스탠스 시퀀스 310개에 아래팔·손 트랙만 재리타겟 반영, 메타데이터 `GraceborneArmRetargetPose`
- 공통 세트·무기 시퀀스도 같은 포즈로 아래팔·손목 회전 키 갱신. 기존 시퀀스 경로, 루트 모션, 노티파이, 수동 보정 레이어 유지
- Graceborne에는 블러드본식 팔 90° 거치 원본이 없음. 081 거치 각도는 시퀀스 직접 편집으로 확정

### 손가락 그립 누락

- 증상: 추출 무기 시퀀스 리타겟 결과 손가락이 꺾이고 뒤틀림. 추출할 때마다 재발
- 원인: 원본은 무기 그립 손 모양을 공격과 별도 층으로 두어, 그립 층이 빠진 추출본은 손가락 키가 없음. 리타겟 후 중간·끝 마디는 Manny 기준 포즈(`index_02_r` 로컬 (0,0,-15) 고정), 뿌리 마디는 손 회전을 따라 뒤틀림. RTG 체인·포즈 문제 아님
- 보정: `Scripts/Editor/BakeGraceborneFingerGrip.py`가 그립이 정상인 GB 시퀀스 한 프레임의 손가락 로컬 포즈를 대상 시퀀스 손가락 트랙 전체에 굽기. Claymore 11개 적용

### 대검 Passive 약공격 1타 시퀀스

- `AS_GB_Claymore_AttackBothHeavy1`: Heavy1Start 0~1.0초(차지 예비동작)를 0.5초로 압축 + Heavy1End 1.26배속, 이음부 0.2초 크로스페이드, 2.17초
- Heavy1SubStart는 다른 자세에서 Heavy1Start 시작으로 들어가는 진입 클립이라 End 앞에 바로 붙이면 66cm 튐. End 첫 프레임은 Heavy1Start 1.0초와 일치
- End 회수 구간의 약 3Hz 팔 떨림은 회수 시작부터 골반·척추·쇄골·팔·손 로컬 회전 가우시안 평활화(σ 4프레임)로 제거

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

- `ABP_Base → Locomotion States → Stop → Idle`: `LocomotionStopComplete > 0.5`로 전환
- `AS_GB_SprintAndStop_022100_Root`·`022200_Root`의 종료 0.133초 전까지 커브 0, 0.1초 전까지 1로 상승 후 유지
- Linked Anim Layer의 중첩 정지 상태에서 메인의 Relevant Anim Time Remaining 조건이 충족되지 않아 마지막 포즈가 유지되던 경로를 종료 커브로 교체
- 정지 모션 교체 시 새 시퀀스에도 같은 종료 커브 필요, 모션 재생 배율에 따라 종료 신호 도달 시간도 함께 변경
- Windows UE 5.8.4에서 락온 유무별 달리기·정지 및 걷기·질주·정지 후 Idle 포즈 움직임 복구 확인

## BloodBorne 테스트 세트

- 경로: 사용 시퀀스는 도메인 폴더(`PC/Locomotion/Animations`, `PC/Locomotion/Stance/<번호>/Animations`, `PC/Dodge/Animations/AdapterDodge`, `PC/Interaction/Animations/Heal`), 대검 두 종 공용은 `Shared/Weapons/GreatSword/Animations/GraceBorne`, 미사용 원천은 `/Game/External/Library/GraceBorne`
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
