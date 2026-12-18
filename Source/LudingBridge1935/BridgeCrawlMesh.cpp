#include "BridgeCrawlMesh.h"
#include "LudingTypes.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "ReferenceSkeleton.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"

namespace
{
FQuat LinkFrame(float X)
{
    return FRotator(FLudingChainMath::GetSlopePitchDeg(X),0,0).Quaternion()*FRotator(0,-90,0).Quaternion();
}

// Keep the authored bend plane. Limiting distance avoids scaling the limbs
// or reflecting the elbow/knee if a target falls outside the reach sphere.
bool BendLimb(FTransform& Upper,FTransform& Lower,const FVector End,const FVector Goal,const FVector Root)
{
    const FVector U=Lower.GetLocation()-Upper.GetLocation();
    const FVector V=End-Lower.GetLocation();
    const double A=U.Size(), B=V.Size();
    const FVector Reach=Goal-Root;
    if (A<.01 || B<.01 || Reach.IsNearlyZero()) return false;
    const FVector Axis=Reach.GetSafeNormal();
    const double D=FMath::Clamp(Reach.Size(),FMath::Abs(A-B)+.01,A+B-.01);
    const double Along=(D*D+A*A-B*B)/(2.*D);
    FVector Bend=FVector::VectorPlaneProject(U,Axis);
    if (!Bend.Normalize()) return false;
    const FVector Joint=Root+Axis*Along+Bend*FMath::Sqrt(FMath::Max(0.,A*A-Along*Along));
    Upper.SetRotation(FQuat::FindBetweenVectors(U,Joint-Root)*Upper.GetRotation());
    Lower.SetRotation(FQuat::FindBetweenVectors(V,Root+Axis*D-Joint)*Lower.GetRotation());
    Upper.SetLocation(Root);
    Lower.SetLocation(Joint);
    return true;
}
FVector EndPoint(const FTransform& Root,const FTransform& Joint,FVector End,FVector Goal,FVector Pivot)
{
    const double A=FVector::Dist(Root.GetLocation(),Joint.GetLocation()), B=FVector::Dist(Joint.GetLocation(),End);
    return Pivot+(Goal-Pivot).GetClampedToSize(FMath::Abs(A-B)+.01,A+B-.01);
}
}

