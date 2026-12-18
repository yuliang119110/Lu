#pragma once

#include "BridgeHandPath.h"

// Foot contacts are staggered. First unweight the foot on the destination side,
// then cross the rail, then lower the toes. The body has its own easing curve.
struct FBridgeFootTransfer
{
    float Travel=0, Lift=0, PhaseOffset=0, SideOffset=0;
    static float Offset(int Lane)
    {
        // The upright links on these four lanes start half a pair earlier.
        return (Lane==2 || Lane==3 || Lane==6 || Lane==7) ? 1.f/6.f : 0.f;
    }
    static FBridgeFootTransfer Sample(int From,int To,int Foot,float Time)
    {
        FBridgeFootTransfer T;
        if (From==To || Time>=1.f)
        {
            T.Travel=1;
            T.PhaseOffset=Offset(To);
            return T;
        }
        const bool Starts = (To>From)==(Foot==1);
        const float Step=FBridgeHandPath::Clamp((Time-(Starts ? 0.f : .50f))/.50f);
        T.Travel=FBridgeHandPath::Ease((Step-.17f)/.66f);
        T.Lift=10.2f*FBridgeHandPath::Ease((Step>.5f ? 1.f-Step : Step)/.28f);
        T.PhaseOffset=Offset(From)+(Offset(To)-Offset(From))*T.Travel;
        T.SideOffset=35.f*(To-From)*(T.Travel-FBridgeHandPath::Ease(Time));
        return T;
    }
};
