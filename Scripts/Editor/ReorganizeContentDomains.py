"""Content 도메인 기반 재구성(A안) 1단계: 로직 자산 이동

Unreal Editor: py "<프로젝트>/Scripts/Editor/ReorganizeContentDomains.py" [--execute]
기본 실행은 검사만 수행. --execute일 때만 AssetTools 이름 변경으로 이동하고 리디렉터를 남김
리디렉터 정리는 ini·C++ 경로 교체와 빌드 확인 후 별도로 수행
기준: docs/todo/content-domain-reorg.md
"""
import sys
import unreal

CHAR = '/Game/Characters'
MISC = '/Game/Miscellaneous'
ABIL = f'{CHAR}/Components/Combat/Abilities'
PROJ = f'{CHAR}/Components/Combat/Projectile'
PASSIVE_BP = f'{ABIL}/Passive'
PASSIVE_DA = f'{MISC}/Weapon/Passive'

WEAPONS = ['OneHand', 'BareHand', 'DualWield', 'GreatSword', 'Hammer', 'Mage']
NUMBERED_STANCES = ['000', '001', '002', '003', '004', '005', '006', '007', '008', '009', '011', '012',
                    '016', '017', '019', '054', '059', '063', '066', '081', '082']


def build_asset_moves():
    """(원본 패키지 경로, 대상 폴더) 목록"""
    moves = []

    def add(folder, names, dst):
        moves.extend((f'{folder}/{name}', dst) for name in names)

    # PC 본체
    add(f'{CHAR}/CharacterLogic', ['BP_ThirdPersonCharacter'], '/Game/PC')
    add('/Game/Blueprint', ['BP_PlayerController'], '/Game/PC')

    # PC/Locomotion
    add(f'{CHAR}/AnimBP', ['ABP_Base'], '/Game/PC/Locomotion')
    add(f'{CHAR}/AnimBP/AnimLayer', ['ALI_PlayerAnimLayer', 'ABP_PlayerAnimLayerBase'], '/Game/PC/Locomotion')
    add(f'{CHAR}/AnimBP/Stance', ['PDA_LocomotionStance'], '/Game/PC/Locomotion')
    add(f'{MISC}/Curve', ['C_TurnInPlaceMap'], '/Game/PC/Locomotion')
    add(f'{MISC}/Enum', ['E_TurnInPlace'], '/Game/PC/Locomotion')
    add(f'{MISC}/Struct', ['S_LocomotionCycle'], '/Game/PC/Locomotion')
    add(f'{CHAR}/AnimBP/Stance', [f'DA_LocomotionStance_{n}' for n in NUMBERED_STANCES], '/Game/PC/Locomotion/Stance')

    # PC/Weapon/<무기>: 무기별 ABP·스킬맵·스탠스
    for weapon in WEAPONS:
        dst = f'/Game/PC/Weapon/{weapon}'
        add(f'{MISC}/DataAsset/SkillMaps', [f'PC_{weapon}'], dst)
        if weapon != 'BareHand':
            add(f'{CHAR}/AnimBP/AnimLayer', [f'ABP_Player{weapon}'], dst)
        if weapon in ('GreatSword', 'Hammer', 'Mage'):
            add(f'{CHAR}/AnimBP/Stance', [f'DA_LocomotionStance_{weapon}'], dst)

    # PC/WeaponPassive/<무기>: BP·DA 통합, CrossBow → CrossbowBow 통일
    passive_bp = {
        'CrossBow': ('CrossbowBow', ['BP_Passive_OutsiderStep', 'BP_Passive_TripleBolt']),
        'GreatSword': ('GreatSword', ['BP_Passive_GiantFortitude', 'BP_Passive_MoonlightCondensation', 'BP_Passive_WeightOfRuin']),
        'Katana': ('Katana', ['BP_Passive_StormBlade', 'BP_Passive_WeakPoint']),
        'TwoHandedShield': ('TwoHandedShield', ['BP_Passive_BloodPrice', 'BP_Passive_IndomitableWill', 'BP_Passive_IronWall']),
        'WhipEnergySword': ('WhipEnergySword', ['BP_Passive_FlexibleFlow', 'BP_Passive_PredatorCycle']),
    }
    for src, (dst, names) in passive_bp.items():
        add(f'{PASSIVE_BP}/{src}', names, f'/Game/PC/WeaponPassive/{dst}')
    passive_da = {
        'CrossbowBow': ['DA_Effect_OutsiderStepStacks', 'DA_Effect_TripleBoltMark', 'DA_Passive_OutsiderStep', 'DA_Passive_TripleBolt'],
        'GreatSword': ['DA_Passive_GiantFortitude', 'DA_Passive_MoonlightCondensation', 'DA_Passive_WeightOfRuin'],
        'Katana': ['DA_Passive_StormBlade', 'DA_Passive_WeakPoint', 'DA_StatusEffect_StormBladeSpeed'],
        'TwoHandedShield': ['DA_Passive_BloodPrice', 'DA_Passive_IndomitableWill', 'DA_Passive_IronWall'],
        'WhipEnergySword': ['DA_Effect_FlexibleFlowStacks', 'DA_Passive_FlexibleFlow', 'DA_Passive_PredatorCycle'],
    }
    for weapon, names in passive_da.items():
        add(f'{PASSIVE_DA}/{weapon}', names, f'/Game/PC/WeaponPassive/{weapon}')

    # PC/Ability
    add(ABIL, ['BP_MeleeAttack', 'BP_PlayerSkillR', 'BP_ShockWave', 'BP_ThirdSkill', 'BP_RangedHitScan'], '/Game/PC/Ability/Skill')
    add(ABIL, ['BP_WeaponSkillCircle', 'BP_WeaponSkillCone', 'BP_WeaponSkillCounter', 'BP_WeaponSkillPull'], '/Game/PC/Ability/WeaponSkill')
    add(PROJ, ['BP_WeaponSkillPullProjectile'], '/Game/PC/Ability/WeaponSkill')
    add(f'{ABIL}/Aatrox', ['BP_Aatrox_E', 'BP_Aatrox_Q1', 'BP_Aatrox_Q2', 'BP_Aatrox_Q3', 'BP_Aatrox_R', 'BP_Aatrox_W',
                           'BP_Passive_Aatrox_Deathbringer'], '/Game/PC/Ability/Aatrox')
    add(PROJ, ['BP_Aatrox_WProjectile'], '/Game/PC/Ability/Aatrox')
    add(f'{MISC}/DataAsset/Aatrox', ['DA_StatusEffect_Aatrox_Deathbringer', 'DA_StatusEffect_Aatrox_WorldEnder'], '/Game/PC/Ability/Aatrox')

    # PC 기타
    add(f'{MISC}/DataAsset/Progression', ['DA_PlayerProgression'], '/Game/PC/Progression')
    add(f'{CHAR}/__Test', ['TEST_FinisherTest'], '/Game/PC/__Test')  # BP_FinisherTestActor: 대상이 없는 리디렉터, 이동 대신 삭제
    add(ABIL, ['BP_TestProjectileAbility'], '/Game/PC/__Test')
    add(PROJ, ['BP_TestStraightProjectile'], '/Game/PC/__Test')

    # Combat: PC·NPC 공용
    add(ABIL, ['BP_BoxCollision', 'BP_BoxCollision_Airborne'], '/Game/Combat/Ability')
    add(f'{ABIL}/Interface', ['BPI_AttackAbilityData'], '/Game/Combat/Ability')
    add(f'{ABIL}/ANS', ['ANS_ActiveAbility', 'ANS_ActivePoise'], '/Game/Combat/Ability')
    add(ABIL, [f'BP_DualWeapon_{n}' for n in ['Flinch', 'KnockBack', 'KnockDown', 'MeleeAttack', 'Stagger', 'WideAttack']],
        '/Game/Combat/DualWeapon')
    add(f'{ABIL}/ANS', ['ANS_DualWeaponTrace'], '/Game/Combat/DualWeapon')
    add(ABIL, ['BP_FinisherAbility'], '/Game/Combat/Finisher')
    add(f'{ABIL}/ANS', ['ANS_FinisherAbility'], '/Game/Combat/Finisher')
    add(f'{MISC}/DataAsset', ['DA_StatusEffect_Burn', 'DA_StatusEffect_BurnBurstCooldown', 'DA_StatusEffect_ThirdHitMark'],
        '/Game/Combat/StatusEffect')
    add(f'{MISC}/DataAsset/CombatFeedback', ['DA_CombatFeedback'], '/Game/Combat/Feedback')
    add('/Game/Blueprint/Camera', ['BP_FinisherShake', 'BP_HitCameraShake', 'BP_SkillRShake'], '/Game/Combat/Feedback')

    # Interaction, Core
    add(f'{MISC}/ItemPickup', ['BP_ItemPickup', 'M_ItemPickupCore', 'M_ItemPickupGlow'], '/Game/Interaction/ItemPickup')
    add(f'{MISC}/Curve', ['C_CharacterMoveSpeedMap'], '/Game/Core/Movement')
    return moves


