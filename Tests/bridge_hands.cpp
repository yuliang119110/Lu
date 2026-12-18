#include "../Source/LudingBridge1935/BridgeHandPath.h"
#include <cstdio>
#include <cassert>
#include <initializer_list>
using Hands=FBridgeHandPath;

static void emit(int track, int frame, int side, Hands::FPose p)
{
	std::printf("%d,%d,%d,%.6f,%.6f,%.6f,%.6f,%.6f\n",track,frame,side,p.X,p.Lane,p.Lift,p.Open,p.Turn);
}
int main(int argc, char** argv)
{
	assert(Hands::Brace(94,0,0)==0 && Hands::Brace(46,0,0)==1);
	assert(Hands::Brace(46,0,1)==0);
	for (int x=30;x<109;++x)
		assert(Hands::Brace(x,0,0)>=Hands::Brace(x+1,0,0));
	// Every intermediate pose stays on one path, including the closing half.
	float previous=0;
	for(int i=0;i<=100;++i)
	{
		const auto p=Hands::Flight({100,3},{166,3},i/100.f);
		assert(std::abs(p.Turn-.4f*p.Open)<1e-5f);
		assert(i<=50 ? p.Open>=previous : p.Open<=previous);
		assert((i<27 || i>73) || p.Open>.6499f);
		previous=p.Open;
	}
	for(int hz : {12,30,60,72,90,120})
	{
		float worst=0;
		int samples=0;
		for(int route=0;route<9;++route)
		{
			Hands hands;
			float x=264;
			int lane=route;
			hands.Reset(x,lane);
			auto run=[&](int count,float speed,bool hang=false)
			{
				for (int f=0; f<count; ++f)
				{
					x+=speed/hz;
					hands.Tick(x,lane,hang,1.f/hz);
					assert(!hands.Pose(0).Open || !hands.Pose(1).Open);
					assert(hands.GaitPhase()>=0 && hands.GaitPhase()<1);
					if (hands.Moving<0) assert(hands.GaitPhase()==0 || hands.GaitPhase()==.5f);
					for(int i=0;i<2;++i)
					{
						auto p=hands.Pose(i);
						const float b=Hands::Brace(p.X-x,p.Lift,hang ? 1.f : 0.f);
						assert(b>=0 && b<=1 && std::abs(hands.SupportLean())<=1.00001f);
						if (hands.Moving<0) assert(!hands.SupportLean());
						worst=std::fmax(worst,std::abs(p.X-x-66));
						if (p.Open==0)
						{
							int l=int(p.Lane);
							assert(l==p.Lane && !p.Lift && !p.Turn);
							assert(int(p.X)%22==((l==2||l==3||l==6||l==7)?1:12));
							assert(!((l==3||l==4)&&p.X>6430&&p.X<7110));
						}
					}
					++samples;
				}
			};
			for(int i=0;i<18;++i)
			{
				lane=8-std::abs((route+i)%16-8);
				run(hz/2,0);
				assert(hands.Moving==-1);
				assert(hands.Planted[0].Lane==Hands::Rail(lane,0,x,false));
				assert(hands.Planted[1].Lane==Hands::Rail(lane,1,x,false));
				run(hz/2,163);
				run(hz/6,-125);
				run(hz/4,0,true);
				run(hz/2,0);
				run(hz/8,440);
				run(hz/2,0);
				assert(hands.Moving==-1);
			}
			lane=route;
			run(hz,0);
			run(hz*36,162.8f);
			run(hz*16,-125);
			run(hz,0);
			assert(hands.Moving==-1);
		}
		std::fprintf(stderr,"%d Hz: %d frames, maximum deviation from 66 cm = %.1f cm\n",hz,samples,worst);
		assert(worst<41);
	}
	// At every short stop on this stride, finish without a second release.
	for(int cm=4;cm<=16;++cm)
	{
		Hands h;
		h.Reset(297,4);
		for(int i=1;i<=cm;++i)h.Tick(297+i,4,false,1.f/90);
		float previousX=h.Pose(0).X;
		bool landed=false;
		for(int i=0;i<90;++i)
		{
			h.Tick(297+cm,4,false,1.f/90);
			auto pose=h.Pose(0);
			assert(pose.X>=previousX-.001f);
			if(landed)assert(!pose.Open);
			previousX=pose.X;
			landed|=pose.Open==0;
		}
		assert(landed && previousX>=297+cm+53);
	}
	// A hand which has just completed the stroke on key-up stays closed.
	Hands settle;
	settle.Reset(132,4);
	for(int i=1;i<=22;++i) settle.Tick(132+i,4,false,1.f/90);
	for(int i=0;i<60;++i) settle.Tick(154,4,false,1.f/90);
	for(int i=1;i<=11;++i)
	{
		settle.Tick(154+i,4,false,1.f/90);
		assert(settle.Pose(1).Open==0);
	}
	// Retreat after a stationary lane change. The hand which reached far
	// sideways must step back before the torso carries it beyond arm length.
	for (int hz : {30,60,72,90,120})
	{
		float farthest=0;
		for (int offset=0;offset<66;offset++)
		{
			Hands h;
			float x=2020+offset;
			h.Reset(x,4);
			for (int frame=0;frame<hz*4;frame++)
			{
				float t=float(frame)/hz;
				x+=(t<.7f ? 163.f : t<1.4f ? 0.f : -125.f)/hz;
				h.Tick(x,t>.7f ? 5 : 4,false,1.f/hz);
				for (int i=0;i<2;i++)
				{
					const float extent=h.Pose(i).X-x;
					assert(extent>=30 && extent<=108);
					farthest=std::fmax(farthest,extent);
				}
			}
		}
		std::fprintf(stderr,"%d Hz after lane change, max forward reach %.2f cm\n",hz,farthest);
	}
	// Keep the initial origin of the Blender comparison film for matching shots.
	std::FILE* elbows=argc>1 ? std::fopen(argv[1],"w") : nullptr;
	if (argc>1) assert(elbows);
	Hands preview;
	preview.Reset(132,4);
	for(int frame=0;frame<=72;++frame)
	{
		float x=132+std::fmin(66.f,frame*1.65f);
		preview.Tick(x,frame>40 ? 5 : 4,false,.01f);
		for(int side=0;side<2;++side)
		{
			const auto p=preview.Pose(side);
			emit(11,frame,side,p);
			if(elbows) std::fprintf(elbows,"%d,%d,%.7f,%.7f\n",frame,side,Hands::Brace(p.X-x,p.Lift,0),preview.SupportLean());
		}
	}
	if(elbows) std::fclose(elbows);
	for(int i=0;i<=100;++i)
		for(int side=0;side<2;++side)
		{
			int a=side?5:3;
			int b=side?6:4;
			for(int j=0;j<8;++j)
			{
				int source=j>=4?190:4;
				int first=(j&1)?b:a,last=(j&1)?a:b;
				if (j>=4) {first=side?5:2; last=side?6:1; if(j&1){int tmp=first;first=last;last=tmp;}}
				int direction=j&2 ? (side?1:-1) : 0;
				emit(j,i,side,Hands::Flight(Hands::Ring(source,side,first),direction ? Hands::Ring(source+direction,side,last) : Hands::Snap(source*33.f+78.f,last),i*.01f));
			}
			emit(8,i,side,Hands::Flight({side?210.f:221.f,a},{side?276.f:287.f,a},i*.01f));
		}
}
