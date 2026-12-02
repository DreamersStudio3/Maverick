"""마네퀸 보스 접근 대시의 머티리얼 교체 해제, 미참조 전용 머티리얼 정리"""

import unreal


def configure_mannequin_dash_appearance():
    root = '/Game/Characters/NPC/Boss/MannequinBoss/'
    blueprint = unreal.load_asset(root + 'BP_MannequinBoss')
    assert blueprint, 'BP_MannequinBoss 로드 실패'
    subsystem = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
    library = unreal.SubobjectDataBlueprintFunctionLibrary
    approaches = []
    for handle in subsystem.k2_gather_subobject_data_for_blueprint(blueprint):
        component = library.get_object(library.get_data(handle))
        if isinstance(component, unreal.MVDuelistApproachComponent):
            component.set_editor_property('DashMaterial', None)
            approaches.append(component.get_path_name())
    assert len(approaches) == 1, approaches
    unreal.BlueprintEditorLibrary.compile_blueprint(blueprint)
    assert unreal.EditorAssetLibrary.save_loaded_asset(blueprint, only_if_is_dirty=False)
    material = root + 'M_MannequinDash'
    deleted = False
    if unreal.EditorAssetLibrary.does_asset_exist(material):
        references = unreal.EditorAssetLibrary.find_package_referencers_for_asset(material, True)
        if not references:
            deleted = unreal.EditorAssetLibrary.delete_asset(material)
    unreal.log('[MannequinDashAppearance] ' + str({'components': approaches, 'unused_material_deleted': deleted}))


if __name__ == '__main__':
    configure_mannequin_dash_appearance()