void UBridgeCrawlMesh::CacheContacts(UAnimSequence* Clip,UAnimSequence* Brace,UAnimSequence* Dressing,UAnimSequence* Deck,UAnimSequence* Jump)
{
    bCached=false;
    Trunk.Reset();
    DressingClip={};
    JumpClip={};
    JumpState={};
    DeckClip.Reset();
    bOnDeck=false;
    RiseFraction=0.f;
    if (!Clip || !Clip->GetSkeleton() || !GetSkeletalMeshAsset()) return;
    const FReferenceSkeleton& Mesh=GetSkeletalMeshAsset()->GetRefSkeleton();
    const FReferenceSkeleton& Track=Clip->GetSkeleton()->GetReferenceSkeleton();
    for (int32 I=0;I<2;++I)
    {
        FContact& C=Contacts[I];
        C.Upper=GetBoneIndex(I ? TEXT("R_UpperArm") : TEXT("L_UpperArm"));
        C.Lower=GetBoneIndex(I ? TEXT("R_LowerArm") : TEXT("L_LowerArm"));
        C.Collar=GetBoneIndex(I ? TEXT("R_Clavicle") : TEXT("L_Clavicle"));
        C.Hand=GetBoneIndex(I ? TEXT("R_Hand") : TEXT("L_Hand"));
        C.Hip=GetBoneIndex(I ? TEXT("thigh_r") : TEXT("thigh_l"));
        C.Knee=GetBoneIndex(I ? TEXT("calf_r") : TEXT("calf_l"));
        C.Foot=GetBoneIndex(I ? TEXT("foot_r") : TEXT("foot_l"));
        for (int32 Index : {C.Upper,C.Lower,C.Collar,C.Hand,C.Hip,C.Knee,C.Foot})
            if (Index==INDEX_NONE) return;
        C.Fingers.Reset();
        C.PalmPose.Reset();
        C.Toes.Reset();
        for (int32 B=0;B<Mesh.GetNum();++B)
        {
            if (B==C.Hand || Mesh.BoneIsChildOf(B,C.Hand)) C.Fingers.Add(B);
            if (B==C.Foot || Mesh.BoneIsChildOf(B,C.Foot)) C.Toes.Add(B);
        }
    }
    TArray<int32> Indices;
    for (int32 I=0;I<Mesh.GetNum();++I)
        Indices.Add(Track.FindBoneIndex(Mesh.GetBoneName(I)));
    TArray<FTransform> Sample=Mesh.GetRefBonePose();
    for (int32 Frame=0;Frame<=60;++Frame)
    {
        const FAnimExtractContext At(Clip->GetPlayLength()*double(Frame)/60.);
        for (int32 B=0;B<Mesh.GetNum();++B)
        {
            FTransform Local=Mesh.GetRefBonePose()[B];
            if (Indices[B]!=INDEX_NONE)
                Clip->GetBoneTransform(Local,FSkeletonPoseBoneIndex(Indices[B]),At,false);
            const int32 Parent=Mesh.GetParentIndex(B);
            Sample[B]=Parent==INDEX_NONE ? Local : Local*Sample[Parent];
        }
        for (int32 I=0;I<2;++I)
        {
            FContact& C=Contacts[I];
            C.Feet[Frame]=Sample[C.Foot];
            const int32 J=Frame-(I ? 0 : 30);
            if (J<0 || J>8) continue;
            auto& Row=C.HandPoses[J];
            Row.Reset();
            for (int32 Bone : C.Fingers)
                Row.Add(Sample[Bone].GetRelativeTransform(Sample[C.Hand]));
            // Finger offsets are in wrist space. Keep the mesh's component-space
            // scale on their parent (FBX may put the 100x conversion at the root).
            Row[0]=Sample[C.Hand];
        }
    }
    // Keep a second, open hand sample for the wooden approach. Translation
    // is solved separately below, so a planted palm doesn't drift with the torso.
    auto* Plant=LoadObject<UAnimSequence>(nullptr,TEXT("/Game/Art/Characters/Anim_BridgePlant.Anim_BridgePlant"));
    if (Plant && Plant->GetSkeleton()==Clip->GetSkeleton())
    {
        const FAnimExtractContext At(0.0);
        for (int32 B=0;B<Mesh.GetNum();++B)
        {
            FTransform Local=Mesh.GetRefBonePose()[B];
            if (Indices[B]!=INDEX_NONE)
                Plant->GetBoneTransform(Local,FSkeletonPoseBoneIndex(Indices[B]),At,false);
            const int32 Parent=Mesh.GetParentIndex(B);
            Sample[B]=Parent==INDEX_NONE ? Local : Local*Sample[Parent];
        }
        for (FContact& C : Contacts)
        {
            for (int32 B : C.Fingers)
                C.PalmPose.Add(Sample[B].GetRelativeTransform(Sample[C.Hand]));
            C.PalmPose[0]=Sample[C.Hand];
        }
    }
    // The packed clip has holds at frames 12, 28, 44 and 60. Keep these
    // transforms relative to the pelvis so the lower-body contacts are free.
    Pelvis=GetBoneIndex(TEXT("pelvis"));
    const int32 Spine=GetBoneIndex(TEXT("spine_01"));
    if (Brace && Brace->GetSkeleton()==Clip->GetSkeleton() && Pelvis!=INDEX_NONE && Spine!=INDEX_NONE)
    {
        for (int32 B=0;B<Mesh.GetNum();++B)
        {
            if (B!=Spine && !Mesh.BoneIsChildOf(B,Spine)) continue;
            if (B!=Contacts[0].Hand && B!=Contacts[1].Hand &&
                (Mesh.BoneIsChildOf(B,Contacts[0].Hand) || Mesh.BoneIsChildOf(B,Contacts[1].Hand))) continue;
            Trunk.Add(B);
        }
        for (int32 I=0;I<4;++I)
        for (int32 J=0;J<=12;++J)
        {
            const FAnimExtractContext At(Brace->GetPlayLength()*double(16*I+J)/60.);
            for (int32 B=0;B<Mesh.GetNum();++B)
            {
                FTransform Local=Mesh.GetRefBonePose()[B];
                if (Indices[B]!=INDEX_NONE)
                    Brace->GetBoneTransform(Local,FSkeletonPoseBoneIndex(Indices[B]),At,false);
                const int32 Parent=Mesh.GetParentIndex(B);
                Sample[B]=Parent==INDEX_NONE ? Local : Local*Sample[Parent];
            }
            auto& Row=BracePose[I][J];
            Row.Reset(Trunk.Num());
            for (int32 B : Trunk) Row.Add(Sample[B].GetRelativeTransform(Sample[Pelvis]));
        }
    }
    if (Dressing && Dressing->GetSkeleton()==Clip->GetSkeleton())
        DressingClip.Read(Mesh,Indices,Dressing,Spine,2*WrapKeys);
    if (Jump && Jump->GetSkeleton()==Clip->GetSkeleton())
        JumpClip.Read(Mesh,Indices,Jump,Pelvis,FBridgeDeckJump::LastKey+1);
    if (Deck && Deck->GetSkeleton()==Clip->GetSkeleton())
    {
        // All six bodies use the same read-only 183-key pose table. Only
        // share within this world and never keep a PIE session alive.
        check(IsInGameThread());
        static TWeakObjectPtr<UWorld> LastWorld;
        static TWeakObjectPtr<USkeletalMesh> LastMesh;
        static TWeakObjectPtr<UAnimSequence> LastSequence;
        static TWeakPtr<const FClip> LastTable;
        if (LastWorld.Get()==GetWorld() && LastMesh.Get()==GetSkeletalMeshAsset() && LastSequence.Get()==Deck)
            DeckClip=LastTable.Pin();
        if (!DeckClip)
        {
            auto Table=MakeShared<FClip>();
            Table->Read(Mesh,Indices,Deck,Pelvis,183);
            if (Table->Ready())
            {
                // The compressed clip can retain the pelvis bob while losing
                // the very small compensating knee rotations. Keep the planted
                // stance below the spine for the entire idle segment only.
                if (Spine!=INDEX_NONE)
                {
                    const int32 Count=Table->Bones.Num();
                    for (int32 I=0;I<Count;++I)
                    {
                        const int32 B=Table->Bones[I];
                        if (B==Spine || Mesh.BoneIsChildOf(B,Spine)) continue;
                        for (int32 K=1;K<=60;++K)
                            Table->Keys[K*Count+I]=Table->Keys[I];
                    }
                }
                DeckClip=Table;
                LastWorld=GetWorld();
                LastMesh=GetSkeletalMeshAsset();
                LastSequence=Deck;
                LastTable=DeckClip;
            }
        }
    }
    bCached=true;
}

