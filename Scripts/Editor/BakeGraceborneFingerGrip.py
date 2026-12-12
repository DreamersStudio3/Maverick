"""Graceborne(GB) 추출 시퀀스의 손가락 트랙에 기준 시퀀스의 그립 포즈를 굽는다.

원인: FromSoft 원본은 무기 그립 손 모양을 공격 애니메이션과 별도 층으로 두므로, 추출 때 그립 층이
섞이지 않은 시퀀스는 손가락에 키가 없다. 이 상태로 RTG_C0000_to_Manny를 거치면 손가락 중간·끝 마디는
Manny 기준 포즈로 펴지고 뿌리 마디는 손 회전을 따라 뒤틀린다. 리타게터 체인·포즈 문제가 아니다.

사용: Editor Output Log `Cmd` 모드에서
  py "C:/Users/mindo/Workspace/Maverick/Scripts/Editor/BakeGraceborneFingerGrip.py"
TARGETS·REFERENCE를 고쳐 쓴다. 손가락 트랙만 기준 프레임 값으로 덮으므로 여러 번 실행해도 결과가 같다.
처음 실행 때 복원용 `<이름>_BeforeFingerGrip` 복제본을 만들고, 결과 확정 뒤 복제본은 지운다.
"""
import unreal

REFERENCE = '/Game/External/Library/GraceBorne/Weapons/RendingGreatsword/AS_GB_RendingGreatsword_AttackBothHeavy1SubStart'
REFERENCE_TIME = 0.0
TARGETS = [
    '/Game/External/Library/GraceBorne/Weapons/Claymore/AS_GB_Claymore_' + n for n in (
        'AttackBothHeavy1Start', 'AttackBothHeavy1SubStart', 'AttackBothHeavy1End',
        'AttackBothHeavy2Start', 'AttackBothHeavy2End', 'AttackBothLightStep',
        'AttackRightHeavy1Start', 'AttackRightHeavy1SubStart', 'AttackRightHeavy1End',
        'AttackRightHeavy2Start', 'AttackRightHeavy2End')
]
FINGERS = ('thumb', 'index', 'middle', 'ring', 'pinky')
BACKUP_SUFFIX = '_BeforeFingerGrip'

EAL = unreal.EditorAssetLibrary
AL = unreal.AnimationLibrary
POSE = unreal.AnimPoseExtensions


def eval_options():
    o = unreal.AnimPoseEvaluationOptions()
    o.set_editor_property('evaluation_type', unreal.AnimDataEvalType.RAW)
    o.set_editor_property('should_retarget', False)
    return o


def finger_tracks(seq):
    return [t for t in AL.get_animation_track_names(seq) if str(t).lower().startswith(FINGERS)]


def reference_grip():
    ref = unreal.load_asset(REFERENCE)
    pose = POSE.get_anim_pose_at_time(ref, REFERENCE_TIME, eval_options())
    return {str(b): POSE.get_bone_pose(pose, b, unreal.AnimPoseSpaces.LOCAL) for b in finger_tracks(ref)}


def bake(target, grip):
    base = target + BACKUP_SUFFIX
    if not EAL.does_asset_exist(base):
        assert EAL.duplicate_asset(target, base), base
    seq = unreal.load_asset(target)
    keys = AL.get_num_frames(seq) + 1
    controller = seq.get_editor_property('controller')
    written = 0
    controller.open_bracket('Bake finger grip', False)
    try:
        for bone in finger_tracks(seq):
            pose = grip.get(str(bone))
            if pose is None:
                continue
            assert controller.set_bone_track_keys(
                bone, [pose.translation] * keys, [pose.rotation] * keys, [pose.scale3d] * keys, False), bone
            written += 1
    finally:
        controller.close_bracket(False)
    EAL.save_loaded_asset(seq, False)
    return written


grip = reference_grip()
assert grip, 'reference has no finger tracks'
report = {t.split('/')[-1]: bake(t, grip) for t in TARGETS if EAL.does_asset_exist(t)}
unreal.log('BakeGraceborneFingerGrip ' + str(report))
