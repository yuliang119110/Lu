#include "LudingHeroPawn.h"
#include "BridgeCrawlMesh.h"
#include "LudingEnemyActor.h"
#include "LudingComradeActor.h"
#include "LudingProjectileActor.h"
#include "LudingHUD.h"
#include "Camera/CameraComponent.h"
#include "EnhancedInputComponent.h"
#include "InputAction.h"
#include "HeadMountedDisplayFunctionLibrary.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/AudioComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "BridgeCoalBeds.h"
#include "Components/InputComponent.h"
#include "GameFramework/PlayerController.h"
#include "Engine/GameViewportClient.h"
#include "UnrealClient.h"
#include "Animation/AnimSequence.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Sound/SoundWave.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "EngineUtils.h"
#include "UObject/ConstructorHelpers.h"

ALudingHeroPawn::ALudingHeroPawn()
{
	PrimaryActorTick.bCanEverTick = true;
	AutoPossessPlayer = EAutoReceiveInput::Player0;

	RootPivot = CreateDefaultSubobject<USceneComponent>(TEXT("RootPivot"));
	SetRootComponent(RootPivot);

	PlayerCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("PlayerCamera"));
	TrackingOrigin = CreateDefaultSubobject<USceneComponent>(TEXT("TrackingOrigin"));
	TrackingOrigin->SetupAttachment(RootPivot);
	PlayerCamera->SetupAttachment(TrackingOrigin);
	PlayerCamera->bLockToHmd = false;
	PlayerCamera->SetRelativeLocation(FVector(12.0f, 0.0f, 23.0f));
	PlayerCamera->bUsePawnControlRotation = false;
	PlayerCamera->FieldOfView = 92.0f;

	LeftGrip = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("LeftGrip"));
	RightGrip = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("RightGrip"));
	for (USkeletalMeshComponent* Grip : {LeftGrip, RightGrip})
	{
		Grip->SetupAttachment(RootPivot);
		// Consume this frame's morph weights after the pawn has placed the
		// wrists. A one-frame delay opens a gap between the roll and cloth.
		Grip->AddTickPrerequisiteActor(this);
		Grip->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		Grip->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Grip->SetCastShadow(false);
		Grip->SetVisibility(false);
	}

	TPBodyMesh = CreateDefaultSubobject<UBridgeCrawlMesh>(TEXT("TPBodyMesh"));
	TPBodyMesh->SetupAttachment(RootPivot);
	TPBodyGauze = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("TPBodyGauze"));
	TPBodyGauze->SetupAttachment(TPBodyMesh);
	TPBodyGauze->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	TPBodyGauze->SetVisibility(false);
	TPBodyGauze->SetCastShadow(false);
	TPBodyGauze->bUseAttachParentBound=true;
	TPBodyGauze->AddTickPrerequisiteComponent(TPBodyMesh);
	TPBodyMesh->AddTickPrerequisiteActor(this);
	TPBodyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	TPBodyMesh->SetVisibility(false);
	TPBodyMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

	// 第一人称真手紧握驳壳枪骨骼组件（直接挂在相机下跟随瞄准，五指握木柄+食指搭扳机，彻底告别“悬空孤枪”！）
	FPArmsGunMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("FPArmsGunMesh"));
	FPArmsGunMesh->SetupAttachment(PlayerCamera);
	FPArmsGunMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FPArmsGunMesh->SetCastShadow(false);
	FPArmsGunMesh->SetVisibility(false);
	FPArmsGunMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

	ViewModelC96Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ViewModelC96Mesh"));
	ViewModelC96Mesh->SetupAttachment(PlayerCamera);
	ViewModelC96Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ViewModelC96Mesh->SetCastShadow(false);
	ViewModelC96Mesh->SetVisibility(false);

	ThirdPersonC96Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ThirdPersonC96Mesh"));
	ThirdPersonC96Mesh->SetupAttachment(TPBodyMesh);
	ThirdPersonC96Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	MuzzleFlashLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("MuzzleFlashLight"));
	MuzzleFlashLight->SetupAttachment(PlayerCamera);
	MuzzleFlashLight->SetRelativeLocation(FVector(58.0f, 14.0f, -8.0f));
	MuzzleFlashLight->SetIntensity(0.0f);
	MuzzleFlashLight->SetLightColor(FLinearColor(1.0f, 0.72f, 0.28f));
	MuzzleFlashLight->SetAttenuationRadius(520.0f);
	MuzzleFlashLight->SetCastShadows(false);

	AmbientStormAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("AmbientStormAudio"));
	AmbientStormAudio->SetupAttachment(RootPivot);
	AmbientStormAudio->bAutoActivate = false;

	// These instances move every frame. No hierarchy rebuild or parent-relative
	// drift when crawling or changing lanes. Each group shares one draw mesh.
	auto WeatherGroup=[this](const FName Name, const TCHAR* Mesh, const TCHAR* Material)
	{
		auto* C=CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
		C->SetupAttachment(RootPivot);
		C->SetAbsolute(true,true,true);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetGenerateOverlapEvents(false);
		C->SetCanEverAffectNavigation(false);
		C->SetCastShadow(false);
		C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,Mesh));
		C->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,Material));
		return C;
	};
	RainStreakISM=WeatherGroup(TEXT("RainStreaks"),TEXT("/Game/Art/Gorge/SM_Raindrop.SM_Raindrop"),TEXT("/Game/Art/Gorge/M_Drops.M_Drops"));
	FirePlumeISM=WeatherGroup(TEXT("BurningTimber"),TEXT("/Game/Art/Gorge/SM_FlameRibbon.SM_FlameRibbon"),TEXT("/Game/Art/Gorge/M_Blaze.M_Blaze"));
	BlackSmokeISM=WeatherGroup(TEXT("Smoke"),TEXT("/Engine/BasicShapes/Plane.Plane"),TEXT("/Game/Art/Gorge/M_Plume.M_Plume"));
	EmberSparkISM=WeatherGroup(TEXT("Sparks"),TEXT("/Game/Art/Gorge/SM_Spark.SM_Spark"),TEXT("/Game/Art/Gorge/M_Sparks.M_Sparks"));
}