void UBridgeCrawlMesh::SetCrawlTargets(const FBridgeHandPath* Path,int32 Lane,int32 From,float Transfer,float Low)
{
    bCrawling=Path && bCached;
    if (!bCrawling) return;
    Distance=Path->GaitDistance();
    Phase=Path->GaitPhase();
    const int32 Mid=FBridgeHandPath::Rail(Lane,0,Distance,true)+FBridgeHandPath::Rail(Lane,1,Distance,true);
    BraceSide=(Mid>2*Lane ? 0 : 2)+(Path->Step&1);
    BraceProgress=FMath::Clamp(Low,0.f,1.f)*12.f;
    for (int32 Side=0;Side<2;++Side)
    {
        FContact& C=Contacts[Side];
        C.Step=FBridgeFootTransfer::Sample(From,Lane,Side,Transfer);
        const auto Support=Path->Support(Side);
        const auto Grip=Support.Hand;
        const FVector Ring(Grip.X,(Grip.Lane-4.)*FLudingChainMath::ChainSpacingCm,
            FLudingChainMath::GetBaseCatenaryZCm(Grip.X)+Grip.Lift+FBridgeHandPath::BoardTop*Support.Timber);
        // Different palm lengths on the full body and eye-view rigs. Closed
        // offset measured from the fitted third-person wrist in solved.npz.
        C.Plant=Support.Plant;
        // Wrist offsets measured on the two different skinned poses in mm,
        // converted to the forward, right and up axes of the inclined board.
        const FVector Closed(-9.19496,Side ? -.41338 : .41338,10.64095);
        const FVector Palm(-9.50,Side ? -.90 : .90,4.18728);
        const FVector Offset=FMath::Lerp(Closed,Palm,C.Plant);
        C.RingFrame=LinkFrame(Grip.X);
        C.Target=Ring+FRotator(FLudingChainMath::GetSlopePitchDeg(Grip.X),0,0).RotateVector(Offset);
        C.Release=Support.Timber>0 ? 8.f : 0.f;
        if (Path->Moving==Side && !Support.Timber)
            C.Release=FMath::Clamp(30.f*FMath::Min(Path->Progress,1.f-Path->Progress),0.f,8.f);
    }
}

