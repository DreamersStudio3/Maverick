# Content 도메인 기반 재구성(A안)

- 목표: `Content/Characters/`, `Content/Miscellaneous/` 해체. PC·NPC·Combat·Interaction·Core 도메인 폴더로 재배치. 기준 문서: https://claude.ai/artifact/9JGVSNtknseYAR8Y4cRCSe (A안 트리)
- 상태: 1단계 `402dd867`, 2단계 루트 정리 `7b597680`·참조 복구 `811c02a5`, PIE 확인 완료. 외부 팩 배치 규칙 POLICY.md 반영. 3단계 아트 배치 완료. 스탠스 번호 폴더·대검 Ability 정리·Aatrox 미사용분 삭제·사운드 노티파이 복구 완료, PIE 확인 완료. 4단계 DataTable 배치 완료, PIE 확인 완료. 위키 초안 검토 대기
  - 에디터 이동: 개별 121(`Scripts/Editor/ReorganizeContentDomains.py`), `Characters/NPC` → `NPC` 353, `Characters/Mannequins` → `ArtAssets/MannequinsTemplate` 46
  - 참조 자산 재저장 534개(ArtAssets 애님 345, Hitreact_Content 145 등)
  - ini·C++·Python 스크립트 옛 경로 교체 23파일
  - 레벨 3개(`BaseBossTestLevel`, `AITestLevel`, `MannequinBossLevel`)를 `NPC/*/Level`에서 `Map/`으로 이동(PIE 확인 후 사용자 요청). 기본 맵 ini, `MVMainHUDWidget.h`, `ConfigureDuelistIntro.py` 경로 교체. 헤더 변경이라 다음 에디터 실행 전 빌드 필요
- 단계:
  1. 로직 자산 이동: 완료
  2. 루트 정리(`Scripts/Editor/ReorganizeContentRoot.py`): 완료. Blueprint→Gameplay 해체, LevelDesign·LevelPrototyping→`Map/LevelDesign/`, Tests·Utility·Weapon_Pack 정리, `ArtAssets` 해체: 공용 원천→`Shared/`, 마켓 팩→`External/Marketplace/`
  3. 아트 도메인 배치(`Scripts/Editor/ReorganizeContentArt.py`, 2,847개): 완료. 캐릭터 전용·실사용 애님·사운드→도메인 `Animations/`·`Sound/`, 미사용 GraceBorne 원천→`External/Library/GraceBorne/` 평탄화
  4. DataTable 도메인 배치: 완료. 직접 관리 표 32개 → 도메인 `Table/`, 생성기 스캔을 도메인 루트 아래 `Table` 폴더로 교체, `Table/`에는 CSV 생성 테이블·매니페스트만
  - 근거: 참조 그래프 분석(에디터 AssetRegistry 6,867 패키지, 참조자를 도메인까지 추적)
  - 고정 제약: `Content/Movies`는 MoviePlayer 규칙상 mp4 위치 고정
- 결정:
  - 팀 토론에서 A안 채택
  - 최상위 비도메인 폴더: 여러 도메인 공용 자산 `Shared/`, 외부 원천(마켓 팩·미사용 라이브러리) `External/`
  - 이동은 에디터 Rename으로만 수행
  - 소유 판정: 현재 참조자 기준(PC 전용 → PC, NPC 전용 → NPC, 공용 → Combat)
  - 옛 경로 원본 82개(NPC 66, Mannequins 16): private 하위 객체(Interchange 임포트 데이터, AnimCurveMetaData) 참조로 리디렉터 저장 실패. 새 경로 사본이 정상이고 옛 사본은 서로만 참조해 git rm
  - `Characters/__Test/BP_FinisherTestActor`: 대상 없는 기존 리디렉터, 참조자 0 → 삭제
  - `ArtAssets/Animations/PC/Moveset/Test_BloodBorne/asset-index.json`의 옛 경로: 실험 기록용 색인, 유지
- 2단계 기록:
  - 마켓 팩 폴더 Rename 중 에디터 크래시 2회(MassiveGreatSword 데모 ControlRig 로드, BP consolidate). 자산 묶음 Rename으로 재개
  - 옛 경로 사본 218개(리디렉터 저장 실패분) git rm, 미참조 리디렉터 96개 제거
  - 옛 경로를 문자열로 가진 151개: 임시 `PackageRedirects`로 재저장 후 리디렉트 제거. 잔여 문자열은 Interchange 임포트 설정 JSON(참조 아님)
  - `BP_FixMigrationUtility`: 참조자 0, 삭제
