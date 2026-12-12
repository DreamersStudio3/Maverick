# 완료 작업 압축 기록

2026-08-08에 루트 `TODO/`의 완료 기록 77개를 이 문서로 통합했다. 이 문서는 과거 작업의 탐색용 요약이며 현재 동작의 기준은 코드와 `docs/wiki/`다. 세부 변경은 Git 이력에서 확인한다.

## 남겨 둔 결과

- **UE 5.9 Preview 전환(2026-12-06):** uproject·Target(`Unreal5_9`)·LockOnTarget uplugin 버전 갱신, 전체 Editor 빌드와 명령줄 블루프린트 컴파일 확인. 남은 경고와 기존 에셋 오류: [Unreal Editor 빌드](../wiki/Convention/Unreal-Build/document.md#2026-12-06-ue-59-preview-전환-검증)
- 대검 Tempo는 판정 시퀀스에서 단계별 결과 큐를 재생한다. 일반·끝단과 Enemy·NonEnemy 조합은 [대검 Tempo](../wiki/Features/Combat/Aatrox-Skillset/document.md)에 정리했다.
- **레벨업 프로토타입:** `8001a813`에 HP·Stamina·MP 투자·재화 차감·실제 최대값·재화 HUD·입력 복구·테스트 저장 구성 반영, 사용자 Windows UE 5.8.1 빌드·자동 검사 7개·PIE 확인 범위에서 종료: [레벨업 프로토타입](../wiki/Features/Progression/Level-Up/document.md)

- **입력과 액션:** GameplayTag 입력을 `UMVInputManagerComponent`에서 버퍼링하고 Dodge·Combat 같은 도메인 처리기로 전달하는 구조, recovery window 전환, hold/instant 입력, 오래된 montage 종료 이벤트 방지가 정리됐다. 현재 흐름은 [Maverick Architecture](../wiki/Architecture/document.md)의 입력·Action 절을 따른다.
- **전투와 피격:** 공격 Ability, 무기 배율 기반 hit resolve, hit reaction·groggy·airborne·recovery 정책과 관련 회귀 수정 반영. 현재 구현 경계: [Maverick Architecture](../wiki/Architecture/document.md), [Maverick 전투 시스템](../wiki/Features/Combat/Combat-System/document.md)
- **전투 문서:** 현재 공격 흐름, 공격 종류, Q·R 스킬 구조: [Maverick 전투 시스템](../wiki/Features/Combat/Combat-System/document.md)
- **월광의 응집:** 유효 명중 5회 충전 후 다음 명중의 피해 20% 증가, 빗나감·사망 초기화와 장착 해제를 상태 효과에 연결; 사용자 Windows UE 5.8 실행 확인: [무기 패시브](../wiki/Features/Combat/Weapon-Passives/document.md)
- **AI:** StateTree의 sensing·focus·공격 기회·cooldown·dodge token·피격 회복·사망 상태와 필드 전환 reset 흐름을 구축했다. StateTree와 Blueprint 연결은 바이너리 에셋이므로 코드만 보고 확정하지 않는다.
- **사망과 부활:** `UMVDeathComponent`가 사망 표현을, UI overlay와 loading gate가 화면 전환을, `UMVFieldTransitionSubsystem`이 reset을 맡도록 책임을 나눴다. dissolve, 입력 차단, HUD 정리, 적 reset 결과도 [Maverick Architecture](../wiki/Architecture/document.md)에 흡수했다.
- **플레이어·무기·소모품:** Dodge·상호작용·lock-on·소모품을 플레이어 소유 하위 모듈로 정리하고, `UMVWeaponComponent`의 장착·소켓 검증·양손 mesh 흐름과 DataTable/manifest 연결을 보완했다.
- **UI와 조작:** CommonUI 창·popup 소유권, 상호작용 후보, stamina/boss damage/skill cooldown HUD, 게임패드와 키보드 입력 구성을 정리했다. 실제 IMC·WBP 연결은 Unreal Editor 에셋에서 확인한다.
- **스킬 선택 화면 재구성(2026-11-30):** 먹색·연노랑 개요, 다섯 칸, 원형 후보와 상세, 적용·저장 재시도 흐름 구현 완료. Windows UE 5.8 빌드·자동 시험 5개·실제 거점 흐름의 독립 게임/에디터 실행·새 프로세스 복원 및 두 해상도 촬영을 확인했고, 키 해제 누락과 빈 키 그림을 수정했다. 실물 패드와 사람이 직접 하는 입력 시험은 미실행: [설계와 최종 화면](../design/weapon-skill-slot-selection.md), [검증 범위](../wiki/Features/Combat/Weapon-Skill-Selection/document.md#재구성-5단계-통합-검증)
- **스킬 선택 방향키 보정(2026-11-30):** 개요의 좌우를 무기 버튼으로 연결하고, 후보판의 네 방향을 해당 후보·해제 안에 제한했다. Windows UE 5.8 빌드·위젯 자동 시험·TestMap 키보드/패드 합성 입력 8항목 통과; 실물 패드는 미검증: [방향키 규칙](../wiki/Features/Combat/Weapon-Skill-Selection/document.md#원형-후보와-상세-설명)
- **문서 운영:** 사람용 내부 위키는 `docs/wiki/`, 에이전트용 Graphify 출력은 로컬 `graphify-out/` 캐시로 분리했다. 에이전트의 근거 기반 초안, 개발자의 Obsidian 편집 완료 전달, 별도 위키 커밋, PR의 커밋 고정 문서 링크 흐름을 사용하며 별도 승인·초안 비교 절차는 두지 않는다. 현재 절차는 [프로젝트 매버릭 위키 README](../wiki/README.md) 기준이다.
- **로코모션 폴백·스탠스 무브셋:** 빈 대각 Cycle 슬롯의 4방향+Orientation Warping 대체, 질주 전용 Pivot, 스탠스 데이터 21종과 팔 고정·RunStop 선택, Graceborne 스탠스 시퀀스 아래팔 리타겟 보정, 081 오른어깨 거치·전용 회피 반영; 사용자 Windows UE 5.8 PIE 확인: [플레이어 애니메이션 교체](../wiki/Features/Player-Animation/document.md)
- **질주 반전·카메라 랙:** 반전 몽타주 조기 블렌드 아웃·중복 재생 방지, 다음 애님 갱신의 최고 속도 복귀로 반전 직후 스태미너 회복 지속 해소(PIE 반전 43회), 질주 SpringArm 랙 서브모듈: [플레이어 애니메이션 교체](../wiki/Features/Player-Animation/document.md), [기본 재화 회복과 소비](../wiki/Features/Resource-Recovery/document.md)
- **Stance081 회피·피격 사운드와 발 구분:** `ArtAssets/Sound/{Walk,Roll,Backstep,Dodge,Hit}`의 `Switch(ShoeType)` 큐, 걷기·달리기·회피 `foot_l`·`foot_r` 부착 노티파이와 `LeftFoot`·`RightFoot` 싱크마커, `DT_HitTest` 몽타주 17개 첫 구간 피격음; 위키 변경 없음
- **Graceborne 081 팔 각도:** 원본 FBX·리타겟 비교 결과 리타겟 오차는 아래팔 약 10°뿐이며, Graceborne에 블러드본식 팔 90° 거치 원본이 없어 081 거치 각도는 시퀀스 직접 편집으로 확정
- **develop rebase 재적용:** `feat/aatrox-skillset`을 develop(f151b167) 위로 rebase하며 유실된 BP_Duelist 태그·`PC_OneHand` 회피 약공 행·`Yone_Attack` 스윙 방향을 에디터에서 재적용, 보스 시험 패널은 develop 토글 방식 채택; 위키 변경 없음
- **GreatSword 스탠스·회피 정리:** GreatSword Default 001·Passive 002, 081 발소리 노티파이를 001·002 시퀀스에 복사, 회피 몽타주·`DT_Dodge_Player`를 S000·S081 기준으로 정리하고 탈출 회피를 Prone·Supine으로 분리: [플레이어 애니메이션 교체](../wiki/Features/Player-Animation/document.md)
- **무기 정리:** DualWield·Mage·Hammer 무기와 전용 에셋 107개 삭제, 플레이어 무기는 맨손·TestSword·GreatSword·ColossalSword: [플레이어 무기 교체](../wiki/Features/Combat/Weapon-Swap/document.md)

## 별도 조사 결론

- 레벨업 UI의 누락 부모·원본 경로 의존성을 분리한 참고 위젯 복구 완료; Windows UE 5.8.1에서 28개 에셋 로드·10개 위젯 컴파일 및 실제 디자이너 표시 확인, 게임 레벨업 동작은 범위 밖: [레벨업 UI 참고 위젯](../wiki/Research/Level-Up-UI-Reference/document.md)

- 기후위기 세계관은 WMO·UNEP·IPCC·한국 공식 전망을 기준으로 관측 사실, 모델 전망, 창작적 추론을 구분한다. 단일 시점의 전면 붕괴보다 지역·계층별 충격과 복합 시스템 압력을 사용한다.
- PvPvE는 독립된 공신력 시장 규모가 없어 인접 장르와 작품별 성과를 함께 봐야 한다. 8인 전면 전환보다 같은 전투 코어의 PvE 협동과 PvPvE 프로토타입을 먼저 비교하고, 매치 인구·서버·운영비를 통과할 때만 확장한다.
- 히트스탑·카메라 셰이크는 `UMVCombatFeedbackSubsystem`이 `OnHitResolved`로 일괄 처리한다. 모든 적이 `Character.NPC.Enemy.E1`을 공유해 대형 판정은 `DA_CombatFeedback.LargeCharacterClasses` 클래스 목록으로 임시 대응한다.
- Content를 도메인 기반(PC·NPC·Combat·Gameplay·Shared·External)으로 재배치하고 DataTable을 도메인 `Table/`로 옮겼다. 헤드리스 묶음 이동은 AssetRegistry 미갱신으로 참조 수정이 누락되므로 에디터 단일 Rename과 이름 테이블 검사로 검증한다: [Content 폴더 구조](../wiki/Convention/Content-Folder-Structure/document.md)

옛 문서의 미완료 체크박스, 임시 로그 계획, 브랜치·merge 절차, 에셋 잠금 메모는 완료된 작업의 현재 지식이 아니므로 승계하지 않았다.
