#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LudingTypes.h"
#include "BridgeHandPath.h"
#include "LudingComradeActor.generated.h"

class USkeletalMeshComponent;
class UStaticMeshComponent;
class UAnimSequence;
class USoundWave;
class ALudingHeroPawn;

UENUM()
enum class EComradeState : uint8
{
	IntroSignaling,
	CrawlingForward,
	KneelingCoverFire,
	GapHitStruggle,
	ChargingPlanks
};

UCLASS()
class LUDINGBRIDGE1935_API ALudingComradeActor : public AActor
{
	GENERATED_BODY()

public:
	ALudingComradeActor();

	void ConfigureComrade(const FString& InName, int32 InChainIdx, float InStartXCm, bool bInIsCommander, bool bInIsCoverRifleman, bool bInIsGapVanguard);
	void ResetComrade();
	void TriggerCoverFireOrder();

	bool HasDroppedSupplyAtGap() const { return bSupplyAvailable; }
	FVector GetSupplyWorldLocation() const { return SupplyDropLocation; }
	void ConsumeDroppedSupply();

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

private:
	void SetAnimLoop(UAnimSequence* NewAnim, bool bLoop = true);

	UPROPERTY()
	USceneComponent* RootPivot;

	UPROPERTY()
	USkeletalMeshComponent* SoldierMesh;

	UPROPERTY()
	UStaticMeshComponent* RifleMesh;

	UPROPERTY()
	UStaticMeshComponent* SupplyPackMesh;

	void UpdateSupportedCrawl(float DeltaTime);
	void UpdateDeckStride(float DeltaTime);
	float DeckLimit() const;
	TWeakObjectPtr<ALudingComradeActor> AheadOnDeck;
	bool bOrderedAtGap = false;

	UPROPERTY()
	UAnimSequence* AnimCrawl;

	UPROPERTY()
	UAnimSequence* AnimCover;

	UPROPERTY()
	UAnimSequence* AnimHitGap;

	UPROPERTY()
	UAnimSequence* AnimDeck;

	UPROPERTY()
	UAnimSequence* CurrentAnim;

	UPROPERTY()
	USoundWave* VOFollow;

	UPROPERTY()
	USoundWave* VOCover;

	UPROPERTY()
	USoundWave* VOGap;

	UPROPERTY()
	USoundWave* VOCharge;

	FString ComradeName = TEXT("突击队员");
	int32 ChainIndex = 1;
	int32 InitialChainIndex = 1;
	float StartXCm = 220.0f;
	float CycleBaseXCm = 220.0f;
	FBridgeHandPath HandPath;
	float StateTimer = 0.0f;

	bool bIsCommander = false;
	bool bIsCoverRifleman = false;
	bool bIsGapVanguard = false;
	bool bPlayedIntroVO = false;
	bool bTriggeredAutoCover = false;
	bool bTriggeredGapEvent = false;
	bool bSupplyAvailable = false;
	FVector SupplyDropLocation = FVector::ZeroVector;

	EComradeState State = EComradeState::CrawlingForward;
};
