#pragma once

#include "CoreMinimal.h"
#include "Components/SkeletalMeshComponent.h"
#include "BridgeFootTransfer.h"
#include "BridgeDeckJump.h"
#include "BridgeCrawlMesh.generated.h"

struct FReferenceSkeleton;

// The shoulder, hand and foot phases are independent during lateral transfers.
// Read just the contact bones from the authored clip once, after assigning the rig.
UCLASS()
class UBridgeCrawlMesh : public USkeletalMeshComponent
{
    GENERATED_BODY()
public:
    void CacheContacts(UAnimSequence* Clip, UAnimSequence* Brace=nullptr, UAnimSequence* Dressing=nullptr,
        UAnimSequence* Deck=nullptr, UAnimSequence* Jump=nullptr);
    void SetDeckJump(const FBridgeDeckJump& Motion) { JumpState=Motion; }
    void SetDeckPose(bool bStanding, float Rise, float Travel, float Dt, FVector LocalOrigin);
    void SetDressing(USkeletalMeshComponent* Fabric, float Weight, float Key, bool bStanding);
    void SetCrawlTargets(const FBridgeHandPath* Path, int32 Lane=4, int32 From=4, float Transfer=1.f, float Low=0.f);
    virtual void FinalizeBoneTransform() override;
private:
    struct FContact
    {
        int32 Hand=INDEX_NONE, Upper=INDEX_NONE, Lower=INDEX_NONE, Collar=INDEX_NONE;
        int32 Hip=INDEX_NONE, Knee=INDEX_NONE, Foot=INDEX_NONE;
        TArray<int32> Fingers, Toes;
        TArray<FTransform> HandPoses[9], PalmPose;
        FTransform Feet[61];
        FBridgeFootTransfer Step;
        FVector Target=FVector::ZeroVector;
        FQuat RingFrame=FQuat::Identity;
        float Release=0, Plant=0;
    };
    // Four non-looping upper-body transitions, keyed by side and leading hand.
    // Hands and feet still get solved against world-space links after this pass.
    TArray<int32> Trunk;
    TArray<FTransform> BracePose[4][13];
    int32 Pelvis=INDEX_NONE, BraceSide=0;
    float BraceProgress=0;
    void PlaceTrunk(TArray<FTransform>& Pose);
    // Two 61-frame segments share the same cloth keys. Keep the feet and
    // lower body in the underlying locomotion clip.
    static constexpr int32 WrapKeys=61;
    struct FClip
    {
        TArray<int32> Bones, Parents;
        TArray<FTransform> Keys;
        void Read(const FReferenceSkeleton& Mesh, const TArray<int32>& Indices,
            UAnimSequence* Sequence, int32 Root, int32 KeyCount);
        void Pose(TArray<FTransform>& BonesInSpace, float Key, float Weight, FVector Offset) const;
        bool Ready() const { return !Bones.IsEmpty(); }
    };
    FClip DressingClip;
    FClip JumpClip;
    FBridgeDeckJump JumpState;
    TSharedPtr<const FClip> DeckClip;
    FVector DeckOffset=FVector::ZeroVector, DressOffset=FVector::ZeroVector;
    bool bOnDeck=false;
    float RiseFraction=0.f, Stride=0.f, JogWeight=0.f, Rest=0.f;
    float WrapWeight=0.f, WrapFrame=0.f;
    int32 ClothPair=INDEX_NONE;
    void PlaceDeck(TArray<FTransform>& Pose);
    FContact Contacts[2];
    bool bCrawling=false, bCached=false;
    float Distance=0, Phase=0;
    void PlaceLeg(FContact& C,TArray<FTransform>& Pose);
    void PlaceArm(FContact& C,TArray<FTransform>& Pose);
};
