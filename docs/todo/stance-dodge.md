# 스탠스 우선 회피 선택과 레이어 슬롯 잠금

- 목표: 회피 행 선택을 스탠스 → 이동 입력(Backstep) → 락온(Step 방향)/자유(Roll) 순으로 전환, 무기 레이어는 스탠스 데이터만 지정
- 상태: 구현·PIE 확인 완료, 위키 초안 갱신. 브랜치 `feat/stance-dodge`, PR #117(base `fix/locomotion-logic`)
- 결정:
  - C++ `UMVLocomotionStanceData`(`Public/DataAsset`)가 `FMVStanceDodgeSet` 소유, `PDA_LocomotionStance` 부모 교체. 스탠스 21종 기존 값 유지
  - 슬롯은 `DT_Dodge_Player` 행 참조, 몽타주·비용·중단 규칙은 행에 유지
  - 현재 스탠스: 레이어 초기화가 `AMVPlayerCharacter::SetLocomotionStance` 호출
  - 선택 순서: 누운 상태 아니면 스탠스 슬롯 → Chooser → 장비 스타일 이름 규칙 → BH 행. 누운 상태 탈출 회피는 Chooser 유지
  - 081 전용 행 `Dodge_P1_*_S081_*` 6개 분리, 공용 1H 행은 공용 몽타주 복귀
  - 스탠스 필드에 낙하 2종·`FallBasePose`·`AimOffset`·`bUseOriginalIdlePose` 추가, Mage·Hammer·GreatSword 전용 스탠스 에셋 생성
  - 레이어 6종 모두 스탠스 지정(베이스·쌍수 001, 한손 081, Mage·Hammer·GreatSword 전용). 슬롯·런타임 변수는 Private
- 코드 리뷰 반영: `UMVAnimInstanceBase::SelectLayerRunStopSequence`·정지 진입 스냅샷 삭제, 레이어 RunStop 분기·`RunStopSequence`·`bUseRunStop` 제거. `RunStopCycle` 데이터 유지, RunStop은 팀원이 ABP에서 구현
- 위키 검토: `갱신: docs/wiki/Features/Player-Animation/document.md`
- 검증: Windows UE 5.8 빌드, 플레이어 레이어 6종 컴파일. PIE 사용자 확인: 081 회피 3종, GreatSword 백스텝 BH 대체, 누운 상태 탈출 회피, 무기별 이동·낙하 이전과 동일
- 남은 범위: 무기 데이터의 스탠스 소유, 제자리 턴 스탠스화, GreatSword 회피 모션(사용자), 공통 세트·무기 팔꿈치 보정
