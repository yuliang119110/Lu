#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LudingTypes.h"
#include "LudingEnemyActor.generated.h"

class USkeletalMeshComponent;
class UStaticMeshComponent;
class UCapsuleComponent;
class USphereComponent;
class UPointLightComponent;
class UAnimSequence;
class USoundWave;
class ALudingHeroPawn;

UENUM()
enum class EEnemyCombatPhase : uint8
{
	Scanning,
	TelegraphAiming,
	FiringBurst,
	Reloading,
	HitStagger,
	KnockedDown
};

UCLASS()
class LUDINGBRIDGE1935_API ALudingEnemyActor : public AActor
{
	GENERATED_BODY()

public:
	ALudingEnemyActor();

	void ConfigureEnemy(ELudingEnemyRole InRole, const FString& InDisplayName, int32 InPreferredChainCenter, int32 InReserveCount);
	void ResetEnemyForRestart();
	void SuppressFromComradeFire(float DurationSec);

	bool ApplyBulletOrBlastDamage(float Damage, bool bHeadshot, bool bFromExplosion, ALudingHeroPawn* Attacker);

	bool IsAlive() const { return Phase != EEnemyCombatPhase::KnockedDown; }
	bool IsTelegraphingOrFiring(int32& OutMinChain, int32& OutMaxChain, bool& bOutIsFiring) const;
	ELudingEnemyRole GetRole() const { return EnemyRole; }
	FString GetEnemyDisplayName() const { return DisplayName; }

	USphereComponent* GetHeadHitbox() const { return HeadHitbox; }
	UCapsuleComponent* GetBodyHitbox() const { return BodyHitbox; }

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

private:
	void PlayOneAnim(UAnimSequence* Anim, bool bLoop);
	void FireBurstShot(ALudingHeroPawn* Hero);
	void TriggerOilDrumExplosion(ALudingHeroPawn* Attacker);

	UPROPERTY(EditAnywhere)
	ELudingEnemyRole EnemyRole = ELudingEnemyRole::MachineGunner;

	UPROPERTY(EditAnywhere)
	FString DisplayName = TEXT("东岸机枪手");

	UPROPERTY()
	USceneComponent* RootPivot;

	UPROPERTY()
	USkeletalMeshComponent* SoldierMesh;

	UPROPERTY()
	UStaticMeshComponent* PropWeaponOrDrumMesh;

	UPROPERTY()
	UCapsuleComponent* BodyHitbox;

	UPROPERTY()
	USphereComponent* HeadHitbox;

	UPROPERTY()
	UPointLightComponent* MuzzleWarningLight;

	UPROPERTY()
	UAnimSequence* AnimMGFire;

	UPROPERTY()
	UAnimSequence* AnimMGReload;

	UPROPERTY()
	UAnimSequence* AnimHitStagger;

	UPROPERTY()
	UAnimSequence* AnimKnockdown;

	UPROPERTY()
	USoundWave* SFXMGFire;

	UPROPERTY()
	USoundWave* SFXRicochet;

	UPROPERTY()
	USoundWave* SFXHitDown;

	UPROPERTY()
	USoundWave* SFXExplosion;

	EEnemyCombatPhase Phase = EEnemyCombatPhase::Scanning;
	float MaxHealth = 100.0f;
	float Health = 100.0f;
	float PhaseTimer = 1.5f;
	float BurstShotCooldown = 0.0f;
	float SuppressedTimer = 0.0f;

	int32 PreferredChain = 4;
	int32 LockedChainCenter = 4;
	int32 InitialReserves = 1;
	int32 RemainingReserves = 1;
	float ReserveRespawnTimer = 0.0f;
	FVector SpawnOrigin = FVector::ZeroVector;
};