# 하위 구조를 유지한 채 폴더째 이동
DIRECTORY_MOVES = [
    (f'{CHAR}/NPC', '/Game/NPC'),
    (f'{CHAR}/Mannequins', '/Game/ArtAssets/MannequinsTemplate'),
]


def package_name(path):
    return path.split('.')[0]


def check(asset_moves):
    eal = unreal.EditorAssetLibrary
    errors = []
    seen = set()
    for src, dst_folder in asset_moves:
        name = src.rsplit('/', 1)[1]
        dst = f'{dst_folder}/{name}'
        if src in seen:
            errors.append(f'중복 원본: {src}')
        seen.add(src)
        if not eal.does_asset_exist(src):
            errors.append(f'원본 없음: {src}')
        if eal.does_asset_exist(dst):
            errors.append(f'대상 존재: {dst}')
    for src, dst in DIRECTORY_MOVES:
        if not eal.does_directory_exist(src):
            errors.append(f'원본 폴더 없음: {src}')
        if eal.does_directory_have_assets(dst):
            errors.append(f'대상 폴더에 자산 존재: {dst}')
    # 이동 목록 밖에 남는 자산: Characters·Miscellaneous 해체 누락 확인
    moved = {src for src, _ in asset_moves}
    leftovers = []
    for root in (CHAR, MISC, '/Game/Blueprint/Camera'):
        for path in eal.list_assets(root, recursive=True, include_folder=False):
            pkg = package_name(path)
            if pkg in moved or any(pkg.startswith(src + '/') for src, _ in DIRECTORY_MOVES):
                continue
            leftovers.append(pkg)
    return errors, leftovers


