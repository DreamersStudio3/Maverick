# 질주 카메라 랙·반전 스태미너 회복

- 목표: 질주 중 SpringArm 카메라 랙 강화로 캐릭터 앞섬 연출, 질주 반전 중 스태미너 즉시 회복
- 상태: 구현·PIE 검증 완료, 위키 초안 갱신, 커밋 전
- 결정:
  - 카메라 랙: 플레이어 전용 UObject 서브모듈 `UMVPlayerSprintCamera`, BP SpringArm 기본값 캐시 후 질주 가중치 보간
  - 락온 중 질주 랙 기본 미적용, `bApplyWhileLockedOn`으로 전환
  - 스태미너: `AMVCharacterBase::CanRecoverStamina()` 가상 훅 추가, 플레이어가 질주 반전 중 회복 허용
- 위키 검토: `갱신: docs/wiki/Features/Player-Animation/document.md`, `갱신: docs/wiki/Features/Resource-Recovery/document.md`, `갱신: docs/wiki/Features/LockOnTarget-Boundary/document.md`
- 검증: MaverickEditor 빌드 성공. PIE(BaseBossTestLevel, `WantsToSprint` MCP 설정 + S/W 키 입력) 측정
  - 카메라: 질주 중 `CameraLagSpeed` 3·`CameraLagMaxDistance` 220, 질주 해제 후 보간되어 6·0 복귀
  - 스태미나: 질주 소모 중 반전 구간에서 Sprinting 유지 상태로 67→85 회복, 반전 종료 후 소모 재개
  - 미검증: 락온 중 질주 랙 미적용(코드 경로만 확인), 체감 튜닝값
