#include "../Source/LudingBridge1935/BridgeFootTransfer.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>
int main()
{
    int count=0;
    for(int hz : {24,30,60,72,90,120,240})
    for(int lane=0;lane<=8;++lane)
    for(int s : {-1,1})
    {
        if(lane+s<0 || lane+s>8) continue;
        float prev[2]{};
        for (int n=0;n<=hz+1;++n)
        {
            const float t=float(n)/hz;
            FBridgeFootTransfer feet[2];
            for(int side=0;side<2;++side)
            {
                auto a=FBridgeFootTransfer::Sample(lane,lane+s,side,t);
                assert(a.Travel>=prev[side] && a.Travel<=1);
                assert(a.Lift>=0 && a.Lift<10.21f);
                assert(std::abs(a.SideOffset)<24.f);
                if(a.Travel>.1f && a.Travel<.9f) assert(a.Lift>=9.8f);
                if(a.Travel==0||a.Travel==1)
                {
                    const int rail=a.Travel==0?lane:lane+s;
                    const float y=35.f*(lane+s*FBridgeHandPath::Ease(t))+a.SideOffset;
                    assert(std::abs(y-35.f*rail)<.001f);
                    assert(std::abs(a.PhaseOffset-FBridgeFootTransfer::Offset(rail))<1.e-6f);
                }
                prev[side]=a.Travel;feet[side]=a;
                ++count;
            }
            assert(feet[s>0].Travel>=feet[s<0].Travel);
            assert(feet[0].Lift<.001f || feet[1].Lift<.001f);
        }
    }
    std::printf("%d foot transfer samples passed.\n",count);
}
