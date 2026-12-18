#include "LudingEnemyActor.h"
#include "LudingHeroPawn.h"
#include "LudingProjectileActor.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SphereComponent.h"
#include "Components/PointLightComponent.h"
#include "Animation/AnimSequence.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"
#include "EngineUtils.h"

ALudingEnemyActor::ALudingEnemyActor()
{
	PrimaryActorTick.bCanEverTick = true;

	RootPivot = CreateDefaultSubobject<USceneComponent>(TEXT("RootPivot"));
	SetRootComponent(RootPivot);

	BodyHitbox = CreateDefaultSubobject<UCapsuleComponent>(TEXT("BodyHitbox"));
	BodyHitbox->SetupAttachment(RootPivot);
	BodyHitbox->InitCapsuleSize(38.0f, 76.0f);
	BodyHitbox->SetRelativeLocation(FVector(0.0f, 0.0f, 74.0f));
	BodyHitbox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	BodyHitbox->SetCollisionResponseToAllChannels(ECR_Ignore);
	BodyHitbox->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	HeadHitbox = CreateDefaultSubobject<USphereComponent>(TEXT("HeadHitbox"));
	HeadHitbox->SetupAttachment(RootPivot);
	HeadHitbox->InitSphereRadius(22.0f);
	HeadHitbox->SetRelativeLocation(FVector(0.0f, 0.0f, 134.0f));
	HeadHitbox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	HeadHitbox->SetCollisionResponseToAllChannels(ECR_Ignore);
	HeadHitbox->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	SoldierMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("SoldierMesh"));
	SoldierMesh->SetupAttachment(RootPivot);
	SoldierMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SoldierMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

	PropWeaponOrDrumMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PropWeaponOrDrumMesh"));
	PropWeaponOrDrumMesh->SetupAttachment(RootPivot);
	PropWeaponOrDrumMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	MuzzleWarningLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("MuzzleWarningLight"));
	MuzzleWarningLight->SetupAttachment(RootPivot);
	MuzzleWarningLight->SetRelativeLocation(FVector(-65.0f, 0.0f, 105.0f));
	MuzzleWarningLight->SetIntensity(0.0f);
	MuzzleWarningLight->SetLightColor(FLinearColor(1.0f, 0.45f, 0.10f));
	MuzzleWarningLight->SetAttenuationRadius(650.0f);
	MuzzleWarningLight->SetCastShadows(false);
}

void ALudingEnemyActor::ConfigureEnemy(ELudingEnemyRole InRole, const FString& InDisplayName, int32 InPreferredChainCenter, int32 InReserveCount)
{
	EnemyRole = InRole;
	DisplayName = InDisplayName;
	PreferredChain = FMath::Clamp(InPreferredChainCenter, 1, 7);
	InitialReserves = InReserveCount;
	RemainingReserves = InReserveCount;
}

