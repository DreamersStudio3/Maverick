#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetTree.h"
#include "Components/VerticalBox.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/ScrollBox.h"
#include "Components/UniformGridPanel.h"
#include "Components/UniformGridSlot.h"
#include "Components/RichTextBlock.h"
#include "Components/Border.h"
#include "Blueprint/WidgetNavigation.h"
#include "CommonUITypes.h"
#include "Engine/World.h"
#include "UI/System/MVCommonUIInputData.h"
#include "UI/Window/MVWeaponPassiveSelectionWindow.h"
#include "Tables/MVSkillDataTableColumn.h"
#include "Slate/WidgetRenderer.h"
#include "ImageUtils.h"
#include "Serialization/BufferArchive.h"
#include "Misc/FileHelper.h"
#include "Misc/CommandLine.h"
#include "CommonInputSettings.h"
#include "ICommonInputModule.h"
#include "CommonActionWidget.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMVSkillSelectionWidgetContractTest, "Maverick.UI.SkillSelection.AssetAndBackContract",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMVSkillSelectionWidgetContractTest::RunTest(const FString& Parameters)
{
	ICommonInputModule::GetSettings().LoadData();
	UClass* Class = LoadClass<UMVWeaponSkillSelectionWindow>(nullptr, TEXT("/Game/UI/Windows/WBP_WeaponPassiveSelection.WBP_WeaponPassiveSelection_C"));
	if (!TestNotNull(TEXT("Existing widget asset loads as common selection window"), Class)) return false;
	TestTrue(TEXT("Legacy type remains compatible"), Class->IsChildOf(UMVWeaponPassiveSelectionWindow::StaticClass()));
	const auto* Generated = Cast<UWidgetBlueprintGeneratedClass>(Class);
	UWidgetTree* Tree = Generated ? Generated->GetWidgetTreeArchetype() : nullptr;
	if (!TestNotNull(TEXT("Authored widget tree"), Tree)) return false;
	TestNotNull(TEXT("Vertical slot host"), Cast<UVerticalBox>(Tree->FindWidget(TEXT("SlotTabs"))));
	TestNotNull(TEXT("Previous weapon"), Cast<UButton>(Tree->FindWidget(TEXT("PreviousWeaponButton"))));
	TestNotNull(TEXT("Next weapon"), Cast<UButton>(Tree->FindWidget(TEXT("NextWeaponButton"))));
	TestNull(TEXT("Old weapon list removed"), Tree->FindWidget(TEXT("WeaponList")));
	TestNotNull(TEXT("Candidate grid"), Cast<UUniformGridPanel>(Tree->FindWidget(TEXT("CandidateGrid"))));
	TestNotNull(TEXT("Rich detail"), Cast<URichTextBlock>(Tree->FindWidget(TEXT("PreviewDescription"))));
	TestNotNull(TEXT("Sharing scope label"), Cast<UTextBlock>(Tree->FindWidget(TEXT("SharingScopeText"))));
	TestNotNull(TEXT("Save retry button"), Cast<UButton>(Tree->FindWidget(TEXT("RetrySaveButton"))));
	TestNotNull(TEXT("Apply button retained"), Cast<UButton>(Tree->FindWidget(TEXT("ApplyButton"))));
	TestNull(TEXT("Close button remains removed"), Tree->FindWidget(TEXT("CloseButton")));
	TestTrue(TEXT("Retry hidden before a failure"), Tree->FindWidget(TEXT("RetrySaveButton"))->GetVisibility() == ESlateVisibility::Collapsed);
	UWorld* PIE = NewObject<UWorld>();
	PIE->WorldType = EWorldType::PIE;
	UWorld* Game = NewObject<UWorld>();
	Game->WorldType = EWorldType::Game;
	auto* Input = GetMutableDefault<UMVCommonUIInputData>();
	const auto PIEBack = Input->GetBackActionForWorld(PIE);
	const auto GameBack = Input->GetBackActionForWorld(Game);
	const auto* PIEData = PIEBack.GetRow<FCommonInputActionDataBase>(TEXT("SkillSelection.PIEBack"));
	const auto* GameData = GameBack.GetRow<FCommonInputActionDataBase>(TEXT("SkillSelection.GameBack"));
	if (TestNotNull(TEXT("PIE back mapping"), PIEData) && TestNotNull(TEXT("Game back mapping"), GameData))
	{
		TestEqual(TEXT("PIE back uses Backspace"), PIEData->GetInputTypeInfo(ECommonInputType::MouseAndKeyboard, NAME_None).GetKey(), EKeys::BackSpace);
		TestEqual(TEXT("Game back uses Escape"), GameData->GetInputTypeInfo(ECommonInputType::MouseAndKeyboard, NAME_None).GetKey(), EKeys::Escape);
	}

	// 실제 배치 자산의 바인딩을 이용해 후보를 접을 때 숨은 후보로 초점이 남는 회귀를 검사한다.
	auto* Window = NewObject<UMVWeaponSkillSelectionWindow>(GetTransientPackage(), Class);
	if (!TestTrue(TEXT("Existing widget initializes"), Window->Initialize())) return false;
	Window->BuildSlotTabs();
	Window->ViewedSlot = EMVSkillSlot::QSkill;
	Window->bCandidatesOpen = true;
	Window->CandidateGrid->AddChildToUniformGrid(NewObject<UButton>(Window));
	Window->ApplyButton->SetIsEnabled(true);
	Window->ShowOverview();
	TestFalse(TEXT("Overview closes candidates"), Window->bCandidatesOpen);
	TestEqual(TEXT("Overview keeps the browsed slot"), Window->GetViewedSkillSlot(), EMVSkillSlot::QSkill);
	TestEqual(TEXT("Overview releases candidate widgets"), Window->CandidateGrid->GetChildrenCount(), 0);
	TestEqual(TEXT("Overview retains scroll content"), Window->CandidateList->GetChildrenCount(), 1);
	TestTrue(TEXT("Overview hides candidates"), Window->CandidateList->GetVisibility() == ESlateVisibility::Collapsed);
	TestTrue(TEXT("Overview hides apply"), Window->ApplyButton->GetVisibility() == ESlateVisibility::Collapsed);
	TestFalse(TEXT("Overview disables apply"), Window->ApplyButton->GetIsEnabled());
	TestEqual(TEXT("Focus returns to Q"), Window->NativeGetDesiredFocusTarget(),
		static_cast<UWidget*>(Window->SlotButtons[1].Get()));
	Window->PreviousWeaponButton->SetVisibility(ESlateVisibility::Visible);
	Window->NextWeaponButton->SetVisibility(ESlateVisibility::Visible);
	Window->UpdateNavigation();
	for (const auto& Tab : Window->SlotButtons)
	{
		TestTrue(TEXT("Overview left goes directly to previous weapon"), Tab->Navigation->Left.Widget.Get() == Window->PreviousWeaponButton);
		TestTrue(TEXT("Overview right goes directly to next weapon"), Tab->Navigation->Right.Widget.Get() == Window->NextWeaponButton);
	}

	Window->SetDetailDescription(FText::FromString(TEXT("체력 < 30% & 1.5초\n효과 유지")));
	TestEqual(TEXT("Rich detail preserves text and highlights numbers"), Window->PreviewDescription->GetText().ToString(),
		FString(TEXT("체력 &lt; <Value>30%</> &amp; <Value>1.5초</>\n효과 유지")));
	UClass* EntryClass = LoadClass<UMVPassiveCandidateEntryWidget>(nullptr, TEXT("/Game/UI/Windows/WBP_PassiveCandidateEntry.WBP_PassiveCandidateEntry_C"));
	if (!TestNotNull(TEXT("Candidate asset loads"), EntryClass)) return false;
	const auto MakeEntry = [&]()
	{
		auto* Entry = NewObject<UMVPassiveCandidateEntryWidget>(Window, EntryClass);
		Entry->Initialize();
		return Entry;
	};
	Window->bCandidatesOpen = true;
	for (int32 Count : {0, 1, 3, 4, 5})
	{
		Window->ResetCandidateEntries();
		for (int32 Index = 0; Index < Count; ++Index) Window->AddEntry(MakeEntry());
		for (float Width : {600.0f, 440.0f, 200.0f})
		{
			Window->UpdateCandidateColumns(Width);
			for (int32 Index = 0; Index < Count; ++Index)
			{
				const auto* GridSlot = CastChecked<UUniformGridSlot>(Window->CandidateEntries[Index]->Slot);
				TestEqual(TEXT("Candidate column fits available width"), GridSlot->GetColumn(), Index % Window->CandidateColumns);
				TestEqual(TEXT("Candidate row wraps"), GridSlot->GetRow(), Index / Window->CandidateColumns);
				const auto* Nav = Window->CandidateEntries[Index]->Navigation.Get();
				if (Index % Window->CandidateColumns == 0)
					TestEqual(TEXT("Candidate left boundary stops"), Nav->Left.Rule, EUINavigationRule::Stop);
				if (Index < Window->CandidateColumns)
					TestEqual(TEXT("Candidate top boundary stops"), Nav->Up.Rule, EUINavigationRule::Stop);
				if ((Index + 1) % Window->CandidateColumns == 0 || Index + 1 == Count)
					TestEqual(TEXT("Candidate right boundary stops"), Nav->Right.Rule, EUINavigationRule::Stop);
				if (Index / Window->CandidateColumns == (Count - 1) / Window->CandidateColumns)
					TestEqual(TEXT("Candidate bottom without clear stops"), Nav->Down.Rule, EUINavigationRule::Stop);
			}
		}
	}
	Window->UpdateCandidateColumns(600);
	TestTrue(TEXT("Incomplete last row remains reachable from above"),
		Window->CandidateEntries[2]->Navigation->Down.Widget.Get() == Window->CandidateEntries[4]);
	TestTrue(TEXT("Last row returns to its column above"),
		Window->CandidateEntries[4]->Navigation->Up.Widget.Get() == Window->CandidateEntries[1]);
	auto* StaleEntry = Window->CandidateEntries[0].Get();
	Window->ResetCandidateEntries();
	TestFalse(TEXT("Previous list candidate rejected"), Window->IsCurrentCandidate(StaleEntry));
	TestEqual(TEXT("Empty candidates keep focus in the open window"), Window->NativeGetDesiredFocusTarget(), static_cast<UWidget*>(Window));
	auto* Clear = MakeEntry();
	Clear->SetClearSelection({});
	Window->AddEntry(Clear);
	TestTrue(TEXT("Clear action belongs to current list"), Window->IsCurrentCandidate(Clear));
	TestTrue(TEXT("Clear action is outside grid"), Clear->GetParent() == Window->CandidateContent);
	Window->UpdateNavigation();
	TestEqual(TEXT("Clear left cannot leave candidates"), Clear->Navigation->Left.Rule, EUINavigationRule::Stop);
	TestEqual(TEXT("Clear right cannot reach footer"), Clear->Navigation->Right.Rule, EUINavigationRule::Stop);
	TestEqual(TEXT("Clear bottom cannot leave candidates"), Clear->Navigation->Down.Rule, EUINavigationRule::Stop);
	TestEqual(TEXT("Clear without regular candidates stops upward"), Clear->Navigation->Up.Rule, EUINavigationRule::Stop);
	for (EUINavigation Direction : {EUINavigation::Left, EUINavigation::Right, EUINavigation::Up, EUINavigation::Down})
	{
		TestEqual(TEXT("Candidate mode stops root spatial navigation"), Window->Navigation->GetNavigationData(Direction).Rule, EUINavigationRule::Stop);
		TestTrue(TEXT("Weapon focus returns into open candidates"), Window->PreviousWeaponButton->Navigation->GetNavigationData(Direction).Widget.Get() == Clear);
	}
	Window->ResetCandidateEntries();

	Window->bCandidatesOpen = true;
	FMVSkillSelectionResult Success;
	Success.Status = EMVSkillSelectionStatus::Changed;
	Success.bSelectionChanged = true;
	Success.SaveStatus = EMVSkillSelectionSaveStatus::Failed;
	Window->FinishSelectionRequest(Success);
	TestFalse(TEXT("Successful selection returns to overview despite save failure"), Window->bCandidatesOpen);
	TestEqual(TEXT("Successful selection returns to the same slot"), Window->GetViewedSkillSlot(), EMVSkillSlot::QSkill);
	TestTrue(TEXT("Save retry is reachable in overview"), Window->SlotButtons.Last()->Navigation->Down.Widget.Get() == Window->RetrySaveButton);
	TestTrue(TEXT("Save retry is displayed"), Window->RetrySaveButton->GetVisibility() == ESlateVisibility::Visible);
	TestTrue(TEXT("Save failure remains visible"), Window->RequestMessage->GetText().ToString().Contains(TEXT("저장 실패")));
	Window->bCandidatesOpen = true;
	FMVSkillSelectionResult Refused;
	Refused.Status = EMVSkillSelectionStatus::CooldownActive;
	Window->FinishSelectionRequest(Refused);
	TestTrue(TEXT("Refused selection stays in candidates"), Window->bCandidatesOpen);
	TestTrue(TEXT("Refusal explains the cooldown"), Window->RequestMessage->GetText().ToString().Contains(TEXT("재사용 대기시간")));
	Window->ShowSaveResult(EMVSkillSelectionSaveStatus::Saved);
	TestTrue(TEXT("Successful retry hides retry action"), Window->RetrySaveButton->GetVisibility() == ESlateVisibility::Collapsed);
	TestTrue(TEXT("First confirm press accepted"), Window->ConsumeConfirmPress(IE_Pressed));
	TestFalse(TEXT("Held repeat rejected"), Window->ConsumeConfirmPress(IE_Repeat));
	TestFalse(TEXT("Duplicate press before release rejected"), Window->ConsumeConfirmPress(IE_Pressed));
	TestFalse(TEXT("Release performs no action"), Window->ConsumeConfirmPress(IE_Released));
	TestTrue(TEXT("Next physical press accepted"), Window->ConsumeConfirmPress(IE_Pressed));
	{
		TGuardValue<bool> ApplyingGuard(Window->bApplyingSelection, true);
		Window->NativeOnRemovedFromFocusPath(FFocusEvent());
		TestTrue(TEXT("Selection focus cleanup keeps confirm held until release"), Window->bConfirmHeld);
	}
	Window->NativeOnRemovedFromFocusPath(FFocusEvent());
	TestFalse(TEXT("Leaving the window releases held confirm"), Window->bConfirmHeld);
	Window->ConsumeConfirmPress(IE_Released);
	Window->ConfirmInputHint->SetInputAction(FDataTableRowHandle());
	Window->bCandidatesOpen = true;
	Window->RefreshInputHints();
	TestEqual(TEXT("An absent confirm icon is collapsed instead of drawing an empty square"),
		Window->ConfirmInputHint->GetVisibility(), ESlateVisibility::Collapsed);
	Window->ShowOverview();

	// 명시적으로 요청할 때 같은 위젯을 두 해상도로 그려 배치 검토용 견본을 남긴다.
	if (FParse::Param(FCommandLine::Get(), TEXT("SkillSelectionCapture")))
	{
		ICommonInputModule::GetSettings().LoadData();
		Window->SetIsEnabled(true);
		Window->SetVisibility(ESlateVisibility::Visible);
		Window->SetRenderOpacity(1);
		Window->ViewedSlot = EMVSkillSlot::PassiveSkill;
		Window->ShowOverview();
		Window->SlotButtons[0]->SetSlotSelected(true);
		Window->SlotButtons[0]->SetSlotDetails(FText::FromString(TEXT("불굴의 의지")), FText::FromString(TEXT("장착 중")), true);
		FMVSkillDataTableColumn Sample;
		Sample.DisplayName = FText::FromString(TEXT("불굴의 의지"));
		Sample.Description = FText::FromString(TEXT("체력이 30% 이하일 때\n받는 체력 피해가 30% 감소한다"));
		Sample.Icon = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(TEXT("/Game/UI/Textures/SkillSelection/Passives/T_Passive_IndomitableWill.T_Passive_IndomitableWill")));
		Sample.Icon.LoadSynchronous();
		Window->SlotButtons[0]->SetSlotIcon(Sample.Icon, nullptr);
		Window->WeaponName->SetText(FText::FromString(TEXT("TestSword (1/2) 장착 중")));
		Window->ShowSkillDetails(Sample);
		const auto SlateWidget = Window->TakeWidget();
		AddInfo(FString::Printf(TEXT("Capture enabled=%d slate=%d"), Window->GetIsEnabled(), SlateWidget->IsEnabled()));
		FWidgetRenderer Renderer(false);
		for (const FVector2D Size : {FVector2D(1920, 1080), FVector2D(1280, 720)})
		{
			auto* Target = Renderer.DrawWidget(SlateWidget, Size);
			FBufferArchive PNG;
			const FString Path = FPaths::ProjectSavedDir() / FString::Printf(TEXT("Logs/SkillSelectionStage2-%dx%d.png"), int32(Size.X), int32(Size.Y));
			TestTrue(TEXT("Render preview exported"), FImageUtils::ExportRenderTarget2DAsPNG(Target, PNG) && FFileHelper::SaveArrayToFile(PNG, *Path));
		}
		Window->bCandidatesOpen = true;
		Window->RefreshSlotTabs();
		Window->SlotButtons[0]->SetSlotIcon(Sample.Icon, nullptr);
		Window->CandidateList->SetVisibility(ESlateVisibility::Visible);
		Window->CandidateHeading->SetVisibility(ESlateVisibility::HitTestInvisible);
		Window->SharingScopeText->SetVisibility(ESlateVisibility::HitTestInvisible);
		Window->SharingScopeText->SetText(FText::FromString(TEXT("이 무기 종류에 공통 적용")));
		auto* SampleTable = NewObject<UDataTable>(Window);
		SampleTable->RowStruct = FMVSkillDataTableColumn::StaticStruct();
		const TCHAR* Names[] = {TEXT("불굴의 의지"), TEXT("피 흘린 만큼.."), TEXT("트리플 볼트")};
		const TCHAR* Icons[] = {TEXT("IndomitableWill"), TEXT("BloodPrice"), TEXT("TripleBolt")};
		for (int32 Index = 0; Index < 3; ++Index)
		{
			FMVSkillDataTableColumn Data = Sample;
			Data.DisplayName = FText::FromString(Names[Index]);
			Data.Icon = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(FString::Printf(TEXT("/Game/UI/Textures/SkillSelection/Passives/T_Passive_%s.T_Passive_%s"), Icons[Index], Icons[Index])));
			Data.Icon.LoadSynchronous();
			if (Index == 1) Data.Description = FText::FromString(TEXT("피격으로 최대 체력의 5%만큼 잃을 때마다\n진행 중인 스킬 쿨타임의 남은 시간을 10% 줄임"));
			const FName RowName(*FString::Printf(TEXT("Candidate%d"), Index));
			SampleTable->AddRow(RowName, Data);
			FDataTableRowHandle Handle;
			Handle.DataTable = SampleTable;
			Handle.RowName = RowName;
			auto* Entry = MakeEntry();
			Entry->SetCandidate(Handle, Data, Index == 0 ? FText::FromString(TEXT("장착 중")) : FText::GetEmpty(), Index != 0, nullptr, Index == 0);
			Window->AddEntry(Entry);
			if (Index == 1)
			{
				Entry->SetPreviewed(true);
				Window->PreviewedEntry = Entry;
				Window->ShowSkillDetails(Data);
			}
		}
		auto* ClearAction = MakeEntry();
		ClearAction->SetClearSelection({});
		Window->AddEntry(ClearAction);
		TestTrue(TEXT("Equipped check survives browsing another candidate"), Window->CandidateEntries[0]->GetWidgetFromName(TEXT("EquippedMarker"))->IsVisible());
		for (const FVector2D Size : {FVector2D(1920, 1080), FVector2D(1280, 720)})
		{
			Window->UpdateCandidateColumns(Size.X * .345f);
			auto* Target = Renderer.DrawWidget(SlateWidget, Size);
			FBufferArchive PNG;
			const FString Path = FPaths::ProjectSavedDir() / FString::Printf(TEXT("Logs/SkillSelectionStage3-%dx%d.png"), int32(Size.X), int32(Size.Y));
			TestTrue(TEXT("Candidate preview exported"), FImageUtils::ExportRenderTarget2DAsPNG(Target, PNG) && FFileHelper::SaveArrayToFile(PNG, *Path));
		}
	}
	Window->bConfirmHeld = true;
	Window->ReleasePreview();
	TestFalse(TEXT("Closing resets held confirm"), Window->bConfirmHeld);
	TestFalse(TEXT("Closing resets candidate mode"), Window->bCandidatesOpen);
	TestTrue(TEXT("Closing releases candidate controls"), Window->CandidateEntries.IsEmpty() && !Window->ClearEntry);
	return !HasAnyErrors();
}
#endif