void ALudingHeroPawn::BeginPlay()
{
	Super::BeginPlay();

	// 屏蔽编辑器流送/天光捕获提示文字，保持战场画面纯净沉浸
	UKismetSystemLibrary::ExecuteConsoleCommand(this, TEXT("DISABLEALLSCREENMESSAGES"));

	AnimCrawl        = Cast<UAnimSequence>(StaticLoadObject(UAnimSequence::StaticClass(), nullptr, TEXT("/Game/Art/Characters/Anim_BridgeCrawl.Anim_BridgeCrawl")));
	AnimLowHang = LoadObject<UAnimSequence>(nullptr,TEXT("/Game/Art/Characters/Anim_BridgeBrace.Anim_BridgeBrace"));
	AnimPistolDraw   = Cast<UAnimSequence>(StaticLoadObject(UAnimSequence::StaticClass(), nullptr, TEXT("/Game/Art/Characters/Anim_PistolDraw.Anim_PistolDraw")));
	AnimPistolAim    = Cast<UAnimSequence>(StaticLoadObject(UAnimSequence::StaticClass(), nullptr, TEXT("/Game/Art/Characters/Anim_PistolAim.Anim_PistolAim")));
	AnimPistolFire   = Cast<UAnimSequence>(StaticLoadObject(UAnimSequence::StaticClass(), nullptr, TEXT("/Game/Art/Characters/Anim_PistolFire.Anim_PistolFire")));
	AnimGrenadeThrow = Cast<UAnimSequence>(StaticLoadObject(UAnimSequence::StaticClass(), nullptr, TEXT("/Game/Art/Characters/Anim_GrenadeThrow.Anim_GrenadeThrow")));
	AnimStandPistol  = Cast<UAnimSequence>(StaticLoadObject(UAnimSequence::StaticClass(), nullptr, TEXT("/Game/Art/Characters/Anim_StandCrouchPistol.Anim_StandCrouchPistol")));
	AnimSprint       = Cast<UAnimSequence>(StaticLoadObject(UAnimSequence::StaticClass(), nullptr, TEXT("/Game/Art/Characters/Anim_Sprint.Anim_Sprint")));

	SFXChainGrab = Cast<USoundWave>(StaticLoadObject(USoundWave::StaticClass(), nullptr, TEXT("/Game/Audio/SFX_ChainGrab.SFX_ChainGrab")));
	SFXC96Fire   = Cast<USoundWave>(StaticLoadObject(USoundWave::StaticClass(), nullptr, TEXT("/Game/Audio/SFX_MauserC96Fire.SFX_MauserC96Fire")));
	SFXHeartbeat = Cast<USoundWave>(StaticLoadObject(USoundWave::StaticClass(), nullptr, TEXT("/Game/Audio/SFX_HeartbeatLowHP.SFX_HeartbeatLowHP")));
	SFXRicochet  = Cast<USoundWave>(StaticLoadObject(USoundWave::StaticClass(), nullptr, TEXT("/Game/Audio/SFX_ChainRicochet.SFX_ChainRicochet")));

	if (USoundWave* StormLoop = Cast<USoundWave>(StaticLoadObject(USoundWave::StaticClass(), nullptr, TEXT("/Game/Audio/SFX_RiverStormLoop.SFX_RiverStormLoop"))))
	{
		StormLoop->bLooping = true;
		AmbientStormAudio->SetSound(StormLoop);
		AmbientStormAudio->SetVolumeMultiplier(0.75f);
		AmbientStormAudio->Play();
	}

	ClaspL = LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Art/BridgeHands/SK_ClaspL.SK_ClaspL"));
	ClaspR = LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Art/BridgeHands/SK_ClaspR.SK_ClaspR"));
	DressingL = LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Art/BridgeHands/SK_BandageL.SK_BandageL"));
	DressingR = LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Art/BridgeHands/SK_BandageR.SK_BandageR"));
	PlantL = LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Art/BridgeHands/SK_BridgePlantL.SK_BridgePlantL"));
	PlantR = LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Art/BridgeHands/SK_BridgePlantR.SK_BridgePlantR"));
	InsideElbow = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/BridgeHands/M_InsideElbow.M_InsideElbow"));
	LeftGrip->SetSkeletalMeshAsset(ClaspL);
	RightGrip->SetSkeletalMeshAsset(ClaspR);
	PlayerCamera->PostProcessSettings.bOverride_MotionBlurAmount = true;
	PlayerCamera->PostProcessSettings.MotionBlurAmount = .05f;
	FPArmsGunMesh->SetSkeletalMeshAsset(LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Art/BridgeHands/SK_BridgeHeld.SK_BridgeHeld")));
	if (USkeletalMesh* TPSK = Cast<USkeletalMesh>(StaticLoadObject(USkeletalMesh::StaticClass(), nullptr, TEXT("/Game/Art/Characters/SK_RedArmySoldier.SK_RedArmySoldier"))))
	{
		TPBodyMesh->SetSkeletalMeshAsset(TPSK);
		TPBodyGauze->SetSkeletalMeshAsset(LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Art/BridgeHands/SK_BridgeGauze.SK_BridgeGauze")));
		auto* Dressing=LoadObject<UAnimSequence>(nullptr,TEXT("/Game/Art/Characters/Anim_BridgeDress.Anim_BridgeDress"));
		AnimDeck=LoadObject<UAnimSequence>(nullptr,TEXT("/Game/Art/Characters/Anim_BridgeDeck.Anim_BridgeDeck"));
		auto* Jump=LoadObject<UAnimSequence>(nullptr,TEXT("/Game/Art/Characters/Anim_BridgeJump.Anim_BridgeJump"));
		CastChecked<UBridgeCrawlMesh>(TPBodyMesh)->CacheContacts(AnimCrawl,AnimLowHang,Dressing,AnimDeck,Jump);
		TPBodyMesh->SetRelativeLocation(FVector(28.0f, 0.0f, -2.0f));
		TPBodyMesh->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
	}

	SetBodyAnim(AnimCrawl, true);

	if (UStaticMesh* C96SM = Cast<UStaticMesh>(StaticLoadObject(UStaticMesh::StaticClass(), nullptr, TEXT("/Game/Art/Props/SM_MauserC96.SM_MauserC96"))))
	{
		ViewModelC96Mesh->SetStaticMesh(C96SM);
		ThirdPersonC96Mesh->SetStaticMesh(C96SM);
		if (UMaterialInterface* C96Mat = Cast<UMaterialInterface>(StaticLoadObject(UMaterialInterface::StaticClass(), nullptr, TEXT("/Game/Materials/MI_MauserC96.MI_MauserC96"))))
		{
			ViewModelC96Mesh->SetMaterial(0, C96Mat);
			ThirdPersonC96Mesh->SetMaterial(0, C96Mat);
		}
		// 平时收在腰间皮套（pelvis 右侧），彻底杜绝攀爬时手枪穿入铁环！拔枪时再切到 R_Hand！
		ThirdPersonC96Mesh->AttachToComponent(TPBodyMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("pelvis"));
		ThirdPersonC96Mesh->SetRelativeLocation(FVector(16.0f, -6.0f, 4.0f));
		ThirdPersonC96Mesh->SetRelativeRotation(FRotator(-75.0f, 0.0f, 0.0f));
	}

	constexpr int32 Drops=215;
	WeatherTransforms.Reserve(Drops);
	RainOffsets.Reserve(Drops);
	for (int32 I=0;I<Drops;++I)
	{
		const float X=WeatherRandom.FRandRange(-680.f,1530.f);
		const float Y=WeatherRandom.FRandRange(-830.f,830.f);
		RainOffsets.Emplace(X,Y,WeatherRandom.FRandRange(-340.f,750.f));
	}

	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		FInputModeGameOnly GameModeInput;
		PC->SetInputMode(GameModeInput);
		PC->bShowMouseCursor = false;
	}

	ActionRetryOrRestart(true);

}

void ALudingHeroPawn::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	// 键鼠与 XR 共用动作入口。
	PlayerInputComponent->BindKey(EKeys::Q, IE_Pressed, this, &ALudingHeroPawn::InputPullLeftHand);
	PlayerInputComponent->BindKey(EKeys::E, IE_Pressed, this, &ALudingHeroPawn::InputPullRightHand);
	PlayerInputComponent->BindKey(EKeys::A, IE_Pressed, this, &ALudingHeroPawn::InputHopLeft);
	PlayerInputComponent->BindKey(EKeys::Left, IE_Pressed, this, &ALudingHeroPawn::InputHopLeft);
	PlayerInputComponent->BindKey(EKeys::D, IE_Pressed, this, &ALudingHeroPawn::InputHopRight);
	PlayerInputComponent->BindKey(EKeys::Right, IE_Pressed, this, &ALudingHeroPawn::InputHopRight);

	PlayerInputComponent->BindKey(EKeys::F, IE_Pressed, this, &ALudingHeroPawn::ActionToggleWeapon);
	PlayerInputComponent->BindKey(EKeys::Two, IE_Pressed, this, &ALudingHeroPawn::ActionToggleWeapon);
	PlayerInputComponent->BindKey(EKeys::RightMouseButton, IE_Pressed, this, &ALudingHeroPawn::InputAimPressed);
	PlayerInputComponent->BindKey(EKeys::RightMouseButton, IE_Released, this, &ALudingHeroPawn::InputAimReleased);
	PlayerInputComponent->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &ALudingHeroPawn::ActionFireWeapon);

	PlayerInputComponent->BindKey(EKeys::R, IE_Pressed, this, &ALudingHeroPawn::InputReload);
	PlayerInputComponent->BindKey(EKeys::G, IE_Pressed, this, &ALudingHeroPawn::ActionThrowGrenade);
	PlayerInputComponent->BindKey(EKeys::H, IE_Pressed, this, &ALudingHeroPawn::ActionUseBandage);
	PlayerInputComponent->BindKey(EKeys::T, IE_Pressed, this, &ALudingHeroPawn::ActionCallComradeCover);
	PlayerInputComponent->BindKey(EKeys::V, IE_Pressed, this, &ALudingHeroPawn::ActionToggleViewMode);
	PlayerInputComponent->BindKey(EKeys::SpaceBar, IE_Pressed, this, &ALudingHeroPawn::InputLungeOrJump);

	PlayerInputComponent->BindKey(EKeys::C, IE_Pressed, this, &ALudingHeroPawn::InputLowHangPressed);
	PlayerInputComponent->BindKey(EKeys::C, IE_Released, this, &ALudingHeroPawn::InputLowHangReleased).bExecuteWhenPaused=true;
	PlayerInputComponent->BindKey(EKeys::LeftControl, IE_Pressed, this, &ALudingHeroPawn::InputLowHangPressed);
	PlayerInputComponent->BindKey(EKeys::LeftControl, IE_Released, this, &ALudingHeroPawn::InputLowHangReleased).bExecuteWhenPaused=true;

	PlayerInputComponent->BindKey(EKeys::P, IE_Pressed, this, &ALudingHeroPawn::ToggleGuide).bExecuteWhenPaused=true;
	PlayerInputComponent->BindKey(EKeys::Enter, IE_Pressed, this, &ALudingHeroPawn::InputRetryCheckpoint).bExecuteWhenPaused=true;
	PlayerInputComponent->BindKey(EKeys::Zero, IE_Pressed, this, &ALudingHeroPawn::InputFullRestart);
	PlayerInputComponent->BindKey(EKeys::M, IE_Pressed, this, &ALudingHeroPawn::InputToggleBattleMap).bExecuteWhenPaused=true;
	PlayerInputComponent->BindKey(EKeys::G, IE_Pressed, this, &ALudingHeroPawn::InputToggleMenuGuide).bExecuteWhenPaused=true;
	PlayerInputComponent->BindKey(EKeys::Gamepad_FaceButton_Bottom, IE_Pressed, this, &ALudingHeroPawn::InputRetryCheckpoint).bExecuteWhenPaused=true;
	PlayerInputComponent->BindKey(EKeys::Gamepad_FaceButton_Left, IE_Pressed, this, &ALudingHeroPawn::InputToggleBattleMap).bExecuteWhenPaused=true;
	PlayerInputComponent->BindKey(EKeys::Gamepad_FaceButton_Top, IE_Pressed, this, &ALudingHeroPawn::InputToggleMenuGuide).bExecuteWhenPaused=true;

	// OpenXR 会话建立时需要已注册的默认映射。避免额外 BindKey 让同一击触发两次。
	if (UEnhancedInputComponent* XR = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		auto Binding = [this, XR](const TCHAR* Id, ETriggerEvent Event, auto Handler)
		{
			const FString Path = FString::Printf(TEXT("/Game/Input/Bridge/IA_%s.IA_%s"),Id,Id);
			if (UInputAction* Action = LoadObject<UInputAction>(nullptr,*Path))
				XR->BindAction(Action, Event, this, Handler);
		};
		for (ETriggerEvent Event : {ETriggerEvent::Triggered, ETriggerEvent::Completed, ETriggerEvent::Canceled})
		{
			Binding(TEXT("Forward"), Event, &ALudingHeroPawn::InputMoveForward);
			Binding(TEXT("Side"), Event, &ALudingHeroPawn::InputMoveRight);
		}
		Binding(TEXT("PullLeft"), ETriggerEvent::Started, &ALudingHeroPawn::StartGesture);
		Binding(TEXT("PullLeft"), ETriggerEvent::Completed, &ALudingHeroPawn::FinishGesture);
		Binding(TEXT("PullLeft"), ETriggerEvent::Canceled, &ALudingHeroPawn::EndGesture);
		Binding(TEXT("PullRight"), ETriggerEvent::Started, &ALudingHeroPawn::InputPullRightHand);
		Binding(TEXT("Lunge"), ETriggerEvent::Started, &ALudingHeroPawn::InputLungeOrJump);
		Binding(TEXT("Hang"), ETriggerEvent::Started, &ALudingHeroPawn::InputLowHangPressed);
		Binding(TEXT("Wrap"), ETriggerEvent::Started, &ALudingHeroPawn::ActionUseBandage);
		Binding(TEXT("Retry"), ETriggerEvent::Started, &ALudingHeroPawn::InputRetryCheckpoint);
		Binding(TEXT("Map"), ETriggerEvent::Started, &ALudingHeroPawn::InputToggleBattleMap);
		Binding(TEXT("Stance"), ETriggerEvent::Started, &ALudingHeroPawn::ActionToggleWeapon);
		Binding(TEXT("Primary"), ETriggerEvent::Started, &ALudingHeroPawn::ActionFireWeapon);
		Binding(TEXT("Secondary"), ETriggerEvent::Started, &ALudingHeroPawn::ActionThrowGrenade);
		Binding(TEXT("Hang"), ETriggerEvent::Completed, &ALudingHeroPawn::InputLowHangReleased);
		Binding(TEXT("Hang"), ETriggerEvent::Canceled, &ALudingHeroPawn::InputLowHangReleased);
	}
	PlayerInputComponent->BindAxisKey(EKeys::MouseX, this, &ALudingHeroPawn::InputLookYaw);
	PlayerInputComponent->BindAxisKey(EKeys::MouseY, this, &ALudingHeroPawn::InputLookPitch);
}

void ALudingHeroPawn::InputMoveForward(const FInputActionValue& Val) { StickForward = Val.Get<float>(); }
void ALudingHeroPawn::InputMoveRight(const FInputActionValue& Val) { StickRight = Val.Get<float>(); }

void ALudingHeroPawn::PulseGrip(int32 Index,float Strength)
{
	if (APlayerController* PC=Cast<APlayerController>(GetController()))
		PC->SetHapticsByValue(.39f,Strength,Index==0 ? EControllerHand::Left : EControllerHand::Right);
	GripPulseTime[Index]=Strength>0.f ? .042f : 0.f;
}

void ALudingHeroPawn::EndPlay(const EEndPlayReason::Type Reason)
{
	for (int32 I=0;I<2;++I)
		if (GripPulseTime[I]>0.f) PulseGrip(I,0.f);
	Super::EndPlay(Reason);
}

void ALudingHeroPawn::UpdateTracking(float DeltaTime)
{
	const bool Enabled=UHeadMountedDisplayFunctionLibrary::IsHeadMountedDisplayEnabled();
	bHeadValid=Enabled && UHeadMountedDisplayFunctionLibrary::HasValidTrackingPosition();
	for (int32 I=0;I<2;++I)
	{
		if (GripPulseTime[I]<=0.f) continue;
		GripPulseTime[I]-=DeltaTime;
		if (!bHeadValid || GripPulseTime[I]<=0.f) PulseGrip(I,0.f);
	}
	if (!Enabled)
	{
		if (bTrackedView)
		{
			bTrackedView=bRecenter=false;
			TrackingOrigin->SetRelativeTransform(FTransform::Identity);
			PlayerCamera->bLockToHmd=false;
			PlayerCamera->PostProcessSettings.MotionBlurAmount=.05f;
			EndGesture();
		}
		return;
	}
	// Skip the untracked startup pose and retain the last tracking origin
	// during brief losses. Yaw aligns both head and controllers to the span.
	if (!bHeadValid) return;
	FRotator Head;
	UHeadMountedDisplayFunctionLibrary::GetOrientationAndPosition(Head,TrackedHead);
	if (TrackedHead.ContainsNaN() || Head.ContainsNaN()) { bHeadValid=false; return; }
	if (bTrackedView && !bRecenter) return;
	TrackingYaw=FRotator(0,-Head.Yaw,0);
	CalibratedHead=TrackingYaw.RotateVector(TrackedHead);
	bThirdPersonView=false;
	TPBodyMesh->SetVisibility(false);
	PlayerCamera->SetRelativeTransform(FTransform::Identity);
	PlayerCamera->PostProcessSettings.MotionBlurAmount=0.f;
	PlayerCamera->bLockToHmd=true;
	bTrackedView=true;
	if (bRecenter) NotifyTacticalToast(TEXT("已校正朝向"),FLinearColor(.5f,.94f,.85f));
	bRecenter=false;
	EndGesture();
}

void ALudingHeroPawn::StartGesture()
{
	Gesture.Reset();
	GestureSeconds=0.f;
	bGestureHeld=true;
	if (!bTrackedView) InputPullLeftHand();
}

void ALudingHeroPawn::FinishGesture()
{
	// A short click remains usable when there is no room for a full pull.
	if (bTrackedView && bGestureHeld && GestureSeconds<.21f && bHeadValid) InputPullLeftHand();
	EndGesture();
}

void ALudingHeroPawn::EndGesture()
{
	bGestureHeld = false;
	Gesture.Reset();
}

void ALudingHeroPawn::UpdateGesture(float DeltaTime)
{
	if (bGestureHeld) GestureSeconds+=DeltaTime;
	if (!bGestureHeld || !bTrackedView || !bHeadValid || bIsDead || bIsVictory || bIsLowHanging ||
		bStage4InfantryMode || BandageTimer>0 || LungeTime>0 || LateralHopTimer>0 || bGapBlocked)
	{
		Gesture.Reset();
		return;
	}
	FXRMotionControllerState Left,Right;
	UHeadMountedDisplayFunctionLibrary::GetMotionControllerState(this, EXRSpaceType::XRTrackingSpace,
		EControllerHand::Left, EXRControllerPoseType::Grip, Left);
	UHeadMountedDisplayFunctionLibrary::GetMotionControllerState(this, EXRSpaceType::XRTrackingSpace,
		EControllerHand::Right, EXRControllerPoseType::Grip, Right);
	const bool bValid = Left.bValid && Right.bValid && Left.TrackingStatus==ETrackingStatus::Tracked &&
		Right.TrackingStatus==ETrackingStatus::Tracked;
	const auto Axis=[this](const FVector& P) { return float(TrackingYaw.RotateVector(P).X); };
	const int Hand=Gesture.Sample(Axis(Left.ControllerLocation),Axis(Right.ControllerLocation),DeltaTime,bValid,Axis(TrackedHead));
	if (!bValid) GestureSeconds=1.f;
	if (Hand)
	{
		GestureSeconds=1.f;
		PullChain(Hand);
	}
}

