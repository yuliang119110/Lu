#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "LudingTypes.h"
#include "BridgePullGesture.h"
#include "BridgeDeckJump.h"
#include "BridgeHandPath.h"
#include "BridgeWrapPlayback.h"
#include "LudingHeroPawn.generated.h"

struct FInputActionValue;
class USkeletalMesh;
class UCameraComponent;
class USkeletalMeshComponent;
class UStaticMeshComponent;
class UPointLightComponent;
class UMaterialInterface;
class UAudioComponent;
class UInstancedStaticMeshComponent;
class UAnimSequence;
class USoundWave;

USTRUCT()
struct FLudingHUDSnapshot
{
	GENERATED_BODY()

	float Health = 100.0f;
	float MaxHealth = 100.0f;
	float Stamina = 100.0f;
	float MaxStamina = 100.0f;
	float ProgressMeters = 0.0f;
	float CheckpointMeters = 2.64f;
	float BestSeconds = 0.f;
	float PullTime = 1.f;
	int32 BestRun = 0;
	int32 CurrentRun = 0;
	int32 Retries = 0;
	bool bNewBest = false;
	bool bGuide = false;
	bool bGapBlocked = false;
	bool bSupplied = false;
	bool bMoving = false;
	int32 CurrentChainNumber = 5; // 1..9
	int32 CurrentStage = 1;       // 1..4
	FString StageTitle;
	FString ObjectiveText;

	bool bWeaponDrawn = false;
	bool bAimingADS = false;
	bool bReloading = false;
	bool bLowHanging = false;
	bool bBandaging = false;
	bool bThirdPerson = false;
	bool bDead = false;
	bool bVictory = false;

	int32 AmmoInMag = 10;
	int32 ReserveAmmo = 40;
	int32 Grenades = 3;
	int32 Bandages = 2;
	float ComradeCoverCooldown = 0.0f;

	bool bMGLaneWarning = false;
	bool bMGFiringNow = false;
	int32 WarnMinChainNum = 4;
	int32 WarnMaxChainNum = 6;
	bool bPlayerInDangerLane = false;
	bool bHotChainBurning = false;
	bool bNearBrokenGap = false;
	bool bNearHeat = false;
	float WrapProgress = 0.0f;
	int32 PullStreak = 0;
	bool bXR = false;
	int NextHand = 0;
	bool bOnBeat = false;
	int32 WarningMask = 0;
	int32 FiringMask = 0;

	float DamageFlashAlpha = 0.0f;
	float HitMarkerAlpha = 0.0f;
	bool bLastHitHeadshot = false;
	float AimSpreadPx = 10.0f;

	FString ToastText;
	FLinearColor ToastColor = FLinearColor::White;
	float ToastAlpha = 0.0f;

	int32 EnemiesKnockedDown = 0;
	int32 TotalActiveEnemies = 0;
	int32 HeadshotKills = 0;
	int32 ShotsFired = 0;
	int32 ShotsHit = 0;
	float ElapsedBattleSeconds = 0.0f;
	FString TacticalRank;
};

UCLASS()
class LUDINGBRIDGE1935_API ALudingHeroPawn : public APawn
{
	GENERATED_BODY()

public:
	ALudingHeroPawn();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaTime) override;
	virtual void CalcCamera(float DeltaTime, FMinimalViewInfo& View) override;
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

	int32 GetCurrentChainIndex() const { return ChainIndex; }
	bool IsLowHangingDodge() const { return bIsLowHanging; }
	bool IsOnFootStage4() const { return bStage4InfantryMode; }
	bool IsPlayerDead() const { return bIsDead; }
	bool IsGameFinished() const { return bIsVictory; }

	void ReceiveEnemyBulletDamage(float Damage, const FVector& SourceLoc, const FString& AttackerName);
	void NotifyEnemyKnockedDown(const FString& EnemyName, bool bHeadshot, bool bExplosion, bool bIsMG, bool bPermanentlySilenced);
	void NotifyTorchIgnitorKilled() { bTorchBearerAlive = false; }
	void NotifyTacticalToast(const FString& Msg, const FLinearColor& Color);

	const FLudingHUDSnapshot& GetHUDState() const { return HUDState; }

	// 供自动化测试或输入绑定直接触发战术动作
	void ActionToggleWeapon();
	void ActionFireWeapon();
	void ActionThrowGrenade();
	void ActionUseBandage();
	void ActionCallComradeCover();
	void ActionHopChain(int32 DeltaChain);
	void ActionToggleViewMode();
	void ActionRetryOrRestart(bool bFullRestart);

