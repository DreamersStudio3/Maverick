"""마네퀸 접근 대시와 후방 회피를 원본 애니메이션 루트 이동으로 설정

기존 몽타주·거리·방향 가중치 보존, 원본 플레이어 시퀀스는 읽기만 수행
"""

import json
import unreal


def configure_mannequin_dash_root_motion():
    root = '/Game/Characters/NPC/Boss/MannequinBoss/'
    for direction in ('F', 'L', 'R', 'B'):
        sequence = unreal.load_asset('/Game/ArtAssets/Animations/PC/OneHand/Dodge/AS_1H_Step_' + direction)
        assert sequence and unreal.AnimationLibrary.is_root_motion_enabled(sequence), direction
    blueprint = unreal.load_asset(root + 'BP_MannequinBoss')
    assert blueprint
    subsystem = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
    library = unreal.SubobjectDataBlueprintFunctionLibrary
    approaches, dodges = [], []
    for handle in subsystem.k2_gather_subobject_data_for_blueprint(blueprint):
        component = library.get_associated_object(library.get_data(handle))
        if isinstance(component, unreal.MVDuelistApproachComponent):
            component.set_editor_property('bUseAnimationRootMotion', True)
            component.set_editor_property('DashPlayRate', 1.0)
            approaches.append(component.get_path_name())
        if isinstance(component, unreal.MVMannequinDodgeChanceComponent):
            component.set_editor_property('bUseAnimationRootMotion', True)
            dodges.append(component.get_path_name())
    assert len(approaches) == 1 and len(dodges) == 1, (approaches, dodges)
    unreal.BlueprintEditorLibrary.compile_blueprint(blueprint)
    table = unreal.load_asset(root + 'DT_MannequinBossDodge')
    rows = json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(table))
    for row in rows:
        if row['Name'] == 'BackStep':
            row['PlayRate'] = 1.0
    assert unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(table, json.dumps(rows))
    for asset in (blueprint, table):
        assert unreal.EditorAssetLibrary.save_loaded_asset(asset, only_if_is_dirty=False)
    unreal.log('[MannequinDashRootMotion] ' + str({'approach': approaches, 'evasion': dodges, 'play_rate': 1.0}))


if __name__ == '__main__':
    configure_mannequin_dash_root_motion()
