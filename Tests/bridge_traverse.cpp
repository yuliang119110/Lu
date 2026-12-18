#include "../Source/LudingBridge1935/BridgeTraverse.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>
#include <cmath>
using T=FBridgeTraverse;
int main()
{
    // A single pull has the same distance at any frame interval, including a
    // hitch long enough to exhaust the old linear interpolation in one step.
    for (float impulse : {68.f,128.f,168.f,210.f})
    {
        float legacy=impulse,expected=0.f;
        for (int i=0;i<180;++i)
        {
            legacy-=legacy*(2.8f/60.f);
            expected+=legacy*(.8f/60.f);
        }
        for (int hz : {12,15,24,30,36,45,60,72,90,120,144})
        {
            float speed=impulse,travel=0.f;
            assert(T::ConsumePull(speed,0.f)==0 && speed==impulse);
            for (int i=0;i<hz*3;++i)
            {
                const float step=T::ConsumePull(speed,1.f/hz);
                assert(step>=0.f && speed>=0.f);
                travel+=step;
            }
            assert(std::abs(travel-expected)<.001f);
            assert(std::abs(speed-legacy)<.001f);
        }
        float speed=impulse,distance=0.f;
        for (float dt : {.025f,.52f,.1f,.005f,.35f,2.f})
            distance+=T::ConsumePull(speed,dt);
        assert(std::abs(distance-expected)<.001f);
    }
    assert(T::Limit(264,-20,4,4,false).X==242);
    assert(T::Limit(8550,8800,4,4,false).X==8600);
    for(int lane : {3,4})
    for(float dir : {-1.f,1.f})
    for(float retreat : {.5f, 4.f, 12.f, 23.f, 36.f, 48.f})
    {
        const float lip=dir>0 ? T::GapStart-1.f : T::GapEnd+1.f;
        auto hit=T::Limit(lip,lip+dir*8.f,lane,lane,false);
        assert(hit.X==lip && hit.BlockedAfter(false,lane,lip));
        auto held=T::Limit(lip,lip,lane,lane,false);
        assert(held.BlockedAfter(true,lane,lip));
        auto away=T::Limit(lip,lip-dir*retreat,lane,lane,false);
        assert(!away.BlockedAfter(true,lane,lip));
        auto back=T::Limit(away.X,lip+dir*2.f,lane,lane,false);
        assert(back.X==lip && back.BlockedAfter(false,lane,away.X));
        const int continuous=lane==3 ? 2 : 5;
        auto shifting=T::Limit(lip,lip+dir*8.f,lane,continuous,true);
        assert(shifting.X==lip && !shifting.BlockedAfter(true,continuous,lip));
    }
    int samples=0;
    for(int sign:{1,-1})
    for(int a=0;a<9;++a)
    for(int b=0;b<9;++b)
    {
        if (std::abs(a-b)>1) continue;
        for(int frame=1;frame<=80;++frame)
        {
            float x=sign>0?6500:7045;
            bool blocked=false;
            for(int j=0;j<145;++j)
            {
                const bool moving=j<frame && a!=b;
                const auto step=T::Limit(x,x+sign*7.3f,a,b,moving);
                assert(!T::Missing(b,step.X));
                if(moving)
                {
                    assert(!T::Missing(a,step.X));
                    assert(!step.HitGap);
                }
                else if(step.HitGap)blocked=true;
                assert((step.X-x)*sign>=0);
                x=step.X;
                ++samples;
            }
            assert(blocked==T::BrokenLane(b));
            if(!blocked) assert(sign>0 ? x>6942 : x<6590);
        }
    }
    for(int a:{1,-1,T::Lunge})
    for(int b:{1,-1,T::Lunge})
    {
        T buffer;
        assert(buffer.Wait(a,true));
        assert(!buffer.Take(true));
        assert(buffer.Wait(b,true));
        assert(buffer.Take(false)==b);
        assert(!buffer.Take(false));
        assert(!buffer.Wait(b,false));
        assert(!buffer.Take(false));
    }
    std::printf("%d gap and transfer samples passed\n",samples);
}
