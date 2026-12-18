#include "../Source/LudingBridge1935/BridgeDeckJump.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <initializer_list>

int main()
{
    using J=FBridgeDeckJump;
    int samples=0;
    for (int hz : {12,18,24,30,45,60,72,90,100,120,144,240})
    {
        J jump;
        assert(!jump.Airborne() && jump.Weight()==0 && jump.Height()==0);
        jump.Start();
        assert(jump.Airborne() && jump.Key()==0);
        for (int n=1;n<=2*hz;++n)
        {
            const float previous=jump.Key();
            jump.Advance(1.f/hz);
            const float age=jump.Time;
            if (jump.Airborne())
            {
                jump.Start();
                assert(jump.Time==age);
            }
            const double t=double(n)/hz;
            const double estimate=std::fmax(0.,420.*t-490.*t*t);
            assert(std::abs(jump.Height()-estimate)<.002);
            assert(previous<=jump.Key() && jump.Key()<=J::LastKey);
            assert(jump.Weight()>=0 && jump.Weight()<=1);
            ++samples;
        }
        assert(!jump.Airborne() && jump.Height()==0 && jump.Weight()==0);
    }
    J jump;
    jump.Start();
    jump.Advance(J::Flight*.5f);
    assert(jump.Key()==24 && jump.Weight()==1 && std::abs(jump.Height()-90)<.0001f);
    jump.Advance(J::Flight*.5f);
    assert(jump.Key()==J::ContactKey && !jump.Airborne() && jump.Height()==0);
    jump.Start();
    jump.Advance(.3f);
    jump={};
    assert(!jump.Airborne() && jump.Weight()==0);
    jump.Start();
    jump.Advance(1.25f);
    assert(!jump.Airborne() && jump.Weight()==0 && jump.Key()==J::LastKey);
    std::printf("%d jump samples, apex 90 cm, no airborne restart\n",samples);
}
