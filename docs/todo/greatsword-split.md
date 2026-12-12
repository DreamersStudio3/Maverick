# 대검 Colossal Sword·Greatsword 분리

- 목표: 기존 대검을 Colossal Sword로 정리, 0.75배 메쉬와 1.25배속 공격·스킬의 Greatsword 추가
- 상태: 구현·PIE 확인 완료, 미커밋
- 결정:
  - 브랜치: `feature/greatsword-split`(락온 커밋 위, claymore 미커밋 변경 동반)
  - 스타일: `EMVEquippedStyle::ColossalSword` 신규, 기존 자산을 명시적으로 재지정. 기존 `GreatSword` 값은 새 Greatsword가 사용(enum 리다이렉트 불필요)
  - 태그: `Weapon.Type.ColossalSword`, `Item.Weapon.ColossalSword.TestColossalSword` 신규. Greatsword는 기존 행·태그 유지
  - 배속: 복제 몽타주 `RateScale` 1.25(1.5 체감 후 하향), 스킬 표 행 `PlayRate`는 원본 값 유지
  - 몽타주: 14개를 `PC/Weapon/GreatSword/Ability/AM_GreatSword_*`로 복제, `Player_GreatSword`만 연결
  - 공유: 애님 시퀀스 84개·사운드 137개는 `Shared/Weapons/GreatSword/Animations/`·`Sound/`로 이동, ABP·스킬 액터는 `PC/Weapon/ColossalSword/`
  - 메쉬: 원본 BuildScale 0.75 → 신규 X·Y 0.5625·Z 0.703125(세로만 1.25배 추가), 소켓 위치 X·Y ×0.75·Z ×0.9375
- 위키 검토: `갱신: docs/wiki/Features/Combat/GreatSword-Variants/document.md`(신규), `docs/wiki/Features/Combat/Aatrox-Skillset/document.md`, `docs/wiki/Features/Player-Animation/document.md`, `docs/wiki/Convention/Content-Folder-Structure/document.md` 초안, 개발자 검토 대기
- 검증:
  - `Build.bat MaverickEditor Win64 Development` 성공
  - PIE: Greatsword 평타·Q·W 1.5와 신규 메쉬 확인, 이후 몽타주 `RateScale` 1.25 전환 뒤 평타 실측 1.249배, Colossal Sword 평타·Q 1.0과 원본 메쉬(퀵슬롯 행을 메모리에서 임시 전환해 확인)
  - 미확인: Colossal Sword를 퀵슬롯에 정식 배치한 장착(휴식 지점 UI 전용), E·R·차지 체감
