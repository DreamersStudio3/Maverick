# 이동 중 연격 run 포즈 혼입 조사 + 세키로식 약공·차지

- 목표: 이동 중 연격 시 run 포즈·회전·발소리 혼입 제거, 약공·차지 공유 입력을 세키로식 규칙으로 전환
- 상태: 세키로식 구현·풀 빌드 성공(2026-12-02 19:00 DLL). PIE 검증 대기

## 1단계: escape window 이동 캔슬 (PIE 1차 통과)

- 원인: window가 열린 첫 프레임에 이동 캔슬이 공격 입력보다 먼저 실행(로그 확정)
- 변경: `MVInputManagerComponent`
  - `RecoveryLocomotionCancelDelay` 0.15초, `ActionInputBufferMaxAgeSeconds` 0.6초(구 `ActionInputBufferMaxFrameAge` 참조 없음)
  - 살아 있는 액션 버퍼 또는 누르고 있는 홀드 입력(`HeldActionInputTag`)이 있으면 이동 캔슬 보류
- 임시 로그: `[EscapeTrace]`(`TODO(EscapeTrace)`). 검증 후 제거

## 2단계: 1타→2타 사이 오른쪽 검 포즈

- 원인: 누름 즉시 `AM_PC_GS_CA2` `LeadIn`(구 `Combo03_4`) 재생 후 0.11초 뒤 해제로 LA2 전환
- 에셋: `AM_PC_GS_CA2` LeadIn → `AS_GB_RendingGreatsword_AttackBothHeavy1SubStart`, PlayRate 1.333(구간 0.4초 유지), 저장 완료
- 한계: 차지 확정 시 SubStart 대기 포즈 → 구 `Combo03` 스윙 전환 불일치, CA1 미변경

## 3단계: 세키로식 규칙 (`MVCombatComponent`)

- 탭 판정 `LightChargeTapThreshold` 0.2초: 전에 놓으면 LeadIn 없이 약공
- 임계 이후 LeadIn 진입, 해제 시점과 무관하게 차지 확정(일찍 놓으면 남은 LeadIn을 건너뛰고 Attack으로 즉시 점프)
  - PIE 1차: 조기 해제 시 LeadIn을 마저 재생해 의도와 다름 → 즉시 점프로 수정
  - PIE 2차(CA1·CA2를 BloodBorne Heavy Start로 교체, 섹션 재분할 후)
    - CA2: `ChargeCommitTime` 1.0초 타이머와 LeadIn 재생 속도 보정 때문에 LeadIn이 끝나기 전 점프 → 타이머 제거, LeadIn 원래 속도 재생, `Montage_GetCurrentSection`이 LeadIn을 벗어나는 시점(Tick)에 확정
    - CA1: 조기 해제 점프 시 포즈 튐 → `RequestSlotGroupInertialization(몽타주 그룹, ChargeEarlyReleaseInertializationTime 0.2초)`
    - 삭제: `FMVSkillDataTableColumn::ChargeCommitTime`, `DefaultChargeCommitTime`, 준비 상태의 시간·재생 속도 필드
    - BP 확인: `ChargeCommitTime` 문자열이 든 BP 12개 원격 컴파일 결과 모두 `BS_UP_TO_DATE`(경고 없음), 에디터 로그에 관련 경고 없음
    - 확인 필요: `ABP_Base` Inertialization 노드가 `DefaultSlot` 하류인지(PIE에서 CA1 조기 해제로 확인)
  - 풀 빌드 성공(2026-12-02, 에디터 종료 상태)
- 진입 허용 단계 `MaxChargeEntryChainStageIndex` 2(첫 타·1타 뒤·2타 뒤), 초과 단계는 누름 즉시 약공
- 차지 행: 공유 단계를 차지 행 수로 clamp(첫 타 CA1, 1타 뒤 CA2, 2타 뒤 CA2)
- 차지 후 공유 단계 0으로 초기화, 공유 단계 길이는 약공 행 수 기준
- 스태미나 부족으로 확정 실패 시에만 약공 전환(`TransitionChargePreparationToLight`) 유지
- 데이터 미작업: 약공 3~5타 행·몽타주(현재 2연타라 단계 2 제한이 아직 드러나지 않음)

- PIE 2차 통과: CA2 LeadIn 전체 재생, CA1 조기 해제 관성 블렌드
- 연속 차지: `ChargeFollowUpStageIndex`. 차지 확정 후 다음 차지 행 예약(CA1→CA2→CA1), 약공·다른 기본 공격·체인 만료(`ResetBasicAttackTime`)·맵 초기화 시 해제
  - PIE 통과 후 규칙 변경으로 대체됨
- 규칙 변경(스윙 흐름): 약공·차지 체인이 섞여도 각자 단계 유지(`NextLightStageIndex`, `NextChargeStageIndex`), 유형 전환 시 진행 단계부터 순환 탐색해 직전 스윙 끝 방향에서 시작하는 행 선택(`SelectBasicAttackStageMatchingSwing`), 같은 유형 연타는 체인 순서
  - 삭제: 공유 단계 `NextLightChargeStageIndex`, `ChargeFollowUpStageIndex`, `MVCombatGetOppositeSwingDirection`, `SelectBasicAttackChainStageForSwing`
  - 데이터 공백: LA1·LA2 `SwingDirection` None, CA1·CA2 모두 `LeftToRight` → 행별 실제 방향 입력 전까지 스윙 매칭 효과 없음
  - 필드 전환: `SwingDirection`(`EMVAttackSwingDirection`) → `SwingStartSide`·`SwingEndSide`(`EMVAttackSwingSide` None/Left/Right). 매칭: 후보 시작 == 직전 끝, None은 어느 쪽과도 연결
  - 데이터 이전: 헤드리스 커맨드렛, 기존 값 백업 후 6개 테이블(DualWield_Test, Yone, Mage, Hammer, GreatSword, PC_Attack_Dual) 변환·저장, 다른 필드 변경 없음 확인
  - BP 12개 컴파일 `BS_UP_TO_DATE`, 풀 빌드 성공
  - enum 값 `None` → `Any` 이름 변경(`DefaultEngine.ini` EnumRedirects ValueChanges 추가), 6개 테이블 재저장
  - GreatSword 입력: CA1 Right→Left, CA2 Left→Right. LA1·LA2는 Any(입력 대기)

