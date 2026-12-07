"""Content 도메인 기반 재구성 3단계: 아트 자산 도메인 배치

UnrealEditor-Cmd <프로젝트> -run=pythonscript -script="<이 파일> <계획 JSON> <진행 로그 JSON>"
계획 JSON: {"/Game/원본 패키지": "/Game/대상 패키지"}. 참조 그래프 분석 결과로 생성
묶음 단위 Rename 후 단계별 저장. 대상이 이미 있으면 건너뛰어 재실행 가능
옛 경로에 남는 사본(리디렉터 저장 실패분)과 리디렉터는 별도 정리
기준: docs/todo/content-domain-reorg.md
"""
import json
import sys
import unreal

BATCH = 100


def load_plan(path):
    with open(path, encoding='utf-8') as f:
        return json.load(f)


def pending(plan):
    eal = unreal.EditorAssetLibrary
    return [(src, dst) for src, dst in sorted(plan.items()) if eal.does_asset_exist(src) and not eal.does_asset_exist(dst)]


def save_dirty(failed):
    for package in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages():
        name = package.get_name()
        if name in failed:
            continue
        if not unreal.EditorLoadingAndSavingUtils.save_packages([package], False):
            failed.add(name)


def run(plan_path, log_path):
    plan = load_plan(plan_path)
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    failed, moved = set(), 0
    todo = pending(plan)
    for start in range(0, len(todo), BATCH):
        data = []
        for src, dst in todo[start:start + BATCH]:
            name = src.rsplit('/', 1)[1]
            obj = unreal.load_asset(f'{src}.{name}')
            if obj is not None:
                data.append(unreal.AssetRenameData(obj, dst.rsplit('/', 1)[0], dst.rsplit('/', 1)[1]))
        if data and tools.rename_assets(data):
            moved += len(data)
        save_dirty(failed)
        with open(log_path, 'w', encoding='utf-8') as f:
            json.dump({'moved': moved, 'total': len(todo), 'save_failed': sorted(failed)}, f)
    left = pending(plan)
    with open(log_path, 'w', encoding='utf-8') as f:
        json.dump({'moved': moved, 'total': len(todo), 'left': [s for s, _ in left], 'save_failed': sorted(failed)}, f)


if __name__ == '__main__':
    args = [a for a in sys.argv[1:] if not a.startswith('-')]
    unreal.AssetRegistryHelpers.get_asset_registry().search_all_assets(True)
    run(args[0], args[1])