private:
#if WITH_EDITOR
	friend struct FBridgeTravelProbe;
#endif
	void InputMoveForward(const FInputActionValue& Val);
	void InputMoveRight(const FInputActionValue& Val);
	void InputLookYaw(float Val);
	void InputLookPitch(float Val);
	void PullChain(int32 Hand);
	void ToggleGuide();
	void InputPullLeftHand();
	void InputPullRightHand();
	void InputHopLeft();
	void InputHopRight();
	void InputAimPressed();
	void InputAimReleased();
	void InputReload();
	void InputLungeOrJump();
	void InputLowHangPressed();
	void InputLowHangReleased();
	void InputRetryCheckpoint();
	void InputToggleBattleMap();
	void InputToggleMenuGuide();
	void InputFullRestart();

	void UpdateWeatherAndBridgeFX(float DeltaTime);
	void UpdateHUDState(float DeltaTime);
	void SetBodyAnim(UAnimSequence* Anim, bool bLoop, float PlayRate = 1.0f);
	FString ComputeBattleRank() const;

	UPROPERTY()
	USceneComponent* RootPivot;
	UPROPERTY()
	USceneComponent* TrackingOrigin;
	FVector CalibratedHead = FVector::ZeroVector;
	FVector TrackedHead = FVector::ZeroVector;
	FRotator TrackingYaw = FRotator::ZeroRotator;
	bool bHeadValid = false, bRecenter = false;
	float GestureSeconds = 0.f;
	float GripPulseTime[2]{};
	void UpdateTracking(float DeltaTime);
	void PulseGrip(int32 Index,float Strength);
	void FinishGesture();
	bool bTrackedView = false;
	bool bGestureHeld = false;
	FBridgePullGesture Gesture;
	void StartGesture();
	void EndGesture();
	void UpdateGesture(float DeltaTime);
	bool AcceptMouse(float Value) const;
	bool bDressed = false;
	FBridgeWrapPlayback WrapPlayback;

	UPROPERTY()
	USkeletalMeshComponent* LeftGrip;

	UPROPERTY()
	USkeletalMeshComponent* RightGrip;

	void UpdateBridgeHands(float DeltaTime, bool bShowProp);
	float DrawBlend = 0.0f;
	float FocusBlend = 0.0f;
	float HangBlend = 0.0f;
	float StandBlend = 0.0f;
	float DeckHeading = 0.f;
	float LungeTime = 0.0f;
	float PullInterval = 1.0f;
	int32 Rhythm = 0;
	int32 BestRun = 0, CurrentRun = 0, Retries = 0;
	float BestSeconds = 0.f;
	bool bNewBest = false, bSupplied = false;
	bool bGapBlocked = false;
	bool bStickLatched = false;
	UPROPERTY()
	USkeletalMesh* ClaspL = nullptr;
	UPROPERTY()
	USkeletalMesh* ClaspR = nullptr;
	UPROPERTY()
	USkeletalMesh* PlantL = nullptr;
	UPROPERTY()
	USkeletalMesh* PlantR = nullptr;
	UPROPERTY()
	UMaterialInterface* InsideElbow = nullptr;
	int32 SwitchedSleeve[2] = {INDEX_NONE,INDEX_NONE};
	UPROPERTY()
	USkeletalMesh* DressingL = nullptr;
	UPROPERTY()
	USkeletalMesh* DressingR = nullptr;
	FBridgeHandPath HandPath;
	float StickForward = 0.f;
	float StickRight = 0.f;

	UPROPERTY()
	USkeletalMeshComponent* FPArmsGunMesh;

	UPROPERTY()
	USkeletalMeshComponent* TPBodyMesh;

	UPROPERTY()
	USkeletalMeshComponent* TPBodyGauze;

	UPROPERTY()
	UCameraComponent* PlayerCamera;

	UPROPERTY()
	UStaticMeshComponent* ViewModelC96Mesh;

	UPROPERTY()
	UStaticMeshComponent* ThirdPersonC96Mesh;

	UPROPERTY()
	UPointLightComponent* MuzzleFlashLight;

	UPROPERTY()
	UAudioComponent* AmbientStormAudio;

	UPROPERTY()
	UInstancedStaticMeshComponent* RainStreakISM;

	UPROPERTY()
	UInstancedStaticMeshComponent* FirePlumeISM;

	UPROPERTY()
	UInstancedStaticMeshComponent* BlackSmokeISM;

	UPROPERTY()
	UInstancedStaticMeshComponent* EmberSparkISM;

	// 动画资源
	UPROPERTY() UAnimSequence* AnimCrawl;
	UPROPERTY() UAnimSequence* AnimDeck;
	UPROPERTY() UAnimSequence* AnimLowHang;
	UPROPERTY() UAnimSequence* AnimPistolDraw;
	UPROPERTY() UAnimSequence* AnimPistolAim;
	UPROPERTY() UAnimSequence* AnimPistolFire;
	UPROPERTY() UAnimSequence* AnimGrenadeThrow;
	UPROPERTY() UAnimSequence* AnimStandPistol;
	UPROPERTY() UAnimSequence* AnimSprint;
	UPROPERTY(VisibleInstanceOnly, Transient, Category="Bridge|Motion") UAnimSequence* ActiveBodyAnim;

	// 音效资源
	UPROPERTY() USoundWave* SFXChainGrab;
	UPROPERTY() USoundWave* SFXC96Fire;
	UPROPERTY() USoundWave* SFXHeartbeat;
	UPROPERTY() USoundWave* SFXRicochet;

	// 核心运动与铁索状态
	int32 ChainIndex = 4;        // 0..8 -> 默认正中 5 号底索
	int32 FromChainIndex = 4;
	int32 TargetChainIndex = 4;
	float LateralHopTimer = 0.0f;
	float LateralHopDuration = 0.34f;
	FBridgeTraverse Traverse;

	float CrawlBaseXCm = 40.0f;
	float CurrentXCm = 40.0f;
	float CurrentYCm = 0.0f;
	float CurrentZCm = 0.0f;

	float MoveForwardInput = 0.0f;
	float MoveRightInput = 0.0f;
	float ViewYawDeg = 0.0f;
	float ViewPitchDeg = -10.0f;

	float SurgeBoostSpeed = 0.0f;
	int32 LastPullHand = 0; // -1 左手 Q, +1 右手 E
	float PullBounce = 0.0f;

	bool bStage4InfantryMode = false;
	FBridgeDeckJump DeckJump;

	// 战斗与生存状态
	float Health = 100.0f;
	float MaxHealth = 100.0f;
	float Stamina = 100.0f;
	float MaxStamina = 100.0f;

	bool bWeaponStanceToggled = false;
	bool bRightMouseAimHeld = false;
	bool bIsLowHanging = false;
	bool bThirdPersonView = false;
	bool bIsDead = false;
	bool bIsVictory = false;
	bool bTorchBearerAlive = true;

	int32 AmmoInMag = 10;
	int32 ReserveAmmo = 40;
	int32 GrenadeCount = 3;
	int32 BandageCount = 2;

	float FireCooldown = 0.0f;
	float RecoilKick = 0.0f;
	float MuzzleFlashTimer = 0.0f;
	float ReloadTimer = 0.0f;
	float BandageTimer = 0.0f;
	float GrenadeAnimTimer = 0.0f;
	float ComradeCoverCooldown = 0.0f;
	float HeartbeatCooldown = 0.0f;
	float HotChainBurnTick = 0.0f;
	float GapPenaltyCooldown = 0.0f;
	float DamageGraceTimer = 0.0f;

	float CheckpointXCm = 40.0f;
	int32 CheckpointChain = 4;

	float DamageFlash = 0.0f;
	float HitMarkerTimer = 0.0f;
	bool bLastHitWasHeadshot = false;
	float ToastTimer = 0.0f;
	FString CurrentToast;
	FLinearColor CurrentToastColor = FLinearColor::White;

	int32 TotalKills = 0;
	int32 TotalHeadshots = 0;
	int32 ShotsFired = 0;
	int32 ShotsHit = 0;
	float BattleTimeSec = 0.0f;

	TArray<FTransform> WeatherTransforms;
	TArray<FVector> RainOffsets;
	FRandomStream WeatherRandom{19350529};
	float NextPlumeUpdate = 0.f;
	float AmbientCrossfireTimer = 0.4f;
	FLudingHUDSnapshot HUDState;
};
