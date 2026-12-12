#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "UI/Base/MVWidgetBase.h"
#include "Enum/MVSkillSlot.h"
#include "Struct/MVWeaponTypes.h"
#include "MVPlayerSkillHUDWidget.generated.h"

class UMVCombatComponent;
class UMVSkillSlotWidget;
class UOverlay;
class USizeBox;
class UTexture2D;
class UInputAction;
class UMVWeaponComponent;
class UEnhancedInputLocalPlayerSubsystem;
struct FMVSkillSelectionContext;

/** 화면 슬롯과 실제 입력 동작의 연결. 보조키는 Blueprint의 W/E 분기, GamepadAction은 게임패드 전용 동작을 가리킨다. */
USTRUCT(BlueprintType)
struct FMVSkillHUDInputBinding
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadWrite) EMVSkillSlot Slot = EMVSkillSlot::NONE;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) TSoftObjectPtr<UInputAction> Action;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) TSoftObjectPtr<UInputAction> Modifier;
	/** 게임패드에서 별도 동작을 쓰는 슬롯. 비어 있으면 Action·Modifier를 그대로 사용한다. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite) TSoftObjectPtr<UInputAction> GamepadAction;
};

/**
 * 현재 무기의 패시브·QWER 선택과 사용 키를 마름모 배치로 표시하는 전투 HUD.
 * 상하좌우 칸은 시계방향 Tempo(Q)·Spatial(W)·Ultimate(R)·Reactive(E), 중앙 작은 칸은 패시브다.
 * 선택·무기·패시브·입력 변경 때 그림과 안내를 다시 읽고, 매 프레임에는 연계·대기시간·게이지만 읽는다.
 * Construct에서 무기·입력 알림을 구독하고 Destruct/재연결에서 이전 구독을 해제한다.
 * 선택·비용·게이지를 변경하지 않으며 미완성 선택은 그림과 준비 중 상태만 표시한다.
 */
UCLASS(Blueprintable)
class MAVERICK_API UMVPlayerSkillHUDWidget : public UMVWidgetBase
{
	GENERATED_BODY()

public:
	UMVPlayerSkillHUDWidget(const FObjectInitializer& ObjectInitializer);

	UFUNCTION(BlueprintCallable, Category = "Maverick|UI|Skill")
	void BindToCombatComponent(UMVCombatComponent* InCombatComponent);

	UFUNCTION(BlueprintCallable, Category = "Maverick|UI|Skill")
	void UnbindCombatComponent();
	UFUNCTION(BlueprintPure, Category = "Maverick|UI|Skill")
	UMVSkillSlotWidget* GetSkillSlot(EMVSkillSlot InSkillSlot) const;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Maverick|UI|Skill")
	TObjectPtr<USizeBox> SkillDiamondBox;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Maverick|UI|Skill")
	TObjectPtr<UOverlay> SkillDiamondOverlay;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Maverick|UI|Skill")
	TObjectPtr<UMVSkillSlotWidget> PassiveSkillSlot;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Maverick|UI|Skill")
	TObjectPtr<UMVSkillSlotWidget> QSkillSlot;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Maverick|UI|Skill")
	TObjectPtr<UMVSkillSlotWidget> WSkillSlot;
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Maverick|UI|Skill")
	TObjectPtr<UMVSkillSlotWidget> ESkillSlot;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Maverick|UI|Skill")
	TObjectPtr<UMVSkillSlotWidget> RSkillSlot;

	/** 마름모 한 칸의 한 변 길이 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Maverick|UI|Skill", meta = (ClampMin = "1.0"))
	float SkillSlotSize = 64.0f;

	/** 중앙 패시브 칸 크기. 마름모 한 칸 대비 비율 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Maverick|UI|Skill", meta = (ClampMin = "0.1", ClampMax = "1.0"))
	float PassiveSlotScale = 0.6f;

	/** 이전 Blueprint 직렬화 호환용. 실제 그림은 선택 행에서 읽는다. */
	UPROPERTY(meta = (DeprecatedProperty, DeprecationMessage = "Icons now come from selected skill rows"))
	TArray<TSoftObjectPtr<UTexture2D>> QSkillIconAssets;

	UPROPERTY(meta = (DeprecatedProperty, DeprecationMessage = "Icons now come from selected skill rows"))
	TArray<TSoftObjectPtr<UTexture2D>> RSkillIconAssets;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Maverick|UI|Skill")
	TSoftObjectPtr<UTexture2D> FallbackSkillIcon;
	UPROPERTY()
	TMap<FKey, TSoftObjectPtr<UTexture2D>> InputGlyphs;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Maverick|UI|Skill|Input")
	TArray<FMVSkillHUDInputBinding> SkillInputBindings;

private:
	bool BuildNativeWidgetTree();
	void ApplyDiamondLayout();
	void RefreshPresentation();
	void RefreshSkillSlots();
	void HandleSelectionChanged(const FMVSkillSelectionContext& Scope);
	void BindInputNotifications();
	void UnbindInputNotifications();
	UFUNCTION() void RefreshInputHints();
	UFUNCTION() void HandleWeaponChanged(const FMVEquippedWeaponState& State);
	UFUNCTION() void HandlePawnChanged(APawn* Previous, APawn* Next);
	UFUNCTION() void HandleActivePassiveChanged();

	UPROPERTY(Transient)
	TWeakObjectPtr<UMVCombatComponent> BoundCombatComponent;

	UPROPERTY(Transient)
	TWeakObjectPtr<UMVWeaponComponent> BoundWeaponComponent;

	UPROPERTY(Transient)
	TWeakObjectPtr<UEnhancedInputLocalPlayerSubsystem> BoundInputSubsystem;
	FDelegateHandle SelectionChangedHandle;
	FGameplayTag DisplayedWeaponType;
};
