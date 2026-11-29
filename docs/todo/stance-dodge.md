# 스탠스 우선 회피 선택

- 목표: 회피 행 선택을 스탠스 → 이동 입력(Backstep) → 락온(Step 방향)/자유(Roll) 순으로 전환, 스탠스별 회피 슬롯 소유
- 상태: 구현·PIE 확인 완료, 위키 초안 갱신. 브랜치 `feat/stance-dodge`(`fix/locomotion-logic` 기반), push·PR 전
- 결정:
  - C++ `UMVLocomotionStanceData`(`Public/DataAsset`)가 `FMVStanceDodgeSet` 소유, `PDA_LocomotionStance` 부모 교체. 스탠스 21종 기존 값 유지
  - 슬롯은 `DT_Dodge_Player` 행 참조, 몽타주·비용·중단 규칙은 행에 유지
  - 현재 스탠스: 레이어 초기화가 `AMVPlayerCharacter::SetLocomotionStance` 호출
  - 선택 순서: 누운 상태 아니면 스탠스 슬롯 → Chooser → 장비 스타일 이름 규칙 → BH 행. 누운 상태 탈출 회피는 Chooser 유지
  - 081 전용 행 `Dodge_P1_*_S081_*` 6개 분리, 공용 1H 행은 공용 몽타주 복귀
- 위키 검토: `갱신: docs/wiki/Features/Player-Animation/document.md`
- 검증: Windows UE 5.8 빌드, 플레이어 레이어 6종 컴파일. PIE 사용자 확인: 081 제자리·구르기·락온 스텝, GreatSword 백스텝 BH 대체, 누운 상태 탈출 회피
- 남은 범위: GreatSword 회피 모션 교체(사용자 예정), 무기 데이터가 스탠스를 직접 소유하는 구조는 별도 작업
