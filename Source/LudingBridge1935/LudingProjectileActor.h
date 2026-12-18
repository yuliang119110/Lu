#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LudingProjectileActor.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;
class USoundWave;

UCLASS()
class LUDINGBRIDGE1935_API ALudingTracerActor : public AActor
{
	GENERATED_BODY()

public:
	ALudingTracerActor();

	void InitTracer(const FVector& Start, const FVector& End, const FLinearColor& Color, float SpeedCmPerSec, bool bSparkAtEnd);

	virtual void Tick(float DeltaTime) override;

private:
	UPROPERTY()
	UStaticMeshComponent* TracerMesh;

	UPROPERTY()
	UPointLightComponent* GlowLight;

	FVector TargetLocation;
	FVector MoveDir;
	float MoveSpeed = 16000.0f;
	float RemainingDist = 0.0f;
	bool bSpawnImpactSpark = false;
	bool bImpacted = false;
	float ImpactHoldTimer = 0.0f;
};

UCLASS()
class LUDINGBRIDGE1935_API ALudingGrenadeActor : public AActor
{
	GENERATED_BODY()

public:
	ALudingGrenadeActor();

	void InitThrow(const FVector& InitialVelocity, AActor* InstigatorPawn);

	virtual void Tick(float DeltaTime) override;

private:
	void Detonate();

	UPROPERTY()
	UStaticMeshComponent* GrenadeMesh;

	UPROPERTY()
	UPointLightComponent* BlastLight;

	UPROPERTY()
	USoundWave* ExplosionSFX;

	FVector Velocity = FVector::ZeroVector;
	float FuseTimer = 1.65f;
	bool bExploded = false;
	float PostBlastTimer = 0.0f;
};
