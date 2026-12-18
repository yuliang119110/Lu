#include "LudingComradeActor.h"
#include "BridgeCrawlMesh.h"
#include "BridgeCompanionDeck.h"
#include "LudingHeroPawn.h"
#include "LudingEnemyActor.h"
#include "LudingProjectileActor.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Animation/AnimSequence.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"
#include "EngineUtils.h"

ALudingComradeActor::ALudingComradeActor()
{
	PrimaryActorTick.bCanEverTick = true;

	RootPivot = CreateDefaultSubobject<USceneComponent>(TEXT("RootPivot"));
	SetRootComponent(RootPivot);

	SoldierMesh = CreateDefaultSubobject<UBridgeCrawlMesh>(TEXT("SoldierMesh"));
	SoldierMesh->SetupAttachment(RootPivot);
	SoldierMesh->AddTickPrerequisiteActor(this);
	SoldierMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SoldierMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

	RifleMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RifleMesh"));
	RifleMesh->SetupAttachment(SoldierMesh);
	RifleMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	SupplyPackMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SupplyPackMesh"));
	SupplyPackMesh->SetupAttachment(RootPivot);
	SupplyPackMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SupplyPackMesh->SetVisibility(false);
}

void ALudingComradeActor::ConfigureComrade(const FString& InName, int32 InChainIdx, float InStartXCm, bool bInIsCommander, bool bInIsCoverRifleman, bool bInIsGapVanguard)
{
	ComradeName = InName;
	InitialChainIndex = FMath::Clamp(InChainIdx, 0, 8);
	ChainIndex = InitialChainIndex;
	StartXCm = InStartXCm;
	bIsCommander = bInIsCommander;
	bIsCoverRifleman = bInIsCoverRifleman;
	bIsGapVanguard = bInIsGapVanguard;
	// SpawnActor 已经触发过 BeginPlay，此时才拿到本人的起点和角色。
	if (HasActorBegunPlay()) ResetComrade();
}

void ALudingComradeActor::BeginPlay()
{
	Super::BeginPlay();

	AnimCrawl  = Cast<UAnimSequence>(StaticLoadObject(UAnimSequence::StaticClass(), nullptr, TEXT("/Game/Art/Characters/Anim_BridgeCrawl.Anim_BridgeCrawl")));
	AnimCover  = Cast<UAnimSequence>(StaticLoadObject(UAnimSequence::StaticClass(), nullptr, TEXT("/Game/Art/Characters/Anim_CoverRifle.Anim_CoverRifle")));
	AnimHitGap = Cast<UAnimSequence>(StaticLoadObject(UAnimSequence::StaticClass(), nullptr, TEXT("/Game/Art/Characters/Anim_HitGap.Anim_HitGap")));
	AnimDeck   = LoadObject<UAnimSequence>(nullptr,TEXT("/Game/Art/Characters/Anim_BridgeDeck.Anim_BridgeDeck"));

	VOFollow = Cast<USoundWave>(StaticLoadObject(USoundWave::StaticClass(), nullptr, TEXT("/Game/Audio/VO_CommanderFollow.VO_CommanderFollow")));
	VOCover  = Cast<USoundWave>(StaticLoadObject(USoundWave::StaticClass(), nullptr, TEXT("/Game/Audio/VO_ComradeCover.VO_ComradeCover")));
	VOGap    = Cast<USoundWave>(StaticLoadObject(USoundWave::StaticClass(), nullptr, TEXT("/Game/Audio/VO_ComradeGapWarn.VO_ComradeGapWarn")));
	VOCharge = Cast<USoundWave>(StaticLoadObject(USoundWave::StaticClass(), nullptr, TEXT("/Game/Audio/VO_ComradeCharge.VO_ComradeCharge")));

	if (USkeletalMesh* SK = Cast<USkeletalMesh>(StaticLoadObject(USkeletalMesh::StaticClass(), nullptr, TEXT("/Game/Art/Characters/SK_RedArmySoldier.SK_RedArmySoldier"))))
	{
		SoldierMesh->SetSkeletalMeshAsset(SK);
		CastChecked<UBridgeCrawlMesh>(SoldierMesh)->CacheContacts(AnimCrawl,nullptr,nullptr,AnimDeck);
		SoldierMesh->SetRelativeLocation(FVector(24.0f, 0.0f, -2.0f));
		SoldierMesh->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
		SetAnimLoop(AnimCrawl, true);
	}

	if (UStaticMesh* Rifle = Cast<UStaticMesh>(StaticLoadObject(UStaticMesh::StaticClass(), nullptr, TEXT("/Game/Art/Props/SM_Hanyang88.SM_Hanyang88"))))
	{
		RifleMesh->SetStaticMesh(Rifle);
		RifleMesh->AttachToComponent(SoldierMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("spine_03"));
		RifleMesh->SetRelativeLocation(FVector(-12.0f, 16.0f, 8.0f));
		RifleMesh->SetRelativeRotation(FRotator(32.0f, 90.0f, 0.0f));
	}

	SupplyPackMesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,
		TEXT("/Game/Art/BridgeHands/SM_BridgeSupplies.SM_BridgeSupplies")));

	ResetComrade();
}

