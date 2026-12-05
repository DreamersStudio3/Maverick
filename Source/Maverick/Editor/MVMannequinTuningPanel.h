#pragma once

#if WITH_EDITOR
/** 편집기 모듈 수명에 연결된 보스 설정 탭 등록·해제, 런타임 정책·별도 설정 사본은 소유하지 않음 */
namespace MVMannequinTuningPanel
{
	void Register();
	void Unregister();
}
#endif