bool ALudingHeroPawn::AcceptMouse(float Value) const
{
	const APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC || PC->IsLookInputIgnored() || bTrackedView || bIsDead || bIsVictory || FMath::Abs(Value)>16.f) return false;
	// 编辑器重新捕获指针时可能上报一次非常大的相对移动。
	const UGameViewportClient* GameView = GetWorld()->GetGameViewport();
	return GameView && GameView->Viewport && GameView->Viewport->HasFocus() && GameView->Viewport->HasMouseCapture();
}

void ALudingHeroPawn::InputLookYaw(float Val)
{
	if (AcceptMouse(Val))
	{
		const float Sens = bRightMouseAimHeld ? 1.15f : 1.85f;
		ViewYawDeg = FMath::Clamp(ViewYawDeg + Val * Sens, -115.0f, 115.0f);
	}
}

void ALudingHeroPawn::InputLookPitch(float Val)
{
	if (AcceptMouse(Val))
	{
		const float Sens = bRightMouseAimHeld ? 1.10f : 1.75f;
		ViewPitchDeg = FMath::Clamp(ViewPitchDeg + Val * Sens, -68.0f, 52.0f);
	}
}

void ALudingHeroPawn::InputPullLeftHand() { PullChain(-1); }
void ALudingHeroPawn::InputPullRightHand() { PullChain(1); }

void ALudingHeroPawn::PullChain(int32 Hand)
{
	if (bIsDead || bIsVictory || bStage4InfantryMode || bIsLowHanging || bGapBlocked || BandageTimer > 0 || PullInterval < .13f) return;
	const bool bOnBeat = Hand == -LastPullHand && PullInterval >= .22f && PullInterval <= .62f;
	Rhythm = bOnBeat ? FMath::Min(6, Rhythm + 1) : 0;
	CurrentRun=bOnBeat ? CurrentRun+1 : 1;
	BestRun=FMath::Max(CurrentRun,BestRun);
	LastPullHand = Hand;
	PullInterval = 0;
	SurgeBoostSpeed = FMath::Min(210.f, SurgeBoostSpeed + (bOnBeat ? 120.f + 8.f * Rhythm : 68.f));
	PullBounce = 1.f;
	if (SFXChainGrab) UGameplayStatics::PlaySound2D(this, SFXChainGrab, .65f, 1.f + .04f * Hand + .02f * Rhythm);
}

void ALudingHeroPawn::InputHopLeft()  { ActionHopChain(-1); }
void ALudingHeroPawn::InputHopRight() { ActionHopChain(+1); }

void ALudingHeroPawn::ActionHopChain(int32 DeltaChain)
{
	if (bIsDead || bIsVictory || bStage4InfantryMode || bIsLowHanging || BandageTimer>0) return;
	if (Traverse.Wait(DeltaChain,LateralHopTimer>0.f || LungeTime>0.f || HangBlend>.1f)) return;
	const int32 NextChain = FMath::Clamp(ChainIndex + DeltaChain, 0, FLudingChainMath::NumBottomChains - 1);
	if (NextChain == ChainIndex)
	{
		NotifyTacticalToast(TEXT("已在最外侧的铁索上"),FLinearColor(.79f,.88f,.97f));
		return;
	}
	if (FLudingChainMath::IsInBrokenGap(NextChain, CurrentXCm))
	{
		NotifyTacticalToast(TEXT("这条索已断，先沿当前铁索通过断口"), FLinearColor(1.f,.6f,.25f));
		return;
	}

	FromChainIndex = ChainIndex;
	TargetChainIndex = NextChain;
	ChainIndex = NextChain;
	LateralHopTimer = LateralHopDuration;
	if (!bWeaponStanceToggled && !bRightMouseAimHeld) SetBodyAnim(AnimCrawl,true);
}

void ALudingHeroPawn::ActionToggleWeapon()
{
	if (bIsDead || bIsVictory) return;
	bWeaponStanceToggled = !bWeaponStanceToggled;
	if (bWeaponStanceToggled)
	{
		bIsLowHanging = false;
		NotifyTacticalToast(TEXT("【单手挂索·拔出驳壳枪】鼠标瞄准敌军机枪手，左键射击（爆头一击必杀，Shift 屏息稳枪）！"), FLinearColor(0.75f, 0.92f, 1.0f));
	}
}

void ALudingHeroPawn::InputAimPressed()
{
	if (bIsDead || bIsVictory) return;
	bRightMouseAimHeld = true;
	bIsLowHanging = false;
}

void ALudingHeroPawn::InputAimReleased()
{
	bRightMouseAimHeld = false;
}

void ALudingHeroPawn::InputReload()
{
	if (bIsDead)
	{
		ActionRetryOrRestart(false);
		return;
	}
	if (bIsVictory || BandageTimer > 0 || GrenadeAnimTimer > 0 || ReloadTimer > 0.0f || AmmoInMag >= 10 || ReserveAmmo <= 0) return;
	ReloadTimer = 1.35f;
	NotifyTacticalToast(TEXT("正在压入驳壳枪 10 发桥夹弹药..."), FLinearColor(0.85f, 0.88f, 0.92f));
}

void ALudingHeroPawn::InputLungeOrJump()
{
	if (bIsDead || bIsVictory || BandageTimer > 0.f) return;
	if (bStage4InfantryMode)
	{
		DeckJump.Start();
	}
	else if (!bIsLowHanging && LungeTime <= 0 && !bGapBlocked)
	{
		if (Traverse.Wait(FBridgeTraverse::Lunge,LateralHopTimer>0.f || HangBlend>.1f)) return;
		if (Stamina<25.f)
		{
			NotifyTacticalToast(TEXT("前扑需要 25 点握力"),FLinearColor(1.f,.71f,.36f));
			return;
		}
		// 铁索飞跃抓握：消耗 25 点握力向前猛扑跨越 1.45m（可紧急越过小缺口或脱离火力线）
		Stamina -= 25.0f;
		LungeTime = .42f;
		PullBounce = 1.4f;
		if (SFXChainGrab) UGameplayStatics::PlaySound2D(this, SFXChainGrab, 0.95f, 0.88f);
	}
}

void ALudingHeroPawn::InputLowHangPressed()
{
	if (bIsDead || bIsVictory || bStage4InfantryMode || BandageTimer > 0 || LateralHopTimer > 0 || LungeTime > 0) return;
	if (Stamina < 10.f)
	{
		NotifyTacticalToast(TEXT("低伏需要 10 点握力"),FLinearColor(1.f,.71f,.36f));
		return;
	}
	Traverse={};
	bIsLowHanging = true;
	bWeaponStanceToggled = false;
	bRightMouseAimHeld = false;
}

void ALudingHeroPawn::InputLowHangReleased()
{
	bIsLowHanging = false;
}

void ALudingHeroPawn::ActionToggleViewMode()
{
	if (bTrackedView) return;
	bThirdPersonView = !bThirdPersonView;
	ViewPitchDeg = bStage4InfantryMode ? -2.f : -11.3f;
	ViewYawDeg = 0.f;
	TPBodyMesh->SetVisibility(bThirdPersonView);
	if (bThirdPersonView)
	{
		LeftGrip->SetVisibility(false);
		RightGrip->SetVisibility(false);
		if (FPArmsGunMesh) FPArmsGunMesh->SetVisibility(false);
	}
	NotifyTacticalToast(bThirdPersonView ? TEXT("全身视角    按 V 回到第一人称") : TEXT("第一人称    按 V 查看全身"), FLinearColor(0.85f, 0.95f, 0.85f));
}

void ALudingHeroPawn::ToggleGuide()
{
	if (bIsDead || bIsVictory || bTrackedView) return;
	const bool Show=!HUDState.bGuide;
	if (UGameplayStatics::SetGamePaused(this,Show)) HUDState.bGuide=Show;
}

void ALudingHeroPawn::InputRetryCheckpoint()
{
	if (APlayerController* PC=Cast<APlayerController>(GetController()))
		if (ALudingHUD* Hud=Cast<ALudingHUD>(PC->GetHUD()); Hud && Hud->IsFrontEndVisible())
		{
			Hud->ActivateFrontEndPrimary();
			return;
		}
	if (bIsDead) ActionRetryOrRestart(false);
	else if (bIsVictory) ActionRetryOrRestart(true);
	else if (bTrackedView) bRecenter=true;
}

void ALudingHeroPawn::InputToggleBattleMap()
{
	if (APlayerController* PC=Cast<APlayerController>(GetController()))
		if (ALudingHUD* Hud=Cast<ALudingHUD>(PC->GetHUD())) Hud->ToggleBattleMap();
}

void ALudingHeroPawn::InputToggleMenuGuide()
{
	if (APlayerController* PC=Cast<APlayerController>(GetController()))
		if (ALudingHUD* Hud=Cast<ALudingHUD>(PC->GetHUD()); Hud && Hud->IsFrontEndVisible()) Hud->ShowGuideFromMenu();
}

void ALudingHeroPawn::InputFullRestart()
{
	ActionRetryOrRestart(true);
}

void ALudingHeroPawn::ActionRetryOrRestart(bool bFullRestart)
{
	Traverse={};
	LungeTime = LateralHopTimer = SurgeBoostSpeed = PullBounce = 0;
	FireCooldown = RecoilKick = GrenadeAnimTimer = HotChainBurnTick = GapPenaltyCooldown = 0;
	ComradeCoverCooldown = HeartbeatCooldown = HitMarkerTimer = ToastTimer = MuzzleFlashTimer = 0;
	DeckJump = {};
	HangBlend = DrawBlend = FocusBlend = 0;
	MuzzleFlashLight->SetIntensity(0);
	EndGesture();
	LastPullHand = Rhythm = CurrentRun = 0;
	PullInterval = 1;
	bGapBlocked = false;
	bIsDead = false;
	bIsVictory = false;
	Health = MaxHealth;
	Stamina = MaxStamina;
	bIsLowHanging = false;
	bRightMouseAimHeld = false;
	ReloadTimer = 0.0f;
	BandageTimer = 0.f;
	WrapPlayback = {};
	bDressed = false;
	DamageFlash = 0.0f;
	DamageGraceTimer = bFullRestart ? 0.f : 3.f;

	if (bFullRestart)
	{
		for (TActorIterator<AActor> It(GetWorld()); It; ++It)
			if (It->ActorHasTag(TEXT("VictoryRedFlag"))) It->SetActorHiddenInGame(true);
		CheckpointXCm = 264.f; // 留出一整段身长，避免脚踝与西岸木板重叠
		CheckpointChain = 4;
		TotalKills = 0;
		TotalHeadshots = 0;
		ShotsFired = 0;
		ShotsHit = 0;
		BattleTimeSec = 0.0f;
		BestRun=Retries=0;
		bNewBest=bSupplied=false;
		AmmoInMag = 10;
		ReserveAmmo = 40;
		GrenadeCount = 3;
		BandageCount = 2;
		bTorchBearerAlive = true;
		bWeaponStanceToggled = false;

		for (TActorIterator<ALudingEnemyActor> It(GetWorld()); It; ++It)
		{
			It->ResetEnemyForRestart();
		}
		for (TActorIterator<ALudingComradeActor> It(GetWorld()); It; ++It)
		{
			It->ResetComrade();
		}
	}
	else
	{
		AmmoInMag = 10;
		ReserveAmmo = FMath::Max(ReserveAmmo, 20);
		BandageCount = FMath::Max(BandageCount, 1);
		++Retries;
	}

	ChainIndex = CheckpointChain;
	FromChainIndex = ChainIndex;
	TargetChainIndex = ChainIndex;
	CrawlBaseXCm = CheckpointXCm;
	CurrentXCm = CheckpointXCm;
	CurrentYCm = FLudingChainMath::GetChainYCm(ChainIndex);
	CurrentZCm = FLudingChainMath::GetBaseCatenaryZCm(CurrentXCm);
	bStage4InfantryMode = (CurrentXCm >= 8600.0f);
	bWeaponStanceToggled = bStage4InfantryMode;
	StandBlend = bStage4InfantryMode ? 1.f : 0.f;
	DeckHeading=0.f;
	SetActorLocation(FVector(CurrentXCm, CurrentYCm, CurrentZCm));
	ViewYawDeg = 0.0f;
	HandPath.Reset(CurrentXCm, ChainIndex);
	bStickLatched = false;
	ViewPitchDeg = bStage4InfantryMode ? -2.0f : -11.3f;
}

