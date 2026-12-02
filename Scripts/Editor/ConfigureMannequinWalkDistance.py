"""마네퀸 보스의 원거리 걷기 기준을 1000cm로 설정, 다른 전투·이동 설정 보존"""

import unreal


def configure_mannequin_walk_distance():
    blueprint = unreal.load_asset('/Game/Characters/NPC/Boss/MannequinBoss/BP_MannequinBoss')
    assert blueprint, 'BP_MannequinBoss 로드 실패'
    subsystem = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
    library = unreal.SubobjectDataBlueprintFunctionLibrary
    components = []
    for handle in subsystem.k2_gather_subobject_data_for_blueprint(blueprint):
        component = library.get_associated_object(library.get_data(handle))
        if isinstance(component, unreal.MVMannequinLocomotionComponent):
            component.set_editor_property('WalkDistance', 1000.0)
            components.append(component.get_path_name())
    assert len(components) == 1, components
    unreal.BlueprintEditorLibrary.compile_blueprint(blueprint)
    assert unreal.EditorAssetLibrary.save_loaded_asset(blueprint, only_if_is_dirty=False)
    unreal.log('[MannequinWalkDistance] WalkDistance=1000cm: ' + str(components))


if __name__ == '__main__':
    configure_mannequin_walk_distance()
