# 무기 스킬 선택 UI · 단계별 구현 계획

[화면 설계](../weapon-skill-slot-selection.md) · [첫 화면 시안](overview.png) · [후보 선택 시안](passive-open.png)

**순서**　① 열기·접기 → ② 다섯 칸과 무기 전환 → ③ 후보 격자·상세 → ④ 적용·저장·입력 복귀 → ⑤ 게임 안에서 대조

각 단계는 앞 단계의 동작을 유지한 채 진행한다. 아래 완료 기준은 구현 후 확인할 항목이다

**2026-11-30 결과** — 1~5단계 구현·검증 완료. Windows UE 5.8 빌드, 자동 시험 5개, TestMap 독립 게임·에디터 안 실행의 거점 흐름 각각 15항목, 새 프로세스 저장 복원 통과. 키 해제 누락과 빈 확인 그림의 흰 네모를 수정했다. [최종 화면](../weapon-skill-slot-selection.md)과 [통합 검증 범위](../../wiki/Features/Combat/Weapon-Skill-Selection/document.md#재구성-5단계-통합-검증)를 함께 참고한다. 실물 패드·직접 손으로 하는 키보드 조작, 다른 맵으로 이동, 완성 스킬 전체 전투는 미검증이며 합성 입력·임시 자료 시험과 구분한다

## 1. 기존 창에서 개요와 후보를 분리

- **변경 위치** — [스킬 창 선언](../../../Source/Maverick/UI/Window/MVWeaponSkillSelectionWindow.h)과 [구현](../../../Source/Maverick/UI/Window/MVWeaponSkillSelectionWindow.cpp)의 `NativeOnActivated`, `SelectSkillSlot`, `RefreshWeapons`, `RebuildCandidates`, `NativeGetDesiredFocusTarget`
- **작업** — 창을 열면 장착 무기와 패시브 칸을 가리킨 개요로 시작한다. 칸에 초점을 옮기는 동작과 후보판을 여는 동작을 나눈다. `SelectSkillSlot`은 지정한 칸을 여는 기존 공개 진입점으로 유지한다. 외부 알림에 따른 다음 프레임 갱신도 현재 모드를 따른다
- **뒤로** — 후보가 보이면 `NativeOnHandleBackAction`에서 후보를 접고 같은 칸으로 복귀한 뒤 입력 처리를 끝낸다. 개요에서만 기존 창 닫기를 호출한다. 같은 동작을 구현한 [인벤토리 창](../../../Source/Maverick/UI/Window/MVInventoryWindow.cpp)을 참고한다
- **완료 기준** — 휴식 거점 → 스킬 선택 → Q 열기 → 뒤로 한 번은 개요의 Q → 한 번 더 누르면 거점으로 복귀. 이 경로에서 장착·저장 요청 0회. 다시 들어가면 후보판이 닫혀 있음

## 2. 무기 목록과 가로 탭을 시안의 다섯 칸으로 교체

| 현재 연결 | 구현할 배치 |
|---|---|
| `WeaponList`에 보유 무기 행을 생성하고 `ViewedWeaponEntry`로 현재 행을 추적 | 상단에 이전·무기명·다음 배치. 조회 중인 태그를 기준으로 기존 보유 목록을 찾고, 목록 변화 뒤에도 같은 무기를 유지. 0개면 안내, 1개면 화살표 숨김, 2개 이상이면 양 끝에서 순환 |
| `SlotTabs`는 `UHorizontalBox`이며 `BuildSlotTabs`가 가로 버튼을 생성 | 세로 칸 컨테이너와 같은 너비의 행 버튼으로 교체. [칸 정의](../../../Source/Maverick/Weapon/Skill/MVSkillSelectionData.cpp)의 순서로 그림·칸 이름·현재 기술명·상태 표시 |
| 기존 세 열에 무기 목록·후보 목록·미리보기를 항상 표시 | 제목과 하단은 고정. 왼쪽 아이콘과 오른쪽 상세는 두 모드에서 같은 위치. 개요는 넓은 이름 영역을 쓰고 후보를 열면 이 영역을 후보판으로 할당 |

- **함께 변경** — [기존 창 위젯](../../../Content/UI/Windows/WBP_WeaponPassiveSelection.uasset), C++의 `BindWidget` 선언·초기화 검사·비활성화 정리, [자산과 뒤로 입력 시험](../../../Source/Maverick/UI/Tests/MVSkillSelectionWidgetTests.cpp)을 같은 변경 단위로 다룬다. 이 시험은 현재 `SlotTabs`가 가로 상자인지 직접 검사한다. 새 세로 컨테이너·무기 화살표를 검사하도록 대상을 바꾸고 기존 자산 경로·상속·뒤로 키 검사는 유지한다
- **완료 기준** — `MaverickEditor`와 창 위젯 블루프린트 컴파일 후 휴식 거점에서 실제 창 진입. 선택된 패시브·빈 칸·같은 이름의 보유 무기 둘을 표시. 무기 화살표를 눌러도 캐릭터의 실제 장착 무기는 그대로. 좁은 창에서도 다섯 행과 하단 조작 표시

## 3. 열린 칸의 후보와 오른쪽 상세 연결

- **작업** — `CandidateList`는 세로 스크롤 영역으로 두고 안에 후보 격자를 둔다. [기존 후보 위젯](../../../Content/UI/Windows/WBP_PassiveCandidateEntry.uasset)의 아이콘·이름·상태를 원형 후보에 연결한다. 패시브의 ‘선택 해제’는 격자 뒤에 독립된 글자 버튼으로 두되 같은 미리보기·확정 경로를 사용한다
- **클릭과 이동** — 기존 `PreviewCandidate`와 `ApplyPreviewedCandidate`는 후보의 직접 부모가 `CandidateList`인지 검사한다. 격자를 넣는 단계에서 이 검사와 `AddEntry`, 자식 순회를 쓰는 `UpdateNavigation`, 스크롤 대상을 함께 바꾼다. 현재 무기·칸의 후보만 입력을 받고 이전 목록에서 늦게 도착한 클릭은 무시한다
- **표시** — 현재 선택을 첫 칸에 놓고 나머지 순서를 유지한다. 잠긴 기술은 자물쇠와 필요 포인트, 준비 중인 기술은 ‘전투 사용 불가’를 표시한다. 현재 선택의 체크와 미리보는 후보의 테두리는 따로 그린다
- **그림·효과** — 스킬 표의 `DisplayName`, `Description`, `PreviewImage`, `Icon`을 읽는다. 수치 강조는 상세 본문 위젯에서 처리한다. 현재 `UTextBlock`인 `PreviewDescription`을 서식 있는 본문으로 교체할 때 C++ 바인딩과 위젯 타입을 함께 바꾼다. 원문과 줄바꿈을 보존하고 숫자·인접 단위만 연노랑으로 그린다. 수치가 없는 설명도 그대로 표시한다
- **완료 기준** — 투구에 체크가 있는 상태에서 모래시계를 클릭하면 왼쪽은 투구, 오른쪽은 모래시계와 5%·10%. 후보가 0·1·3·4개 이상인 경우와 마지막 줄이 덜 찬 경우에도 패드로 접근 가능. 긴 이름·그림 누락·잠긴 후보를 열어도 이전 기술의 상세가 남지 않음

## 4. 적용 결과·저장 재시도·입력 복귀 연결

- **적용** — 하단 ‘적용’ 클릭과 후보에서의 확인 입력은 [무기 선택 처리](../../../Source/Maverick/Weapon/Skill/MVWeaponSkillSelection.cpp)의 `TrySelectSkill`로 모은다. 누른 순간 무기·칸·후보를 재확인한다. 패시브 해제 요청은 미리본 해제 대상과 실제 선택이 일치할 때만 보낸다
- **결과** — 성공하면 실제 선택을 다시 읽고 개요의 같은 칸에 초점을 둔다. 재사용 대기·연계·투사체로 거부되면 후보를 열어 둔 채 이유를 표시한다. 적용 실패 때도 실제 선택을 다시 읽는다. 저장만 실패하면 바뀐 선택을 보여 주고 ‘다시 저장’을 제공한다. 재시도는 `RetrySkillSelectionSave`만 호출한다
- **탐색** — 개요에서 좌우는 이전·다음 무기 선택 버튼으로 바로 이동한다. 후보판의 네 방향은 후보 격자와 패시브 해제 안에서만 이동하며 경계에서 멈춘다. 후보가 없으면 창에 초점을 유지한다. 후보판에서 무기·패시브/QWER 목록으로 돌아가는 방향키 경로는 두지 않고 뒤로 입력으로 개요의 같은 칸에 복귀한다. 적용·저장 재시도 버튼은 클릭 또는 Tab으로 접근하고, 그곳의 방향키는 후보로 돌린다. 패드/키보드 확인 키를 길게 눌러도 ‘칸 열기’와 ‘적용’이 같은 누름에서 연속 실행되지 않게 한다
- **종료** — [CommonUI 입력 안내](../../../Source/Maverick/UI/System/MVMenuInputHint.cpp)가 장치와 실행 환경의 키를 표시한다. 빈 곳을 클릭한 뒤에도 방향키가 이어져야 한다. 피격·사망·행동 시작·필드 전환·조종 캐릭터 교체 때는 후보판과 창을 함께 닫고, 기존 이벤트 구독·예약된 갱신을 정리하고 전투 HUD의 이전 표시 상태를 복구한다
- **완료 기준** — 취소·무기 조회는 적용 0회, 확인 한 번은 적용 1회, 저장 실패 후 재시도는 추가 적용 0회. 개요에서 저장 실패가 보이고 장치를 바꿔도 재시도 가능. 후보를 살펴보는 중 피격되면 닫힌 창이 다음 프레임에 다시 열리지 않음

## 5. 자동 시험과 실제 화면 대조

| 실행 위치 | 확인할 내용 | 완료 기준 |
|---|---|---|
| Windows · UE 5.8 에디터 자동 시험 | `Maverick.UI.SkillSelection.AssetAndBackContract`, `Maverick.Combat.WeaponSkillMap.SelectionDataContract`, `Maverick.Combat.WeaponSkillSelection.Requests`, `.SafeReplacement`, `.Persistence` | 새 위젯 연결과 기존 선택·안전 교체·저장 시험 통과. 저장 시험은 전용 시험 슬롯 사용 |
| TestMap · 휴식 거점 · 마우스/키보드/패드 | 각 칸 열기, 다른 후보 미리보기 → 취소 → 다시 열기 → 적용, 패시브 해제, 무기 전환, 피격 닫기 | 기존 선택·미리보기·실제 전투 적용을 구별. 패시브는 같은 무기 종류, Q·W·E·R은 같은 장착 스타일에서만 해당 선택을 공유. 창을 닫고 다시 열어 실제 결과 확인 |
| TestMap · 에디터 안 실행(PIE) 및 독립 게임 | 후보에서 뒤로, 개요에서 뒤로, 장치 변경, 무기 0개와 빈 후보에서 빠져나오기 | PIE는 Backspace, 독립 게임은 Escape, 패드는 현재 뒤로 입력 표시. 두 화면을 한 번에 닫거나 전투로 입력이 새는 경우 0건 |
| 1920×1080 · 1280×720 | 개요와 패시브 후보를 각각 촬영해 승인 시안과 같은 상태에서 비교. 긴 한글 설명·마지막 후보 줄 추가 확인 | 제목·다섯 칸·오른쪽 상세 구분선이 두 화면에서 정렬. 그림·글자·하단 키 안내가 겹치지 않고 체크와 초점 원을 색 없이도 구별 |

기존 시험은 [위젯 연결](../../../Source/Maverick/UI/Tests/MVSkillSelectionWidgetTests.cpp) · [요청](../../../Source/Maverick/Combat/Tests/MVWeaponSkillSelectionTests.cpp) · [교체 제한](../../../Source/Maverick/Combat/Tests/MVSkillSafeReplacementTests.cpp) · [저장과 복원](../../../Source/Maverick/Combat/Tests/MVSkillSelectionPersistenceTests.cpp)을 검증한다. 실제 칸을 열고 닫을 때의 초점과 마우스 클릭은 TestMap에서 별도로 확인한다