void ALudingHeroPawn::ActionFireWeapon()
{
	if (APlayerController* PC=Cast<APlayerController>(GetController()))
		if (ALudingHUD* Hud=Cast<ALudingHUD>(PC->GetHUD()); Hud && Hud->IsFrontEndVisible())
		{
			Hud->ActivateFrontEndPrimary();
			return;
		}
	if (bIsDead || bIsVictory || ReloadTimer > 0.0f || BandageTimer > 0.0f || FireCooldown > 0.0f) return;

	// 若尚未拔枪时按左键，自动快速拔出驳壳枪进入战斗状态，降低上手门槛！
	if (!bWeaponStanceToggled && !bRightMouseAimHeld)
	{
		bWeaponStanceToggled = true;
		bIsLowHanging = false;
		FireCooldown = 0.22f;
		NotifyTacticalToast(TEXT("已拔出驳壳枪！再次点击左键射击，按 F 收枪全力攀爬！"), FLinearColor(0.82f, 0.94f, 1.0f));
		return;
	}

	if (AmmoInMag <= 0)
	{
		InputReload();
		return;
	}

	AmmoInMag--;
	ShotsFired++;
	FireCooldown = 0.20f;
	RecoilKick = 1.0f;
	MuzzleFlashTimer = 0.065f;
	MuzzleFlashLight->SetIntensity(24.0f);

	if (SFXC96Fire)
	{
		UGameplayStatics::PlaySound2D(this, SFXC96Fire, 0.92f, FMath::FRandRange(0.97f, 1.04f));
	}

	// 计算弹道射线（铁索晃动下支持 Shift/右键精瞄 + 1.0° 悬索辅助瞄准磁吸，确保百米跨江点射机枪手手感爽快精准！）
	APlayerController* PC = Cast<APlayerController>(GetController());
	const bool bSteadyBreath = PC && (PC->IsInputKeyDown(EKeys::LeftShift) || PC->IsInputKeyDown(EKeys::RightShift)) && Stamina > 5.0f;
	const float SpreadDeg = (bRightMouseAimHeld || bSteadyBreath) ? 0.10f : 0.28f;

	const FVector CamLoc = PlayerCamera->GetComponentLocation();
	FRotator AimRot = PlayerCamera->GetComponentRotation();
	AimRot.Yaw   += FMath::FRandRange(-SpreadDeg, SpreadDeg);
	AimRot.Pitch += FMath::FRandRange(-SpreadDeg, SpreadDeg);
	FVector AimDir = AimRot.Vector();

	ALudingEnemyActor* BestAssistEnemy = nullptr;
	bool bAssistHeadshot = false;
	FVector BestAssistPt = FVector::ZeroVector;
	float BestAssistCos = FMath::Cos(FMath::DegreesToRadians(1.15f));
	const float HeadConeCos = FMath::Cos(FMath::DegreesToRadians(0.65f));

	for (TActorIterator<ALudingEnemyActor> It(GetWorld()); It; ++It)
	{
		ALudingEnemyActor* Cand = *It;
		if (!Cand || !Cand->IsAlive()) continue;
		if (Cand->GetHeadHitbox() && Cand->GetHeadHitbox()->IsCollisionEnabled())
		{
			const FVector HPt = Cand->GetHeadHitbox()->GetComponentLocation();
			const float CosA = FVector::DotProduct(AimDir, (HPt - CamLoc).GetSafeNormal());
			if (CosA >= HeadConeCos && CosA > BestAssistCos - 0.0002f)
			{
				BestAssistCos = CosA;
				BestAssistEnemy = Cand;
				bAssistHeadshot = true;
				BestAssistPt = HPt;
				continue;
			}
		}
		const FVector BPt = Cand->GetActorLocation() + FVector(0.0f, 0.0f, (Cand->GetRole() == ELudingEnemyRole::ExplosiveOilDrum) ? 45.0f : 82.0f);
		const float CosB = FVector::DotProduct(AimDir, (BPt - CamLoc).GetSafeNormal());
		if (CosB > BestAssistCos)
		{
			BestAssistCos = CosB;
			BestAssistEnemy = Cand;
			bAssistHeadshot = false;
			BestAssistPt = BPt;
		}
	}

	const FVector RayEnd = BestAssistEnemy ? (CamLoc + (BestAssistPt - CamLoc) * 1.05f) : (CamLoc + AimDir * 16000.0f);
	FCollisionQueryParams QParams(SCENE_QUERY_STAT(HeroC96Shot), false, this);
	FHitResult Hit;
	const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, CamLoc, RayEnd, ECC_Visibility, QParams);

	const FVector MuzzleStart = (FPArmsGunMesh && FPArmsGunMesh->IsVisible())
		? (CamLoc + PlayerCamera->GetForwardVector() * 56.0f + PlayerCamera->GetRightVector() * (bRightMouseAimHeld ? 0.0f : 13.0f) - PlayerCamera->GetUpVector() * (bRightMouseAimHeld ? 7.5f : 12.0f))
		: (CamLoc + PlayerCamera->GetForwardVector() * 35.0f + PlayerCamera->GetRightVector() * 14.0f - PlayerCamera->GetUpVector() * 10.0f);

	ALudingEnemyActor* HitEnemy = bHit ? Cast<ALudingEnemyActor>(Hit.GetActor()) : nullptr;
	bool bIsHead = HitEnemy && (Hit.GetComponent() == HitEnemy->GetHeadHitbox());
	FVector TracerEnd = bHit ? Hit.ImpactPoint : RayEnd;

	if (!HitEnemy && BestAssistEnemy)
	{
		HitEnemy = BestAssistEnemy;
		bIsHead = bAssistHeadshot;
		TracerEnd = BestAssistPt;
	}

	if (ALudingTracerActor* Tracer = GetWorld()->SpawnActor<ALudingTracerActor>(MuzzleStart, FRotator::ZeroRotator))
	{
		Tracer->InitTracer(MuzzleStart, TracerEnd, FLinearColor(1.0f, 0.86f, 0.35f), 22000.0f, bHit || (HitEnemy != nullptr));
	}

	if (HitEnemy)
	{
		ShotsHit++;
		HitMarkerTimer = 0.35f;
		bLastHitWasHeadshot = bIsHead;
		HitEnemy->ApplyBulletOrBlastDamage(48.0f, bIsHead, false, this);
	}

	// 轻微枪口上跳反馈
	ViewPitchDeg = FMath::Clamp(ViewPitchDeg + (bSteadyBreath ? 0.55f : 1.15f), -68.0f, 52.0f);
	if (AmmoInMag == 0 && ReserveAmmo > 0)
	{
		InputReload();
	}
}

void ALudingHeroPawn::ActionThrowGrenade()
{
	if (bIsDead || bIsVictory || GrenadeCount <= 0 || BandageTimer > 0 || ReloadTimer > 0 || GrenadeAnimTimer > 0.0f) return;

	GrenadeCount--;
	GrenadeAnimTimer = 0.85f;
	SetBodyAnim(AnimGrenadeThrow, false, 1.15f);

	const FVector SpawnPos = PlayerCamera->GetComponentLocation() + PlayerCamera->GetForwardVector() * 55.0f + FVector(0.0f, 0.0f, 18.0f);
	// 自动辅助测距抛物线：瞄准东桥头方向时赋予精准跨江攻坚初速，在 50m 内均可投进东岸碉堡！
	const float DistToFortress = FMath::Max(600.0f, 10220.0f - CurrentXCm);
	const float Speed = FMath::Clamp(DistToFortress * 1.12f, 1200.0f, 3400.0f);
	FVector ThrowDir = PlayerCamera->GetForwardVector();
	ThrowDir.Z = FMath::Max(ThrowDir.Z + 0.28f, 0.32f);
	ThrowDir.Normalize();

	if (ALudingGrenadeActor* Gren = GetWorld()->SpawnActor<ALudingGrenadeActor>(SpawnPos, FRotator::ZeroRotator))
	{
		Gren->InitThrow(ThrowDir * Speed, this);
	}
	NotifyTacticalToast(FString::Printf(TEXT("已投出木柄手榴弹！（剩余 %d 枚）"), GrenadeCount), FLinearColor(1.0f, 0.78f, 0.32f));
}

void ALudingHeroPawn::ActionUseBandage()
{
	if (APlayerController* PC=Cast<APlayerController>(GetController()))
		if (ALudingHUD* Hud=Cast<ALudingHUD>(PC->GetHUD()); Hud && Hud->IsFrontEndVisible())
		{
			if (!Hud->HasMissionStarted()) Hud->ShowGuideFromMenu();
			return;
		}
	if (bIsDead || bIsVictory || WrapPlayback.Blend>0.f || BandageTimer>0.f || ReloadTimer>0 || GrenadeAnimTimer>0 || LungeTime>0 || LateralHopTimer>0) return;
	if (BandageCount<=0 || Health >= MaxHealth - .01f)
	{
		NotifyTacticalToast(BandageCount<=0 ? TEXT("绷带已用完") : TEXT("生命已满，绷带已保留"),FLinearColor(.72f,.87f,1.f));
		return;
	}
	if (bIsLowHanging || HangBlend > 0.01f)
	{
		NotifyTacticalToast(TEXT("先松开悬垂，再包扎"), FLinearColor(1.f,.85f,.52f));
		return;
	}
	// The initial jump impulse and H can arrive in either order in one frame.
	if (bStage4InfantryMode && DeckJump.Airborne())
	{
		NotifyTacticalToast(TEXT("落地站稳后再包扎"), FLinearColor(1.f,.85f,.52f));
		return;
	}
	BandageTimer = FBridgeWrapPlayback::Duration;
	NotifyTacticalToast(bStage4InfantryMode
		? TEXT("原地包扎中，受伤仍会扣血")
		: TEXT("正在包扎，受伤会打断，绷带保留"), FLinearColor(0.55f, 1.0f, 0.65f));
}

void ALudingHeroPawn::ActionCallComradeCover()
{
	if (bIsDead || bIsVictory || ComradeCoverCooldown > 0.0f) return;
	ComradeCoverCooldown = 14.0f;
	for (TActorIterator<ALudingComradeActor> It(GetWorld()); It; ++It)
	{
		It->TriggerCoverFireOrder();
	}
	NotifyTacticalToast(TEXT("★ 红军掩护组跪索齐射！已压制东岸一座敌军机枪火力点 6 秒，趁机推进！"), FLinearColor(0.45f, 0.95f, 1.0f));
}

void ALudingHeroPawn::ReceiveEnemyBulletDamage(float Damage, const FVector& SourceLoc, const FString& AttackerName)
{
	if (bIsDead || bIsVictory || DamageGraceTimer > 0.0f) return;

	// 让新手在最初一段有时间理解预警，靠近东岸逐渐恢复完整压力。
	Damage *= FMath::Lerp(.48f, 1.f, FMath::SmoothStep(1200.f, 7200.f, CurrentXCm));
	DamageGraceTimer = bStage4InfantryMode ? .62f : .86f;
	Health = FMath::Max(0.0f, Health - Damage);
	DamageFlash = 1.0f;
	// On a chain the injured hand has to regain its grip. With firm footing
	// the player can finish winding while stationary, provided they survive.
	if (BandageTimer > 0 && (!bStage4InfantryMode || Health <= 0.0f))
	{
		BandageTimer = 0;
		NotifyTacticalToast(TEXT("包扎被打断，绷带已保留"), FLinearColor(1.f,.78f,.42f));
	}
	ViewPitchDeg = FMath::Clamp(ViewPitchDeg + FMath::FRandRange(-2.2f, 2.6f), -68.0f, 52.0f);
	ViewYawDeg   = FMath::Clamp(ViewYawDeg + FMath::FRandRange(-2.5f, 2.5f), -115.0f, 115.0f);

	if (Health <= 0.0f)
	{
		bIsDead = true;
		NotifyTacticalToast(FString::Printf(TEXT("被【%s】火力击中壮烈负伤倒下！按 R 或 Enter 从当前阶段检查点重整突击！"), *AttackerName), FLinearColor(1.0f, 0.28f, 0.25f));
	}
}

void ALudingHeroPawn::NotifyEnemyKnockedDown(const FString& EnemyName, bool bHeadshot, bool bExplosion, bool bIsMG, bool bPermanentlySilenced)
{
	TotalKills++;
	if (bHeadshot) TotalHeadshots++;

	FString Prefix = bExplosion ? TEXT("★ 手榴弹/爆炸歼灭") : (bHeadshot ? TEXT("★ 精准爆头击倒") : TEXT("★ 射击击倒"));
	FString Suffix = bIsMG ? (bPermanentlySilenced ? TEXT("（该机枪火力点已彻底拔除！）") : TEXT("（机枪哑火 22 秒，快冲！）")) : TEXT("");
	NotifyTacticalToast(FString::Printf(TEXT("%s【%s】！%s"), *Prefix, *EnemyName, *Suffix), bHeadshot ? FLinearColor(1.0f, 0.86f, 0.22f) : FLinearColor(0.65f, 1.0f, 0.68f));
}

void ALudingHeroPawn::NotifyTacticalToast(const FString& Msg, const FLinearColor& Color)
{
	CurrentToast = Msg;
	CurrentToastColor = Color;
	ToastTimer = 2.35f;
}

void ALudingHeroPawn::SetBodyAnim(UAnimSequence* Anim, bool bLoop, float PlayRate)
{
	if (!Anim || ActiveBodyAnim == Anim) return;
	ActiveBodyAnim = Anim;
	if (TPBodyMesh)
	{
		TPBodyMesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
		TPBodyMesh->PlayAnimation(Anim, bLoop);
		TPBodyMesh->SetPlayRate(PlayRate);
	}
}

void ALudingHeroPawn::CalcCamera(float DeltaTime,FMinimalViewInfo& View)
{
	Super::CalcCamera(DeltaTime,View);
	// The roll crosses the camera's 10 cm plane on each inward turn. Keep
	// the cuff intact there and when the low pose passes between the arms.
	if (!bThirdPersonView && !bTrackedView && (HangBlend>0.f || WrapPlayback.Blend>0.f))
		View.PerspectiveNearClipPlane=FMath::Min(2.f,View.GetFinalPerspectiveNearClipPlane());
}