void ALudingComradeActor::ResetComrade()
{
	ChainIndex = InitialChainIndex;
	CycleBaseXCm = StartXCm + (bIsCommander ? 0.f : FMath::FRandRange(0.f, 66.f));
	HandPath.Reset(CycleBaseXCm-FBridgeCompanionDeck::Pivot,ChainIndex);
	bOrderedAtGap=false;
	AheadOnDeck.Reset();
	CastChecked<UBridgeCrawlMesh>(SoldierMesh)->SetDeckPose(false,0.f,0.f,0.f,FVector::ZeroVector);
	SoldierMesh->SetRelativeRotation(FRotator(0,-90,0));
	bPlayedIntroVO = false;
	bTriggeredAutoCover = false;
	bTriggeredGapEvent = false;
	bSupplyAvailable = false;
	SupplyPackMesh->SetVisibility(false);
	SoldierMesh->SetVisibility(true, true);
	SoldierMesh->SetRelativeLocation(FVector(24.f,0,-2.f));
	CurrentAnim = nullptr;

	if (bIsCommander)
	{
		State = EComradeState::IntroSignaling;
		StateTimer = 4.2f;
		SetAnimLoop(AnimCrawl, true);
	}
	else
	{
		State = EComradeState::CrawlingForward;
		SetAnimLoop(AnimCrawl, true);
	}
}

void ALudingComradeActor::SetAnimLoop(UAnimSequence* NewAnim, bool bLoop)
{
	if (!SoldierMesh || !NewAnim || CurrentAnim == NewAnim)
	{
		return;
	}
	CastChecked<UBridgeCrawlMesh>(SoldierMesh)->SetCrawlTargets(nullptr);
	CurrentAnim = NewAnim;
	SoldierMesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	SoldierMesh->PlayAnimation(NewAnim, bLoop);
	SoldierMesh->SetPlayRate(1.0f);
}

void ALudingComradeActor::TriggerCoverFireOrder()
{
	if (State == EComradeState::GapHitStruggle || !bIsCoverRifleman)
	{
		return;
	}
	State = EComradeState::KneelingCoverFire;
	StateTimer = 5.5f;
	SetAnimLoop(AnimCover ? AnimCover : AnimCrawl, false);
	if (VOCover)
	{
		UGameplayStatics::PlaySoundAtLocation(this, VOCover, GetActorLocation(), 1.15f);
	}

	// 压制东桥头最近的一座活跃机枪火力点 6 秒，并打出友军掩护曳光弹！
	for (TActorIterator<ALudingEnemyActor> It(GetWorld()); It; ++It)
	{
		ALudingEnemyActor* Enemy = *It;
		if (Enemy && Enemy->IsAlive() && Enemy->GetRole() == ELudingEnemyRole::MachineGunner)
		{
			Enemy->SuppressFromComradeFire(6.2f);
			if (ALudingTracerActor* T = GetWorld()->SpawnActor<ALudingTracerActor>(GetActorLocation() + FVector(45.0f, 0.0f, 75.0f), FRotator::ZeroRotator))
			{
				T->InitTracer(GetActorLocation() + FVector(45.0f, 0.0f, 75.0f), Enemy->GetActorLocation() + FVector(0, 0, 95.0f), FLinearColor(0.35f, 0.95f, 1.0f), 18000.0f, true);
			}
			break;
		}
	}
}

void ALudingComradeActor::ConsumeDroppedSupply()
{
	bSupplyAvailable = false;
	SupplyPackMesh->SetVisibility(false);
}

void ALudingComradeActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	ALudingHeroPawn* Hero = Cast<ALudingHeroPawn>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Hero || Hero->IsPlayerDead() || Hero->IsGameFinished())
	{
		return;
	}

	const float HeroX = Hero->GetActorLocation().X;

	// 镜头和无碰撞队友重叠时仅隐藏人物，保持补给物独立可见。
	const FVector ToEye = Hero->GetActorLocation() + FVector(12,0,0) - SoldierMesh->GetComponentLocation();
	const bool bOverlap = FMath::Abs(ToEye.Y) < 49.f && ToEye.X > -125.f && ToEye.X < 105.f;
	if (SoldierMesh->IsVisible() == bOverlap)
		SoldierMesh->SetVisibility(!bOverlap, true);

	if (State == EComradeState::IntroSignaling)
	{
		if (!bPlayedIntroVO && VOFollow)
		{
			bPlayedIntroVO = true;
			UGameplayStatics::PlaySoundAtLocation(this, VOFollow, GetActorLocation(), 1.15f);
		}
		StateTimer -= DeltaTime;
		// Share the same planted hold as the rest of the group, including
		// the opening pause. A standing gesture has no support on the links.
		UpdateSupportedCrawl(DeltaTime);
		if (StateTimer <= 0.0f || HeroX > 392.0f)
		{
			State = EComradeState::CrawlingForward;
			SetAnimLoop(AnimCrawl, true);
		}
		return;
	}

	if (State == EComradeState::KneelingCoverFire)
	{
		StateTimer -= DeltaTime;
		if (StateTimer <= 0.0f)
		{
			State = EComradeState::CrawlingForward;
			SetAnimLoop(AnimCrawl, true);
		}
		return;
	}

	if (State == EComradeState::GapHitStruggle)
	{
		// 先锋侧身让开六号索。仅平移身体，根组件上的补给留在原处。
		const float Clearance = FMath::SmoothStep(6050.f,6270.f,HeroX);
		SoldierMesh->SetRelativeLocation(FVector(24.f,70.f*Clearance,-2.f-10.f*Clearance));
		return;
	}

	if (State == EComradeState::ChargingPlanks)
	{
		UpdateDeckStride(DeltaTime);
		return;
	}

	// 正常匍匐伴随推进：与主角推进速度动态呼应（不会把玩家远远甩丢，也不会挡在玩家同一根铁索上）
	const float DesiredLead = bIsCommander ? 480.f : bIsGapVanguard ? 620.f :
		ChainIndex==2 ? 780.f : ChainIndex==7 ? 595.f : 320.f;
	const float CurX = CycleBaseXCm;
	// 匹配玩家节奏，领先时停下等候，避免在断口从玩家背后瞬移。
	const float Error = HeroX + DesiredLead - CurX;
	const float CrawlSpeed = FMath::Clamp(.88f * Error, 0.f, 308.f);
	// Keep the actual order in which each pair passed the gap. A delayed
	// companion can fall in behind instead of running through a neighbour.
	if (!bOrderedAtGap && CurX>=FBridgeTraverse::PastGap)
	{
		bOrderedAtGap=true;
		for (TActorIterator<ALudingComradeActor> It(GetWorld()); It; ++It)
		{
			if (*It==this || It->bIsGapVanguard || (It->ChainIndex<4)!=(ChainIndex<4)) continue;
			if (It->CycleBaseXCm>CurX || (It->CycleBaseXCm==CurX && It->ChainIndex<ChainIndex))
				AheadOnDeck=*It;
			break;
		}
	}
	if (CurX >= FBridgeTraverse::Board+FBridgeCompanionDeck::Pivot && AnimDeck)
	{
		State = EComradeState::ChargingPlanks;
		SetAnimLoop(AnimDeck,true);
		SoldierMesh->SetPlayRate(0.f);
		UpdateDeckStride(DeltaTime);
		if (bIsCommander && VOCharge)
		{
			UGameplayStatics::PlaySoundAtLocation(this, VOCharge, GetActorLocation(), 1.15f);
		}
		return;
	}

	// 左翼步枪手在 24m 自动跪索射击掩护一次
	if (bIsCoverRifleman && !bTriggeredAutoCover && HeroX >= 1800.0f)
	{
		bTriggeredAutoCover = true;
		TriggerCoverFireOrder();
		return;
	}

	// 断口先锋抵达 64.8m 触发断口惊险预警 + 留下战术补给包（+1 手榴弹 +1 绷带）
	if (bIsGapVanguard && !bTriggeredGapEvent && CurX >= 6480.0f)
	{
		bTriggeredGapEvent = true;
		SetActorLocation(FVector(CurX, FLudingChainMath::GetChainYCm(ChainIndex), FLudingChainMath::GetBaseCatenaryZCm(CurX)));
		State = EComradeState::GapHitStruggle;
		SetAnimLoop(AnimHitGap ? AnimHitGap : AnimCrawl, false);
		if (VOGap)
		{
			UGameplayStatics::PlaySoundAtLocation(this, VOGap, GetActorLocation(), 1.25f);
		}
		bSupplyAvailable = true;
		SupplyDropLocation = FVector(6420.0f, FLudingChainMath::GetChainYCm(ChainIndex), FLudingChainMath::GetBaseCatenaryZCm(6420.0f) + 12.4f);
		SupplyPackMesh->SetWorldLocationAndRotation(SupplyDropLocation,FRotator(FLudingChainMath::GetSlopePitchDeg(6420.f),0,0));
		SupplyPackMesh->SetVisibility(true);
		Hero->NotifyTacticalToast(TEXT("【先锋战友】『前面四、五号索断了！走两边，我把补给留在六号索了！』"), FLinearColor(1.0f, 0.76f, 0.22f));
		return;
	}

	CycleBaseXCm=FBridgeCompanionDeck::Advance(CurX,
		FMath::Min(DeckLimit(),FBridgeTraverse::Board)+FBridgeCompanionDeck::Pivot,CrawlSpeed,DeltaTime);
	UpdateSupportedCrawl(DeltaTime);
}

