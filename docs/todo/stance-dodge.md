# 스탠스 우선 회피 선택

- 목표: 회피 행 선택을 스탠스 → 이동 입력(Backstep) → 락온(Step 방향)/자유(Roll) 순으로 전환, 스탠스별 회피 슬롯 소유
- 상태: 1단계 현황 확인 중. 브랜치 `feat/stance-dodge`(`fix/locomotion-logic` 기반)
- 결정:
  - 스탠스는 회피 행(`DT_Dodge_Player`) 참조를 소유, 몽타주·비용·중단 규칙은 행에 유지
  - C++ 스탠스 기반 클래스에 회피 슬롯, `PDA_LocomotionStance` 부모 교체
  - 스탠스 없음·슬롯 없음은 기존 장비 스타일 행, 행 없는 스타일은 BH 대체(확인 후 확정)
- 현황:
  - `CHT_Dodge_Player`: 열 `bHasDodgeMovementInput`·`WantsToStrafe`·`bIsLying`, 결과는 `DT_Dodge_Player` 또는 탈출 회피 행 핸들
  - 행 이름: `Dodge_{캐릭터}_{Backstep|Step|Roll}_{BH|1H|2H|DW}[_{방향}]_{번호}`, 테이블 행은 BH·1H·DW·Escape만 존재
  - `Mage`·`Hammer`·`GreatSword`·`None`은 스타일 토큰 없음, `TwoHand`는 행 없음
  - PIE(StanceDodgeTrace): Chooser가 일부 스타일의 행 핸들을 직접 반환. GreatSword 구르기 `Roll_DW`, 락온 스텝 `Step_BH_*`, 백스텝은 매핑 없음(`Row=None`) → 실패. OneHand는 Backstep·Roll 정상
  - 질주 반전 복귀 램프 0.2초 → 0.35초(`SprintPivotRecoveryRampSeconds`), 사용자 0.2초 체감 개선 확인
- 위키 검토: 미정
- 검증: 미실시
