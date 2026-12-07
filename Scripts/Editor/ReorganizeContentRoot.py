"""Content 도메인 기반 재구성 2단계: 루트 정리

Unreal Editor: py "<프로젝트>/Scripts/Editor/ReorganizeContentRoot.py" [--execute]
기본 실행은 검사만 수행. --execute일 때 항목 순서대로 이동하고 리디렉터를 남김
리디렉터 정리, 옛 경로 원본 삭제는 별도 수행
기준: docs/todo/content-domain-reorg.md
"""
import sys
import unreal

# (종류, 원본, 대상) — asset: 대상 폴더, dir: 대상 폴더 전체 경로
MOVES = [
    # Blueprint 해체
    ('asset', '/Game/Blueprint/BP_MVGamemode', '/Game/Gameplay/GameMode'),
    ('asset', '/Game/Blueprint/BP_InvisibleWall', '/Game/Gameplay/Level'),
    ('asset', '/Game/Blueprint/RestPoint/BP_RestPoint', '/Game/Gameplay/Interaction/RestPoint'),
    ('asset', '/Game/Blueprint/Interface/BPI_RotateActor', '/Game/Combat/Ability'),
    ('asset', '/Game/Blueprint/NotifyState/ANS_RotateActor', '/Game/Combat/Ability'),
    ('asset', '/Game/Blueprint/NotifyState/ANS_PivotEndCheck', '/Game/PC/Locomotion'),
    ('dir', '/Game/Interaction/ItemPickup', '/Game/Gameplay/Interaction/ItemPickup'),
    # 레벨 디자인
    ('dir', '/Game/LevelDesign/Blockout', '/Game/Map/LevelDesign/Blockout'),
    ('dir', '/Game/LevelPrototyping', '/Game/Map/LevelDesign/Prototyping'),
    # 로딩 화면 이미지(mp4는 MoviePlayer 규칙상 Content/Movies 고정)
    ('dir', '/Game/Movies/SceneImages', '/Game/UI/LoadingScreen'),
    # 스킬 선택 시험 자산
    ('dir', '/Game/Tests/SkillSelection', '/Game/PC/__Test/SkillSelection'),
    # 무기 아트
    ('dir', '/Game/ArtAssets/Weapons', '/Game/Shared/Weapons'),
    ('dir', '/Game/Weapon_Pack/Materials/Weapons', '/Game/Shared/Weapons/WeaponKit/Materials'),
    ('dir', '/Game/Weapon_Pack/Mesh/Weapons', '/Game/Shared/Weapons/WeaponKit/Mesh'),
    ('dir', '/Game/Weapon_Pack/Textures/Weapons', '/Game/Shared/Weapons/WeaponKit/Textures'),
    # GraceBorne 원천: 마네킹 폴더에서 분리
    ('dir', '/Game/ArtAssets/Mannequins/Meshes/Test_BloodBorne', '/Game/External/Library/GraceBorne/Meshes'),
    ('dir', '/Game/ArtAssets/Mannequins/Rigs/Test_BloodBorne/SourceAnimations', '/Game/External/Library/GraceBorne/SourceAnimations'),
    ('dir', '/Game/ArtAssets/Mannequins/Rigs/Test_BloodBorne', '/Game/External/Library/GraceBorne/Rigs'),
    # 공용 원천
    ('dir', '/Game/ArtAssets/Mannequins', '/Game/Shared/Mannequins'),
    ('dir', '/Game/ArtAssets/MannequinsTemplate', '/Game/Shared/MannequinsTemplate'),
    ('dir', '/Game/ArtAssets/Props', '/Game/Shared/Props'),
    ('dir', '/Game/ArtAssets/MetaHumans', '/Game/Shared/MetaHumans'),
    ('dir', '/Game/ArtAssets/LookDev', '/Game/Shared/LookDev'),
    # 마켓 팩(Frank_Pack/Retargeted는 아트 단계에서 PC로)
    ('dir', '/Game/AdvancedLocomotionV4', '/Game/External/Marketplace/AdvancedLocomotionV4'),
    ('dir', '/Game/Frank_Pack/Frank_RPG_Mage', '/Game/External/Marketplace/Frank_Pack/Frank_RPG_Mage'),
    ('dir', '/Game/Frank_Slash_Pack', '/Game/External/Marketplace/Frank_Slash_Pack'),
    ('dir', '/Game/Hitreact_Content', '/Game/External/Marketplace/Hitreact_Content'),
    ('dir', '/Game/MassiveGreatSwordAnimset', '/Game/External/Marketplace/MassiveGreatSwordAnimset'),
    ('dir', '/Game/SlashHitVFX', '/Game/External/Marketplace/SlashHitVFX'),
    ('dir', '/Game/SlashTrail_SoftTofu', '/Game/External/Marketplace/SlashTrail_SoftTofu'),
]

# 참조자 없는 에디터 우클릭 도구(마이그레이션 BP 부모 재지정, 버그 기록 있음)
DELETES = ['/Game/Utility/BP_FixMigrationUtility']


def check():
    eal = unreal.EditorAssetLibrary
    errors = []
    for kind, src, dst in MOVES:
        if kind == 'asset':
            if not eal.does_asset_exist(src):
                errors.append(f'원본 없음: {src}')
            if eal.does_asset_exist(f'{dst}/{src.rsplit("/", 1)[1]}'):
                errors.append(f'대상 존재: {dst}')
        else:
            if not eal.does_directory_exist(src):
                errors.append(f'원본 폴더 없음: {src}')
            if eal.does_directory_have_assets(dst):
                errors.append(f'대상 폴더에 자산 존재: {dst}')
    return errors


def move(index):
    kind, src, dst = MOVES[index]
    eal = unreal.EditorAssetLibrary
    if kind == 'asset':
        data = [unreal.AssetRenameData(unreal.load_asset(src), dst, src.rsplit('/', 1)[1])]
        return unreal.AssetToolsHelpers.get_asset_tools().rename_assets(data)
    return eal.rename_directory(src, dst)


def main():
    errors = check()
    for line in errors:
        unreal.log_error(f'[ContentRoot] {line}')
    if '--execute' not in sys.argv:
        unreal.log(f'[ContentRoot] 검사만 수행. 이동 {len(MOVES)}개, 삭제 {len(DELETES)}개')
        return
    if errors:
        raise RuntimeError('검사 오류가 있어 이동 중단')
    for index in range(len(MOVES)):
        if not move(index):
            raise RuntimeError(f'이동 실패: {MOVES[index]}')
    for path in DELETES:
        unreal.EditorAssetLibrary.delete_asset(path)


if __name__ == '__main__':
    main()
