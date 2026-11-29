# Claude 인수인계 — 081 스탠스·질주 스태미너·카메라

- 기준: 2026-11-29, Maverick UE 5.8, 브랜치 `feat/player-skills`
- 로컬 커밋: `4f1af4c3` 081 어깨 거치·회피, `0d3cd372` 로코모션·질주 반전·스탠스, `5a472fdb` 질주 카메라 랙·반전 스태미너. 원격 상태 미확인
- 별도 작업 트리 변경: `Config/DefaultEngine.ini`, `SK_Mannequin.uasset`, 위키 3개, 미추적 `.claude/`. 변경 전 diff 확인

## 확정 — 081 오른어깨 대검 거치

- 사용자가 마지막 팔꿈치 조정(직전 자세에서 약 4.4cm 추가 외측 이동)을 직접 확인하고 현재 자세 확정
- `DA_LocomotionStance_081`의 `IdleAnimation`은 081 전용 `Idle_ShoulderCarry`, `RightArmIdleLock = 1.0`. 걷기·달리기·질주에서 새 오른팔 거치 자세 사용
- 질주 반전 `026250_ShoulderCarry`는 양끝 4프레임에서 거치 자세와 연결. 중간 반전 동작 유지
- `DT_Dodge_Player`의 한손 6개 행은 081용 전후좌우 스텝·백스텝·구르기 몽타주를 사용. 스텝은 오른팔 거치 유지. 구르기는 30fps 기준 36~47프레임에서 거치 자세로 복귀. UE Blend Profile은 미적용
- 에디터에서 본 트랙과 에셋 참조 확인. 구르기 복귀 타이밍과 무기 접촉의 별도 PIE 측정은 진행하지 않음

## 다음 조사 — 질주 반전 직후 스태미너 소모 지연

- 사용자 재현: 반전 중에는 회복됨. 화면이 다시 질주 모션으로 돌아온 뒤에도 잠시 회복되다가 소모 재개
- `Source/Maverick/Animation/MVAnimInstanceBase.cpp`의 `UpdateSprintPivotMontage`: 최소 재생 시간 경과 및 액터 전방과 가속 방향 정렬로 루트 모션 차단, 몽타주 블렌드 아웃, 질주 최고 속도로 복귀
- `Source/Maverick/Character/PC/MVPlayerCharacter.cpp`의 `UpdateSprintPivotState`: 실제 속도 방향·가속 방향 내적 > 0.5, 평면 속력 ≥ 최고 속력의 90%에서 별도 반전 상태 해제. `bIsSprintPivotActive` 동안 `CanRecoverStamina`가 회복을 허용하고 `ShouldPauseSprintStaminaDrain`이 소모 중단
- 원인(Claude, PIE 추적 로그): 블렌드 아웃 프레임의 최고 속도 설정이 같은 프레임 몽타주 루트 모션 속도에 덮어써짐. 속도가 0~190에서 재가속해 90% 도달까지 50~170프레임 반전 상태·회복 유지
- 수정: `UMVAnimInstanceBase`가 최고 속도 설정을 다음 애님 갱신 시작(`ApplyPendingSprintPivotVelocity`)에 적용. 해제 기준은 유지
- 검증: Windows UE 5.8 PIE 반전 43회, 전부 블렌드 아웃 다음 프레임 속도 750·반전 해제·소모 재개. 임시 로그 제거

## 사용자 직접 조정 — 질주 카메라 랙

- 사용자 의견: 현재 랙이 과함. 직접 튜닝 예정, Codex 변경 없음
- `/Game/Characters/CharacterLogic/BP_ThirdPersonCharacter` → Class Defaults → Sprint Camera. 에디터 확인값: Lag Speed 3, Max Distance 220cm, Blend In 3, Blend Out 1.5
- 첫 비교값으로 Speed 4.5, 최대 밀림도 크면 Max Distance 120cm, 질주 해제 후 복귀가 느리면 Blend Out 2.5 안내. 락온 중 랙 미적용의 PIE 검증은 남아 있음

## 별도 참고 — 로딩 직후 기본 카메라 프레이밍

- 첨부 화면에서 머리 높이 약 42%, 발 약 96%. 캐릭터 180cm·가로 FOV 90° 가정으로 카메라 뒤 약 3m, 바닥 위 약 1.35m, 시선 약 +3° 추정
- 같은 BP의 SpringArm: Target Arm Length 300cm 유지, Socket Offset Z 30 → 43cm 제안. Camera FOV 90° 유지. 입력값은 프레이밍 추정에 따른 초기 튜닝값이며 적용하지 않음
- SpringArm은 Use Pawn Control Rotation 켜짐. 초기 Pitch +3°는 SpringArm Relative Rotation 대신 플레이어 조종 시작 시점의 Control Rotation에서 한 번 적용하도록 안내. 초기 런타임 Pitch는 미확인