void ALudingHeroPawn::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	UpdateTracking(DeltaTime);
	UpdateGesture(DeltaTime);

	APlayerController* PC = Cast<APlayerController>(GetController());
	if (PC)
	{
		// 直接轮询 WASD 持续按键状态，确保在任何输入焦点下按住 W 100% 丝滑爬进！
		float Fwd = 0.0f;
		if (PC->IsInputKeyDown(EKeys::W) || PC->IsInputKeyDown(EKeys::Up))   Fwd += 1.0f;
		if (PC->IsInputKeyDown(EKeys::S) || PC->IsInputKeyDown(EKeys::Down)) Fwd -= 1.0f;
		MoveForwardInput = Fwd == 0 && FMath::Abs(StickForward) > .25f ? StickForward : Fwd;

		float Right = 0.0f;
		if (PC->IsInputKeyDown(EKeys::D)) Right += 1.0f;
		if (PC->IsInputKeyDown(EKeys::A)) Right -= 1.0f;
		MoveRightInput = Right == 0 && FMath::Abs(StickRight) > .25f ? StickRight : Right;
		if (FMath::Abs(StickRight) < .35f) bStickLatched = false;
		if (!bStage4InfantryMode && !bStickLatched && FMath::Abs(StickRight) > .72f)
		{
			ActionHopChain(StickRight > 0 ? 1 : -1);
			bStickLatched = true;
		}

		// 支持键盘 I/K/J/L 辅助精准微调准星（极大提升 MacBook 单触控板瞄准手感！）
		if (!bIsDead && !bIsVictory)
		{
			const float KeyAimRate = bRightMouseAimHeld ? 28.0f : 58.0f;
			if (PC->IsInputKeyDown(EKeys::I)) ViewPitchDeg = FMath::Clamp(ViewPitchDeg + KeyAimRate * DeltaTime, -68.0f, 52.0f);
			if (PC->IsInputKeyDown(EKeys::K)) ViewPitchDeg = FMath::Clamp(ViewPitchDeg - KeyAimRate * DeltaTime, -68.0f, 52.0f);
			if (PC->IsInputKeyDown(EKeys::L)) ViewYawDeg   = FMath::Clamp(ViewYawDeg + KeyAimRate * DeltaTime, -115.0f, 115.0f);
			if (PC->IsInputKeyDown(EKeys::J)) ViewYawDeg   = FMath::Clamp(ViewYawDeg - KeyAimRate * DeltaTime, -115.0f, 115.0f);
		}
	}

	// 计时器衰减
	FireCooldown = FMath::Max(0.0f, FireCooldown - DeltaTime);
	RecoilKick = FMath::FInterpTo(RecoilKick, 0.0f, DeltaTime, 16.0f);
	DamageFlash = FMath::Max(0.0f, DamageFlash - DeltaTime * 1.65f);
	HitMarkerTimer = FMath::Max(0.0f, HitMarkerTimer - DeltaTime);
	ToastTimer = FMath::Max(0.0f, ToastTimer - DeltaTime);
	ComradeCoverCooldown = FMath::Max(0.0f, ComradeCoverCooldown - DeltaTime);
	GapPenaltyCooldown = FMath::Max(0.0f, GapPenaltyCooldown - DeltaTime);
	DamageGraceTimer = FMath::Max(0.0f, DamageGraceTimer - DeltaTime);
	PullBounce = FMath::FInterpTo(PullBounce, 0.0f, DeltaTime, 7.5f);
	const float PullDistance = FBridgeTraverse::ConsumePull(SurgeBoostSpeed,DeltaTime);

	if (MuzzleFlashTimer > 0.0f)
	{
		MuzzleFlashTimer -= DeltaTime;
		if (MuzzleFlashTimer <= 0.0f) MuzzleFlashLight->SetIntensity(0.0f);
	}

	if (!bIsDead && !bIsVictory)
	{
		BattleTimeSec += DeltaTime;
		PullInterval += DeltaTime;
		if (PullInterval>.62f) Rhythm=CurrentRun=0;

		// 换弹计时
		if (ReloadTimer > 0.0f)
		{
			ReloadTimer -= DeltaTime;
			if (ReloadTimer <= 0.0f)
			{
				const int32 Need = 10 - AmmoInMag;
				const int32 Load = FMath::Min(Need, ReserveAmmo);
				AmmoInMag += Load;
				ReserveAmmo -= Load;
				NotifyTacticalToast(FString::Printf(TEXT("驳壳枪换弹完毕（%d / %d）！"), AmmoInMag, ReserveAmmo), FLinearColor(0.82f, 0.96f, 0.85f));
			}
		}

		// 急救包扎计时
		if (BandageTimer > 0.0f)
		{
			BandageTimer = FMath::Max(0.f,BandageTimer-DeltaTime);
			if (BandageTimer <= 0.0f && BandageCount > 0)
			{
				BandageCount--;
				bDressed = true;
				const float Gain = FMath::Min(48.f,MaxHealth-Health);
				Health += Gain;
				NotifyTacticalToast(FString::Printf(TEXT("包扎完成   生命 +%.0f   剩余 %d 卷"), Gain, BandageCount), FLinearColor(0.45f, 1.0f, 0.58f));
			}
		}

		if (GrenadeAnimTimer > 0.0f)
		{
			GrenadeAnimTimer -= DeltaTime;
		}

		WrapPlayback.Advance(BandageTimer,DeltaTime);

		// 握力耐力消耗与恢复
		const bool bHoldingSteady = PC && (PC->IsInputKeyDown(EKeys::LeftShift) || PC->IsInputKeyDown(EKeys::RightShift));
		if (bIsLowHanging)
		{
			Stamina = FMath::Max(0.0f, Stamina - 22.0f * DeltaTime);
			if (Stamina <= 0.5f)
			{
				bIsLowHanging = false;
				NotifyTacticalToast(TEXT("握力耗尽，已恢复抓索"), FLinearColor(1.0f, 0.65f, 0.30f));
			}
		}
		else if (bHoldingSteady && (bWeaponStanceToggled || bRightMouseAimHeld))
		{
			Stamina = FMath::Max(0.0f, Stamina - 15.0f * DeltaTime);
		}
		else
		{
			Stamina = FMath::Min(MaxStamina, Stamina + 18.0f * DeltaTime);
		}

		// 残血心跳声反馈
		if (Health > 0.0f && Health < 38.0f)
		{
			HeartbeatCooldown -= DeltaTime;
			if (HeartbeatCooldown <= 0.0f)
			{
				HeartbeatCooldown = 0.95f;
				if (SFXHeartbeat) UGameplayStatics::PlaySound2D(this, SFXHeartbeat, 0.85f);
			}
		}

		const bool bWeaponOut = bWeaponStanceToggled || bRightMouseAimHeld;
		const float TimeSec = GetWorld()->GetTimeSeconds();
		const FVector BeforeMove(CurrentXCm,CurrentYCm,0);

		// 两个主检查点之间保留一个重试位置，避免反复回到同一段开头。
		for (float Marker : {1500.f, 4500.f})
		{
			if (CheckpointXCm < Marker && CurrentXCm >= Marker)
			{
				CheckpointXCm = Marker;
				NotifyTacticalToast(FString::Printf(TEXT("抵达 %.1f 米检查点"),Marker*.01f),FLinearColor(.62f,.86f,1.f));
				CheckpointChain = ChainIndex;
			}
		}
		// 主要阶段检查点
		if (CurrentXCm >= 3000.0f && CheckpointXCm < 3000.0f)
		{
			CheckpointXCm = 3000.0f; CheckpointChain = ChainIndex;
			NotifyTacticalToast(TEXT("抵达 30 米检查点"), FLinearColor(0.65f, 0.92f, 1.0f));
		}
		else if (CurrentXCm >= 6000.0f && CheckpointXCm < 6000.0f)
		{
			CheckpointXCm = 6000.0f; CheckpointChain = ChainIndex;
			NotifyTacticalToast(TEXT("抵达 60 米检查点"), FLinearColor(1.0f, 0.82f, 0.30f));
		}
		else if (CurrentXCm >= 8600.0f && !bStage4InfantryMode)
		{
			bStage4InfantryMode = true;
			Traverse={};
			LungeTime=LateralHopTimer=SurgeBoostSpeed=0.f;
			FromChainIndex=TargetChainIndex=ChainIndex;
			bGapBlocked=false;
			ViewPitchDeg = -2.f;
			bIsLowHanging = false;
			bWeaponStanceToggled = true; // 踏上东桥头残板自动拔出驳壳枪冲锋！
			CheckpointXCm = 8620.0f; CheckpointChain = ChainIndex;
			NotifyTacticalToast(TEXT("已踏上桥板，沿桥面向城门前进"), FLinearColor(1.0f, 0.58f, 0.20f));
		}

		// 拾取 64m 先锋战友遗留的手榴弹/急救包补给
		for (TActorIterator<ALudingComradeActor> It(GetWorld()); It; ++It)
		{
			if (It->HasDroppedSupplyAtGap() && FMath::Abs(CurrentYCm-It->GetSupplyWorldLocation().Y)<24.f
				&& FMath::Abs(CurrentXCm-It->GetSupplyWorldLocation().X)<65.f)
			{
				It->ConsumeDroppedSupply();
				bSupplied=true;
				GrenadeCount += 2;
				BandageCount += 1;
				ReserveAmmo += 20;
				NotifyTacticalToast(TEXT("已拾取补给包，绷带增加 1 卷"), FLinearColor(0.55f, 1.0f, 0.72f));
			}
		}

		// -------------------------------------------------------------------
		// 运动学更新：阶段一~三 铁索匍匐攀爬 vs 阶段四 东桥头木板步战突击
		// -------------------------------------------------------------------
		if (!bStage4InfantryMode)
		{
			const int32 Queued=Traverse.Take(LungeTime>0.f || LateralHopTimer>0.f || HangBlend>.1f);
			if (Queued==FBridgeTraverse::Lunge) InputLungeOrJump();
			else if (Queued) ActionHopChain(Queued);
			if (LungeTime > 0)
			{
				const float Before = 1.f - LungeTime / .42f;
				LungeTime = FMath::Max(0.f, LungeTime - DeltaTime);
				const float After = 1.f - LungeTime / .42f;
				CrawlBaseXCm += 145.f * (FMath::SmoothStep(0.f, 1.f, After) - FMath::SmoothStep(0.f, 1.f, Before));
			}
			// 横向换索插值
			float BaseY = FLudingChainMath::GetChainYCm(ChainIndex);
			if (LateralHopTimer > 0.0f)
			{
				LateralHopTimer = FMath::Max(0.0f, LateralHopTimer - DeltaTime);
				const float Alpha = 1.0f - (LateralHopTimer / LateralHopDuration);
				const float Smooth = Alpha * Alpha * (3.0f - 2.0f * Alpha);
				BaseY = FMath::Lerp(FLudingChainMath::GetChainYCm(FromChainIndex), FLudingChainMath::GetChainYCm(TargetChainIndex), Smooth);
			}

			// 距离驱动手和全身。旧的 88 厘米根位移表与 66 厘米抓索周期不同步，
			// 手在半空时也会突然停住。保留平均速度，让收放节奏只由抓点决定。
			if (!bIsLowHanging && BandageTimer <= 0.0f)
			{
				float TravelSpeed = 0.f;
				if (MoveForwardInput > .05f && !(bGapBlocked && CurrentXCm < FBridgeTraverse::GapStart))
					TravelSpeed = (bWeaponOut ? 83.6f : 162.8f) * FMath::Clamp(MoveForwardInput,.25f,1.f);
				else if (MoveForwardInput < -.05f && !(bGapBlocked && CurrentXCm > FBridgeTraverse::GapEnd))
					TravelSpeed = 125.f * MoveForwardInput;
				CrawlBaseXCm += TravelSpeed * DeltaTime + PullDistance;
			}
			const float PreviousX = CurrentXCm;
			const auto Step=FBridgeTraverse::Limit(PreviousX,CrawlBaseXCm,FromChainIndex,ChainIndex,LateralHopTimer>0.f);
			CurrentXCm=CrawlBaseXCm=Step.X;
			// Save the completed crossing in this movement tick. Both feet are
			// now on the far side, even if a long frame finished a lunge.
			if (CheckpointXCm<FBridgeTraverse::PastGap && CurrentXCm>=FBridgeTraverse::PastGap)
			{
				CheckpointXCm=FBridgeTraverse::PastGap;
				CheckpointChain=ChainIndex;
				NotifyTacticalToast(TEXT("已过断口    70.8 米检查点"), FLinearColor(.43f,.9f,.77f));
			}
			// The HUD reads the current lane each frame, so a timed instruction
			// from the old lane must not linger once the transfer begins.
			if (Step.HitGap)
			{
				LungeTime = SurgeBoostSpeed = 0;
				if (!bGapBlocked && GapPenaltyCooldown <= 0)
				{
					GapPenaltyCooldown = 1.8f;
					ReceiveEnemyBulletDamage(24.f, GetActorLocation(), TEXT("断索失足"));
				}
			}
			bGapBlocked=Step.BlockedAfter(bGapBlocked,ChainIndex,PreviousX);

			// 76m ~ 89m 烧红铁索灼伤手掌机制（可按 A/D 切冷铁索，或射杀东桥头纵火兵/引爆煤油桶灭火！）
			if (FLudingChainMath::IsHotBurningChain(ChainIndex, CurrentXCm, bTorchBearerAlive))
			{
				HotChainBurnTick += DeltaTime;
				if (HotChainBurnTick >= 0.85f)
				{
					HotChainBurnTick = 0.0f;
					ReceiveEnemyBulletDamage(9.0f, GetActorLocation(), TEXT("烈火烧红的高温铁索"));
				}
			}
			else
			{
				HotChainBurnTick = 0.0f;
			}

			CurrentYCm = BaseY + FLudingChainMath::GetDynamicSwayYCm(CurrentXCm, TimeSec);
			CurrentZCm = FLudingChainMath::GetBaseCatenaryZCm(CurrentXCm) + FLudingChainMath::GetDynamicSwayZCm(CurrentXCm, TimeSec, PullBounce);

			SetActorLocation(FVector(CurrentXCm, CurrentYCm, CurrentZCm));
			SetActorRotation(FRotator(FLudingChainMath::GetSlopePitchDeg(CurrentXCm), 0.0f, 0.0f));

			// 近景和检视视角共用支撑状态，切回第一人称时不会回到旧抓点。
			const int32 Caught = HandPath.Tick(CurrentXCm, ChainIndex, bIsLowHanging, DeltaTime);
			if (Caught>=0 && bHeadValid && bTrackedView && BandageTimer<=0 && !bWeaponOut)
				PulseGrip(Caught,bIsLowHanging ? .16f : .29f);
			if (Caught >= 0 && SFXChainGrab && PullInterval > .15f && BandageTimer <= 0 && (!bWeaponOut || Caught == 0))
			{
				UGameplayStatics::PlaySound2D(this, SFXChainGrab, LateralHopTimer > 0 ? .64f : .42f, Caught ? 1.04f : .97f);
			}

			// 按路程驱动全身动作
			if (GrenadeAnimTimer <= 0.0f && LateralHopTimer <= 0.0f)
			{
				if (bIsLowHanging)
				{
					SetBodyAnim(AnimCrawl, true);
				}
				else if (bWeaponOut)
				{
					SetBodyAnim((FireCooldown > 0.08f) ? AnimPistolFire : AnimPistolAim, true);
				}
				else
				{
					SetBodyAnim(AnimCrawl, true);
				}
			}
		}
		else
		{
			// 阶段四：东桥头木板与城门步战突击 (86.0m ~ 103.8m)
			const FRotator YawRot(0.0f, ViewYawDeg, 0.0f);
			const FVector FwdDir = FRotationMatrix(YawRot).GetUnitAxis(EAxis::X);
			const FVector RightDir = FRotationMatrix(YawRot).GetUnitAxis(EAxis::Y);
			const FVector MoveVec = BandageTimer > 0 ? FVector::ZeroVector : (FwdDir * MoveForwardInput + RightDir * MoveRightInput).GetClampedToMaxSize(1.0f);

			CurrentXCm = FMath::Clamp(CurrentXCm + MoveVec.X * 360.0f * DeltaTime, 8550.0f, 10420.0f);
			CurrentYCm = FMath::Clamp(CurrentYCm + MoveVec.Y * 280.0f * DeltaTime, -138.0f, 138.0f);
			ChainIndex = FMath::Clamp(FMath::RoundToInt((CurrentYCm + 140.0f) / 35.0f), 0, 8);

			DeckJump.Advance(DeltaTime);
			CurrentZCm = FLudingChainMath::GetBaseCatenaryZCm(FMath::Min(CurrentXCm, FLudingChainMath::BridgeSpanCm)) + 6.0f + DeckJump.Height();
			SetActorLocation(FVector(CurrentXCm, CurrentYCm, CurrentZCm));
			SetActorRotation(FRotator::ZeroRotator);

			if (GrenadeAnimTimer <= 0.0f)
			{
				if (AnimDeck) SetBodyAnim(AnimDeck,true,0.f);
				else SetBodyAnim((MoveVec.SizeSquared() > 0.1f) ? AnimSprint : AnimStandPistol, true);
			}

			// 冲入东桥头城门拱洞 (X >= 10250cm) —— 升起红军战旗，夺下泸定桥胜利结算！
			if (CurrentXCm >= 10250.0f && FMath::Abs(CurrentYCm) <= 138.f)
			{
				bIsVictory = true;
				bNewBest=BestSeconds<=0.f || BattleTimeSec<BestSeconds;
				if (bNewBest) BestSeconds=BattleTimeSec;
				for (TActorIterator<AActor> It(GetWorld()); It; ++It)
				{
					if (It->ActorHasTag(TEXT("VictoryRedFlag")))
					{
						It->SetActorHiddenInGame(false);
					}
				}
				NotifyTacticalToast(TEXT("★ 红军突击队成功夺占泸定桥东岸城楼！天险大渡河已被突破！"), FLinearColor(1.0f, 0.85f, 0.25f));
			}
		}

		// -------------------------------------------------------------------
		// 相机视角与第一人称【双手抓铁索 / 真手五指握驳壳枪射击】位姿更新
		// -------------------------------------------------------------------
		HangBlend = FMath::FInterpConstantTo(HangBlend, bIsLowHanging ? 1.f : 0.f, DeltaTime, 2.64f);
		const bool bWeaponOutNow = bWeaponStanceToggled || bRightMouseAimHeld;
		const float BoardRise=bStage4InfantryMode ? 1.f :
			FBridgeTraverse::Rise(CurrentXCm)*(1.f-HangBlend)*(1.f-WrapPlayback.Blend);
		if (TPBodyMesh)
		{
			auto* Body=CastChecked<UBridgeCrawlMesh>(TPBodyMesh);
			const bool bDeck=bStage4InfantryMode && AnimDeck && ActiveBodyAnim==AnimDeck;
			const FVector Motion=FVector(CurrentXCm,CurrentYCm,0)-BeforeMove;
			if (!bDeck) DeckHeading=0.f;
			else if (Motion.SizeSquared()>.0001f)
				DeckHeading=FMath::FixedTurn(DeckHeading,Motion.Rotation().Yaw,540.f*DeltaTime);
			const float Slope=bDeck ? FLudingChainMath::GetSlopePitchDeg(CurrentXCm)*
				(1.f-FMath::SmoothStep(10132.f,10187.f,CurrentXCm)) : 0.f;
			const FQuat BodyRotation=FRotator(Slope,0,0).Quaternion()*FRotator(0,DeckHeading-90.f,0).Quaternion();
			TPBodyMesh->SetRelativeRotation(BodyRotation);
			FVector BodyOffset = bStage4InfantryMode ? FVector(0,0,1.62f) : FVector(28,0,-2);
			FVector DeckBase=FVector::ZeroVector;
			const bool bSupport = ActiveBodyAnim==AnimCrawl && AnimCrawl && !bStage4InfantryMode;
			const float Depth=HangBlend*(1.f-.59f*FMath::SmoothStep(8180.f,8330.f,CurrentXCm));
			CastChecked<UBridgeCrawlMesh>(TPBodyMesh)->SetCrawlTargets(bSupport ? &HandPath : nullptr,ChainIndex,FromChainIndex,
				1.f-LateralHopTimer/LateralHopDuration,Depth);
			if (bSupport)
			{
				const FVector Sway(0,FLudingChainMath::GetDynamicSwayYCm(CurrentXCm,TimeSec),
					FLudingChainMath::GetDynamicSwayZCm(CurrentXCm,TimeSec,PullBounce));
				const float Settle = FMath::Clamp(HandPath.GaitDistance()-CurrentXCm,-16.5f,16.5f);
				BodyOffset.X = 64.f+Settle;
				DeckBase=BodyRotation.UnrotateVector(FVector(-BodyOffset.X,0,2));
				BodyOffset.Z += FBridgeHandPath::BodyRise(CurrentXCm);
				BodyOffset -= GetActorQuat().UnrotateVector(Sway);
			}
			TPBodyMesh->SetRelativeLocation(BodyOffset);
			Body->SetDeckPose(bDeck,bSupport ? BoardRise : 0.f,Motion.Size(),DeltaTime,DeckBase);
			Body->SetDeckJump(DeckJump);
			Body->SetDressing(TPBodyGauze,
				bThirdPersonView ? WrapPlayback.Blend : 0.f,WrapPlayback.Frame,bStage4InfantryMode);
			if (bSupport)
			{
				TPBodyMesh->SetPlayRate(0.0f);
				TPBodyMesh->SetPosition(HandPath.GaitPhase()*AnimCrawl->GetPlayLength(), false);
			}
		}

		const float TimeS = GetWorld()->GetTimeSeconds();
		const float SwayBreath = (bHoldingSteady ? 0.15f : 1.0f) * FMath::Sin(TimeS * 2.4f) * 0.45f;

		// Standing progresses with the body even when the eye camera is hidden.
		StandBlend = FMath::FInterpTo(StandBlend, bStage4InfantryMode ? 1.f : 0.f, DeltaTime, 7.f);
		if (!bThirdPersonView)
		{
			// 先移入相邻两根底索之间再下降，起身反向。在板区只低伏。
			const float Clear = FMath::SmoothStep(0.f,.39f,HangBlend);
			const float Lower = FMath::SmoothStep(.30f,1.f,HangBlend);
			const float Deck = FMath::SmoothStep(8180.f,8330.f,CurrentXCm);
			const float Drop = FMath::Lerp(42.f,10.f,Deck);
			const float Rise=FBridgeHandPath::BodyRise(CurrentXCm);
			const float EyeHeight = FMath::Lerp(29.f - Lower * Drop + Rise, 152.f, StandBlend);
			const float Edge = -FMath::Clamp((CurrentYCm - FMath::Clamp(CurrentYCm,-105.f,105.f))/35.f, -1.f, 1.f);
			const float Between = .5f*(FLudingChainMath::GetChainYCm(FBridgeHandPath::Rail(ChainIndex,0,CurrentXCm,true))
				+ FLudingChainMath::GetChainYCm(FBridgeHandPath::Rail(ChainIndex,1,CurrentXCm,true)));
			const float Centred=HandPath.NarrowView(CurrentYCm,Edge*17.5f);
			const float EyeY = FMath::Lerp(Centred, Between-CurrentYCm, Clear);
			if (bTrackedView)
			{
				// 水平跟踪空间吸收桥面坡度。头部相对位姿与视场交给 XR 运行时。
				const float Z = FMath::Lerp(39.f - 9.f*Lower + Rise,152.f,StandBlend);
				TrackingOrigin->SetWorldLocationAndRotation(FVector(CurrentXCm+12.f, bStage4InfantryMode ? CurrentYCm : CurrentYCm - FLudingChainMath::GetDynamicSwayYCm(CurrentXCm, TimeS),
					bStage4InfantryMode ? CurrentZCm : FLudingChainMath::GetBaseCatenaryZCm(CurrentXCm))
					+ FVector(0,0,Z) - CalibratedHead,TrackingYaw);
			}
			else
			{
				// Transfer a little weight onto the planted hand in desktop view only.
				const float Lean = HandPath.SupportLean()*(1.f-HangBlend)*(1.f-StandBlend)*(1.f-WrapPlayback.Blend);
				// Look over the extended forearm so the knuckles remain visible.
				// Return to the original eye line when hanging or standing. XR
				// tracking uses its own calibrated eye height above.
				const float CrawlFraming = (1.f - Clear) * (1.f - StandBlend);
				// In the low stance look from between the links, forward of the
				// sleeves. The normal crawl and tracked camera keep their own poses.
				const float Dip=FMath::SmoothStep(.04f,.78f,HangBlend)*(1.f-Deck)*(1.f-StandBlend);
				// The furthest wrist sets the clearance needed when passing the
				// thickest part of that sleeve. Undo vertical sway beside the rail.
				const float Reach=FMath::Max(HandPath.Pose(0).X,HandPath.Pose(1).X)-CurrentXCm;
				const float Pass=4.f*Lower*(1.f-Lower)*(1.f-Deck)*FMath::Clamp(Reach-62.f,12.f,29.f);
				const float Bob=Lower*(1.f-StandBlend)*FLudingChainMath::GetDynamicSwayZCm(CurrentXCm,TimeS,PullBounce);
				PlayerCamera->SetRelativeLocation(FVector(6.f + 28.f*Dip + Pass + 6.f*StandBlend + PullBounce * 1.6f + .45f*FMath::Abs(Lean),
					EyeY*(1.f-StandBlend) + .48f*Lean, EyeHeight + 11.5f*CrawlFraming - Bob));
				PlayerCamera->SetRelativeRotation(FRotator(ViewPitchDeg + SwayBreath - 7.2f*CrawlFraming + HangBlend * 20.f + 6.3f*Dip, ViewYawDeg, -.22f*Lean));
				PlayerCamera->SetFieldOfView(FMath::FInterpTo(PlayerCamera->FieldOfView, bRightMouseAimHeld ? 72.f : 90.f, DeltaTime, 12.f));
			}
			UpdateBridgeHands(DeltaTime, bWeaponOutNow && BandageTimer <= 0 && GrenadeAnimTimer <= 0);
		}
		else
		{
			// 第三人称检视相机：完整红军战士全身匍匐/持枪
			ViewModelC96Mesh->SetVisibility(false);
			LeftGrip->SetVisibility(false);
			RightGrip->SetVisibility(false);
			if (FPArmsGunMesh) FPArmsGunMesh->SetVisibility(false);
			TPBodyMesh->SetVisibility(true);
			const FRotator OrbitRot(FMath::Clamp(ViewPitchDeg - 10.0f, -48.0f, 0.f), ViewYawDeg, 0.0f);
			const float Up=FMath::SmoothStep(.12f,1.f,BoardRise);
			const FVector CamOffset = -OrbitRot.Vector() * 215.0f + FVector(-20.0f, 42.0f, FMath::Lerp(66.f,125.f,Up));
			PlayerCamera->SetRelativeLocation(CamOffset);
			PlayerCamera->SetRelativeRotation((FVector(15.0f, 0.0f, FMath::Lerp(16.f,105.f,Up)) - CamOffset).Rotation());
			PlayerCamera->SetFieldOfView(84.0f);
		}

		// 第三人称腰间皮套 ↔ 右手 R_Hand 动态切换（零穿模铁索！）
		if (ThirdPersonC96Mesh && TPBodyMesh->GetSkeletalMeshAsset())
		{
			if (bWeaponOutNow)
			{
				ThirdPersonC96Mesh->AttachToComponent(TPBodyMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("R_Hand"));
				ThirdPersonC96Mesh->SetRelativeLocation(FVector(3.1f, 18.6f, 6.0f));
				ThirdPersonC96Mesh->SetRelativeRotation(FRotator(-9.0f, 64.0f, 39.0f));
			}
			else
			{
				ThirdPersonC96Mesh->AttachToComponent(TPBodyMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("pelvis"));
				ThirdPersonC96Mesh->SetRelativeLocation(FVector(16.0f, -6.0f, 4.0f));
				ThirdPersonC96Mesh->SetRelativeRotation(FRotator(-75.0f, 0.0f, 0.0f));
			}
		}
	}

	UpdateWeatherAndBridgeFX(DeltaTime);
	UpdateHUDState(DeltaTime);
}

