#pragma once

// The pawn owns the vertical displacement. The authored clip supplies
// independent limb poses and compresses the knees after ground contact.
struct FBridgeDeckJump
{
    static constexpr float Speed=420.f, Gravity=980.f;
    static constexpr float Flight=2.f*Speed/Gravity, Recovery=.24f;
    static constexpr int ContactKey=48, LastKey=72;
    float Time=Flight+Recovery;

    bool Airborne() const { return Time<Flight; }
    void Start() { if (!Airborne()) Time=0.f; }
    void Advance(float Dt)
    {
        if (Dt>0.f && Time<Flight+Recovery)
        {
            Time+=Dt;
            if (Time>Flight+Recovery) Time=Flight+Recovery;
        }
    }
    float Height() const
    {
        return Airborne() ? .5f*Gravity*Time*(Flight-Time) : 0.f;
    }
    float Key() const
    {
        if (Time>=Flight+Recovery) return LastKey;
        if (Airborne()) return ContactKey*(Time/Flight);
        return ContactKey+(LastKey-ContactKey)*((Time-Flight)/Recovery);
    }
    float Weight() const
    {
        if (Time>=Flight+Recovery) return 0.f;
        if (Time>=.096f && Time<=Flight+.045f) return 1.f;
        const float A=Time<.096f ? Time/.096f : (Flight+Recovery-Time)/(Recovery-.045f);
        return A*A*(3.f-2.f*A);
    }
};