void ALudingEnemyActor::BeginPlay()
{
	Super::BeginPlay();
	SpawnOrigin = GetActorLocation();

	AnimMGFire     = Cast<UAnimSequence>(StaticLoadObject(UAnimSequence::StaticClass(), nullptr, TEXT("/Game/Art/Characters/Anim_Enemy_MG_Fire.Anim_Enemy_MG_Fire")));
	AnimMGReload   = Cast<UAnimSequence>(StaticLoadObject(UAnimSequence::StaticClass(), nullptr, TEXT("/Game/Art/Characters/Anim_Enemy_MG_Reload.Anim_Enemy_MG_Reload")));
	AnimHitStagger = Cast<UAnimSequence>(StaticLoadObject(UAnimSequence::StaticClass(), nullptr, TEXT("/Game/Art/Characters/Anim_Enemy_HitStagger.Anim_Enemy_HitStagger")));
	AnimKnockdown  = Cast<UAnimSequence>(StaticLoadObject(UAnimSequence::StaticClass(), nullptr, TEXT("/Game/Art/Characters/Anim_Enemy_KnockdownDeath.Anim_Enemy_KnockdownDeath")));

	SFXMGFire    = Cast<USoundWave>(StaticLoadObject(USoundWave::StaticClass(), nullptr, TEXT("/Game/Audio/SFX_ZB26Burst.SFX_ZB26Burst")));
	SFXRicochet  = Cast<USoundWave>(StaticLoadObject(USoundWave::StaticClass(), nullptr, TEXT("/Game/Audio/SFX_ChainRicochet.SFX_ChainRicochet")));
	SFXHitDown   = Cast<USoundWave>(StaticLoadObject(USoundWave::StaticClass(), nullptr, TEXT("/Game/Audio/SFX_EnemyHitDown.SFX_EnemyHitDown")));
	SFXExplosion = Cast<USoundWave>(StaticLoadObject(USoundWave::StaticClass(), nullptr, TEXT("/Game/Audio/SFX_Explosion.SFX_Explosion")));

	if (EnemyRole == ELudingEnemyRole::ExplosiveOilDrum)
	{
		SoldierMesh->SetVisibility(false);
		HeadHitbox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		BodyHitbox->SetCapsuleSize(38.0f, 52.0f);
		BodyHitbox->SetRelativeLocation(FVector(0.0f, 0.0f, 46.0f));
		if (UStaticMesh* DrumSM = Cast<UStaticMesh>(StaticLoadObject(UStaticMesh::StaticClass(), nullptr, TEXT("/Game/Art/Props/SM_ExplosiveOilDrum.SM_ExplosiveOilDrum"))))
		{
			PropWeaponOrDrumMesh->SetStaticMesh(DrumSM);
			if (UMaterialInterface* DrumMat = Cast<UMaterialInterface>(StaticLoadObject(UMaterialInterface::StaticClass(), nullptr, TEXT("/Game/Materials/MI_ExplosiveDrum.MI_ExplosiveDrum"))))
			{
				PropWeaponOrDrumMesh->SetMaterial(0, DrumMat);
			}
		}
		MaxHealth = 30.0f;
		Health = 30.0f;
		return;
	}

	if (USkeletalMesh* EnemySK = Cast<USkeletalMesh>(StaticLoadObject(USkeletalMesh::StaticClass(), nullptr, TEXT("/Game/Art/Characters/SK_EnemyDefender.SK_EnemyDefender"))))
	{
		SoldierMesh->SetSkeletalMeshAsset(EnemySK);
		SoldierMesh->SetRelativeRotation(FRotator(0.0f, 90.0f, 0.0f));
		PlayOneAnim(AnimMGFire, true);
		SoldierMesh->TickAnimation(0.05f, false);
		SoldierMesh->RefreshBoneTransforms();

		// 实测双手中心相对 pelvis 的真实射击朝向，精确对齐西桥头 (-X, Yaw=180°)
		const FVector Pel = SoldierMesh->GetSocketLocation(TEXT("pelvis"));
		const FVector HandsMid = 0.5f * (SoldierMesh->GetSocketLocation(TEXT("L_Hand")) + SoldierMesh->GetSocketLocation(TEXT("R_Hand")));
		FVector FwdDir = (HandsMid - Pel);
		FwdDir.Z = 0.0f;
		if (!FwdDir.IsNearlyZero())
		{
			const float CurYaw = FwdDir.Rotation().Yaw;
			SoldierMesh->AddRelativeRotation(FRotator(0.0f, 180.0f - CurYaw, 0.0f));
		}
	}

	if (EnemyRole == ELudingEnemyRole::MachineGunner)
	{
		MaxHealth = 90.0f;
		if (UStaticMesh* ZB26 = Cast<UStaticMesh>(StaticLoadObject(UStaticMesh::StaticClass(), nullptr, TEXT("/Game/Art/Fortress/SM_MG_ZB26.SM_MG_ZB26"))))
		{
			PropWeaponOrDrumMesh->SetStaticMesh(ZB26);
			PropWeaponOrDrumMesh->SetRelativeLocation(FVector(-48.0f, 0.0f, 88.0f));
			PropWeaponOrDrumMesh->SetRelativeRotation(FRotator(0.0f, 90.0f, 0.0f));
		}
	}
	else
	{
		MaxHealth = 65.0f;
		if (UStaticMesh* Rifle = Cast<UStaticMesh>(StaticLoadObject(UStaticMesh::StaticClass(), nullptr, TEXT("/Game/Art/Props/SM_Hanyang88.SM_Hanyang88"))))
		{
			PropWeaponOrDrumMesh->SetStaticMesh(Rifle);
			PropWeaponOrDrumMesh->SetRelativeLocation(FVector(-38.0f, 8.0f, 96.0f));
			PropWeaponOrDrumMesh->SetRelativeRotation(FRotator(0.0f, 180.0f, 0.0f));
		}
	}

	ResetEnemyForRestart();
}

