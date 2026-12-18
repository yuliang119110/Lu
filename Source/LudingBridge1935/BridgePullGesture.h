#pragma once
#include <cmath>

// Samples are centimetres projected on the calibrated bridge axis. Measure the
// actual retreat of the leading grip and the other hand reaching out. A change
// in hand order on its own can come from reaching for a menu or a tracking jump.
struct FBridgePullGesture
{
    int Extended=0;
    float Elapsed=0,Peak=0,FarBack=0,PrevL=0,PrevR=0;
    bool Valid=false;

    void Reset() { *this=FBridgePullGesture{}; }
    int Sample(float LeftX,float RightX,float Dt,bool Tracked,float HeadX=0.f)
    {
        const float L=LeftX-HeadX, R=RightX-HeadX;
        if (!Tracked || !(Dt>0 && Dt<.12f) || !(L> -85 && L<145 && R> -85 && R<145)
            || std::abs(L-R)>110.f)
        {
            Reset(); return 0;
        }
        const float Jump=Dt*460.f+2.6f;
        if (Valid && (std::abs(L-PrevL)>Jump || std::abs(R-PrevR)>Jump))
        {
            Reset(); return 0;
        }
        Valid=true;
        PrevL=L; PrevR=R;
        Elapsed+=Dt;
        if (Elapsed>1.35f) Extended=0;
        const int Ahead=L-R>12.f ? -1 : R-L>12.f ? 1 : 0;
        const float Forward=Extended<0 ? L : R;
        const float Back=Extended<0 ? R : L;
        if (Extended)
        {
            if (Forward>Peak) Peak=Forward;
            if (Back<FarBack) FarBack=Back;
        }
        if (!Ahead || Ahead==Extended) return 0;
        const int Result=(Extended && Elapsed>=.15f && Peak-Forward>=9.f && Back-FarBack>=5.f) ? Extended : 0;
        Extended=Ahead;
        Elapsed=0;
        Peak=Ahead<0 ? L : R;
        FarBack=Ahead<0 ? R : L;
        return Result;
    }
};
