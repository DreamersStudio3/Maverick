---
제목: "전투 피드백"
부제목: "타격 확정 기반 카메라 셰이크·히트스탑·명중 연출"
최근수정일: 2026-12-12
최근수정자: "Claude"
관련문서:
  - "[[Features/Combat/Combat-System/document|Maverick 전투 시스템]]"
  - "[[Features/Hit-Stat-HitReaction/document|Hit, Stat, HitReaction]]"
  - "[[Features/Combat/Finisher/document|피니셔]]"
---

# 전투 피드백

## 구조

```mermaid
flowchart LR
    Ability["Ability·BP·발사체<br/>FMVHitResolveRequest.FeedbackTag"] --> Resolver["UMVHitResolverSubsystem<br/>FeedbackTag 결과 복사"]
    Resolver -->|OnHitResolved| Feedback["UMVCombatFeedbackSubsystem"]
    Feedback --> Profile["DA_CombatFeedback<br/>태그별 프로파일"]
    Feedback -->|다음 틱 1개| Shake["로컬 PlayerController<br/>ClientStartCameraShake"]
    Feedback -->|대형 피격자| HitStop["로컬 플레이어<br/>CustomTimeDilation"]
    Feedback --> Impact["명중 VFX<br/>Niagara 1회 생성"]
    Feedback --> Flash["피격자 메시<br/>오버레이 머티리얼"]
    Feedback -->|로컬 관여| Local["화면 플래시·진동"]
```

- 처리 대상: `AttackCollision` 타격, 방어 차단·`DirectDamage` 제외
- Ability는 셰이크·히트스탑을 직접 호출하지 않음
- `CustomTimeDilation` 소유자: 피드백 서브시스템 단독

## 태그 결정

| 우선순위 | 출처 |
|---|---|
| 1 | 스킬 row `FeedbackTag` |
| 2 | Ability `DefaultFeedbackTag` |
| 3 | 폴백: `PoiseBreak` 또는 Stagger·Knockback·KnockDown·Airborne·Groggy 반응이면 `Feedback.Hit.Heavy`, 그 외 `Feedback.Hit.Light` |

- 로컬 플레이어 피격 시 `Feedback.PlayerHit` 요청 추가
- 요청 생성 지점: 근접 BP 4종, `UMVBoxDamageAbility`, 무기 스킬 영역 판정, 튜토리얼 보스·전기뱀장어맨·Duelist 사슬
- 미연결: 일반 발사체, 폴백 적용
- `BP_FinisherAbility`: 일반 타 `Feedback.Finisher.Hit`, `AbilityIndex` 1 `Feedback.Finisher.Final`을 그래프에서 지정

## 셰이크 규칙

- 로컬 플레이어가 공격자·피격자: 감쇠 없음
- 그 외: 로컬 폰과 발생 지점 거리 기준, `InnerRadius` 안 1배, `OuterRadius` 밖 미재생
- 기본 `OuterRadius` 1200cm: 보스 감지 거리와 동일, 별도 전투 상태 판정 대체
- 같은 틱 요청: `Priority` 최대 1개, 동률이면 최종 Scale 큰 쪽

## 히트스탑 규칙

- 대상: 로컬 플레이어 공격자만, 피격자 정지 없음
- 조건: 피격자 클래스 또는 부모 클래스가 `LargeCharacterClasses`에 포함, 프로파일 `LargeVictimHitStopDuration` > 0
- 재타격: 진행 중 타이머 재설정
- 클래스 목록 사용 이유: 모든 적이 `Character.NPC.Enemy.E1`을 공유해 `CharacterIndexCode`로 체급 구분 불가
- 비교 방식: 소프트 클래스 경로 비교, 목록 클래스 로드 없음
- 월드 종료: 진행 중 대상 1.0 복구

## 명중 연출 규칙

- 명중 VFX: 프로파일 `ImpactEffect`를 명중 지점에 공격자→피격 방향으로 1회 생성, 수명은 Niagara 자동 파괴
- 피격자 플래시: 피격자 `GetMesh()` 오버레이 머티리얼을 `VictimFlashDuration` 동안 교체 후 원래 값 복구. 플래시 중 재타격은 시간만 재설정
- 화면 플래시: 로컬 플레이어가 그 프로파일로 때렸을 때(`Feedback.PlayerHit`는 맞았을 때) 카메라 페이드로 짧게 깜빡임. 다른 시스템이 페이드를 붙잡고 있으면 생략
- 진동: 같은 조건에서 `ForceFeedback` 재생
- 몽타주 구간 감속은 `UMVAnimNotifyState_MontagePlayRate`(몽타주 노티파이, 명중과 무관). 히트스탑과 별개

## 데이터

- 설정: `Maverick Combat Feedback Settings` → `/Game/Combat/Feedback/DA_CombatFeedback`

| 태그 | 셰이크 | Scale | Priority | 대형 히트스탑 |
|---|---|---|---|---|
| `Feedback.Hit.Light` | `BP_HitCameraShake` | 1.0 | 10 | 0.1초·0.1배 |
| `Feedback.Hit.Heavy` | `BP_FinisherShake` | 0.6 | 20 | 0.12초·0.1배 |
| `Feedback.Skill.Heavy` | `BP_FinisherShake` | 1.0 | 30 | 0.12초·0.1배 |
| `Feedback.Skill.Special` | `BP_SkillRShake` | 1.0 | 50 | 없음 |
| `Feedback.Finisher.Hit` | `BP_FinisherShake` | 0.4 | 20 | 없음 |
| `Feedback.Finisher.Final` | `BP_FinisherShake` | 1.0 | 40 | 0.3초·0.1배 |
| `Feedback.PlayerHit` | `BP_FinisherShake` | 1.0 | 35 | 해당 없음 |
| `Feedback.Hit.Empowered` | `BP_FinisherShake` | 0.9 | 25 | 0.12초·0.1배 |

- `Feedback.Hit.Empowered`: 대검 `Passive_*` 행 전용. `NS_Damage` 명중 VFX, `M_HitFlashOverlay` 0.1초, 붉은 화면 플래시 0.12·0.15초, 진동 애셋 미지정
- `LargeCharacterClasses`가 비어 있어 현재 대형 히트스탑은 발동하지 않음. 대형 적 클래스 등록 필요

- Ability 기본값: `BP_PlayerSkillR` → `Feedback.Skill.Special`, `BP_ThirdSkill` → `Feedback.Skill.Heavy`
- 셰이크 재생 공간: 기존 체감 유지를 위해 `World`
