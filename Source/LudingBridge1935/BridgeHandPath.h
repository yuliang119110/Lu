#pragma once
#include <cmath>

// World centimetres. One pending grip at a time, with one planted support hand.
// Shared with Tests/bridge_hands.cpp and the Blender mesh checks via sampled poses.
struct FBridgeHandPath
{
	struct FRing { float X; int Lane; };
	struct FPose { float X, Lane, Lift, Open, Turn; };
	FRing Planted[2]{}, Destination{};
	int Step = 0, Moving = -1, Direction = 0;
	float Progress = 0, PreviousX = 0, Idle = 0;
	float StopOffset = 0, StopPhase = 0;

	static float Clamp(float T) { return T<0 ? 0 : T>1 ? 1 : T; }
	static float Ease(float T) { T=Clamp(T); return T*T*(3-2*T); }
	static int Rail(int Lane, int Side, float BodyX, bool Hanging)
	{
		// Avoid the curved ends as well as the missing links. At the gap, the
		// inside hand of a player on either safe route rests on the body rail.
		if (BodyX >= 6270 && BodyX <= 7100 && Lane>=2 && Lane<=5)
		{
			if (Lane==2) return 1+Side;
			if (Lane==5) return 5+Side;
			return Side==0 ? 2 : 5;
		}
		if (Hanging) return Lane + Side - (Lane>=5 ? 1 : 0);
		int Next = Lane+(Side==0 ? -1 : 1);
		return Next<0 ? 0 : Next>8 ? 8 : Next;
	}
	static FRing Snap(float Nominal,int Lane)
	{
		const float Origin = (Lane==2 || Lane==3 || Lane==6 || Lane==7) ? 1.f : 12.f;
		return {Origin+22.f*std::round((Nominal-Origin)/22.f),Lane};
	}
	static FRing Ring(int Index, int Side, int Lane)
	{
		return Snap(Index*33.f+((Index&1)==Side ? 83.f : 50.f), Lane);
	}
	void Reset(float X, int Lane, bool Hanging=false)
	{
		PreviousX=X;
		Idle=1;
		Step=int(std::round(X/33.f));
		Moving=-1;
		for (int I=0; I<2; ++I) Planted[I]=Ring(Step,I,Rail(Lane,I,X,Hanging));
	}
	// A late second rotation pulled the fingertips back out after opening.
	static float TurnForOpening(float Open) { return .4f*Open; }
	static float CurlWeight(float Open,int Sample)
	{
		return Clamp(1.f-std::abs(Open*(8.f/.65f)-Sample));
	}
	// The wrist stays on the ring. Shorten the exposed forearm by bending
	// the elbow as the body travels beneath it, fading into the hanging pose.
	static float Brace(float ReachCm, float LiftCm, float Hang)
	{
		return Ease((94.f-ReachCm)/48.f)*(1.f-.55f*Ease(LiftCm/8.f))*(1.f-Clamp(Hang));
	}
	float SupportLean() const
	{
		if (Moving<0 || (Direction==0 && StopPhase==0)) return 0.f;
		const float Arch=4.f*Progress*(1.f-Progress);
		return (Moving==0 ? 1.f : -1.f)*Arch*Arch;
	}
	static FPose Flight(FRing A, FRing B, float T)
	{
		const float Edge = T<.5f ? T : 1.f-T;
		const bool Sideways = A.Lane!=B.Lane;
		const float Travel = Sideways ? Ease((T-.27f)/.46f) : Ease((T-.16f)/.68f);
		const float Lift = Ease((Edge-.075f)/.23f);
		const float Open = .65f*Ease(Edge/.27f);
		return {A.X+(B.X-A.X)*Travel, A.Lane+(B.Lane-A.Lane)*Travel,
			(Sideways ? 10.f : 7.9f)*Lift, Open, TurnForOpening(Open)};
	}
	// Absolute distance through the authored 66 cm gait. On a stop the
	// body finishes the same reach as the active hand instead of freezing in air.
	float GaitDistance() const
	{
		const float Offset=StopPhase>0 ? StopPhase*(1.f-Ease((Progress-StopPhase)/(1.f-StopPhase))) : Direction*Progress;
		return 33.f*(Step+(Moving>=0 ? Offset : 0.f));
	}
	float GaitPhase() const
	{
		const float Cycles=GaitDistance()/66.f;
		return Cycles-std::floor(Cycles);
	}
	FPose Pose(int I) const
	{
		FRing A=Planted[I];
		if (I==Moving) A.X+=StopOffset;
		return I==Moving ? Flight(A,Destination,Progress) : FPose{A.X,float(A.Lane),0,0,0};
	}
	// The first approach board starts just beyond the final upright at x=8372.
	// Resolve each planted anchor independently. This keeps a supporting hand
	// still while the other one opens around the last link and reaches the deck.
	struct FSupport { FPose Hand; float Timber, Plant; };
	static constexpr float BoardTop=7.54f;
	static bool OnBoard(float GripX) { return GripX>=8378.f; }
	static float BoardCentre(float X)
	{
		return 8400.f+32.f*std::round((X>8400.f ? X-8400.f : 0.f)/32.f);
	}
	static float BodyRise(float X) { return BoardTop*Ease((X-8324.f)/62.f); }
	FSupport Support(int Side) const
	{
		FPose H=Pose(Side);
		const FRing A=Planted[Side];
		const FRing B=Moving==Side ? Destination : A;
		const bool Start=OnBoard(A.X), End=OnBoard(B.X);
		if (!Start && !End) return {H,0,0};
		const float T=Moving==Side ? Progress : 0.f;
		const float Travel=A.Lane==B.Lane ? Ease((T-.16f)/.68f) : Ease((T-.27f)/.46f);
		const float X0=Start ? BoardCentre(A.X) : A.X;
		const float X1=End ? BoardCentre(B.X) : B.X;
		H.X=X0+(X1-X0)*Travel;
		// The fully-open mesh is shared at the boundary of both gestures.
		const float Timber=(Start && End) ? 1.f : Ease(((Start ? 1.f-T : T)-.27f)/.46f);
		if (Timber>0.f) { H.Open=.65f; H.Turn=TurnForOpening(H.Open); }
		if (Start && End) H.Lift*=.68f;
		const float Press=Timber*(1.f-.018f*H.Lift);
		return {H,Timber,Press};
	}
	// At a broken or outside rail the hands can be one pitch apart. Re-centre
	// between the actual supports, without changing a normal two-pitch reach.
	float NarrowView(float BodyY,float EdgeY) const
	{
		const float L=Pose(0).Lane, R=Pose(1).Lane;
		const float Gap=Ease(2.f-(R-L));
		const float Offset=(L+R-8.f)*17.5f-BodyY;
		const float Near=Offset<-29.f ? -29.f : Offset>29.f ? 29.f : Offset;
		return EdgeY+(Near-EdgeY)*Gap;
	}
	// Return the side that just caught a ring, or -1. No snap on reversal or key-up.
	int Tick(float X, int Lane, bool Hanging, float Dt)
	{
		// A long frame can cover more than one 33 cm support change.
		const float Start=PreviousX;
		const int Count=1+int(std::abs(X-Start)/6.f);
		int Caught=-1;
		for (int N=1; N<=Count; ++N)
		{
			const int I=Advance(Start+(X-Start)*N/Count,Lane,Hanging,Dt/Count);
			if (I>=0) Caught=I;
		}
		return Caught;
	}
private:
	int Advance(float X, int Lane, bool Hanging, float Dt)
	{
		const float Dx=X-PreviousX;
		PreviousX=X;
		Idle = std::abs(Dx)<.005f ? Idle+Dt : 0.f;
		const bool Still = Idle>.045f || Hanging;
		const float Distance = X/33.f-Step;
		const int Left=Rail(Lane,0,X,Hanging), Right=Rail(Lane,1,X,Hanging);
		if (Moving<0)
		{
			const bool NeedLeft=Planted[0].Lane!=Left, NeedRight=Planted[1].Lane!=Right;
			// After completing a reach on key-up, do not immediately undo
			// that catch when the torso moves forward to meet the hand.
			const int Back=(Step+1)&1;
			const bool Retreat = Dx<0 && Planted[Back].X-Step*33.f>61.f && Planted[Back].X-X>56.f;
			if (Retreat && std::abs(Distance)<.5f)
			{
				Direction=0;
				Moving=Back;
			}
			else if (std::abs(Distance)>.501f || (!Still && Distance*Dx>0 && std::abs(Distance)>.002f))
			{
				Direction=Distance>0 ? 1 : -1;
				Moving=(Step+(Direction>0 ? 1 : 0))&1;
			}
			else if (NeedLeft || NeedRight)
			{
				Direction=0;
				Moving=NeedRight && (!NeedLeft || Right>Planted[1].Lane) ? 1 : 0;
			}
			else if (Idle>.14f && !Hanging &&
				(Planted[0].X-X<53.f || Planted[1].X-X<53.f))
			{
				// The closer wrist would be outside the camera after stopping.
				// Reach the next upright link, without sliding the supporting palm.
				Direction=0;
				Moving=Planted[0].X-X<53.f ? 0 : 1;
			}
			else return -1;
			const int RailIndex=Moving==0 ? Left : Right;
			// A stationary transfer reaches slightly forward, keeping the leading
			// wrist inside the 90 degree view as the torso follows.
			if (Direction) Destination=Ring(Step+Direction,Moving,RailIndex);
			else if (Retreat || Moving!=Back) Destination=Ring(Step,Moving,RailIndex);
			else Destination=Snap(X+((NeedLeft || NeedRight) ? 78.f : 68.f),RailIndex);
			Progress=StopPhase=StopOffset=0;
		}
		// A short tap used to close on the takeoff ring and immediately reopen
		// for an idle reach. Finish on the next reachable ring in one motion.
		if (Still && !Hanging && Direction==1 && Distance>0 && Distance<=.5f &&
			Progress>0 && Progress<=.5f && Planted[Moving].X-X<53.f &&
			Destination.Lane==Planted[Moving].Lane && !OnBoard(Destination.X) && !OnBoard(Planted[Moving].X))
		{
			const float Current=Pose(Moving).X;
			const float Travel=Ease((Progress-.16f)/.68f);
			const float Target=Planted[Moving].X+(Current>Planted[Moving].X+17.f ? 44.f : 22.f);
			if (Target>=X+53.f && Target<Destination.X && Target>Current)
			{
				// Preserve the current position, lift and curl through retargeting.
				StopOffset=(Destination.X-Target)*Travel/(1.f-Travel);
				StopPhase=Progress;
				Destination.X=Target;
				Direction=0;
			}
		}
		float Goal = Direction ? Clamp(Distance*Direction) : 1.f;
		if (Still) Goal=Goal>.5f ? 1.f : 0.f;
		// A quick reversal can leave the support one step ahead. Catch up at
		// walking cadence instead of sweeping a full 66 cm in 55 ms. If the
		// elbow is nearly straight, free that hand early enough for retreat.
		const float Base=Planted[Moving].X-X>98.f ? 9.f : 6.5f;
		const float Tempo=std::fmin(18.f*Dt,std::fmax(Base*Dt,std::abs(Dx)*(1.15f/33.f)));
		const float Limit=Direction ? Tempo : Dt*(std::abs(Dx)>.005f ? 11.f : 6.f);
		const float Delta=Goal-Progress;
		Progress += Delta>Limit ? Limit : Delta< -Limit ? -Limit : Delta;
		if (Progress<=0) Moving=-1;
		if (Progress<1.f) return -1;
		int Landed=Moving;
		Planted[Moving]=Destination;
		Step+=Direction;
		Moving=-1;
		return Landed;
	}
};
