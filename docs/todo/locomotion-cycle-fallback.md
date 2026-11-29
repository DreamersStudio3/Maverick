# 로코모션 Cycle 4방향 폴백과 질주 반전

- 목표: 빈 대각 Cycle 슬롯을 4방향 + Orientation Warping으로 대체, 락온 질주 반전 후 정지 자세 경유 버그 수정
- 상태: 구현·PIE 확인 완료. 반전 종료의 루트 모션 차단·Inertialization은 Live Coding 반영만 확인, 다음 에디터 종료 시 전체 빌드 필요. 커밋·push 대기
- 결정:
  - 걷기 정지는 별도 클립 없이 Idle 짧은 블렌드 유지
  - `S_LocomotionCycle` 구조 유지, 선택은 `UMVAnimInstanceBase::SelectLayerCycleSequence`(self 기준 스레드 세이프)
  - FR/FL→F, BR/BL→B 클립, 측면 경계 67.5°/112.5°, 히스테리시스 5°
  - `IsPivot` 질주 전용, Walk/Run 방향 전환은 Cycle 관성 블렌드
  - 질주 반전 몽타주는 회전 완료 시 블렌드 아웃 + 질주 최고 속도 설정, 잠금은 몽타주 종료 시 해제
- 위키 검토: `갱신: docs/wiki/Features/Player-Animation/document.md`
- 검증: Windows UE 5.8.4 PIE 사용자 확인(연속 질주 반전 1회 재생, 락온 Run A→D, W→S→S+D, L/R→대각), 플레이어 ABP 7개 컴파일
- 남은 확인: Stance 정지 클립 `LocomotionStopComplete` 커브, Locomotion States의 `enable_transition` 전이
