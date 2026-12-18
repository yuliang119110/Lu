#pragma once
#include "BridgeTraverse.h"
#include <cmath>

// The actor's pivot leads its pelvis by 40 cm in the crawl. Keep it there
// through the lift, so all distances here use the player's pelvis convention.
struct FBridgeCompanionDeck
{
    static constexpr float Pivot=40.f;
    static constexpr float Separation=210.f;
    static constexpr float MergeLength=162.f;
    static float Stop(int Lane) { return Lane<4 ? 10042.f : 9988.f; }
    static float Limit(int Lane, float Ahead)
    {
        const float StopX=Stop(Lane);
        return Ahead-Separation<StopX ? Ahead-Separation : StopX;
    }
    static float Advance(float X, float LimitX, float Speed, float Dt)
    {
        if (X>=LimitX || Dt<=0.f) return X;
        const float Brake=30.f*std::sqrt(LimitX-X);
        const float Next=X+(Brake<Speed ? Brake : Speed)*Dt;
        return Next>LimitX ? LimitX : Next;
    }
    // Come in from the outer rails once upright, before the first charred
    // ends. Ease the direction as well as the path at both ends of the turn.
    static float Aisle(int Lane) { return Lane<4 ? -56.f : 51.f; }
    static float Fraction(float X)
    {
        const float T=(X-FBridgeTraverse::Board)/MergeLength;
        return T<0.f ? 0.f : (T>1.f ? 1.f : T);
    }
    static float Side(int Lane, float Start, float X)
    {
        const float T=Fraction(X);
        return Start+(Aisle(Lane)-Start)*T*T*(3.f-2.f*T);
    }
    static float Heading(int Lane, float Start, float X)
    {
        const float T=Fraction(X);
        return std::atan((Aisle(Lane)-Start)*6.f*T*(1.f-T)/MergeLength)*57.29577951f;
    }
};