- 3단계 기록:
  - 헤드리스 커맨드렛 묶음 이동. 저장 후 AssetRegistry 미갱신으로 앞 묶음 참조자 204개가 옛 경로 유지 → 패키지 단위 임시 PackageRedirects로 재저장 후 제거
  - 옛 경로 사본 149개 git rm. 잔여 옛 경로 문자열은 GraceBorne 메타데이터 태그(참조 아님)
  - 하드코딩 경로: `MVMannequinDodgeChanceComponent.cpp`, `MVMannequinBossCommandlet.cpp`, `MaverickBossStateTreeCommandlet.cpp`, `ConfigureMannequinDashRootMotion.py`. 빌드 성공
  - 끊긴 참조: 이동 관련 0(기존 마켓·템플릿 끊김만 잔존)
- 4단계 기록:
  - 에디터 단일 `rename_assets`로 32개 이동. 옛 경로 사본 15개(리디렉터 저장 실패분·리디렉터 2) git rm, `TestMap`의 `DT_EnemyDrops` 참조는 헤드리스 재저장
  - 행 구조 필터 대신 폴더 규칙 채택: 보스 전용 DataTable(`NPC/Boss/<이름>/`)과 `PC/__Test` 시제품 표 자연 제외. TableName 중복 검사는 기존 `TableAssetGeneratorAddManifestRow` 사용
  - 매니페스트 재생성: 23행 → 28행. 존재하지 않던 `HR_Player` 제거, 누락이던 `EnemyDrops`·`PC_Attack_Dual`·`Player_GreatSword`·`Player_Hammer`·`Player_Mage`·`WeaponPassives` 등록(이름 기반 코드 조회 없음)
  - 하드코딩 경로: `MVPlayerDodge.h`, `MVEnemyDodgeActionTask.h`, `MVPlayerConsumable.cpp`, `MVEnemyRewardTests.cpp`, `MaverickBossStateTreeCommandlet.cpp`, `DefaultGame.ini`, `ConfigureTutorialBossBasicAttackWeapon.py`. 빌드 성공
  - 끊긴 참조: 이동 관련 0, 리디렉터 0
- 후속 정리(사용자 요청):
  - 스탠스: `PC/Locomotion/Stance/<번호>/`에 DA와 `Animations/`
  - 스킬맵 6개 `PC_<무기>` → `DA_SkillMap_<무기>`
  - 대검: 몽타주 14개와 대검 전용 BP 4개 → `Weapon/GreatSword/Ability/`, Tempo가 쓰는 아트록스 Q 사운드 129개 → `GreatSword/Sound/Tempo/`
  - 삭제(참조자 0): Aatrox BP 8·DA 2·`Player_GreatSword_Aatrox`·몽타주 5·시퀀스 3·사운드 200, `DA_LocomotionStance_GreatSword`
- 위키 검토: 초안 완료, 개발자 검토 대기
  - 신규: `docs/wiki/Convention/Content-Folder-Structure/document.md`, README·Architecture 관련 문서 링크
  - 경로 갱신: `docs/wiki` 문서 16개(2단계 4개 추가), Convention 트리 Shared·External·Gameplay 반영
  - 4단계: Convention `DataTable 배치` 절, `Features/Table-Data` 직접 관리 DataTable 절
  - 유지: `docs/design` 설계 기록, 위키 `attachments/` 검증 기록 JSON(당시 상태 기록)
- 검증:
  - 빌드: Rider 빌드 성공, 재실행 로그 ConstructorHelpers·옛 경로 누락 0
  - 리디렉터: 프로젝트 전체 0(Fix Up 6개 처리)
  - 옛 경로 문자열: 코드·ini·스크립트 0(`PackageRedirects` OldName 제외)
  - 참조 무결성: 이동 관련 끊긴 의존성 0. 기존 끊김 7건(`MannequinsTemplate/Anims/Unarmed`의 `SKM_Manny`·`EditableAnimations`, MassiveGreatSword 데모 `Heroes`)은 HEAD에도 없는 자산
  - Validate Assets(PC·Combat·Interaction·Core 121개): 113 정상, 8 실패. Aatrox BP 7개(기존 파손), `PC_BareHand`의 `Yone_Attack` 후보 행 오류 3건(경로 무관)
  - 레벨별 PIE: 사용자 확인 완료(레벨 `Map/` 이동 전)
