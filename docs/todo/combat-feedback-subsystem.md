# 전투 피드백 서브시스템 1단계

- 목표: 어빌리티 BP 직접 호출형 히트스탑·카메라 셰이크를 `UMVCombatFeedbackSubsystem` 중심 구조로 이관
- 상태: 1단계 구현·검증 완료, `LargeCharacterClasses` 등록 대상 미정(현재 비어 있음)
- 결정:
  - 발생원: `UMVHitResolverSubsystem::OnHitResolved` 구독, 공격 의도는 스킬 row `FeedbackTag` → 요청 → 결과 전달, 비어 있으면 반응·로컬 관계 기반 폴백
  - 셰이크: 로컬 플레이어 관련 타격은 항상, 그 외 거리 감쇠(기본 Outer 1200cm), 같은 틱 최고 Priority 1개
  - 히트스탑: 로컬 플레이어 공격자만, 피격자 클래스가 데이터 애셋 `LargeCharacterClasses`에 속할 때만, 서브시스템이 `CustomTimeDilation` 단독 관리
  - 삭제: `AMVCharacterBase` 히트스탑, `UMVAbilityBase` 유틸 2종, 어빌리티 BP 5종 호출 노드, SkillR 피격자 정지
  - PR 언급: 모든 적이 `Character.NPC.Enemy.E1` 공유, 적별 고유 코드와 체급 구분값이 정석이나 회피·사망 액션 테이블 분리 비용으로 클래스 목록 임시 채택
  - 보류: SkillR 재설계(관통 후 연타·다중 대상), AN_CameraShake, 지면 충돌 노티파이, 피격자 체급 공통 데이터
- 위키 검토: `갱신: docs/wiki/Features/Combat/Combat-Feedback/document.md`(신규), `갱신: docs/wiki/Features/Combat/Combat-System/document.md`
- 검증: MaverickEditor 빌드 성공, BP 5종 컴파일 정상, PIE(BaseBossTestLevel) 일반 타격 셰이크·PlayerHit 셰이크·대형 지정 시 공격자 히트스탑 0.3초 복구 확인, 클래스 목록 전환 후 재빌드·PIE에서 목록 비어 있음→미적용, BP_Duelist 등록→Duelist만 적용·Eelman 미적용 확인
