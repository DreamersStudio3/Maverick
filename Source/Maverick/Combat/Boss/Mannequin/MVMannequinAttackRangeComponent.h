#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "MVMannequinAttackRangeComponent.generated.h"

class ULineBatchComponent;

/** 공격·걷기 원의 전용 선 묶음 소유. 위치·반경·색 변화 시에만 재작성, 표시 해제·등록 해제 시 소유 선 정리 */
UCLASS(ClassGroup=(Maverick), meta=(BlueprintSpawnableComponent))
class MAVERICK_API UMVMannequinAttackRangeComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UMVMannequinAttackRangeComponent();
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|AttackRange") bool bShowAttackRange = true;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|WalkRange") bool bShowWalkRange = true;
	UPROPERTY(EditAnywhere, Category="Boss|WalkRange") FLinearColor WalkRangeColor = FLinearColor(0.f, 0.65f, 1.f);
	UPROPERTY(EditAnywhere, Category="Boss|AttackRange", meta=(ClampMin="0", Units="cm")) float HeightOffset = 6.f;
	UPROPERTY(EditAnywhere, Category="Boss|AttackRange", meta=(ClampMin="0.1")) float LineThickness = 3.f;
	UPROPERTY(EditAnywhere, Category="Boss|AttackRange") FLinearColor OutsideColor = FLinearColor::Yellow;
	UPROPERTY(EditAnywhere, Category="Boss|AttackRange") FLinearColor InsideColor = FLinearColor::Green;
	UPROPERTY(EditAnywhere, Category="Boss|AttackRange") FLinearColor AttackingColor = FLinearColor::Red;
	UPROPERTY(Transient, VisibleInstanceOnly, BlueprintReadOnly, AdvancedDisplay, Category="Boss|Diagnostics") int32 RangeRebuildCount = 0;
	UFUNCTION(BlueprintPure, Category="Boss|AttackRange") float GetAttackRange() const;
	UFUNCTION(BlueprintPure, Category="Boss|WalkRange") float GetWalkRange() const;
	UFUNCTION(BlueprintPure, Category="Boss|AttackRange") bool IsTargetInRange() const;
	UFUNCTION(BlueprintPure, Category="Boss|AttackRange") FLinearColor GetRangeColor() const;
protected:
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void OnUnregister() override;
private:
	void ClearRangeLines();
	TWeakObjectPtr<ULineBatchComponent> RangeLineBatcher;
	FVector LastCenter = FVector::ZeroVector;
	float LastAttackRadius = -1.f;
	float LastWalkRadius = -1.f;
	float LastThickness = -1.f;
	FLinearColor LastAttackColor;
	FLinearColor LastWalkColor;
};