void UBridgeCrawlMesh::FinalizeBoneTransform()
{
    if ((bCrawling || bOnDeck || WrapWeight>0.f) && IsVisible() && bNeedToFlipSpaceBaseBuffers && GetSkeletalMeshAsset())
    {
        auto& Pose=GetEditableComponentSpaceTransforms();
        if (bCrawling)
        {
            if (BraceProgress>0.f && !Trunk.IsEmpty()) PlaceTrunk(Pose);
            for (FContact& C : Contacts)
            {
                PlaceArm(C,Pose);
                PlaceLeg(C,Pose);
            }
        }
        PlaceDeck(Pose);
        DressingClip.Pose(Pose,WrapFrame,WrapWeight,DressOffset);
    }
    Super::FinalizeBoneTransform();
}

void UBridgeCrawlMesh::SetDressing(USkeletalMeshComponent* Fabric, float Weight, float Key, bool bStanding)
{
    WrapWeight=DressingClip.Ready() ? FMath::Clamp(Weight,0.f,1.f) : 0.f;
    // The grounded stance lowers the neutral pelvis by 7 cm.
    DressOffset=bStanding ? FVector(0,0,-7.f) : FVector::ZeroVector;
    WrapFrame=FMath::Clamp(Key,0.f,float(WrapKeys-1))+(bStanding ? WrapKeys : 0);
    if (!Fabric || !Fabric->GetSkeletalMeshAsset()) return;
    const float Reveal=FMath::SmoothStep(.78f,.99f,WrapWeight);
    if (Reveal<=0.f)
    {
        if (Fabric->IsVisible()) Fabric->SetVisibility(false);
        if (ClothPair!=INDEX_NONE)
        {
            Fabric->ClearMorphTargets();
            ClothPair=INDEX_NONE;
        }
        return;
    }
    static const TArray<FName> Keys=[](){
        TArray<FName> Names;
        for (int32 I=0;I<2*WrapKeys;++I)
            Names.Emplace(*FString::Printf(TEXT("Gauze%03d"),I));
        return Names;
    }();
    const int32 Next=FMath::Min(FMath::FloorToInt(WrapFrame),(bStanding ? 2 : 1)*WrapKeys-2);
    if (Next!=ClothPair && ClothPair!=INDEX_NONE)
        for (int32 I : {ClothPair,ClothPair+1})
            if (I<Next || I>Next+1) Fabric->SetMorphTarget(Keys[I],0.f);
    ClothPair=Next;
    Fabric->SetMorphTarget(Keys[Next],1.f-(WrapFrame-Next));
    Fabric->SetMorphTarget(Keys[Next+1],WrapFrame-Next);
    const FVector Centre=bStanding ? FVector(0,43,123) : FVector(0,19,26);
    Fabric->SetRelativeLocation(DressOffset+Centre*(1.f-Reveal));
    Fabric->SetRelativeScale3D(FVector(Reveal));
    Fabric->SetVisibility(true);
}

// Cache only the requested branch. The first bone keeps component space,
// all its descendants keep their authored local translations and rotations.
void UBridgeCrawlMesh::FClip::Read(const FReferenceSkeleton& Mesh, const TArray<int32>& Indices,
    UAnimSequence* Sequence, int32 Root, int32 KeyCount)
{
    if (!Sequence || Root==INDEX_NONE || KeyCount<2) return;
    for (int32 B=0;B<Mesh.GetNum();++B)
    {
        if (B!=Root && !Mesh.BoneIsChildOf(B,Root)) continue;
        Bones.Add(B);
        Parents.Add(B==Root ? INDEX_NONE : Mesh.GetParentIndex(B));
    }
    Keys.Reserve(KeyCount*Bones.Num());
    TArray<FTransform> Row=Mesh.GetRefBonePose();
    for (int32 Key=0;Key<KeyCount;++Key)
    {
        const FAnimExtractContext At(Sequence->GetPlayLength()*double(Key)/(KeyCount-1));
        for (int32 B=0;B<Mesh.GetNum();++B)
        {
            FTransform Local=Mesh.GetRefBonePose()[B];
            if (Indices[B]!=INDEX_NONE)
                Sequence->GetBoneTransform(Local,FSkeletonPoseBoneIndex(Indices[B]),At,false);
            const int32 P=Mesh.GetParentIndex(B);
            Row[B]=P==INDEX_NONE ? Local : Local*Row[P];
            if (B==Root) Keys.Add(Row[B]);
            else if (Mesh.BoneIsChildOf(B,Root)) Keys.Add(Local);
        }
    }
}

