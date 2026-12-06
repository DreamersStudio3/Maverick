# 코드 예시

## 포즈 읽기와 트랙 쓰기

```python
import unreal

o = unreal.AnimPoseEvaluationOptions()
o.set_editor_property('evaluation_type', unreal.AnimDataEvalType.RAW)
o.set_editor_property('should_retarget', False)
frames = unreal.AnimationLibrary.get_num_frames(src)
length = src.get_play_length()
poses = [unreal.AnimPoseExtensions.get_anim_pose_at_time(src, min(length, k * length / frames), o)
         for k in range(frames + 1)]
tracks = {str(t).lower(): t for t in unreal.AnimationLibrary.get_animation_track_names(src)}
bone = tracks['upperarm_r']
local = [unreal.AnimPoseExtensions.get_bone_pose(p, bone, unreal.AnimPoseSpaces.LOCAL) for p in poses]
comp = [unreal.AnimPoseExtensions.get_bone_pose(p, bone, unreal.AnimPoseSpaces.WORLD) for p in poses]

controller = seq.get_editor_property('controller')
controller.open_bracket('edit', False)
try:
    assert controller.set_bone_track_keys(bone, [t.translation for t in local], new_rots,
                                          [t.scale3d for t in local], False)
finally:
    controller.close_bracket(False)
unreal.EditorAssetLibrary.save_loaded_asset(seq, False)
```

## 복제본 기준 재계산

```python
base = TARGET + '_BeforeFootLock'
if not unreal.EditorAssetLibrary.does_asset_exist(base):
    assert unreal.EditorAssetLibrary.duplicate_asset(TARGET, base)
src = unreal.load_asset(base)    # 읽기
seq = unreal.load_asset(TARGET)  # 쓰기
```

## 컴포넌트 수직축 기준으로 뼈 틀기

```python
def yaw_quat(deg):
    h = math.radians(deg) * 0.5
    return unreal.Quat(0.0, 0.0, math.sin(h), math.cos(h))

def smoothstep(x):
    x = max(0.0, min(1.0, x))
    return x * x * (3.0 - 2.0 * x)

for k in range(frames + 1):
    w = smoothstep((k - START) / (SLAM - START))
    if k > END:
        w *= 1.0 - smoothstep((k - END) / RELEASE_FRAMES)
    self_cs = comp[k].rotation
    parent_cs = self_cs * local[k].rotation.inversed()
    rots[k] = parent_cs.inversed() * (yaw_quat(YAW * w) * self_cs)
```

## 발 z 지면 밀착

```python
# 발마다: g_foot, g_ball = 첫 프레임 foot·ball 컴포넌트 z
# ball_off = ball 뼈 로컬 위치(발 기준, 일정)
def clearance(p, r):            # p: foot 위치, r: foot 컴포넌트 회전
    return min(p.z - g_foot, (p + rotate(r, ball_off)).z - g_ball)

contact = [clearance(p[k], r[k]) < 5.0 for k in ...]   # 높이로만 판정
spans = 접지 구간(2프레임 이하 끊김은 잇고, 3프레임 미만 구간은 버림)
for 각 구간 앞뒤 3프레임 포함 k:
    w = 구간 안 1, 밖은 smoothstep으로 0까지
    z_ground = max(g_foot, g_ball - rotate(r[k], ball_off).z)   # 그 프레임 각도 그대로 발바닥이 지면
    target[k] = (p[k].x, p[k].y, lerp(p[k].z, z_ground, w))     # 수평·각도는 원래 그대로
모든 프레임: clearance < 0 이면 그만큼 올림
```

2본 IK(A=thigh, B=calf, C=foot 컴포넌트 위치, T=목표):

```python
l1, l2 = |B-A|, |C-B|
d = clamp(|T-A|, |l1-l2|+0.1, l1+l2-0.01)
dir = normalize(T-A)
pole = normalize((B-A) - dir * dot(B-A, dir))      # 원래 무릎 방향
a = (l1*l1 - l2*l2 + d*d) / (2*d);  h = sqrt(max(0, l1*l1 - a*a))
B2 = A + dir*a + pole*h;  C2 = A + dir*d
r1 = between(B-A, B2-A);       thigh_cs = r1 * thigh_cs
r2 = between(r1*(C-B), C2-B2); calf_cs  = r2 * r1 * calf_cs
thigh_local = thigh_parent_cs^-1 * thigh_cs
calf_local  = thigh_cs^-1 * calf_cs
foot_local  = calf_cs^-1 * foot_cs(원래 각도)
```

다리가 짧아 `|T-A| > l1+l2`인 프레임만 그 차이만큼 pelvis 로컬 z를 내린다(봉우리 유지하며 다듬기).

## 회전 떨림 정리(1-4-6-4-1)

```python
W = (1, 4, 6, 4, 1)
for i in range(1, n - 1):
    acc = 0
    for k, w in enumerate(W):
        r = rots[clamp(i + k - 2, 0, n - 1)]
        if dot(r, rots[i]) < 0: r = -r     # 부호 맞추기
        acc += r * w
    out[i] = normalize(acc / sum(W))
```
