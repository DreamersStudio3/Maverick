# 인수인계: 로코모션·스탠스 무브셋·Graceborne 팔 리타겟

작성 2026-11-29, Claude 세션에서 Codex로 이관. 브랜치 `feat/player-skills`, 전부 미커밋

## 1. 현재 사용자 문제 (다음 작업의 핵심)

- 081 스탠스(Bonewheel 한손, 검을 어깨에 걸침)에서 **위팔 각도는 블러드본과 일치, 아래팔(팔꿈치 이하)부터 각도가 다름**. 달리기에서도 리타겟 오류로 판단
- 사용자 기준 영상: https://youtu.be/7sgFUU4XZaA (블러드본 직접 촬영). Claude는 영상 미확인
- 사용자 스크린샷: Manny 팔꿈치가 거의 접혀 손이 머리 옆, 검이 머리 위 수평. 블러드본은 팔꿈치 약 90°

### 지금까지의 측정 (UE Python, 골반 기준 좌표계, 마디 방향 비교)

| 항목 | 값 |
|---|---|
| 원본 FBX 081 Idle 오른팔 | 위팔 거상 약 86°, 팔꿈치 굽힘 약 128°(내각 약 52°) |
| 원본 Run / Sprint 위팔 거상 | 102~108° / 83~107°(흔들림이 원본에 존재) |
| 리타겟 전 오차 | 오른쪽 아래팔 약 10°, 왼쪽 4~7°, 오른쪽 쇄골 약 15°, 위팔·다리 1~3° |
| 보정 후 오차 | 아래팔·손목 0.2~2°(001 Walk 오른쪽 아래팔 5.4°) |

- 결론: 현재 Manny 결과는 **원본 FBX와는 거의 일치**. 그런데 사용자 기준 블러드본과는 아래팔이 다름 → **HKX→FBX 추출 단계 또는 원본 C0000 팔 구조 해석**이 의심 대상
- 원본 C0000 팔 계층: `collar → r_clavicle → r_shoulder → r_upperarm → r_elbow → r_forearm → r_forearmtwist → r_forearmtwist1 → r_hand`, `r_uparmtwist`. `r_elbow`와 `r_forearm`은 0.5cm 간격
- 가설
  - 추출 시 `r_elbow`/`r_forearm`/twist 본의 로컬 회전 해석 오류(보조 본이 실제 팔꿈치 회전을 나눠 가짐)
  - FromSoft 애니메이션이 일부 본만 트랙을 가진 부분 애니메이션이고, 트랙 없는 본을 잘못된 기본값으로 채움
  - 리타게터 팔 체인(`R_UpperArm → R_Hand`)이 중간 보조 본까지 보간해 팔꿈치 위치를 바꿈
- 권장 다음 단계: 원본 HKX를 다른 경로(예: 블렌더 HKX 도구, Havok 스켈레톤 참조 포즈)로 다시 읽어 팔꿈치 각도를 블러드본 영상 프레임과 대조

## 2. 완료한 작업

### C++ (`Source/Maverick/Animation/MVAnimInstanceBase.h/.cpp`)
- `CycleCardinalDirection`: FR/FL→F, BR/BL→B 4방향, 측면 경계 67.5°/112.5°, 히스테리시스 5°
- `SelectLayerCycleSequence`, `GetLayerMovingDirection`: 레이어 self 기준 정적 스레드 세이프 함수
- `IsPivot` 질주 전용
- `UpdateSprintPivotMontage`: 회전 완료 시 루트 모션 차단 + Inertialization 종료 + 질주 최고 속도
- `SelectLayerRunStopSequence` + 정지 진입 스냅샷(`LatchStopEntrySnapshot`)
- 임시 추적 로그는 제거 완료. 클래스 문서 블록 작성

### ABP
- `ABP_PlayerAnimLayerBase`
  - Cycle: 폴백 선택, Orientation Warping 출력 체인 연결
  - Pivot 레이어 선택도 폴백 함수 사용
  - `LocomotionStance` 초기화 복사(Idle/Walk/Run/Sprint/SprintStop/SprintPivot/팔 고정 가중치/RunStopCycle)
  - Cycle·Stop·Idle 출력에 팔 고정 레이어드 블렌드 2단(clavicle_l/r 이하를 스탠스 Idle로)
  - Stop: `bUseRunStop`이면 RunStop 시퀀스, 아니면 기존 Stop State
  - `BlueprintThreadSafeUpdateAnimation`에서 RunStop 선택
