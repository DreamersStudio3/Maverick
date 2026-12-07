---
제목: 테이블 데이터
부제목: CSV·DataTable·Manifest·런타임 조회 파이프라인
최근수정일: 2026-12-07
최근수정자: "Claude"
관련문서:
  - "[[Architecture/document|Maverick Architecture]]"
  - "[[Convention/Content-Folder-Structure/document|Content 폴더 구조]]"
---

# 테이블 데이터

## 데이터 흐름

```mermaid
flowchart TD
    CSV["MaverickDesign/Csv"] --> Converter["CsvToJsonConverter.py"]
    Converter --> JSON["MaverickDesign/Json + SheetRecipe"]
    JSON --> Generator["Editor 전용 UMVTableAssetGenerator"]
    Generator --> Generated["Generated /Game/Table/DT_*"]
    Direct["직접 관리 <도메인>/Table/*"] --> Manifest["DT_MVTableManifest"]
    Generated --> Manifest
    Manifest --> Manager["UMVTableManager"]
    Manager --> Lookup["Typed FindRow / TMVPropTable<br/>Blueprint Lookup"]
```

## 런타임 계약

- JSON: Editor 중간 산출물
- 런타임 기준: CSV 생성 테이블, 직접 관리 `UDataTable`, Manifest
- `UMVTableManager`: `UEngineSubsystem`
- 조회 방식: Typed Row와 Blueprint Reflection

## 직접 관리 DataTable

- 스캔 루트: `/Game/PC`, `/Game/NPC/Common`, `/Game/Combat`, `/Game/Gameplay` 아래 `Table` 폴더
- TableName: 애셋 이름에서 `DT_` 제거, 중복 시 갱신 오류
- 이동·추가 후 `MV.Table.RefreshManifest` 실행, 매니페스트 함께 커밋
- 배치 기준: [[Convention/Content-Folder-Structure/document|Content 폴더 구조]]
- JSON 직접 관리 Design Root(`Attack`, `Death`, `Dodge`, `Groggy`, `HitReaction`, `Props`, `Sprint`, `Weapons`): 가져오기 제외 대상

## GameGuide 경계

- `GameGuide`: 도움말·팁 노출 문구 소유
- 아이템 설명·Lore 복제 금지
- 아이템 도움말 추가 시: 별도 큐레이션 데이터에서 `Item` Row 참조