void ALudingHeroPawn::UpdateWeatherAndBridgeFX(float DeltaTime)
{
	const float TimeS = GetWorld()->GetTimeSeconds();

	// One scratch array, shared sequentially. Static meshes have no physics
	// body and their coordinates stay in world space even when the player moves.
	auto Commit=[this](UInstancedStaticMeshComponent* C)
	{
		if (C->GetInstanceCount()==0)
			C->AddInstances(WeatherTransforms,false,true,false);
		else
			C->BatchUpdateInstancesTransforms(0,WeatherTransforms,true,true,true);
		WeatherTransforms.Reset();
	};
	const FVector Eye=PlayerCamera->GetComponentLocation();
	const FQuat Wind=FRotator(-14.f,0,-5.f).Quaternion();
	for (int32 I=0;I<RainOffsets.Num();++I)
	{
		FVector& P=RainOffsets[I];
		P.Z-=DeltaTime*(1560.f+52.f*(I%9));
		P.X-=345.f*DeltaTime;
		P.Y+=118.f*DeltaTime;
		if (P.Z< -340.)
		{
			P.Z+=1090.;
			P.X=WeatherRandom.FRandRange(-600.f,1500.f);
			P.Y=WeatherRandom.FRandRange(-900.f,800.f);
		}
		const float W=.0024f+.00055f*(I%4);
		const FVector D=GetActorLocation()+P;
		const float Fade=FMath::SmoothStep(65.f,176.f,float((D-Eye).Size()));
		WeatherTransforms.Emplace(Wind,D,FVector(W,W,.27f+.063f*(I%6))*Fade);
	}
	Commit(RainStreakISM);
	// Flipping atlases use shader time. Winds also bend the ribbons; the
	// pivot stays at the charred wood and the tip height changes independently.
	if (TimeS>=NextPlumeUpdate)
	{
		NextPlumeUpdate=TimeS+(CurrentXCm<6300.f ? 1.f/24.f : 1.f/58.f);
		constexpr int32 Beds=UE_ARRAY_COUNT(BridgeCoalBeds);
		for (int32 I=0;I<Beds;++I)
		{
			const auto& A=BridgeCoalBeds[I];
			const float T=TimeS*(5.8f+(I%5)*.43f)+1.457f*I;
			const float H=A.Size*(1.04f+.12f*FMath::Sin(T)+.066f*FMath::Cos(T*2.33f));
			const float W=.36f+.46f*A.Size;
			for (int32 N=0;N<2;++N)
			{
				const float Yaw=168.f+FMath::Sin(I*3.94f)*33.f + 78.f*N;
				const FRotator Gust(6.f+4.1f*FMath::Cos(T),Yaw,8.f*FMath::Sin(.64f*T+N));
				WeatherTransforms.Emplace(Gust,FVector(A.X,A.Y,A.Z),FVector(.67,W*(N?.82f:1.f),H*(N?.69f:1.f)));
			}
		}
		Commit(FirePlumeISM);
		// A stream of staggered puffs instead of isolated dark cards. Spin
		// around the facing axis, billow with height and taper at both ends.
		for (int32 I=0;I<50;++I)
		{
			const auto& A=BridgeCoalBeds[(I*7)%Beds];
			const float Age=FMath::Frac(TimeS*(.109f+.005f*(I%7))+.618034f*I);
			const float Ease=FMath::SmoothStep(0.f,.16f,Age)*(1.f-FMath::SmoothStep(.72f,1.f,Age));
			const float Radius=(1.26f+Age*8.39f)*(.68f+.54f*Ease);
			const FVector P=FVector(A.X,A.Y,A.Z)+FVector(-330.f*Age+61.f*Age*FMath::Sin(I*2.f+Age*6.f),
				Age*(235.f+232.f*FMath::Sin(I*8.f)),40.f+Age*(1140.f+142.f*(I%5)));
			const FVector Face=(Eye-P).GetSafeNormal();
			const FQuat Rot=FQuat(Face,TimeS*.21f+I*1.88f)*FQuat::FindBetweenNormals(FVector::UpVector,Face);
			const float K=Radius*FMath::Max(.001f,Ease)*FMath::SmoothStep(95.f,245.f,float((Eye-P).Size()));
			WeatherTransforms.Emplace(Rot,P,FVector(K,K*1.03f,1.f));
		}
		Commit(BlackSmokeISM);
		for (int32 I=0;I<72;++I)
		{
			const auto& A=BridgeCoalBeds[(I*19)%Beds];
			const float Age=FMath::Frac(TimeS*(.42f+.066f*(I%7))+I*.381966f);
			const float Theta=Age*4.2f+I*2.679f;
			const FVector P=FVector(A.X,A.Y,A.Z)+FVector(-Age*(64.f+29.f*(I%9)),Age*(39.f+66.f*FMath::Sin(Theta)),Age*(130.f+19.f*(I%11)));
			const float R=.0065f*FMath::Max(.002f,FMath::Sin(Age*PI));
			WeatherTransforms.Emplace(FRotator(32.f,24.f*FMath::Sin(Theta),4.f),P,FVector(R,R,R*5.f));
		}
		Commit(EmberSparkISM);
	}

	// 5) 两岸持续激烈交火弹道氛围：西岸红军掩护机枪阵地与东岸城楼持续对射曳光弹，炮火划破阴暗峡谷！
	AmbientCrossfireTimer -= DeltaTime;
	if (AmbientCrossfireTimer <= 0.0f && !bIsVictory)
	{
		AmbientCrossfireTimer = FMath::FRandRange(0.22f, 0.55f);
		const bool bRedArmyCoverVolley = (FMath::FRand() < 0.58f);
		if (bRedArmyCoverVolley)
		{
			// 西桥头红军重机枪/步枪掩护火力越过头顶射向东岸城楼垛口！
			const FVector StartPos(-260.0f, (FMath::RandBool() ? -320.0f : 320.0f) + FMath::FRandRange(-60.0f, 60.0f), FMath::FRandRange(125.0f, 220.0f));
			const FVector EndPos(FMath::FRandRange(9650.0f, 10550.0f), FMath::FRandRange(-460.0f, 460.0f), FMath::FRandRange(160.0f, 620.0f));
			if (ALudingTracerActor* T = GetWorld()->SpawnActor<ALudingTracerActor>(StartPos, FRotator::ZeroRotator))
			{
				T->InitTracer(StartPos, EndPos, FLinearColor(1.0f, 0.82f, 0.30f), 19500.0f, true);
			}
		}
		else
		{
			// 东岸城楼高处暗火力点向西岸阵地与铁索上方扫射压制曳光弹（纯视觉战场弹雨氛围，不额外扣血）
			const FVector StartPos(FMath::FRandRange(9800.0f, 10450.0f), FMath::FRandRange(-420.0f, 420.0f), FMath::FRandRange(220.0f, 540.0f));
			const FVector EndPos(FMath::FRandRange(-200.0f, 7500.0f), FMath::FRandRange(-360.0f, 360.0f), FMath::FRandRange(95.0f, 320.0f));
			if (ALudingTracerActor* T = GetWorld()->SpawnActor<ALudingTracerActor>(StartPos, FRotator::ZeroRotator))
			{
				T->InitTracer(StartPos, EndPos, FLinearColor(1.0f, 0.28f, 0.06f), 16500.0f, false);
			}
		}
	}
}

