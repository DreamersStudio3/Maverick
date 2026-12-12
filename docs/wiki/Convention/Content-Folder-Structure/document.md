---
제목: "Content 폴더 구조"
부제목: "도메인 기반 자산 배치 규칙과 소유 판정"
최근수정일: 2026-12-10
최근수정자: "Claude"
관련문서:
  - "[[Architecture/document|Maverick Architecture]]"
  - "[[Features/Player-Animation/document|플레이어 애니메이션 교체]]"
  - "[[Features/AI-StateTree/document|AI StateTree]]"
---

# Content 폴더 구조

## 원칙

- 최상위: 게임 도메인. 한 기능의 BP·DA·ABP·스킬맵은 같은 폴더
- 유형 구분: 폴더 대신 접두사(`BP_`, `DA_`, `ABP_`, `ANS_`, `AM_`, `AS_`). 무기 스킬맵은 `DA_SkillMap_<무기>`, 유형별 조회는 Content Browser 클래스 필터
- 소유 판정: 현재 참조자 기준. PC만 사용 → `PC/`, NPC만 사용 → `NPC/`, 양쪽 사용 → `Combat/` 등 공용 도메인
- 아트(애님·사운드): 사용하는 도메인 폴더의 `Animations/`·`Sound/`. 여러 도메인 공용 → `Shared/`, 미사용 원천 → `External/Library/`
- 도메인 밖 자산: 여러 도메인 공용 원천 → `Shared/`, 외부 원천(마켓 팩·미사용 라이브러리) → `External/`
- 이동: 에디터 Rename·Move만 사용, 파일시스템 이동 금지. 이동 후 Fix Up Redirectors로 리디렉터 0 유지
- 대량 이동: 폴더 단위 Rename은 ControlRig 등 일부 자산 로드에서 에디터 크래시 가능(5.9 Preview). 자산 묶음 단위 Rename과 단계별 저장 사용
- 헤드리스(커맨드렛) 이동: 저장 직후 AssetRegistry 미갱신으로 앞 묶음에서 옮긴 참조자를 놓침. 이동 후 이름 테이블 검색으로 옛 경로 참조 확인 필수
- 리디렉터 삭제 판단: ini `PackageRedirects`가 켜진 상태의 AssetRegistry 참조자 조회는 옛 경로 참조를 숨김. 리디렉트 없는 상태에서 확인하거나 `.uasset`·`.umap` 이름 테이블을 직접 검색
- 외부 팩 추가: Fab·런처의 `Add to Project`는 `Content/<팩 이름>`에 고정 설치. 추가 직후 커밋 전에 에디터에서 `External/Marketplace/<팩>`으로 Move, Fix Up Redirectors 후 커밋

## 구조