## 4단계: ActionComponent 몽타주 덮어쓰기

- 원인(팀 디버깅·Rewind Debugger): 전환 시 `CancelActiveAction`이 `Montage_Stop(BlendOut)` 후 새 몽타주 재생 → 블렌드 아웃·인 시간이 어긋나 슬롯 가중치 공백에 로코모션이 섞임
- 변경: `TryOverrideActiveAction`. 같은 슬롯 그룹이면 액션 상태만 종료하고 `Montage_Play` 교차 블렌드(새 몽타주 BlendIn)에 맡김, 그룹이 다르면 기존 취소. 새 액션 시작 실패 시 이전 몽타주를 `FallbackBlendOutTime`으로 정지
  - 적용: `TryStartActionFromRowHandleWithPlayRate`(중단 가능 시), `TryTransitionActionFromTable`, `TryTransitionActionFromRowHandleWithPlayRate`
  - `CancelActiveAction` 유지(피동 취소·이동 캔슬 등)
  - 남음: `MVCombatComponent` 같은 행 재시작 경로의 선행 `CancelActiveAction` 미변경
- 테이블 블렌드 필드 삭제: `EarlyReleaseStartSection`, `EarlyReleaseBlendOutTime`(교차 블렌드 후 실패 시 정지 시간으로만 남아 무의미). `TransitionChargePreparationToLight`는 약공 처음부터·기본값으로 단순화
- 풀 빌드 성공, BP 12개 `BS_UP_TO_DATE`, 에디터 로그 관련 경고 없음
- GreatSword 스윙 데이터 현황: LA1 Right→Left, LA2 Left→Right, CA1 Right→Left, CA2 Left→Right
- 위키 갱신 대상: `docs/wiki/Features/Combat/Combat-System/document.md` 50행(EarlyRelease 필드 설명) 등 차지·콤보 규칙

## 5단계: 공격 사운드

- LA2(왼쪽 스윙) 변주: `AS_GB_RendingGreatsword_AttackRightLight2`의 swoosh-3 피치 0.92, FallE_02→FallE_03 피치 0.95, AirCutting14 피치 0.94(LA1은 원본 유지)
- 차지음 조기 해제 정지: 신규 `UMVAnimNotifyState_SectionBoundSound`. 시작 섹션을 끝까지 재생하면 유지, 점프·정지·중단으로 벗어나면 `InterruptFadeOutTime`(0.1초) 페이드
  - 판정: 섹션 이탈 직전 몽타주 위치가 섹션 끝(허용 오차 max(1/30초, 직전 진행량×1.5))에 닿았는지
  - CA1·CA2 시퀀스의 `SW_CA2_ChargeGlitch` PlaySound 제거 → 각 몽타주에 같은 시각(0.1388/0.1864)부터 몽타주 끝까지 상태 배치, 나머지 PlaySound는 비교 검증 후 저장
- LA 사운드: 변주 결과가 어색해 사용자가 직접 수정함, 이후 건드리지 않음
- PIE 1차: 조기 해제해도 차지음이 끝까지 재생됨 → `[ChargeSoundTrace]` 임시 로그 추가(`TODO(ChargeSoundTrace)`)
  - 로그: 조기 해제 시 `Resolve Completed=0 Playing=1`로 ChargeGlitch(1.1초) 페이드는 정상 호출, 풀차지 시 `Completed=1`
  - 남은 원인: LeadIn에서 일반 PlaySound로 재생되는 `SW_FallE_Swoosh_702097_01`(2.75초, 볼륨 0.4)이 스윙과 겹침
  - 조치: FallE_01도 시퀀스에서 제거하고 CA1(0.1225)·CA2(0.1995) 몽타주에 섹션 바운드 사운드로 이전, 저장
  - PIE 2차: 겹침 해소, 끊김이 너무 빠름 → CA1·CA2 상태 4개 `InterruptFadeOutTime` 0.1 → 0.3초, PIE 3차 검증 대기

- CA2 차지음 교체 예정: freesound tosha73 `Hells Bell Hit5-Reverse.wav`(545627, 10.2초, CC BY 4.0, 크레딧 필요). 미리듣기 파형 피크 2.73초
  - 배치안: CA2 섹션 바운드 상태 0.1864초 시작, LeadIn 끝 1.163초 → `SoundStartTime` = 2.73 − 0.977 ≈ 1.75초로 피크를 차징 완료에 정렬
  - `SoundStartTime` 옵션 추가, 컴파일 성공·링크는 에디터 실행 중이라 실패
  - 원본 wav 다운로드(로그인 필요) 대기, bicycle-bell 추가 여부 미정

## 검증 포인트

- 탭 연타: LeadIn 없이 LA1→LA2, 오른쪽 검 포즈 사라짐
- 0.2초 이상 누르고 일찍 놓기: 차지 공격 그대로 진행
- 차지 후 다음 약공이 LA1부터 시작
- 탭 판정 중 이동키 유지 시 run 포즈 미개입
- 위키 검토: 미정(검증 후 전투 입력·콤보 문서 확인)