void ALudingComradeActor::UpdateSupportedCrawl(float DeltaTime)
{
	const float ExactX = CycleBaseXCm;
	// The comrade pivot is 40 cm ahead of the player pivot for this clip.
	const float BodyX=ExactX-FBridgeCompanionDeck::Pivot;
	HandPath.Tick(BodyX,ChainIndex,false,DeltaTime);
	if (SoldierMesh && AnimCrawl)
	{
		SoldierMesh->SetPlayRate(0.0f);
		const float Settle = FMath::Clamp(HandPath.GaitDistance()-BodyX,-16.5f,16.5f);
		SoldierMesh->SetRelativeLocation(FVector(24.f+Settle,0,-2.f+FBridgeHandPath::BodyRise(BodyX)));
		auto* Body=CastChecked<UBridgeCrawlMesh>(SoldierMesh);
		Body->SetCrawlTargets(&HandPath,ChainIndex);
		const FVector Origin=SoldierMesh->GetRelativeRotation().UnrotateVector(FVector(-64.f-Settle,0,2));
		Body->SetDeckPose(false,FBridgeTraverse::Rise(BodyX),0.f,DeltaTime,Origin);
		SoldierMesh->SetPosition(HandPath.GaitPhase()*AnimCrawl->GetPlayLength(), false);
	}

	const float ExactY = FLudingChainMath::GetChainYCm(ChainIndex);
	const float ExactZ = FLudingChainMath::GetBaseCatenaryZCm(ExactX);
	SetActorLocation(FVector(ExactX, ExactY, ExactZ));
	SetActorRotation(FRotator(FLudingChainMath::GetSlopePitchDeg(ExactX), 0.0f, 0.0f));
}

float ALudingComradeActor::DeckLimit() const
{
	if (const ALudingComradeActor* Leader=AheadOnDeck.Get())
		return FBridgeCompanionDeck::Limit(ChainIndex,Leader->CycleBaseXCm-FBridgeCompanionDeck::Pivot);
	return FBridgeCompanionDeck::Stop(ChainIndex);
}

void ALudingComradeActor::UpdateDeckStride(float DeltaTime)
{
	using Deck=FBridgeCompanionDeck;
	const float Prev=CycleBaseXCm-Deck::Pivot;
	const float X=Deck::Advance(Prev,DeckLimit(),260.f,DeltaTime);
	const float Rail=FLudingChainMath::GetChainYCm(ChainIndex);
	const float Y=Deck::Side(ChainIndex,Rail,X);
	// Turn in slightly on the last steps, while the feet are still moving.
	const bool bFollowing=AheadOnDeck.IsValid();
	const float End=Deck::Stop(ChainIndex)-(bFollowing ? Deck::Separation : 0.f);
	const float Turn=(ChainIndex<4 ? 1.f : -1.f)*(bFollowing ? 17.f : 7.f);
	const float Heading=Deck::Heading(ChainIndex,Rail,X)+Turn*FMath::SmoothStep(End-113.f,End-12.f,X);
	const float Travel=FVector2D(X-Prev,Y-Deck::Side(ChainIndex,Rail,Prev)).Size();
	CycleBaseXCm=X+Deck::Pivot;
	SetActorLocationAndRotation(FVector(CycleBaseXCm,Y,FLudingChainMath::GetBaseCatenaryZCm(CycleBaseXCm)),
		FRotator(FLudingChainMath::GetSlopePitchDeg(CycleBaseXCm),0,0));
	SoldierMesh->SetRelativeLocationAndRotation(FVector(-Deck::Pivot,0,FBridgeHandPath::BoardTop+.08f),
		FRotator(0,Heading-90.f,0));
	CastChecked<UBridgeCrawlMesh>(SoldierMesh)->SetDeckPose(true,1.f,Travel,DeltaTime,FVector::ZeroVector);
}