void ALudingEnemyActor::ResetEnemyForRestart()
{
	Health = MaxHealth;
	RemainingReserves = InitialReserves;
	ReserveRespawnTimer = 0.0f;
	SuppressedTimer = 0.0f;
	SetActorLocation(SpawnOrigin);

	if (EnemyRole == ELudingEnemyRole::ExplosiveOilDrum)
	{
		Phase = EEnemyCombatPhase::Scanning;
		PropWeaponOrDrumMesh->SetVisibility(true);
		BodyHitbox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		MuzzleWarningLight->SetIntensity(6.0f);
		MuzzleWarningLight->SetLightColor(FLinearColor(1.0f, 0.25f, 0.05f));
		return;
	}

	SoldierMesh->SetVisibility(true);
	SoldierMesh->SetRelativeLocation(FVector::ZeroVector);
	if (EnemyRole != ELudingEnemyRole::MachineGunner)
	{
		PropWeaponOrDrumMesh->SetVisibility(true);
	}
	BodyHitbox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	HeadHitbox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Phase = EEnemyCombatPhase::Scanning;
	// 按横向站位错开各火力点首轮扫射时间，形成有节奏的交替交叉火力网而非同时齐射秒杀
	const float StaggerOffset = FMath::Abs(SpawnOrigin.Y) * 0.012f;
	PhaseTimer = FMath::FRandRange(1.4f, 3.2f) + StaggerOffset;
	MuzzleWarningLight->SetIntensity(0.0f);
	PlayOneAnim(AnimMGReload, true);
}

void ALudingEnemyActor::SuppressFromComradeFire(float DurationSec)
{
	if (!IsAlive() || EnemyRole == ELudingEnemyRole::ExplosiveOilDrum)
	{
		return;
	}
	SuppressedTimer = FMath::Max(SuppressedTimer, DurationSec);
	Phase = EEnemyCombatPhase::Reloading;
	PhaseTimer = DurationSec;
	MuzzleWarningLight->SetIntensity(0.0f);
	PlayOneAnim(AnimMGReload, true);
}

bool ALudingEnemyActor::IsTelegraphingOrFiring(int32& OutMinChain, int32& OutMaxChain, bool& bOutIsFiring) const
{
	if (!IsAlive() || EnemyRole == ELudingEnemyRole::ExplosiveOilDrum)
	{
		return false;
	}
	if (Phase == EEnemyCombatPhase::TelegraphAiming || Phase == EEnemyCombatPhase::FiringBurst)
	{
		const int32 HalfSpan = (EnemyRole == ELudingEnemyRole::MachineGunner) ? 1 : 0;
		OutMinChain = FMath::Clamp(LockedChainCenter - HalfSpan, 0, 8);
		OutMaxChain = FMath::Clamp(LockedChainCenter + HalfSpan, 0, 8);
		bOutIsFiring = (Phase == EEnemyCombatPhase::FiringBurst);
		return true;
	}
	return false;
}

void ALudingEnemyActor::PlayOneAnim(UAnimSequence* Anim, bool bLoop)
{
	if (SoldierMesh && Anim)
	{
		SoldierMesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
		SoldierMesh->PlayAnimation(Anim, bLoop);
	}
}

void ALudingEnemyActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// 头盔受击碰撞球实时跟随 head 骨骼，保证蹲下/后仰时爆头判定 100% 精准
	if (IsAlive() && EnemyRole != ELudingEnemyRole::ExplosiveOilDrum && SoldierMesh && SoldierMesh->GetSkeletalMeshAsset())
	{
		const FVector HeadWorld = SoldierMesh->GetBoneLocation(TEXT("head"));
		if (!HeadWorld.IsNearlyZero())
		{
			HeadHitbox->SetWorldLocation(HeadWorld + FVector(0.0f, 0.0f, 8.0f));
		}
	}

	if (EnemyRole == ELudingEnemyRole::ExplosiveOilDrum)
	{
		return;
	}

	ALudingHeroPawn* Hero = Cast<ALudingHeroPawn>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Hero)
	{
		return;
	}

	// 已击倒状态：若该机枪堡还有 1 名预备队敌兵，22 秒后补位重开火（给玩家持续压制与推进动力；预备队也击毙后彻底哑火！）
	if (Phase == EEnemyCombatPhase::KnockedDown)
	{
		MuzzleWarningLight->SetIntensity(0.0f);
		if (RemainingReserves > 0 && !Hero->IsGameFinished())
		{
			ReserveRespawnTimer -= DeltaTime;
			if (ReserveRespawnTimer <= 0.0f)
			{
				RemainingReserves--;
				Health = MaxHealth;
				Phase = EEnemyCombatPhase::Reloading;
				PhaseTimer = 2.2f;
				BodyHitbox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
				HeadHitbox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
				if (EnemyRole != ELudingEnemyRole::MachineGunner) PropWeaponOrDrumMesh->SetVisibility(true);
				PlayOneAnim(AnimMGReload, true);
				Hero->NotifyTacticalToast(FString::Printf(TEXT("【敌情】敌预备队补入【%s】！可再次将其彻底击毙！"), *DisplayName), FLinearColor(1.0f, 0.72f, 0.25f));
			}
		}
		return;
	}

	if (Hero->IsPlayerDead() || Hero->IsGameFinished())
	{
		MuzzleWarningLight->SetIntensity(0.0f);
		return;
	}

	if (SuppressedTimer > 0.0f)
	{
		SuppressedTimer -= DeltaTime;
		MuzzleWarningLight->SetIntensity(0.0f);
		return;
	}

	PhaseTimer -= DeltaTime;

	switch (Phase)
	{
	case EEnemyCombatPhase::Scanning:
		MuzzleWarningLight->SetIntensity(0.0f);
		if (PhaseTimer <= 0.0f && Hero->GetActorLocation().X >= 450.0f)
		{
			// 锁定主角当前铁索或机枪负责扇区（机枪手偏向追踪主角所在铁索，步枪手点射）
			LockedChainCenter = (FMath::FRand() < 0.68f) ? Hero->GetCurrentChainIndex() : PreferredChain;
			LockedChainCenter = FMath::Clamp(LockedChainCenter, 0, 8);
			Phase = EEnemyCombatPhase::TelegraphAiming;
			PhaseTimer = (EnemyRole == ELudingEnemyRole::MachineGunner) ? 1.45f : 1.75f;
			PlayOneAnim(AnimMGFire, true);
		}
		break;

	case EEnemyCombatPhase::TelegraphAiming:
		// 枪口探照橙红强闪预警 1.45s，给玩家按 A/D 换索、按 C 低伏或拔驳壳枪爆头反制的公平博弈时间！
		{
			const float Pulse = 0.5f + 0.5f * FMath::Sin(GetWorld()->GetTimeSeconds() * 22.0f);
			MuzzleWarningLight->SetLightColor(FLinearColor(1.0f, 0.35f, 0.06f));
			MuzzleWarningLight->SetIntensity(8.0f + 16.0f * Pulse);
			if (PhaseTimer <= 0.0f)
			{
				Phase = EEnemyCombatPhase::FiringBurst;
				PhaseTimer = (EnemyRole == ELudingEnemyRole::MachineGunner) ? 2.15f : 0.85f;
				BurstShotCooldown = 0.0f;
			}
		}
		break;

	case EEnemyCombatPhase::FiringBurst:
		{
			BurstShotCooldown -= DeltaTime;
			if (BurstShotCooldown <= 0.0f)
			{
				BurstShotCooldown = (EnemyRole == ELudingEnemyRole::MachineGunner) ? 0.24f : 0.45f;
				FireBurstShot(Hero);
			}
			if (PhaseTimer <= 0.0f)
			{
				Phase = EEnemyCombatPhase::Reloading;
				PhaseTimer = (EnemyRole == ELudingEnemyRole::MachineGunner) ? 3.25f : 3.60f;
				MuzzleWarningLight->SetIntensity(0.0f);
				PlayOneAnim(AnimMGReload, true);
			}
		}
		break;

	case EEnemyCombatPhase::Reloading:
		MuzzleWarningLight->SetIntensity(0.0f);
		if (PhaseTimer <= 0.0f)
		{
			Phase = EEnemyCombatPhase::Scanning;
			PhaseTimer = FMath::FRandRange(0.7f, 1.8f);
		}
		break;

	case EEnemyCombatPhase::HitStagger:
		MuzzleWarningLight->SetIntensity(0.0f);
		if (PhaseTimer <= 0.0f)
		{
			Phase = EEnemyCombatPhase::Reloading;
			PhaseTimer = 1.6f;
			PlayOneAnim(AnimMGReload, true);
		}
		break;

	default:
		break;
	}
}

