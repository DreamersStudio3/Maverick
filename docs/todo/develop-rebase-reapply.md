# develop rebase 후 에디터 재적용

- 목표: `feat/aatrox-skillset`을 `origin/develop`(f151b167) 위로 rebase하면서 develop 버전을 채택한 바이너리 에셋에 로컬 변경 재적용
- 상태: rebase·`MaverickEditor Win64 Development` 빌드 성공. 아래 에디터 작업 대기. 백업 브랜치 `backup/aatrox-skillset-pre-rebase`
- 재적용:
  - [ ] `/Game/Characters/NPC/Boss/DuelistComplete/BP_Duelist`: Actor Tags `MainBoss`·`DuelistTest` 추가, 이벤트 그래프의 보스 체력 갱신(`In Current HP`·`In Max HP`) 호출 노드 제거
  - [ ] `/Game/UI/HUD/WBP_MainHUD`: `/Game/UI/HUD/Help/Test` 자식 위젯 제거와 배치 조정
  - [ ] `PC_OneHand`: 기본 공격 `RollLightAttack`·`DirectionalStepLightAttack`·`BackstepLightAttack` 행 지정(기존 `DodgeLightAttack` 값 유실)
  - [ ] `Yone_Attack`: 행별 `SwingStartSide`·`SwingEndSide` 지정(기존 `SwingDirection` 값 유실), develop의 `SkillW_CorpsePiler_01~03` 행 유지
- 결정: 보스 시험 패널은 develop의 토글 버튼 방식 채택, 로컬의 `DuelistTest` 태그 기반 자동 표시(`RefreshDuelistTestPanels`) 제거. 메인 보스 체력 바는 `MainBoss` 태그 + AI 대상이 플레이어일 때 표시
- 미커밋 유지: `Test_BloodBorne/SourceAnimations` 원본(#115에서 저장소 제외), 부모 클래스가 삭제된 아트록스 BP·상태효과 9개
