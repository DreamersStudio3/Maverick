# develop rebase 후 에디터 재적용

- 목표: `feat/aatrox-skillset`을 `origin/develop`(f151b167) 위로 rebase하면서 develop 버전을 채택한 바이너리 에셋에 로컬 변경 재적용
- 상태: rebase·`MaverickEditor Win64 Development` 빌드 성공. 아래 에디터 작업 대기. 백업 브랜치 `backup/aatrox-skillset-pre-rebase`
- 재적용:
  - [x] `/Game/Characters/NPC/Boss/DuelistComplete/BP_Duelist`: Actor Tags `MainBoss`·`DuelistTest` 추가. 그래프의 `SetCurrentHP`·`SetMaxHP` 노드는 유지
  - [x] `/Game/UI/HUD/WBP_MainHUD`: 재적용 불필요. 로컬에서 뺀 `Help/Test` 자식은 develop에서도 빠짐. PIE에서 화폐 우측 상단·스킬 우측 하단 배치만 확인
  - [ ] `PC_OneHand`: 기본 공격 `RollLightAttack`·`DirectionalStepLightAttack`·`BackstepLightAttack` 행 지정(기존 `DodgeLightAttack` 값 유실)
  - [ ] `Yone_Attack`: 행별 `SwingStartSide`·`SwingEndSide` 지정(기존 `SwingDirection` 값 유실), develop의 `SkillW_CorpsePiler_01~03` 행 유지
- 결정: 보스 시험 패널은 develop의 토글 버튼 방식 채택, 로컬의 `DuelistTest` 태그 기반 자동 표시(`RefreshDuelistTestPanels`) 제거. 메인 보스 체력 바는 `MainBoss` 태그 + AI 대상이 플레이어일 때 표시
- 미커밋 유지: `Test_BloodBorne/SourceAnimations` 원본(#115에서 저장소 제외), 부모 클래스가 삭제된 아트록스 BP·상태효과 9개
