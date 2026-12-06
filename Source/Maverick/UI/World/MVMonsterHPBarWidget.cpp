#include "UI/World/MVMonsterHPBarWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/MVStatComponent.h"
#include "UI/HUD/MVStatusBarWidget.h"

void UMVMonsterHPBarWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	if (WidgetTree && !WidgetTree->RootWidget)
	{
		HPBar = WidgetTree->ConstructWidget<UMVStatusBarWidget>();
		WidgetTree->RootWidget = HPBar;
		HPBar->SetBarSize(100.0f, 7.0f);
		HPBar->SetLabelVisible(false);
		HPBar->SetValueVisible(false);
		HPBar->SetFillColor(FLinearColor(0.78f, 0.09f, 0.08f));
	}
}

void UMVMonsterHPBarWidget::BindToActor(AActor* TargetActor)
{
	UMVStatComponent* NewStatComponent = TargetActor ? TargetActor->FindComponentByClass<UMVStatComponent>() : nullptr;
	if (BoundStatComponent == NewStatComponent)
	{
		return;
	}

	UnbindStatComponent();
	BoundStatComponent = NewStatComponent;

	if (!BoundStatComponent)
	{
		SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	BoundStatComponent->OnHPChanged.AddUniqueDynamic(this, &UMVMonsterHPBarWidget::HandleHPChanged);
	if (HPBar)
	{
		HPBar->SetProgressImmediate(BoundStatComponent->CurrentHP, BoundStatComponent->MaxHP);
	}
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UMVMonsterHPBarWidget::UnbindStatComponent()
{
	if (!BoundStatComponent)
	{
		return;
	}

	BoundStatComponent->OnHPChanged.RemoveDynamic(this, &UMVMonsterHPBarWidget::HandleHPChanged);
	BoundStatComponent = nullptr;
}

void UMVMonsterHPBarWidget::NativeDestruct()
{
	UnbindStatComponent();
	Super::NativeDestruct();
}

void UMVMonsterHPBarWidget::HandleHPChanged(float CurrentValue, float MaxValue)
{
	if (HPBar)
	{
		HPBar->SetProgress(CurrentValue, MaxValue);
	}
}
