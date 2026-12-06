---
name: bpread-asset-reading
description: Editor 없이 .uasset의 Blueprint·StateTree·위젯·AnimBP·머티리얼 로직을 텍스트로 읽는 Skill. BP 이벤트·함수 흐름, StateTree 상태·태스크·전이, 위젯 계층, 컴포넌트 기본값을 조사하거나 리뷰할 때 사용. 에셋 수정, 레벨 배치·런타임 동작 확인에는 사용하지 않음.
---

# bpread로 에셋 읽기

도구: `Scripts/BPRead/bpread.py` (Python 3.8+ 표준 라이브러리, 읽기 전용). 출처: Epic Games 행사 배포본, 원문 설명 `Scripts/BPRead/README.md`

## 1. 실행

```
python Scripts/BPRead/bpread.py <file.uasset>                 # 목차: 그래프·엔트리·노드 수
python Scripts/BPRead/bpread.py <file.uasset> <Graph>         # 그래프 하나
python Scripts/BPRead/bpread.py <file.uasset> <Graph>/<Entry> # 이벤트 하나
python Scripts/BPRead/bpread.py <file.uasset> '*'             # 전체
python Scripts/BPRead/bpread.py <file.uasset> --edges         # 핀 연결 원본, 출력 검증용
```

- 프로젝트 루트의 PowerShell·터미널에서 실행. Editor Output Log `Cmd` 입력창은 콘솔 명령 전용이라 아무 출력 없이 무시됨
- 목차부터 읽고 필요한 그래프만 연다. 전체 출력은 작은 에셋에만 사용
- Editor가 켜져 있어도 읽기 가능. 쓰기 없음
- `ext_*.py`는 `bpread.py`와 같은 폴더에 둔다. StateTree·Niagara·ControlRig·EQS·SoundCue·Dataflow 해석 담당

## 2. 에셋별 출력

| 에셋 | 출력 | 프로젝트 예시 |
| --- | --- | --- |
| Blueprint | 부모 클래스, 변수, 컴포넌트 기본값, 이벤트·함수 실행 흐름 | `BP_Duelist`, `BP_PlayerSkillR` |
| StateTree | 상태 트리, 태스크와 파라미터, 전이 | `ST_DuelistBoss_Attack` |
| Widget Blueprint | 위젯 계층, 바인딩 이벤트 | `WBP_BossHPBar` |
| Anim Blueprint | AnimGraph, 상태 머신, 전이 규칙 | `ABP_PlayerAnimLayerBase` |
| Niagara | 스크립트 이름 수준, 모듈 세부는 얕음 | `NS_Damage` |

- 저장된 컴파일 오류·경고는 `; compile-error (saved)` 줄로 표시
- 출력은 엔진 Blueprint DSL과 비슷하지만 같지 않음. 편집 도구 입력으로 재사용 금지

## 3. 판단 기준

- C++ 호출 관계는 Graphify, BP·StateTree 쪽 연결은 bpread로 확인
- 출력이 이상하면 `--edges`로 핀 연결 대조, 최종 동작은 Editor에서 검증
- `not an uncooked package`: LFS 포인터 파일이거나 쿠킹된 에셋. `git lfs pull` 상태 확인
- `untested package version` 경고: 엔진 버전 상승 뒤 형식 변화 가능성, 결과를 Editor와 대조
