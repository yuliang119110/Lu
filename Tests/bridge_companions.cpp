// Standalone checks for the supported transition and the two walking files.
#include "../Source/LudingBridge1935/BridgeCompanionDeck.h"
#include "../Source/LudingBridge1935/BridgeCoalBeds.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <initializer_list>
#include <algorithm>

using Path=FBridgeCompanionDeck;
using Bridge=FBridgeTraverse;
int main()
{
    int samples=0;
    float nearest=10000.f, maxYaw=0.f;
    for (int lane : {1,2,7,8})
    {
        const float y=(lane-4)*35.f;
        assert(Path::Side(lane,y,Bridge::Board)==y);
        assert(Path::Heading(lane,y,Bridge::Board)==0.f);
        assert(Bridge::Rise(8464)==0 && Bridge::Rise(8532)==.5f && Bridge::Rise(8600)==1);
        for(float x=8600;x<=Path::Stop(lane);x+=.5f)
        {
            const float side=Path::Side(lane,y,x),yaw=Path::Heading(lane,y,x);
            assert(std::abs(side)>=50 && std::abs(side)<=140);
            maxYaw=std::max(maxYaw,std::abs(yaw));
            if(x>=8762) assert(yaw==0 && std::abs(side-Path::Aisle(lane))<.001);
            for(const auto& bed : BridgeCoalBeds)
                nearest=std::min(nearest,std::hypot(x-bed.X,side-bed.Y));
        }
        for(int hz : {12,24,30,45,72,90,120,144,240})
        for(float lead : {12.f,100.f,245.f,375.f})
        {
            float a=7220.f+lead,b=7220.f;
            const float end=Path::Stop(lane),dt=1.f/hz;
            bool merged=false;
            for(int i=0;i<hz*24;++i)
            {
                const float prev=a,last=b;
                if(i<hz*4 || i>hz*6)
                    a=Path::Advance(prev,prev<Bridge::Board ? Bridge::Board : end,prev<Bridge::Board ? 162.8f : 260.f,dt);
                const float bound=Path::Limit(lane,a);
                b=Path::Advance(last,std::min(last<Bridge::Board ? Bridge::Board : end,bound),last<Bridge::Board ? 308.f : 260.f,dt);
                assert(a>=prev && b>=last && b<a);
                assert(a<=end && a-prev<=260*dt+.001f && b-last<=308*dt+.001f);
                if(a-b>=Path::Separation-.005f) merged=true;
                if(merged) assert(a-b>=Path::Separation-.005f);
                if(b>8464) assert(merged);
                if(i>=hz*20) assert(a==prev && b==last);
                ++samples;
            }
            assert(a==end && b==end-Path::Separation);
        }
    }
    assert(nearest>35 && maxYaw<40);
    std::printf("%d movement samples, %.1f cm minimum centre distance to ember anchors, %.1f deg peak heading\n",samples,nearest,maxYaw);
}
