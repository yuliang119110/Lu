// Approach planks, narrow supports and reversals. No Unreal dependency.
#include "../Source/LudingBridge1935/BridgeHandPath.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <initializer_list>

int main()
{
    using Path=FBridgeHandPath;
    int samples=0;
    float peak=0;
    for (int lane=0;lane<=8;lane++)
    {
        Path h;
        h.Reset(6461,lane);
        const float y=(lane-4)*35.f;
        const float centre=17.5f*(h.Pose(0).Lane+h.Pose(1).Lane-8.f);
        const bool narrow=(lane==0 || lane==2 || lane==5 || lane==8);
        const float offset=h.NarrowView(y,0);
        assert(std::abs(offset-(narrow ? centre-y : 0.f))<.01f);
        for(int hz : {24,30,45,60,72,90,120,144})
        for(float velocity : {79.f,162.8f,246.f,304.f})
        {
            float x=8150.f;
            h.Reset(x,lane);
            bool planted[2]={};
            auto run=[&](int count,float speed)
            {
                for (int i=0;i<count;++i)
                {
                    Path before=h;
                    x+=speed/hz;
                    h.Tick(x,lane,false,1.f/hz);
                    for (int side=0;side<2;++side)
                    {
                        const auto s=h.Support(side);
                        ++samples;
                        assert(s.Plant>=0 && s.Plant<=s.Timber && s.Timber<=1);
                        assert(s.Hand.Lift>=0 && s.Hand.Open<.651f);
                        if (s.Timber>0) assert(s.Hand.Open>.649f);
                        if (s.Hand.Lift<.001f && s.Timber==1)
                        {
                            planted[side]=true;
                            assert(std::abs(s.Hand.X-Path::BoardCentre(s.Hand.X))<.01f);
                            assert(s.Plant>.999f);
                        }
                        if (s.Timber==0 && s.Hand.Lift==0) assert(s.Hand.X<8378.f);
                        const auto last=before.Support(side);
                        const float dtX=std::abs(s.Hand.X-last.Hand.X);
                        if (dtX*hz>peak) peak=dtX*hz;
                        if (before.Moving!=side && h.Moving!=side && std::abs(speed)<.01f)
                            assert(dtX<.02f);
                    }
                }
            };
            run(int(428*hz/velocity),velocity);
            run(hz,0);
            assert(planted[0] && planted[1]);
            run(int(428*hz/velocity),-velocity);
            run(hz,0);
            for (int side=0;side<2;++side)
                assert(h.Support(side).Timber==0 && h.Support(side).Hand.Open<.01f);
        }
    }
    // Stop the rapid snap-back when reversing on the first board from returning.
    assert(peak<1800.f);
    std::printf("%d support samples, max projected reach speed %.1f cm/s\n",samples,peak);
}
