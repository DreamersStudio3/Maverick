"""마네퀸 보스 공격 몽타주에 기존 타깃 회전 알림 적용

Unreal Editor Python에서 실행, 보스 생성 명령을 다시 실행한 경우에도 재적용 가능
플레이어 원본·공격 판정·스킬 알림 보존, 중복 회전 알림 추가 방지
"""

import unreal


def configure_mannequin_attack_rotation():
    library = unreal.AnimationLibrary
    notify_class = unreal.load_class(
        None, '/Game/Blueprint/NotifyState/ANS_RotateActor.ANS_RotateActor_C')
    assert notify_class, 'ANS_RotateActor 로드 실패'
    result = []
    for name in ('Attack1', 'Attack2', 'SkillQ', 'SkillW'):
        path = '/Game/Characters/NPC/Boss/MannequinBoss/Animations/AM_MannequinBoss_' + name
        montage = unreal.load_asset(path)
        assert montage, path
        existing = library.get_animation_notify_events(montage)
        rotation = [event for event in existing
                    if event.get_editor_property('notify_state_class')
                    and event.get_editor_property('notify_state_class').get_class() == notify_class]
        if not rotation:
            track = 'TargetRotation'
            if not library.is_valid_anim_notify_track_name(montage, track):
                library.add_animation_notify_track(montage, track)
            # 몽타주 종료 경계보다 먼저 끝내 알림 종료를 보장한다
            state = library.add_animation_notify_state_event(
                montage, track, 0.0, max(0.01, montage.get_play_length() - 0.02), notify_class)
            state.set_editor_property('InterpSpeed', 5.0)
        after = library.get_animation_notify_events(montage)
        assert len(after) == len(existing) + (0 if rotation else 1), path
        assert unreal.EditorAssetLibrary.save_loaded_asset(montage, only_if_is_dirty=False), path
        result.append({'asset': path, 'notifies_before': len(existing), 'notifies_after': len(after)})
    unreal.log('[MannequinAttackRotation] ' + str(result))
    return result


if __name__ == '__main__':
    configure_mannequin_attack_rotation()