void ALudingEnemyActor::FireBurstShot(ALudingHeroPawn* Hero)
{
	if (!Hero)
	{
		return;
	}

	MuzzleWarningLight->SetLightColor(FLinearColor(1.0f, 0.68f, 0.22f));
	MuzzleWarningLight->SetIntensity(26.0f);

	const FVector MuzzleLoc = GetActorLocation() + FVector(-68.0f, 0.0f, 98.0f);
	if (SFXMGFire)
	{
		UGameplayStatics::PlaySoundAtLocation(this, SFXMGFire, MuzzleLoc, 0.85f);
	}

	const int32 HalfSpan = (EnemyRole == ELudingEnemyRole::MachineGunner) ? 1 : 0;
	const int32 ShotChain = FMath::Clamp(LockedChainCenter + FMath::RandRange(-HalfSpan, HalfSpan), 0, 8);
	const float HeroX = Hero->GetActorLocation().X;
	const float ImpactX = FMath::Clamp(HeroX + FMath::FRandRange(-240.0f, 320.0f), 0.0f, FLudingChainMath::BridgeSpanCm);
	const float ImpactY = FLudingChainMath::GetChainYCm(ShotChain) + FMath::FRandRange(-12.0f, 12.0f);
	const float ImpactZ = FLudingChainMath::GetBaseCatenaryZCm(ImpactX) + FMath::FRandRange(4.0f, 45.0f);
	const FVector ImpactPt(ImpactX, ImpactY, ImpactZ);

	if (ALudingTracerActor* Tracer = GetWorld()->SpawnActor<ALudingTracerActor>(MuzzleLoc, FRotator::ZeroRotator))
	{
		Tracer->InitTracer(MuzzleLoc, ImpactPt, FLinearColor(1.0f, 0.42f, 0.08f), 14500.0f, true);
	}

	// 若子弹落在玩家附近 6 米内播放清脆铁链跳弹声
	if (SFXRicochet && FMath::Abs(ImpactX - HeroX) < 600.0f && FMath::FRand() < 0.55f)
	{
		UGameplayStatics::PlaySoundAtLocation(this, SFXRicochet, ImpactPt, 0.72f);
	}

	// 判定是否命中主角：
	// 若主角处于该火力覆盖的铁索通道内：
	// - 正常匍匐/站立：高概率受创 (18~22 HP)
	// - 按住 C / Ctrl 低姿挂索悬垂躲避：体积降为 15%，绝大多数曳光弹从头顶铁环擦出火花飞过！
	const int32 HeroChain = Hero->GetCurrentChainIndex();
	if (HeroChain >= (LockedChainCenter - HalfSpan) && HeroChain <= (LockedChainCenter + HalfSpan))
	{
		// 按跨江距离真实衰减敌方百米远射命中率：西桥头起步段 (80~102m) 为火力威慑压制，越逼近东桥头交火越激烈！
		const float DistM = FMath::Max(5.0f, (GetActorLocation().X - HeroX) * 0.01f);
		const float DistAccuracyScale = FMath::GetMappedRangeValueClamped(FVector2D(25.0f, 92.0f), FVector2D(0.95f, 0.20f), DistM);
		const float BaseHitProb = (Hero->IsLowHangingDodge() ? 0.08f : (Hero->IsOnFootStage4() ? 0.38f : 0.44f)) * DistAccuracyScale;
		if (FMath::FRand() < BaseHitProb)
		{
			const float Dmg = (EnemyRole == ELudingEnemyRole::MachineGunner) ? 16.0f : 12.0f;
			Hero->ReceiveEnemyBulletDamage(Dmg, GetActorLocation(), DisplayName);
		}
	}
}

