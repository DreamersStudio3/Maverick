# 패시브 타격감
- 목표: 강화(Passive 스탠스) 평타 적중 타격감 강화. 히트스탑은 기존 정책(대형 적 대상 플레이어만) 유지, 피격자 정지 없음
- 상태: 빌드·데이터 반영 완료, PIE 체감 확인 대기
- 완료: `UMVAnimNotifyState_MontagePlayRate`(몽타주 구간 감속), `Feedback.Hit.Empowered` 태그, 피드백 프로필에 명중 VFX·피격자 플래시(오버레이)·화면 플래시(카메라 페이드)·진동 필드 추가
- 데이터: DA_CombatFeedback `Feedback.Hit.Empowered`(FinisherShake 0.9, 히트스탑 Heavy와 동일, 붉은 오버레이 `M_HitFlashOverlay` 0.1초, 화면 플래시 0.12/0.15초), `Passive_*` 7행 FeedbackTag, Passive 몽타주 7개 판정 시작+0.03초에 x0.5·0.04초 감속(x0.3·0.06초는 PIE에서 공격 구간이 느려 보여 완화)
- 남음: 진동 `ForceFeedbackEffect` 애셋(Python 커브 작성 불가, 에디터에서 생성해 프로필에 지정)
- 명중 VFX: 개발자 승인으로 `Niagara` private 의존 추가, 프로필 `ImpactEffect`(Empowered에 `Hitreact_Content/.../NS_Damage` 지정, 공격 방향 회전)
- 발견: DA_CombatFeedback `LargeCharacterClasses` 비어 있음 → 현재 히트스탑 전혀 발동 안 함
- 위키: `Features/Combat/Combat-Feedback`, `Features/Combat/Weapon-Passives`, `Convention/Shared-Animation-Sequences`, `Features/Player-Animation` 갱신
- 검증: 개발자 PIE 확인 완료(약공격 1타 예비동작·배속·떨림, 감속 완화, 명중 연출)