```text
Content/
├── PC/                       BP_ThirdPersonCharacter, BP_PlayerController
│   ├── Locomotion/           ABP_Base, ALI_PlayerAnimLayer, ABP_PlayerAnimLayerBase, PDA_LocomotionStance, 회전 커브·Enum·Struct, Animations/, Sound/
│   │   └── Stance/<번호>/    DA_LocomotionStance_<번호>, Animations/(Idle·Walk·Run·SprintAndStop·Turn)
│   ├── Weapon/               Table/(DT_Weapons_Player)
│   ├── Weapon/<무기>/        ABP_Player<무기>, 스킬맵 DA_SkillMap_<무기>, 무기 전용 DA_LocomotionStance_<무기>, Stance/(DA_WeaponStance_<무기>_<역할>), Animations/, Sound/, Table/(공격표)
│   │                         Ability/(무기 전용 어빌리티 BP·몽타주, 예: GreatSword)
│   ├── WeaponPassive/<무기>/ BP_Passive_*, DA_Passive_*, DA_Effect_* (Table/: DT_WeaponPassives)
│   ├── Ability/
│   │   ├── Skill/            BP_MeleeAttack, BP_PlayerSkillR, BP_ShockWave, BP_ThirdSkill, BP_RangedHitScan
│   │   └── WeaponSkill/      BP_WeaponSkillCone(현재 미사용)
│   ├── Dodge/                회피 Animations/(Stance000·Stance081), Sound/, Table/
│   ├── HitReaction/          피격 Animations/, Sound/, Table/
│   ├── Death/                사망 Animations/, Table/
│   ├── Interaction/          상호작용 Animations/(Gate·Items·Teleport·Heal), Table/(DT_Props_P1)
│   ├── Progression/          DA_PlayerProgression
│   └── __Test/               시험용 캐릭터·투사체, SkillSelection/(스킬 선택 시제품)
├── NPC/
│   ├── BaseBoss/             공용 보스 StateTree·태스크·순찰
│   ├── Boss/<이름>/          BP·StateTree·DataTable·Animations·Mesh·Materials·Textures
│   ├── Common/Table/         일반 적 공용 E1 표(공격·사망·회피·그로기·피격·무기, 선택 테이블 포함)
│   └── Enemy/<이름>/         BP·Animations
├── Combat/
│   ├── Ability/              BP_BoxCollision*, BPI_AttackAbilityData, BPI_RotateActor, ANS_ActiveAbility, ANS_ActivePoise, ANS_RotateActor
│   ├── DualWeapon/           BP_DualWeapon_*, ANS_DualWeaponTrace
│   ├── Finisher/             BP_FinisherAbility, ANS_FinisherAbility, Table/(처형 표·선택 테이블)
│   ├── StatusEffect/         공용 DA_StatusEffect_*
│   └── Feedback/             DA_CombatFeedback, 카메라 셰이크 BP
├── Gameplay/
│   ├── GameMode/             BP_MVGamemode
│   ├── Level/                BP_InvisibleWall
│   ├── Interaction/          ItemPickup/(BP_ItemPickup, 픽업 머티리얼), RestPoint/
│   └── Item/Table/           아이템·인벤토리·적 드롭 표
├── Core/Movement/            C_CharacterMoveSpeedMap(원본 CSV 동봉)
├── Map/                      플레이·시험 레벨(기본 맵 BaseBossTestLevel 포함)
│   └── LevelDesign/          Blockout/(블록아웃 재료·실험 맵), Prototyping/(템플릿 프로토타입 메시)
├── UI/LoadingScreen/         로딩 화면 이미지
├── Movies/                   mp4(MoviePlayer 규칙상 위치 고정)
├── Table/                    매니페스트 DT_MVTableManifest, CSV 생성 테이블(DT_CharacterIndex, Stat/, UI/)
├── Shared/                   여러 도메인 공용 원천
│   ├── Mannequins/           프로젝트 마네킹 스켈레톤·메시·머티리얼
│   ├── MannequinsTemplate/   UE 템플릿 마네킹
│   ├── Weapons/              무기 메시(WeaponKit/: 구 Weapon_Pack), 여러 무기 공용 애님·사운드(GreatSword/Animations/, Sound/)
│   ├── Sound/                여러 도메인 공용 효과음(Swoosh·Electric)
│   └── Props/, MetaHumans/, LookDev/
└── External/
    ├── Marketplace/<팩>/     AdvancedLocomotionV4, Frank_Pack, Frank_Slash_Pack, Hitreact_Content, MassiveGreatSwordAnimset, SlashHitVFX, SlashTrail_SoftTofu
    └── Library/GraceBorne/   GraceBorne 원천 메시·리그·소스 애님, 미사용 리타겟 시퀀스(<분류>/)
```

## 구조 변경 병합 후 동기화

1. pull 전: 진행 중 작업 push 또는 커밋, 에디터 종료
2. pull 후: `Content/` 아래 git 미추적 잔여 폴더 확인(`git status -uall Content`), 옛 루트(`Blueprint/`, `ArtAssets/` 하위 이동분, 마켓 팩 루트 등)의 개인 자산은 백업 후 삭제
3. `Intermediate/CachedAssetRegistry*.bin` 삭제(옛 폴더 캐시 제거), Rider 빌드 후 에디터 실행
4. 작업 브랜치: 구조 변경 이전 브랜치는 develop 병합 직후 리베이스·병합. 옛 경로에서 수정한 자산의 modify/delete 충돌은 develop 쪽 유지 후 새 경로 자산에 변경 재적용(옛 경로 `.uasset` 복원 금지)
5. 옛 경로에 새로 만든 자산: 병합 전 원 브랜치 에디터에서 새 구조 폴더로 Move 후 병합



자산 경로 변경 시 함께 수정

| 위치 | 대상 |
|---|---|
| `Config/DefaultEngine.ini` | `GameDefaultMap`, `EditorStartupMap`, `PackageRedirects` |
| `Config/DefaultGame.ini` | `MVProgressionSettings`, `MVCombatFeedbackSettings`의 `DefinitionAsset`, 로딩 화면 이미지 |
| C++ `ConstructorHelpers`·`FSoftObjectPath` | 리디렉터 미추적, 문자열 직접 교체 후 빌드 |
| `Scripts/Editor/*.py` | 에디터 자동화 스크립트의 자산 경로 |
| `DT_MVTableManifest` | `AssetPath` 문자열, 테이블 이동 후 `MV.Table.RefreshManifest` 재실행 |

## DataTable 배치

- 직접 관리 DataTable: 도메인 폴더의 `Table/` 하위. `MVTableAssetGenerator`가 `/Game/PC`, `/Game/NPC/Common`, `/Game/Combat`, `/Game/Gameplay` 아래 `Table` 폴더만 스캔
- TableName: 애셋 이름에서 `DT_` 제거, 전역 중복 시 매니페스트 갱신 오류
- 보스 전용 DataTable(`NPC/Boss/<이름>/`): 매니페스트 미등록, 직접 참조
- `Table/`: 매니페스트와 CSV 생성 테이블 고정 위치
