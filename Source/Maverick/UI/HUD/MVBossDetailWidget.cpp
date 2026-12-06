#include "UI/HUD/MVBossDetailWidget.h"
#include "Combat/Boss/Duelist/MVDuelistApproachComponent.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/TextBlock.h"
#include "AI/Controller/MVAIController.h"
#include "Combat/Boss/Duelist/MVDuelistDodgeChanceComponent.h"
#include "Components/MVActionComponent.h"
#include "Components/StateTreeComponent.h"
#include "GameFramework/Pawn.h"

void UMVBossDetailWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	UBorder* Panel = WidgetTree->ConstructWidget<UBorder>();
	Panel->SetBrushColor(FLinearColor(0.02f, 0.025f, 0.035f, 0.85f));
	Panel->SetPadding(FMargin(16.f));
	Details = WidgetTree->ConstructWidget<UTextBlock>();
	FSlateFontInfo Font = Details->GetFont();
	Font.Size = 15;
	Details->SetFont(Font);
	Details->SetColorAndOpacity(FSlateColor(FLinearColor::White));
	Panel->SetContent(Details);
	WidgetTree->RootWidget = Panel;
	SetVisibility(ESlateVisibility::Collapsed);
}

void UMVBossDetailWidget::SetBoss(AActor* InBoss)
{
	Boss = InBoss;
	SetVisibility(InBoss ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}

void UMVBossDetailWidget::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
	Super::NativeTick(Geometry, DeltaTime);
	const APawn* Pawn = Cast<APawn>(Boss.Get());
	if (!Pawn || !Details)
	{
		SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	const AMVAIController* AI = Cast<AMVAIController>(Pawn->GetController());
	const auto* Tree = AI ? AI->FindComponentByClass<UStateTreeComponent>() : nullptr;
	TArray<FString> States;
	if (Tree) for (FName State : Tree->GetActiveStateNames()) States.Add(State.ToString());
	const auto* Approach = Pawn->FindComponentByClass<UMVDuelistApproachComponent>();
	const auto* Dodge = Pawn->FindComponentByClass<UMVDuelistDodgeChanceComponent>();
	const auto* Action = Pawn->FindComponentByClass<UMVActionComponent>();
	const FString Chance = Dodge ? FString::Printf(TEXT("%d%%"), Dodge->CurrentDodgeChance) : TEXT("해당 없음");
	const FString Current = Action && Action->IsActionRunning() ? Action->GetActiveActionRowName().ToString() : TEXT("대기");
	const FString Target = AI ? GetNameSafe(AI->TargetActor) : TEXT("없음");
	const float Distance = AI && IsValid(AI->TargetActor) ? Pawn->GetDistanceTo(AI->TargetActor) : 0.f;
	Details->SetText(FText::FromString(FString::Printf(
		TEXT("%s\n상태  %s\n현재 공격  %s\n다음 순서 후보  %s\n회피 확률  %s\n이동 속도  %.0f cm/s\n대상  %s\n대상 거리  %.0f cm\n접근 패턴  %s"),
		*Pawn->GetName(), *FString::Join(States, TEXT(" > ")), *Current,
		AI ? *AI->NextBossAttackPreview.ToString() : TEXT("없음"), *Chance, Pawn->GetVelocity().Size2D(), *Target, Distance, Approach ? *Approach->CurrentPattern : TEXT("해당 없음"))));
}
