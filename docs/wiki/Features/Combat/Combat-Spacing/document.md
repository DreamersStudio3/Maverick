---
제목: 전투 간격과 근접 회피
부제목: 적 결계·루트모션 제한·우회와 락온 회피 방향 기준
최근수정일: 2026-12-09
최근수정자: "Claude"
관련문서:
  - "[[Features/Hit-Stat-HitReaction/document|Hit, Stat, HitReaction]]"
  - "[[Features/Combat/Combat-System/document|Maverick 전투 시스템]]"
  - "[[Features/LockOnTarget-Boundary/document|LockOnTarget 경계]]"
---

# 전투 간격과 근접 회피

## 문제

- 적 공격 루트모션이 플레이어 캡슐에 파고들어 미끄러지며 회전, 락온 카메라 급회전
- 보스 다리·치마에 막혀 옆 회피로 빠져나가지 못함, 대각 회피는 접촉 중 급감속
- 근거리 락온 카메라 축이 플레이어→대상 방향과 최대 32° 어긋나 회피 방향이 대상 기준으로 틀어짐

## UMVCombatSpacingComponent

모든 `AMVEnemy`가 소유. `AttackTarget`과의 최소 수평 거리를 유지

| 수단 | 동작 |
|---|---|
| 결계 캡슐 | 적 캡슐 반경 + `ExtraGap`(50cm), WorldDynamic·Pawn만 Block, 사망 시 해제. 자식 부착이라 적 이동 시 스윕 없음 |
| 적 루트모션 제한 | 루트모션 중 대상 쪽 수평 성분을 `반경 합 + ExtraGap + ContactMargin(2cm)`에서 멈춤 |
| 접촉 해소 Tick | `TG_PostPhysics`, 대상이 정지 거리 안이면 적을 접촉 직전까지 물림(스윕) |
| 플레이어 루트모션 우회 | `RedirectRootMotionAroundBarriers`: 결계 접촉 직전까지만 들어가고 남는 양을 둘레 방향으로 돌려 크기 유지. 접선 성분이 속도의 10% 미만이면 멈춤만 |

- 우회 연결: `AMVPlayerCharacter::BeginPlay`에서 이동 컴포넌트의 `ProcessRootMotionPostConvertToWorld`에 바인딩
- `ContactMargin` 이유: 결계와 정확히 맞닿은 캡슐은 시작부터 침투 상태라 모든 방향 스윕이 0cm

## 회피 방향 기준

- `UMVPlayerDodge::ResolveStrafeReferenceRotation`: 락온 중에는 플레이어→락온 대상 수평 방향, 아니면 카메라 기준
- 이동 입력 역변환(`DodgeResolveControllerSpaceInputFromWorldDirection`)은 카메라 기준 유지
- 누운 상태 탈출 회피: 액터를 입력 방향으로 돌리지 않으므로 입력 월드 방향을 현재 액터 기준으로 다시 분류해 Chooser 방향 결정, 이동 방향은 입력 월드 방향 그대로
- 서 있는 회피 몽타주 34개 무적 0~0.4초. 탈출 회피는 기존 0.58초 이상 유지

## 검증

2026-12-08~09 / Claude / Windows / UE 5.9 PIE

- 110cm에 밀어 넣어도 다음 프레임 121cm·접선 이동 30cm
- 40° 대각 구르기가 결계 둘레를 따라 780cm/s 유지, 총 386cm
- 락온 160·300cm, 카메라 오차 14~29°에서 FR·FL·R·L 모두 대상 기준 ±45°·±90°
- 누운 상태 좌우 반전 수정은 빌드만 통과, PIE 재확인 필요