void UBridgeCrawlMesh::FClip::Pose(TArray<FTransform>& Target, float Key, float Weight, FVector Offset) const
{
    if (Weight<=0.f || !Ready() || !Target.IsValidIndex(Bones.Last())) return;
    const int32 N=Bones.Num();
    const int32 Frame=FMath::Min(FMath::FloorToInt(Key),Keys.Num()/N-2);
    if (Weight<1.f)
    {
        for (int32 I=N-1;I>0;--I)
            Target[Bones[I]]=Target[Bones[I]].GetRelativeTransform(Target[Parents[I]]);
    }
    for (int32 I=0;I<N;++I)
    {
        FTransform T;
        T.Blend(Keys[Frame*N+I],Keys[(Frame+1)*N+I],Key-Frame);
        if (I==0) T.AddToTranslation(Offset);
        auto& B=Target[Bones[I]];
        if (Weight<1.f) B.BlendWith(T,Weight);
        else B=T;
        if (I>0) B=B*Target[Parents[I]];
    }
}

void UBridgeCrawlMesh::SetDeckPose(bool bStanding, float Rise, float Travel, float Dt, FVector LocalOrigin)
{
    bOnDeck=bStanding && DeckClip.IsValid();
    RiseFraction=DeckClip.IsValid() ? FMath::Clamp(Rise,0.f,1.f) : 0.f;
    DeckOffset=LocalOrigin;
    if (!bOnDeck)
    {
        JogWeight=Stride=Rest=0.f;
        return;
    }
    Rest=FMath::Fmod(Rest+Dt*.5f,1.f);
    Stride=FMath::Fmod(Stride+Travel/218.f,1.f);
    JogWeight=FMath::FInterpConstantTo(JogWeight,Travel>.01f ? 1.f : 0.f,Dt,7.f);
    if (JogWeight==0.f) Stride=0.f;
}

void UBridgeCrawlMesh::PlaceDeck(TArray<FTransform>& Pose)
{
    if (bOnDeck)
    {
        const float Jump=JumpClip.Ready() ? JumpState.Weight() : 0.f;
        if (Jump<1.f)
        {
            if (JogWeight<1.f) DeckClip->Pose(Pose,60.f*Rest,1.f,FVector::ZeroVector);
            if (JogWeight>0.f) DeckClip->Pose(Pose,61.f+60.f*Stride,JogWeight,FVector::ZeroVector);
        }
        if (Jump>0.f) JumpClip.Pose(Pose,JumpState.Key(),Jump,FVector::ZeroVector);
    }
    else if (RiseFraction>0.f)
    {
        const float In=FMath::SmoothStep(0.f,.18f,RiseFraction);
        DeckClip->Pose(Pose,122.f+60.f*RiseFraction,In,DeckOffset);
    }
}

void UBridgeCrawlMesh::PlaceTrunk(TArray<FTransform>& Pose)
{
    if (!Pose.IsValidIndex(Trunk.Last()) || !Pose.IsValidIndex(Pelvis)) return;
    const int32 A=FMath::Min(11,FMath::FloorToInt(BraceProgress));
    const float In=FMath::SmoothStep(0.f,3.f,BraceProgress);
    for (int32 I=0;I<Trunk.Num();++I)
    {
        FTransform T;
        T.Blend(BracePose[BraceSide][A][I],BracePose[BraceSide][A+1][I],BraceProgress-A);
        Pose[Trunk[I]].BlendWith(T*Pose[Pelvis],In);
    }
}

