#include "LudingProjectileActor.h"
#include "LudingEnemyActor.h"
#include "LudingHeroPawn.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"
#include "EngineUtils.h"
#include "UObject/ConstructorHelpers.h"

ALudingTracerActor::ALudingTracerActor()
{
	PrimaryActorTick.bCanEverTick = true;

	TracerMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TracerMesh"));
	SetRootComponent(TracerMesh);
	TracerMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	TracerMesh->SetCastShadow(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (SphereFinder.Succeeded())
	{
		TracerMesh->SetStaticMesh(SphereFinder.Object);
	}
	TracerMesh->SetWorldScale3D(FVector(0.42f, 0.012f, 0.012f));

	GlowLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("GlowLight"));
	GlowLight->SetupAttachment(TracerMesh);
	GlowLight->SetIntensity(4.5f);
	GlowLight->SetAttenuationRadius(260.0f);
	GlowLight->SetCastShadows(false);
}

void ALudingTracerActor::InitTracer(const FVector& Start, const FVector& End, const FLinearColor& Color, float SpeedCmPerSec, bool bSparkAtEnd)
{
	SetActorLocation(Start);
	TargetLocation = End;
	const FVector Delta = End - Start;
	RemainingDist = Delta.Size();
	MoveDir = (RemainingDist > 1.0f) ? (Delta / RemainingDist) : FVector::ForwardVector;
	SetActorRotation(MoveDir.Rotation());
	MoveSpeed = FMath::Max(3000.0f, SpeedCmPerSec);
	bSpawnImpactSpark = bSparkAtEnd;

	GlowLight->SetLightColor(Color);
	UObject* EmissiveParent = StaticLoadObject(UMaterialInterface::StaticClass(), nullptr, TEXT("/Game/Materials/M_EmissiveTracer"));
	if (UMaterialInterface* Mat = Cast<UMaterialInterface>(EmissiveParent))
	{
		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Mat, this);
		MID->SetVectorParameterValue(TEXT("EmissiveColor"), Color * 14.0f);
		TracerMesh->SetMaterial(0, MID);
	}
}

void ALudingTracerActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!bImpacted)
	{
		const float Step = MoveSpeed * DeltaTime;
		if (Step >= RemainingDist)
		{
			SetActorLocation(TargetLocation);
			bImpacted = true;
			if (bSpawnImpactSpark)
			{
				TracerMesh->SetWorldScale3D(FVector(.082f, .009f, .009f));
				SetActorRotation(FRotator(52.f, FMath::FRandRange(0.f,360.f),0.f));
				GlowLight->SetIntensity(14.0f);
				ImpactHoldTimer = 0.11f;
			}
			else
			{
				Destroy();
			}
		}
		else
		{
			AddActorWorldOffset(MoveDir * Step);
			RemainingDist -= Step;
		}
	}
	else
	{
		ImpactHoldTimer -= DeltaTime;
		const float Fade = FMath::Clamp(ImpactHoldTimer / .11f, 0.f, 1.f);
		AddActorWorldOffset(GetActorForwardVector() * (135.f * Fade * DeltaTime));
		TracerMesh->SetWorldScale3D(FVector(.082f,.009f,.009f)*Fade);
		GlowLight->SetIntensity(FMath::Max(0.0f, ImpactHoldTimer * 120.0f));
		if (ImpactHoldTimer <= 0.0f)
		{
			Destroy();
		}
	}
}

ALudingGrenadeActor::ALudingGrenadeActor()
{
	PrimaryActorTick.bCanEverTick = true;

	GrenadeMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GrenadeMesh"));
	SetRootComponent(GrenadeMesh);
	GrenadeMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	UStaticMesh* GMesh = Cast<UStaticMesh>(StaticLoadObject(UStaticMesh::StaticClass(), nullptr, TEXT("/Game/Art/Props/SM_StickGrenade.SM_StickGrenade")));
	if (GMesh)
	{
		GrenadeMesh->SetStaticMesh(GMesh);
	}
	else
	{
		static ConstructorHelpers::FObjectFinder<UStaticMesh> CylFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
		if (CylFinder.Succeeded())
		{
			GrenadeMesh->SetStaticMesh(CylFinder.Object);
			GrenadeMesh->SetWorldScale3D(FVector(0.08f, 0.08f, 0.35f));
		}
	}

	BlastLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("BlastLight"));
	BlastLight->SetupAttachment(GrenadeMesh);
	BlastLight->SetIntensity(3.5f);
	BlastLight->SetLightColor(FLinearColor(1.0f, 0.55f, 0.15f));
	BlastLight->SetAttenuationRadius(1200.0f);
	BlastLight->SetCastShadows(false);

	ExplosionSFX = Cast<USoundWave>(StaticLoadObject(USoundWave::StaticClass(), nullptr, TEXT("/Game/Audio/SFX_Explosion.SFX_Explosion")));
}