FString ALudingHeroPawn::ComputeBattleRank() const
{
	if (Retries==0 && BestRun>=8 && BattleTimeSec<=85.f) return TEXT("飞越天险");
	if (Retries==0) return TEXT("一鼓作气");
	if (BestRun>=6) return TEXT("步调如一");
	return TEXT("越过大渡河");
}

void ALudingHeroPawn::UpdateHUDState(float DeltaTime)
{
	HUDState.Health = Health;
	HUDState.CheckpointMeters=CheckpointXCm*.01f;
	HUDState.BestRun=BestRun;
	HUDState.CurrentRun=CurrentRun;
	HUDState.Retries=Retries;
	HUDState.BestSeconds=BestSeconds;
	HUDState.bNewBest=bNewBest;
	HUDState.bSupplied=bSupplied;
	HUDState.bMoving=FMath::Abs(MoveForwardInput)>.05f || LungeTime>0 || LateralHopTimer>0;
	HUDState.bGapBlocked=bGapBlocked;
	HUDState.PullTime=PullInterval;
	HUDState.MaxHealth = MaxHealth;
	HUDState.Stamina = Stamina;
	HUDState.MaxStamina = MaxStamina;
	HUDState.ProgressMeters = FMath::Min(102.5f, CurrentXCm * 0.01f);
	HUDState.CurrentChainNumber = ChainIndex + 1;
	HUDState.bWeaponDrawn = (bWeaponStanceToggled || bRightMouseAimHeld) && BandageTimer <= 0 && GrenadeAnimTimer <= 0;
	HUDState.WrapProgress = BandageTimer > 0 ? 1.f - BandageTimer / FBridgeWrapPlayback::Duration : 0;
	HUDState.PullStreak = Rhythm;
	HUDState.bXR = bTrackedView;
	HUDState.NextHand = PullInterval <= .62f && !bIsLowHanging ? -LastPullHand : 0;
	HUDState.bOnBeat = PullInterval >= .22f && PullInterval <= .62f;
	HUDState.WarningMask = HUDState.FiringMask = 0;
	HUDState.bNearHeat = !bStage4InfantryMode && bTorchBearerAlive && CurrentXCm >= 7100;
	HUDState.bAimingADS = bRightMouseAimHeld;
	HUDState.bReloading = (ReloadTimer > 0.0f);
	HUDState.bLowHanging = bIsLowHanging;
	HUDState.bBandaging = (BandageTimer > 0.0f);
	HUDState.bThirdPerson = bThirdPersonView;
	HUDState.bDead = bIsDead;
	HUDState.bVictory = bIsVictory;

	HUDState.AmmoInMag = AmmoInMag;
	HUDState.ReserveAmmo = ReserveAmmo;
	HUDState.Grenades = GrenadeCount;
	HUDState.Bandages = BandageCount;
	HUDState.ComradeCoverCooldown = ComradeCoverCooldown;

	HUDState.DamageFlashAlpha = DamageFlash;
	HUDState.HitMarkerAlpha = FMath::Clamp(HitMarkerTimer / 0.25f, 0.0f, 1.0f);
	HUDState.bLastHitHeadshot = bLastHitWasHeadshot;
	HUDState.AimSpreadPx = bRightMouseAimHeld ? 5.0f : 13.0f;

	HUDState.ToastText = CurrentToast;
	HUDState.ToastColor = CurrentToastColor;
	HUDState.ToastAlpha = FMath::Clamp(ToastTimer, 0.0f, 1.0f);

	HUDState.EnemiesKnockedDown = TotalKills;
	HUDState.HeadshotKills = TotalHeadshots;
	HUDState.ShotsFired = ShotsFired;
	HUDState.ShotsHit = ShotsHit;
	HUDState.ElapsedBattleSeconds = BattleTimeSec;
	if (bIsVictory) HUDState.TacticalRank = ComputeBattleRank();

	// 扫描东岸敌军数量与机枪火力锁定通道预警
	int32 AliveCount = 0;
	bool bWarn = false;
	bool bFiring = false;
	int32 WMin = 8, WMax = 0;
	bool bInDanger = false;

	for (TActorIterator<ALudingEnemyActor> It(GetWorld()); It; ++It)
	{
		if (It->GetRole() != ELudingEnemyRole::ExplosiveOilDrum && It->IsAlive())
		{
			AliveCount++;
		}
		int32 C0 = 0, C1 = 0;
		bool bFireNow = false;
		if (It->IsTelegraphingOrFiring(C0, C1, bFireNow))
		{
			bWarn = true;
			for (int32 Lane = FMath::Max(0, C0); Lane <= FMath::Min(8, C1); ++Lane)
			{
				HUDState.WarningMask |= 1 << Lane;
				if (bFireNow) HUDState.FiringMask |= 1 << Lane;
			}
			bFiring = bFiring || bFireNow;
			WMin = FMath::Min(WMin, C0);
			WMax = FMath::Max(WMax, C1);
			if (ChainIndex >= C0 && ChainIndex <= C1)
			{
				bInDanger = true;
			}
		}
	}

	HUDState.TotalActiveEnemies = AliveCount;
	HUDState.bMGLaneWarning = bWarn && !bStage4InfantryMode;
	HUDState.bMGFiringNow = bFiring;
	HUDState.WarnMinChainNum = WMin + 1;
	HUDState.WarnMaxChainNum = WMax + 1;
	HUDState.bPlayerInDangerLane = bInDanger;
	HUDState.bHotChainBurning = !bStage4InfantryMode && FLudingChainMath::IsHotBurningChain(ChainIndex, CurrentXCm, bTorchBearerAlive);
	HUDState.bNearBrokenGap = (CurrentXCm >= 5800.0f && CurrentXCm <= FBridgeTraverse::GapEnd);

	// Once standing, backing up to the lip of the boards still uses deck controls.
	const int32 Stage=bStage4InfantryMode ? 4 : CurrentXCm<2600.f ? 1 : CurrentXCm<5800.f ? 2 : 3;
	static const TCHAR* const Chapters[]={TEXT("西桥头"),TEXT("峡谷中段"),TEXT("断索险段"),TEXT("东岸城门")};
	HUDState.CurrentStage=Stage;
	HUDState.StageTitle=Chapters[Stage-1];
	if (Stage==4)
		HUDState.ObjectiveText=FString::Printf(TEXT("穿过城门   还剩 %.1f 米"),FMath::Max(0.f,102.5f-HUDState.ProgressMeters));
	else if (bTrackedView)
		HUDState.ObjectiveText=TEXT("左摇杆移动    握住左手柄交替拉索");
	else HUDState.ObjectiveText=TEXT("按住 W 前进    A / D 换索");
}