- `ABP_Base`
  - `Pivot_Sprint`: `PivotCheck && IsPivot`, 에셋은 `SprintPivotAnimation` 변수, 2초 타이머 제거
  - EventGraph: `UpdateSprintPivotMontage` 호출, 몽타주 종료 시 `PivotEnd`
- 자식 레이어 5종 `SprintPivotAnimation` 기본값 공통 026250, OneHand·DualWield `LocomotionStance` = 001

### 스탠스 데이터
- `/Game/Characters/AnimBP/Stance/PDA_LocomotionStance`(BP 데이터 에셋), `DA_LocomotionStance_000~082`(21개, CSV 기반)
- 팔 고정 기본값: 한손 전용·겸용(1,2,3,4,6,81) 오른팔 1, 양손 전용 양팔 1, 000은 0

### 리타겟
- `RTG_C0000_to_Manny`: 대상 포즈 `GroundedFeet_ElbowFix` 추가·현재 포즈. `lowerarm_l/r`, `hand_l/r` 오프셋은 원본 방향 오차 최소화로 산출. 기존 `GroundedFeet` 유지
- `WeaponStances` 310개: 재리타겟 후 `lowerarm`·`lowerarm_twist_01/02`·`hand` 트랙만 덮어씀. 메타데이터 `GraceborneArmRetargetPose`
- 백업: `Saved/GraceborneStances/elbowfix-backup/WeaponStances`(덮어쓰기 전 310개)
- RunStop 69개 클립에 `enable_transition` 커브 추가(종료 0.2초 전 0 → 0.1초 전 1). 공통 `SprintAndStop/AS_GB_SprintAndStop_02210x_Root` 4개도 포함

## 3. 미확인·남은 작업

- PIE 미확인: 팔꿈치 보정 체감, 스탠스 RunStop 방향 정지·Idle 복귀, 걷기·질주 정지 회귀
- 회피 후 팔 "휙" 복귀: 스켈레톤 블렌드 프로필 필요. `SK_Mannequin`이 수정돼 있으나 `BP_ArmRecovery` 미발견. 프로필 생성 후 회피 몽타주 12개 `BlendProfileOut` 지정 예정
- 팔꿈치 보정은 공통 세트 132개·무기 1,098개 미적용
- 제자리 턴은 스탠스 미적용(Idle 그래프 고정 시퀀스)
- `ABP_Base` Stop→Idle 전이(`enable_transition`)와 #114 병합 때 사라진 `LocomotionStopComplete` 경로 정리 필요
- 위키 `docs/wiki/Features/Player-Animation/document.md`: 다른 세션(질주 카메라 랙·반전 스태미너)의 변경이 섞여 있음. 커밋 시 분리
- TODO: `docs/todo/locomotion-cycle-fallback.md`, `docs/todo/locomotion-stance-moveset.md`

## 4. 같은 체크아웃의 다른 세션 변경 (분리 커밋 필요)

- `Source/Maverick/Character/MVCharacterBase.*`, `MVPlayerCharacter.cpp`, 신규 `UMVPlayerSprintCamera`, `Config/DefaultEngine.ini`(Python 원격 실행 포함 여부 확인)
- 작업 전부터 있던 변경: `Test_BloodBorne/README.md`, `WeaponStances/` 폴더 전체(미추적), `.claude/`

## 5. 도구 메모

- 에디터 MCP: `http://127.0.0.1:8001/mcp`(`.mcp.json` 없음, `.codex/config.toml`에 등록). 상태 그래프·전이 그래프 내부는 노드 생성 불가, 상위 레이어 그래프는 가능. `IsValid` 순수 노드 선택 불가, `K2Node_PropertyAccess` 경로 설정 불가, 스켈레톤 `BlendProfiles` 접근 불가
- UE Python 원격 실행: 프로젝트 설정에서 켜 둠. 실행기 예시 `Saved/GraceborneStances/hand_live.py`
- 리타겟 파이프라인: `Saved/GraceborneStances/`(원본 FBX 633개 `fbx/`, 레코드 `done/*.json`, 임포트 `import_stances.py`)
- C++ 헤더 변경 시 에디터 종료 후 `Build.bat MaverickEditor Win64 Development -Project=...` 필요. PIE 실행 중에는 에셋 저장 실패