def execute(asset_moves):
    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
    rename_data = []
    for src, dst_folder in asset_moves:
        asset = unreal.load_asset(src)
        name = src.rsplit('/', 1)[1]
        rename_data.append(unreal.AssetRenameData(asset, dst_folder, name))
    if not asset_tools.rename_assets(rename_data):
        raise RuntimeError('rename_assets 실패, 출력 로그 확인')
    for src, dst in DIRECTORY_MOVES:
        if not unreal.EditorAssetLibrary.rename_directory(src, dst):
            raise RuntimeError(f'폴더 이동 실패: {src} -> {dst}')
    unreal.EditorAssetLibrary.save_directory('/Game', only_if_is_dirty=True, recursive=True)


def main():
    asset_moves = build_asset_moves()
    errors, leftovers = check(asset_moves)
    unreal.log(f'[ContentReorg] 개별 이동 {len(asset_moves)}개, 폴더 이동 {len(DIRECTORY_MOVES)}개')
    for line in errors:
        unreal.log_error(f'[ContentReorg] {line}')
    for line in leftovers:
        unreal.log_warning(f'[ContentReorg] 이동 목록 밖 잔여: {line}')
    if '--execute' not in sys.argv:
        unreal.log('[ContentReorg] 검사만 수행. 이동은 --execute')
        return
    if errors:
        raise RuntimeError('검사 오류가 있어 이동 중단')
    execute(asset_moves)
    unreal.log('[ContentReorg] 이동 완료. 리디렉터 정리는 경로 교체·빌드 확인 후 수행')


main()