// 双手独立抓环。以桥面世界坐标为基准，让转头、呼吸和横摆不拖动接触点。
void ALudingHeroPawn::UpdateBridgeHands(float DeltaTime, bool bShowProp)
{
	DrawBlend = FMath::FInterpConstantTo(DrawBlend, bShowProp ? 1.f : 0.f, DeltaTime, 4.5f);
	FocusBlend = FMath::FInterpTo(FocusBlend, bRightMouseAimHeld ? 1.f : 0.f, DeltaTime, 14.f);
	const float WrapBlend = WrapPlayback.Blend;
	const bool bWind = WrapBlend > .36f && DressingL && DressingR;
	const float WrapWeight = FMath::SmoothStep(.36f,1.f,WrapBlend);
	const float Tuck = FMath::SmoothStep(0.f,.36f,WrapBlend);
	auto SelectPose = [](USkeletalMeshComponent* Grip, USkeletalMesh* Mesh)
	{
		if (Grip->GetSkeletalMeshAsset()!=Mesh)
		{
			Grip->ClearMorphTargets();
			Grip->SetSkeletalMeshAsset(Mesh);
		}
	};
	const FBridgeHandPath::FSupport Supports[]={HandPath.Support(0),HandPath.Support(1)};
	const bool Planting[]={Supports[0].Timber>0 && PlantL,Supports[1].Timber>0 && PlantR};
	SelectPose(LeftGrip,bWind ? DressingL : Planting[0] ? PlantL : ClaspL);
	SelectPose(RightGrip,bWind ? DressingR : Planting[1] ? PlantR : ClaspR);
	// UV1.y = sleeve arc length / 58.9 cm. Move the elbow away from
	// the centre only on adjacent rails. The cuff and dressing end before
	// 20 cm, where the offset is identically zero. No change to skin.
	const float Narrow=bWind || bStage4InfantryMode || !InsideElbow ? 0.f :
		FBridgeHandPath::Ease(2.f-(Supports[1].Hand.Lane-Supports[0].Hand.Lane))*(1.f-Tuck);
	for (int32 I=0; I<2; ++I)
	{
		auto* Sleeve=I ? RightGrip : LeftGrip;
		int32& Slot=SwitchedSleeve[I];
		if (Narrow>.001f)
		{
			if (Slot==INDEX_NONE)
			{
				Slot=Sleeve->GetMaterialIndex(TEXT("Cloth"));
				if (Slot!=INDEX_NONE) Sleeve->SetMaterial(Slot,InsideElbow);
			}
			Sleeve->SetCustomPrimitiveDataFloat(0,(I ? 8.f : -8.f)*Narrow);
		}
		else if (Slot!=INDEX_NONE)
		{
			Sleeve->SetMaterial(Slot,nullptr);
			Sleeve->SetCustomPrimitiveDataFloat(0,0.f);
			Slot=INDEX_NONE;
		}
	}
	static const FName Turns[] = {TEXT("Wrap00"),TEXT("Wrap01"),TEXT("Wrap02"),TEXT("Wrap03"),TEXT("Wrap04"),
		TEXT("Wrap05"),TEXT("Wrap06"),TEXT("Wrap07"),TEXT("Wrap08"),TEXT("Wrap09")};
	if (bWind) WrapPlayback.Apply(LeftGrip,RightGrip);
	else
	{
		const bool bCovered = bDressed || (BandageTimer>0 && WrapPlayback.Frame>=FBridgeWrapPlayback::Last-.01f);
		for (const FName& Turn : Turns) LeftGrip->SetMorphTarget(Turn,bCovered ? 1.f : 0.f);
	}
	for (int32 Sign : {-1,1})
	{
		USkeletalMeshComponent* Grip = Sign < 0 ? LeftGrip : RightGrip;
		Grip->SetVisibility(bWind || (!bStage4InfantryMode && (Sign < 0 || DrawBlend < .32f)));
		if (!Grip->IsVisible()) continue;

		const int32 Contact=Sign>0 ? 1 : 0;
		const FBridgeHandPath::FPose Hand=Supports[Contact].Hand;
		const float Surface=FBridgeHandPath::BoardTop*Supports[Contact].Timber;
		FVector Location(Hand.X, (Hand.Lane-4.f)*FLudingChainMath::ChainSpacingCm,
			FLudingChainMath::GetBaseCatenaryZCm(Hand.X)+Hand.Lift+Surface);
		FRotator Rotation(FLudingChainMath::GetSlopePitchDeg(Hand.X),0,0);
		if (Sign > 0) Location.Z -= DrawBlend*60.f;
		if (bWind)
		{
			// Keep both hands in the same space during entry and withdrawal,
			// so the strip stays attached to its roll even when interrupted.
			FTransform Relative = WrapPlayback.Sample(Sign<0);
			// Anchor to the chest, never to the tracked head. Pitching the head
			// down must not rotate a withdrawing hand through the bridge.
			Relative.AddToTranslation(FVector(-55,0,-13.7)*(1.f-WrapWeight));
			const float FloorZ = FLudingChainMath::GetBaseCatenaryZCm(CurrentXCm);
			FRotator Axis(FLudingChainMath::GetSlopePitchDeg(CurrentXCm)-15.f,0,0);
			FVector Chest(CurrentXCm+6.f,CurrentYCm,FloorZ+40.5f+FBridgeHandPath::BodyRise(CurrentXCm));
			if (bStage4InfantryMode)
			{
				Chest=GetActorLocation()+FVector(0,0,152.f);
				Axis=FRotator(-6.f,bTrackedView ? 0.f : ViewYawDeg,0.f);
			}
			const FTransform Pose = Relative * FTransform(Axis,Chest);
			Grip->SetWorldLocationAndRotation(Pose.GetLocation(),Pose.GetRotation());
			continue;
		}
		// Uncurl around the link before retracting. Keep the palm above the
		// iron on the way back to the same grip, including after interruption.
		const float Lift = FMath::Max(Hand.Lift,9.3f*FMath::SmoothStep(.105f,.43f,Tuck));
		if (Tuck>0.f)
		{
			const float Retract = FMath::SmoothStep(.42f,1.f,Tuck);
			Location.X = FMath::Lerp(Hand.X,CurrentXCm-4.f,Retract);
			// Withdraw straight back. The wrist already lies on the body side of the link.
			Location.Z += FLudingChainMath::GetBaseCatenaryZCm(Location.X)-FLudingChainMath::GetBaseCatenaryZCm(Hand.X)+Lift-Hand.Lift;
		}
		Grip->SetWorldLocationAndRotation(Location, Rotation);
		const float Open = FMath::Max(Hand.Open,.65f*FMath::SmoothStep(0.f,.38f,Tuck));
		if (Planting[Contact])
		{
			Grip->SetMorphTarget(TEXT("Plant"),Supports[Contact].Plant);
			Grip->SetMorphTarget(TEXT("LiftElbow"),.075f*Lift);
			if (Sign<0) Grip->SetMorphTarget(TEXT("LiftDressing"),.075f*Lift);
			continue;
		}
		Grip->SetMorphTarget(TEXT("ForwardReach"), FBridgeHandPath::TurnForOpening(Open));
		// Match the eight intervals baked from the sculpted finger poses.
		static const FName CurlKeys[]={TEXT("Curl01"),TEXT("Curl02"),TEXT("Curl03"),TEXT("Curl04"),
			TEXT("Curl05"),TEXT("Curl06"),TEXT("Curl07")};
		for (int32 I=0; I<7; ++I)
			Grip->SetMorphTarget(CurlKeys[I],FBridgeHandPath::CurlWeight(Open,I+1));
		const float Brace = FBridgeHandPath::Brace(Hand.X-CurrentXCm,Lift,HangBlend);
		Grip->SetMorphTarget(TEXT("BraceSleeve"),Brace);
		if (Sign<0) Grip->SetMorphTarget(TEXT("BraceDressing"),Brace);
		Grip->SetMorphTarget(TEXT("LiftElbow"), Lift*.1f);
		const int32 Side = Sign>0 ? 1 : 0;
		const bool bChangingRail=HandPath.Moving==Side && HandPath.Destination.Lane!=HandPath.Planted[Side].Lane;
		const float CrossWeight=bChangingRail ? Hand.Lift*.1f*(1.f-.66f*FMath::SmoothStep(0.f,.22f,HangBlend)) : 0.f;
		Grip->SetMorphTarget(TEXT("CrossSleeve"),CrossWeight);
		if (Sign<0) Grip->SetMorphTarget(TEXT("CrossDressing"),CrossWeight);
		if (Sign<0) Grip->SetMorphTarget(TEXT("LiftDressing"), Lift*.1f);
		Grip->SetMorphTarget(TEXT("Reach"),Open);
		const float Drop = .05f*HangBlend*(1.f-FMath::SmoothStep(0.f,6.f,Hand.Lift));
		Grip->SetMorphTarget(TEXT("DropSleeve"),Drop);
		Grip->SetMorphTarget(TEXT("DropSphere"),Drop);
		if (Sign<0) Grip->SetMorphTarget(TEXT("DropDressing"),Drop);
	}

	FPArmsGunMesh->SetVisibility(DrawBlend >= .32f);
	if (FPArmsGunMesh->IsVisible())
	{
		const float Raise = 1.f - FMath::SmoothStep(.32f,1.f,DrawBlend);
		const float Rest = ReloadTimer > 0 ? FMath::Sin(PI*ReloadTimer/1.35f) : 0;
		const float Breath = .25f*FMath::Sin(BattleTimeSec*2.4f);
		const FVector Framing = FMath::Lerp(FVector(42,13,-13), FVector(39,0,-13), FocusBlend);
		FPArmsGunMesh->SetRelativeLocationAndRotation(Framing + FVector(-Raise*16-RecoilKick*3, Raise*8-Rest*6, Breath-Raise*30-Rest*6),
			FRotator(RecoilKick*9-Raise*42, -Raise*8, -Rest*32 + Raise*20));
	}
}