bool ALudingEnemyActor::ApplyBulletOrBlastDamage(float Damage, bool bHeadshot, bool bFromExplosion, ALudingHeroPawn* Attacker)
{
	if (!IsAlive())
	{
		return false;
	}

	if (EnemyRole == ELudingEnemyRole::ExplosiveOilDrum)
	{
		Health = 0.0f;
		Phase = EEnemyCombatPhase::KnockedDown;
		TriggerOilDrumExplosion(Attacker);
		return true;
	}

	const float FinalDmg = bHeadshot ? (Damage * 2.8f) : Damage;
	Health -= FinalDmg;

	if (SFXHitDown)
	{
		UGameplayStatics::PlaySoundAtLocation(this, SFXHitDown, GetActorLocation(), 1.0f);
	}

	if (Health <= 0.0f)
	{
		Health = 0.0f;
		Phase = EEnemyCombatPhase::KnockedDown;
		MuzzleWarningLight->SetIntensity(0.0f);
		BodyHitbox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		HeadHitbox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		if (EnemyRole != ELudingEnemyRole::MachineGunner)
		{
			PropWeaponOrDrumMesh->SetVisibility(false); // 步枪手毙命脱手步枪
		}
		PlayOneAnim(AnimKnockdown, false);

		// 若击毙的是纵火兵，解除东桥头烧红铁索持续灼烧！
		if (EnemyRole == ELudingEnemyRole::TorchIgnitor && Attacker)
		{
			Attacker->NotifyTorchIgnitorKilled();
		}

		ReserveRespawnTimer = 22.0f;
		if (Attacker)
		{
			Attacker->NotifyEnemyKnockedDown(DisplayName, bHeadshot, bFromExplosion, EnemyRole == ELudingEnemyRole::MachineGunner, RemainingReserves == 0);
		}
		return true;
	}
	else
	{
		// 躯干受击硬直：立即打断敌军正在进行的机枪扫射！
		Phase = EEnemyCombatPhase::HitStagger;
		PhaseTimer = 0.65f;
		MuzzleWarningLight->SetIntensity(0.0f);
		PlayOneAnim(AnimHitStagger, false);
		return false;
	}
}

void ALudingEnemyActor::TriggerOilDrumExplosion(ALudingHeroPawn* Attacker)
{
	PropWeaponOrDrumMesh->SetVisibility(false);
	BodyHitbox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MuzzleWarningLight->SetIntensity(0.0f);

	if (SFXExplosion)
	{
		UGameplayStatics::PlaySoundAtLocation(this, SFXExplosion, GetActorLocation(), 1.35f);
	}

	// 生成可视化爆炸冲击波球体并掀翻周围 5.2 米内所有机枪手与纵火兵！
	if (ALudingGrenadeActor* VisualBoom = GetWorld()->SpawnActor<ALudingGrenadeActor>(GetActorLocation(), FRotator::ZeroRotator))
	{
		VisualBoom->InitThrow(FVector::ZeroVector, Attacker);
	}

	if (Attacker)
	{
		Attacker->NotifyTorchIgnitorKilled();
		Attacker->NotifyTacticalToast(TEXT("★ 引爆敌军桥头煤油桶！烈焰掀翻周边机枪掩体！"), FLinearColor(1.0f, 0.55f, 0.12f));
	}
}
