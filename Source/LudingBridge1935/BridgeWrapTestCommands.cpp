// Deterministic interruption and inventory checks in Play In Editor only.
#if WITH_EDITOR
#include "LudingHeroPawn.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"

namespace
{
ALudingHeroPawn* WrapTestHero(UWorld* World)
{
    if (!World || World->WorldType!=EWorldType::PIE) return nullptr;
    return Cast<ALudingHeroPawn>(UGameplayStatics::GetPlayerPawn(World,0));
}
FAutoConsoleCommandWithWorld WrapInterrupt(
    TEXT("Bridge.Test.WrapInterrupt"),TEXT("PIE only: apply a nonlethal hit through the gameplay damage path."),
    FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
    {
        if (ALudingHeroPawn* Hero=WrapTestHero(World))
            if (Hero->GetHUDState().Health>24.f)
                Hero->ReceiveEnemyBulletDamage(24.f,Hero->GetActorLocation(),TEXT("包扎测试"));
    }));
FAutoConsoleCommandWithWorld WrapReport(
    TEXT("Bridge.Test.WrapReport"),TEXT("PIE only: report bandage stock, health and progress."),
    FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
    {
        if (const ALudingHeroPawn* Hero=WrapTestHero(World))
        {
            const FLudingHUDSnapshot& State=Hero->GetHUDState();
            UE_LOG(LogTemp,Display,TEXT("WrapTestReport %d %.2f %.4f %d"),State.Bandages,State.Health,State.WrapProgress,int32(State.bBandaging));
        }
    }));
}
#endif
