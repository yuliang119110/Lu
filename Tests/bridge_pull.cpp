#include "../Source/LudingBridge1935/BridgePullGesture.h"
#include <cassert>
#include <cstdio>
#include <cmath>
#include <limits>
#include <initializer_list>
int main()
{
    constexpr float Pi=3.14159265f;
    int samples=0,accepted=0;
    for(int hz : {30,45,60,72,80,90,120,144})
    {
        FBridgePullGesture detector;
        const float dt=1.f/hz;
        for(float rate : {.6f,1.f,1.6f})
        for(int side : {-1,1})
        {
            detector.Reset();
            int count=0;
            for(int n=0;n<hz*4/rate;++n)
            {
                const float arm=side*15.f*std::cos(2.f*Pi*rate*n*dt);
                const float torso=20.f*std::sin(6.f*n*dt);
                const float shake=.41f*std::sin(14.5f*n);
                const int pull=detector.Sample(33+torso+arm+shake,33+torso-arm-shake,dt,true,torso);
                if(pull)
                {
                    assert(pull==side*(count%2?1:-1));
                    ++count;
                }
                ++samples;
            }
            assert(count==8);
            accepted+=count;
        }
        for(int test=0;test<7;++test)
        {
            detector.Reset();
            for(int n=0;n<hz*4;++n)
            {
                const float arm=21*std::cos(2.f*Pi*n*dt);
                const float torso=40*std::sin(Pi*n*dt);
                const float step=(n%(hz/2)==0)?40.f:-40.f;
                float l=35,r=35;
                if (test==0) {l+=torso+6;r+=torso-6;}
                if (test==1) l+=arm;
                if (test==2) r-=arm;
                if (test==3) {l+=step;r-=step;}
                if (test==4) {l+=.14f*arm;r-=.14f*arm;}
                if (test==5) {l+=arm;r-=arm;}
                if (test==6) {l+=torso+arm;r+=torso+arm;}
                assert(!detector.Sample(l,r,dt,test!=5)); ++samples;
            }
        }
        detector.Reset();
        assert(!detector.Sample(15,0,.01f,true));
        assert(!detector.Sample(0,15,.01f,false));
        assert(!detector.Sample(0,15,.01f,true));
        assert(!detector.Sample(15,0,.2f,true));
        assert(!detector.Sample(std::numeric_limits<float>::quiet_NaN(),0,.02f,true));
        assert(!detector.Sample(0,0,.02f,true,std::numeric_limits<float>::infinity()));
        assert(!detector.Sample(120,-10,dt,true));
        assert(!detector.Valid);
    }
    std::printf("%d tracked samples, %d alternating pulls, no negative-control triggers\n",samples,accepted);
}