void UBridgeCrawlMesh::PlaceArm(FContact& C,TArray<FTransform>& Pose)
{
    if (!Pose.IsValidIndex(C.Fingers.Last()) || !Pose.IsValidIndex(C.Lower)) return;
    const FTransform& World=GetComponentTransform();
    const FVector Origin=Pose[C.Upper].GetLocation();
    const FVector Elbow=Pose[C.Lower].GetLocation();
    const FVector Wrist=Pose[C.Hand].GetLocation();
    const FVector Goal=World.InverseTransformPosition(C.Target);
    FVector Shoulder=Origin;
    const double Limit=(Elbow-Origin).Size()+(Wrist-Elbow).Size()-1.0;
    if ((Goal-Origin).Size()>Limit)
    {
        const FVector Pivot=Pose[C.Collar].GetLocation();
        const double Radius=(Origin-Pivot).Size(),Span=(Goal-Pivot).Size();
        const FVector Toward=(Goal-Pivot).GetSafeNormal();
        FVector Plane=FVector::VectorPlaneProject(Origin-Pivot,Toward);
        if (Span>.01 && Radius>.01 && Plane.Normalize())
        {
            const double Projection=FMath::Clamp((Span*Span+Radius*Radius-Limit*Limit)/(2.*Span),-Radius,Radius);
            Shoulder=Pivot+Toward*Projection+Plane*FMath::Sqrt(FMath::Max(0.,Radius*Radius-Projection*Projection));
            auto& Collar=Pose[C.Collar];
            Collar.SetRotation(FQuat::FindBetweenVectors(Origin-Pivot,Shoulder-Pivot)*Collar.GetRotation());
        }
    }
    const FVector End=EndPoint(Pose[C.Upper],Pose[C.Lower],Wrist,Goal,Shoulder);
    if (!BendLimb(Pose[C.Upper],Pose[C.Lower],Wrist,Goal,Shoulder)) return;
    const int32 A=FMath::Min(7,FMath::FloorToInt(C.Release));
    for (int32 I=0;I<C.Fingers.Num();++I)
    {
        FTransform T;
        T.Blend(C.HandPoses[A][I],C.HandPoses[A+1][I],C.Release-A);
        if (C.Plant>0.f && C.PalmPose.IsValidIndex(I))
            T.BlendWith(C.PalmPose[I],C.Plant);
        if (!I)
        {
            T.SetRotation(World.GetRotation().Inverse()*C.RingFrame*T.GetRotation());
            T.SetLocation(End);
            Pose[C.Hand]=T;
        }
        else Pose[C.Fingers[I]]=T*Pose[C.Hand];
    }
}

void UBridgeCrawlMesh::PlaceLeg(FContact& C,TArray<FTransform>& Pose)
{
    if (!Pose.IsValidIndex(C.Toes.Last()) || !Pose.IsValidIndex(C.Knee)) return;
    // Adjacent chains may have their upright links half a pitch apart. Sample
    // that foot at the corresponding phase, with the pelvis still on hand time.
    const double T=FMath::Frac(double(Phase+C.Step.PhaseOffset))*60.;
    const int32 I=FMath::Clamp(FMath::FloorToInt(T),0,59);
    FTransform Foot;
    Foot.Blend(C.Feet[I],C.Feet[I+1],T-I);
    const auto& World=GetComponentTransform();
    const FVector Local=Foot.GetLocation();
    const float ToeX=Distance+64.f+Local.Y-11.f;
    const FVector Surface(ToeX,World.GetLocation().Y-Local.X+C.Step.SideOffset,
        FLudingChainMath::GetBaseCatenaryZCm(ToeX)+C.Step.Lift+FBridgeHandPath::BodyRise(ToeX+9.f));
    const FVector Goal=World.InverseTransformPosition(Surface+
        FRotator(FLudingChainMath::GetSlopePitchDeg(ToeX),0,0).RotateVector(FVector(11,0,Local.Z-2.)));
    const FTransform Old=Pose[C.Foot];
    const FVector Pivot=Pose[C.Hip].GetLocation();
    const FVector End=EndPoint(Pose[C.Hip],Pose[C.Knee],Old.GetLocation(),Goal,Pivot);
    if (!BendLimb(Pose[C.Hip],Pose[C.Knee],Old.GetLocation(),Goal,Pivot)) return;
    Foot.SetLocation(End);
    Foot.SetRotation(World.GetRotation().Inverse()*LinkFrame(ToeX)*Foot.GetRotation());
    for (int32 Bone : C.Toes)
        Pose[Bone]=Bone==C.Foot ? Foot : Pose[Bone].GetRelativeTransform(Old)*Foot;
}
