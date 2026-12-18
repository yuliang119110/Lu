#pragma once
#include <cmath>

// Centimetres, lane indices start at zero. Shared by the pawn and the
// stand-alone regression tests. Geometry agrees with chain_layout.json.
struct FBridgeTraverse
{
    static constexpr float StartLimit=242.f;
    static constexpr float GapStart=6590.f, GapEnd=6942.f;
    // Clearance for the trailing foot and the last deformed return link.
    static constexpr float PastGap=7080.f;
    static constexpr float Board=8600.f;
    // The authored lift from forearms to feet covers the last 1.36 m.
    static float Rise(float X) {
        const float F=(X-(Board-136.f))/136.f;
        return F<=0.f ? 0.f : (F>=1.f ? 1.f : F);
    }
    static constexpr int Lunge=2;
    int Pending=0;

    // Preserve the former 60 Hz pull profile. Decaying once per rendered
    // frame and then multiplying by dt lost distance on slow frames.
    static float ConsumePull(float& Speed,float Dt)
    {
        if (Speed<=0.f || Dt<=0.f) return 0.f;
        constexpr float Decay=2.8f, Retained=1.f-Decay/60.f;
        static const float Rate=60.f*std::log(Retained);
        const float Lost=-Speed*std::expm1(Rate*Dt);
        Speed-=Lost;
        if (Speed<.0001f) Speed=0.f;
        return Lost*(.8f*Retained/Decay);
    }

    static bool BrokenLane(int Lane) { return Lane==3 || Lane==4; }
    static bool Missing(int Lane,float X) { return BrokenLane(Lane) && X>=GapStart && X<=GapEnd; }

    // Only one pending movement, revalidated at execution. This lets a player
    // tap twice while the first foot transfer runs, without an unbounded queue.
    bool Wait(int Action,bool Busy)
    {
        if (Busy) { Pending=Action; return true; }
        Pending=0;
        return false;
    }
    int Take(bool Busy)
    {
        if (Busy) return 0;
        const int Action=Pending;
        Pending=0;
        return Action;
    }
    struct FStep
    {
        float X;
        bool HitGap;
        bool BlockedAfter(bool WasBlocked, int Lane, float PreviousX) const
        {
            // A stopped hand stays planted until the player actually moves
            // away from the lip or shifts to a continuous chain.
            return HitGap || (WasBlocked && BrokenLane(Lane) && X==PreviousX);
        }
    };
    static FStep Limit(float FromX,float X,int FromLane,int ToLane,bool Shifting)
    {
        if (X<StartLimit) X=StartLimit;
        if (X>Board) X=Board;
        const bool Vulnerable=BrokenLane(ToLane) || (Shifting && BrokenLane(FromLane));
        if (Vulnerable && (FromX<=GapEnd || X<=GapEnd) && (FromX>=GapStart || X>=GapStart))
        {
            // Until the trailing foot is clear, hold the edge even if the next
            // lane is safe. A timely sidestep should never cause a second fall.
            const float Stop=FromX>GapEnd ? (FromX<GapEnd+1.f ? FromX : GapEnd+1.f)
                : (FromX>GapStart-1.f && FromX<GapStart ? FromX : GapStart-1.f);
            return {Stop,!Shifting};
        }
        return {X,false};
    }
};