void ALudingGrenadeActor::InitThrow(const FVector& InitialVelocity, AActor* InstigatorPawn)
{
	Velocity = InitialVelocity;
	SetInstigator(Cast<APawn>(InstigatorPawn));
}

void ALudingGrenadeActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!bExploded)
	{
		Velocity.Z -= 980.0f * DeltaTime;
		const FVector NextPos = GetActorLocation() + Velocity * DeltaTime;
		SetActorLocation(NextPos);
		AddActorLocalRotation(FRotator(520.0f * DeltaTime, 140.0f * DeltaTime, 280.0f * DeltaTime));

		FuseTimer -= DeltaTime;
		// 落到东桥头台面/碉堡掩体或引信到时即刻引爆
		if (FuseTimer <= 0.0f || (NextPos.X >= 9600.0f && NextPos.Z <= 40.0f) || NextPos.Z <= -450.0f)
		{
			Detonate();
		}
	}
	else
	{
		PostBlastTimer -= DeltaTime;
		const float Alpha = FMath::Clamp(PostBlastTimer / 0.45f, 0.0f, 1.0f);
		BlastLight->SetIntensity(48.0f * Alpha);
		GrenadeMesh->SetWorldScale3D(FVector(4.5f * (1.15f - Alpha)));
		if (PostBlastTimer <= 0.0f)
		{
			Destroy();
		}
	}
}

void ALudingGrenadeActor::Detonate()
{
	if (bExploded)
	{
		return;
	}
	bExploded = true;
	PostBlastTimer = 0.45f;

	if (ExplosionSFX)
	{
		UGameplayStatics::PlaySoundAtLocation(this, ExplosionSFX, GetActorLocation(), 1.25f);
	}
	else
	{
		ExplosionSFX = Cast<USoundWave>(StaticLoadObject(USoundWave::StaticClass(), nullptr, TEXT("/Game/Audio/SFX_Explosion.SFX_Explosion")));
		if (ExplosionSFX)
		{
			UGameplayStatics::PlaySoundAtLocation(this, ExplosionSFX, GetActorLocation(), 1.25f);
		}
	}

	// 将弹体切换为明亮火球材质
	if (UStaticMesh* Sphere = Cast<UStaticMesh>(StaticLoadObject(UStaticMesh::StaticClass(), nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"))))
	{
		GrenadeMesh->SetStaticMesh(Sphere);
	}
	if (UMaterialInterface* Mat = Cast<UMaterialInterface>(StaticLoadObject(UMaterialInterface::StaticClass(), nullptr, TEXT("/Game/Materials/M_EmissiveTracer"))))
	{
		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Mat, this);
		MID->SetVectorParameterValue(TEXT("EmissiveColor"), FLinearColor(18.0f, 6.5f, 1.2f, 1.0f));
		GrenadeMesh->SetMaterial(0, MID);
	}

	// 范围杀伤半径 580cm 内的所有敌军机枪手/步枪手与煤油桶！
	ALudingHeroPawn* Hero = Cast<ALudingHeroPawn>(GetInstigator());
	for (TActorIterator<ALudingEnemyActor> It(GetWorld()); It; ++It)
	{
		ALudingEnemyActor* Enemy = *It;
		if (Enemy && Enemy->IsAlive())
		{
			const float Dist = FVector::Dist(GetActorLocation(), Enemy->GetActorLocation());
			if (Dist <= 580.0f)
			{
				Enemy->ApplyBulletOrBlastDamage(160.0f, false, true, Hero);
			}
		}
	}
}
