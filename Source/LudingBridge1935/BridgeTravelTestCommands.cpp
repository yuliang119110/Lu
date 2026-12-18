// Reproduce an exact contact phase in PIE. Non-editor targets omit this command.
#if WITH_EDITOR
#include "LudingHeroPawn.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"

struct FBridgeTravelProbe
{
    static void Stage(const TArray<FString>& Args, UWorld* World)
    {
        if (!World || World->WorldType!=EWorldType::PIE || Args.Num()!=2) return;
        auto* Hero=Cast<ALudingHeroPawn>(UGameplayStatics::GetPlayerPawn(World,0));
        if (!Hero) return;
        float X=0;
        int32 Lane=0;
        if (!LexTryParseString(X,*Args[0]) || !FMath::IsFinite(X) || !LexTryParseString(Lane,*Args[1])) return;
        if (X<FBridgeTraverse::StartLimit || X>=FBridgeTraverse::Board || Lane<0 || Lane>8 ||
            FBridgeTraverse::Missing(Lane,X)) return;
        Hero->ActionRetryOrRestart(true);
        Hero->CheckpointXCm=X;
        Hero->CheckpointChain=Lane;
        Hero->ActionRetryOrRestart(false);
        Hero->Retries=0;
        Hero->CheckpointXCm=264.f;
        Hero->CheckpointChain=4;
    }
};
static FAutoConsoleCommandWithWorldAndArgs BridgeTravelAt(
    TEXT("Bridge.Test.TravelAt"),TEXT("PIE only. Stage a grip for geometry checks. Centimetres and zero-based lane."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&FBridgeTravelProbe::Stage));
#endif
