#pragma once

#include "CoreMinimal.h"
#include "BridgeWrapClip.h"
#include "Components/SkeletalMeshComponent.h"

// One curve drives the hand transforms, sleeve bends and the moving edge
// of the band. A hit withdraws the hands from the last sampled pose.
struct FBridgeWrapPlayback
{
    static constexpr float Duration = 2.05f;
    static constexpr int32 Last = UE_ARRAY_COUNT(BridgeWrapClip::Left)-1;
    static_assert(Last == 60 && UE_ARRAY_COUNT(BridgeWrapClip::Right)==Last+1);
    int32 ActivePair = INDEX_NONE;
    float Frame = 0.f;
    float Blend = 0.f;

    void Advance(float Remaining, float Dt)
    {
        if (Remaining>0.f)
        {
            const float P=1.f-Remaining/Duration;
            Blend=FMath::SmoothStep(0.f,.16f,P)*(1.f-FMath::SmoothStep(.84f,1.f,P));
            const float T=FMath::Clamp((P-.16f)/.68f,0.f,1.f);
            // A short ease at either end with constant speed through the turns.
            constexpr float Ease=.10f;
            const float End=FMath::Min(T,1.f-T);
            const float Travel=(End<Ease ? End*End/(2.f*Ease) : End-Ease*.5f)/(1.f-Ease);
            Frame=Last*(T<.5f ? Travel : 1.f-Travel);
        }
        else
        {
            Blend=FMath::FInterpConstantTo(Blend,0.f,Dt,5.f);
            if (Blend<=0.f) Frame=0.f;
        }
    }

    FTransform Sample(bool bLeft) const
    {
        const auto* Keys=bLeft ? BridgeWrapClip::Left : BridgeWrapClip::Right;
        const int32 Index=FMath::Min(FMath::FloorToInt(Frame),Last-1);
        auto Pose=[](const BridgeWrapClip::FSample& P)
        {
            return FTransform(FQuat(P.QX,P.QY,P.QZ,P.QW).GetNormalized(),FVector(P.X,P.Y,P.Z));
        };
        const FTransform A=Pose(Keys[Index]),B=Pose(Keys[Index+1]);
        return FTransform(FQuat::Slerp(A.GetRotation(),B.GetRotation(),Frame-Index),
            FMath::Lerp(A.GetLocation(),B.GetLocation(),Frame-Index));
    }
    void Apply(USkeletalMeshComponent* Left, USkeletalMeshComponent* Right)
    {
        static const TArray<FName> Names=[]()
        {
            TArray<FName> Out;
            for (int32 I=0; I<=Last; ++I) Out.Emplace(*FString::Printf(TEXT("Wind%02d"),I));
            for (int32 I=0; I<=Last; ++I) Out.Emplace(*FString::Printf(TEXT("Elbow%02d"),I));
            return Out;
        }();
        // Both arms have a key for every cloth pose. Clear the old pair even
        // when an interrupted clip jumps straight to another section.
        const int32 Next = FMath::Clamp(FMath::FloorToInt(Frame),0,Last-1);
        auto SetPair = [&](int32 I, float Weight)
        {
            Left->SetMorphTarget(Names[I],Weight);
            Right->SetMorphTarget(Names[Last+1+I],Weight);
        };
        if (ActivePair != INDEX_NONE && ActivePair != Next)
        {
            for (int32 I : {ActivePair,ActivePair+1})
                if (I<Next || I>Next+1) SetPair(I,0.f);
        }
        ActivePair = Next;
        SetPair(Next, 1.f-(Frame-Next));
        SetPair(Next+1, Frame-Next);
        Right->SetMorphTarget(TEXT("ShowGauze"),1.f);
    }
};
